#include "alina/alina.hpp"
#include "glm/fwd.hpp"
#include "glm/matrix.hpp"
#include <RoxEngine/core/renderer/Material.hpp>
#include <format>
#include <functional>
#include <unordered_map>
#include <RoxEngine/core/base/Logger.hpp>
#include <RoxEngine/core/app/Engine.hpp>
#include <RoxEngine/core/renderer/RendereringPipeline.hpp>

namespace RoxEngine {
    Material::Material(const ShaderProgram& program, const std::string& vertexMain, const std::string& fragmentMain) 
        : mShaderProgram(program)
    {
        mDevice = Engine::Get()->GetWindow()->GetDevice().get();
        mVertexShader = mDevice->createShader(alina::ShaderType::VERTEX, program.code.data(), program.code.size(), vertexMain);
        mFragmentShader = mDevice->createShader(alina::ShaderType::FRAGMENT, program.code.data(), program.code.size(), fragmentMain); 

        auto cmd = mDevice->createCommandList();
        cmd->begin();
        for(auto& resource : mShaderProgram.reflection.resources) {
            switch(resource.kind) {
            case Reflection::ResourceInfo::UniformBuffer:
                if(resource.sharedName.length() > 0) {
                    mShaderResources.uboBinding.push_back(
                        alina::UniformBufferBinding()
                            .setBuffer(Engine::Get()->GetRenderingPipeline()->GetSharedUbo(
                                resource,
                                mShaderProgram.reflection.structs[resource.layoutIndex.value()]
                                ))
                            .setSet(resource.set)
                            .setBinding(resource.binding)
                    );
                } else if(resource.layoutIndex.has_value()){
                    auto ubo = mDevice->createBuffer(alina::BufferDesc().setType(alina::BufferType::UNIFORM));
                    cmd->writeBuffer(ubo, nullptr, mShaderProgram.reflection.structs[resource.layoutIndex.value()].size, 0);
                    mUbos.push_back(Ubo{ubo, resource.binding, resource.set});
                    mShaderResources.uboBinding.push_back(
                        alina::UniformBufferBinding()
                            .setBuffer(ubo)
                            .setSet(resource.set)
                            .setBinding(resource.binding)
                    );
                }
            break;
            case Reflection::ResourceInfo::StorageBuffer:
            case Reflection::ResourceInfo::Texture:
            case Reflection::ResourceInfo::Sampler:
                log::fatal("Unhandled resource kind at Material.cpp");
                break;
            }
        }
        cmd->end();
        mDevice->execute(cmd);
    }
    alina::GraphicsPipeline Material::GetGraphicsPipeline(AlinaGlue::InputLayoutPool& inputLayoutPool, AlinaGlue::GraphicsPipelinePool& pipelinePool) {
        if(mGraphicsPipeline) {
            return mGraphicsPipeline;
        }

        std::vector<alina::VertexAttributeDesc> inputlayout_desc;
        inputlayout_desc.resize(1);
        inputlayout_desc[0] = alina::VertexAttributeDesc().setFormat(alina::VertexAttributeFormat::Float).setArraySize(3).setStride(sizeof(float)*3);
        
        auto pipeline_desc = alina::GraphicsPipelineDesc()
            .setVertexShader(mVertexShader)
            .setFragmentShader(mFragmentShader)
            .setInputLayout(inputLayoutPool.Get(inputlayout_desc));
        
        mGraphicsPipeline = pipelinePool.Get(pipeline_desc);

        return mGraphicsPipeline;
    }
    std::optional<Material::ParsedPath> Material::parsePath(std::string_view path)
    {
        ParsedPath result;

        while (!path.empty())
        {
            auto dot = path.find('.');

            std::string_view segment =
                path.substr(0, dot);

            if (segment.empty())
                return std::nullopt;

            if (dot == std::string_view::npos)
                path.remove_prefix(path.size());
            else
                path.remove_prefix(dot + 1);

            // Field name.
            auto bracket = segment.find('[');

            std::string_view name =
                segment.substr(0, bracket);

            if (name.empty())
                return std::nullopt;

            result.elements.push_back({
                PathElementKind::Field,
                name,
                0
            });

            // Indices.
            if (bracket == std::string_view::npos)
                continue;

            std::string_view indices =
                segment.substr(bracket);

            while (!indices.empty())
            {
                if (indices.front() != '[')
                    return std::nullopt;

                indices.remove_prefix(1);

                size_t digits = 0;
                uint32_t index = 0;

                while (digits < indices.size())
                {
                    char c = indices[digits];

                    if (c < '0' || c > '9')
                        break;

                    index = index * 10 + (c - '0');
                    ++digits;
                }

                if (digits == 0 ||
                    digits >= indices.size() ||
                    indices[digits] != ']')
                {
                    return std::nullopt;
                }

                result.elements.push_back({
                    PathElementKind::Index,
                    {},
                    index
                });

                indices.remove_prefix(digits + 1);
            }
        }

        return result;
    }
    std::optional<Material::LookupResult> Material::lookup(const Material::ParsedPath& path) {
        if (path.elements.empty())
            return std::nullopt;

        auto it = path.elements.begin();

        // First element must select a top-level resource by name.
        if (it->kind != PathElementKind::Field)
            return std::nullopt;

        const Reflection::ResourceInfo* resource = nullptr;
        for (const auto& r : mShaderProgram.reflection.resources)
        {
            if (r.name == it->name)
            {
                resource = &r;
                break;
            }
        }
        //Fallback for unnamed resources
        if (!resource)
        {
            for (const auto& r : mShaderProgram.reflection.resources)
            {
                if (!r.name.empty() || !r.layoutIndex.has_value())
                    continue;

                const auto& layout = mShaderProgram.reflection.structs[r.layoutIndex.value()];
                bool hasField = false;
                for (const auto& f : layout.fields)
                {
                    if (f.name == it->name)
                    {
                        hasField = true;
                        break;
                    }
                }

                if (hasField)
                {
                    resource = &r;
                    break;
                }
            }
        }

        if (!resource)
            return std::nullopt;

        ++it;

        LookupResult result;
        result.resource = resource;

        // Resources with no layout (Texture, Sampler, ...) can't be descended into.
        if (!resource->layoutIndex.has_value())
        {
            if (it != path.elements.end())
                return std::nullopt;

            return result;
        }

        const Reflection::StructLayout* currentStruct =
            &mShaderProgram.reflection.structs[resource->layoutIndex.value()];

        while (it != path.elements.end())
        {
            // We can only descend into a struct via a field name.
            if (it->kind != PathElementKind::Field || !currentStruct)
                return std::nullopt;

            const Reflection::StructLayout::FieldInfo* field = nullptr;
            for (auto& f : currentStruct->fields)
            {
                if (f.name == it->name)
                {
                    field = &f;
                    break;
                }
            }

            if (!field)
                return std::nullopt;

            result.field = field;
            result.offset += field->offset;
            result.scalar = nullptr;
            currentStruct = nullptr;

            ++it;

            if (auto* scalar = std::get_if<Reflection::ScalarShape>(&field->type))
            {
                result.scalar = scalar;

                // Optional trailing index into this field, if it's an array.
                if (it != path.elements.end() && it->kind == PathElementKind::Index)
                {
                    if (field->arrayCount == 0)
                        return std::nullopt; // not an array

                    if (it->index >= field->arrayCount)
                        return std::nullopt; // out of bounds

                    result.offset += static_cast<size_t>(it->index) * field->arrayStride;

                    ++it;

                    // Only 1D arrays are supported right now; a second consecutive
                    // Index element here means the path over-indexed. Falling
                    // through, the next loop iteration will see kind == Index
                    // (not Field) and correctly reject it.
                }
            }
            else
            {
                // Nested struct.
                auto* nested = std::get_if<uint32_t>(&field->type);
                if (!nested || *nested >= mShaderProgram.reflection.structs.size())
                    return std::nullopt;
                currentStruct = &mShaderProgram.reflection.structs[*nested];

                // Array-of-struct isn't implemented yet, matching parsePath's
                // 1D-array limitation and the known gap in the extractor.
                if (it != path.elements.end() && it->kind == PathElementKind::Index)
                    return std::nullopt;
            }
        }

        return result;
    }
    bool Material::Set(std::string_view path, const void* data, size_t size) {
        auto paths = parsePath(path);
        if(!paths.has_value())
            return false;
        auto lookupResult = lookup(*paths);
        if(!lookupResult.has_value())
            return false;
        for(auto& ubo : mUbos) {
            if(ubo.bindingIndex == lookupResult->resource->binding && ubo.bindingSpace == lookupResult->resource->set) {
                auto cmd = mDevice->createCommandList();
                cmd->begin();
                cmd->writeBuffer(ubo.buffer, data, size, lookupResult->offset);
                cmd->end();
                mDevice->execute(cmd);
                return true;
            }
        }
        return false;
    }
}