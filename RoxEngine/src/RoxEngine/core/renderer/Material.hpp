#pragma once
#include <alina/alina.hpp>
#include <RoxEngine/core/base/Utils.hpp>
#include <RoxEngine/core/renderer/ShaderProgram.hpp>
#include <glm/glm.hpp>
#include <RoxEngine/core/renderer/alina/ResourcePool.hpp>
#include <string>

namespace RoxEngine {
    class Material {
    public:
        Material(const ShaderProgram& program, const std::string& vertexMain = "vertexMain", const std::string& fragmentMain = "fragmentMain");
        inline bool Set(std::string_view path, float value) { return Set(path,&value, sizeof(float));}
        inline bool Set(std::string_view path, glm::vec2 value) { return Set(path, &value.x, sizeof(glm::vec3));}
        inline bool Set(std::string_view path, glm::vec3 value) { return Set(path, &value.x, sizeof(glm::vec3));}
        inline bool Set(std::string_view path, glm::vec4 value) { return Set(path, &value.x, sizeof(glm::vec4));}
        inline bool Set(std::string_view path, glm::mat3 value) { return Set(path, &value[0][0], sizeof(glm::mat3));}
        inline bool Set(std::string_view path, glm::mat4 value) { return Set(path, &value[0][0], sizeof(glm::mat4));}
        inline alina::Shader GetVertexShader() {return mVertexShader;}    
        inline alina::Shader GetFragmentShader() {return mFragmentShader;}
        inline alina::ShaderResources& GetShaderResources() {return mShaderResources;}
        alina::GraphicsPipeline GetGraphicsPipeline(AlinaGlue::InputLayoutPool& inputLayoutPool, AlinaGlue::GraphicsPipelinePool& pipelinePool);     
    private:
        enum class PathElementKind {
            Field,
            Index
        };
        struct PathElement
        {
            PathElementKind kind;

            std::string_view name;
            uint32_t index = 0;
        };
        struct ParsedPath
        {
            std::vector<PathElement> elements;
        };
        struct LookupResult
        {
            const Reflection::ResourceInfo* resource = nullptr;
            const Reflection::StructLayout::FieldInfo* field = nullptr;
            const Reflection::ScalarShape* scalar = nullptr;

            size_t offset = 0;
        };
        struct Ubo {
            alina::Buffer buffer;
            unsigned bindingIndex = 0;
            unsigned bindingSpace = 0;
        };

        std::optional<ParsedPath> parsePath(std::string_view path);
        std::optional<LookupResult> lookup(const ParsedPath& path);
        bool Set(std::string_view path, const void* data, size_t size);
  
        alina::IDevice* mDevice;
        alina::Shader mVertexShader, mFragmentShader;
        ShaderProgram mShaderProgram;
        std::vector<Ubo> mUbos;
        alina::ShaderResources mShaderResources;
        alina::GraphicsPipeline mGraphicsPipeline;
    };
}