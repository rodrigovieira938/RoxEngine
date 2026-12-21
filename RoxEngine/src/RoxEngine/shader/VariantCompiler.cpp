#include <RoxEngine/core/base/Result.hpp>
#include <RoxEngine/shader/MetadataParser.hpp>
#include <RoxEngine/shader/VariantCompiler.hpp>
#include <slang-com-ptr.h>
#include <slang.h>
#include <fstream>
#include <cstring>
#include <filesystem>
#include <unordered_map>

#define GET_SESSION ((slang::ISession*)mSession)
#define GET_COMPILED_PROGRAM ((slang::IComponentType*)mCompiledProgram)

namespace RoxEngine::shader {
    namespace utils {
        std::string blobToString(slang::IBlob* blob)
        {
            if (!blob) return {};
            return std::string(static_cast<const char*>(blob->getBufferPointer()),
                                blob->getBufferSize());
        }
        std::vector<uint8_t> blobToByteVec(slang::IBlob* blob)
        {
            if(!blob) return {};
            return std::vector<uint8_t>((uint8_t*)blob->getBufferPointer(), ((uint8_t*)blob->getBufferPointer())+blob->getBufferSize());
        }
        void appendDiagnostics(std::string& out, slang::IBlob* diagnostics)
        {
            if (!diagnostics) return;
            std::string text = blobToString(diagnostics);
            if (!text.empty()) out += text;
        }
        Stage convertSlangStage(SlangStage stage) {
            switch(stage) {
            case SLANG_STAGE_VERTEX:
                return Stage::Vertex;
            case SLANG_STAGE_FRAGMENT:
                return Stage::Fragment;
            case SLANG_STAGE_NONE:
            case SLANG_STAGE_HULL:
            case SLANG_STAGE_DOMAIN:
            case SLANG_STAGE_GEOMETRY:
            case SLANG_STAGE_COMPUTE:
            case SLANG_STAGE_RAY_GENERATION:
            case SLANG_STAGE_INTERSECTION:
            case SLANG_STAGE_ANY_HIT:
            case SLANG_STAGE_CLOSEST_HIT:
            case SLANG_STAGE_MISS:
            case SLANG_STAGE_CALLABLE:
            case SLANG_STAGE_MESH:
            case SLANG_STAGE_AMPLIFICATION:
            case SLANG_STAGE_DISPATCH:
            case SLANG_STAGE_COUNT:
                return Stage::Unknowed;
              break;
            }
        }
    }
    static Slang::ComPtr<slang::IGlobalSession> sGlobalSession = nullptr;
    VariantCompiler::VariantCompiler(Metadata metadata, const std::string& source, const std::string& path, const std::vector<PermutationChoice>& typeChoices, const std::vector<PermutationChoice>& macroChoices)
     : mMetadata(metadata), mSource(source), mPath(path)
     , mMacroChoices(macroChoices), mTypeChoices(typeChoices)
    {
        if(sGlobalSession == nullptr) {
            if (SLANG_FAILED(slang::createGlobalSession(sGlobalSession.writeRef())))
            {
                mInitError = "failed to create Slang global session";
                return;
            }
        }

        slang::TargetDesc target;
        target.format = SLANG_SPIRV;

        slang::SessionDesc sessionDesc;
        sessionDesc.targets = &target;
        sessionDesc.targetCount = 1;
        sessionDesc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;

        //allow relative paths
        std::string shaderDirectory = std::filesystem::path(mPath).parent_path().generic_string();
        if (shaderDirectory.empty())
            shaderDirectory = ".";
        const char* searchPaths[] = { shaderDirectory.c_str() };
        sessionDesc.searchPaths = searchPaths;
        sessionDesc.searchPathCount = 1;

        std::vector<slang::PreprocessorMacroDesc> macroDescs;
        macroDescs.reserve(mMacroChoices.size());
        for (const PermutationChoice& choice : mMacroChoices)
        {
            slang::PreprocessorMacroDesc desc;
            desc.name = choice.name.c_str();
            desc.value = choice.value.c_str();
            macroDescs.push_back(desc);
        }
        sessionDesc.preprocessorMacros = macroDescs.data();
        sessionDesc.preprocessorMacroCount = macroDescs.size();

        if (SLANG_FAILED(sGlobalSession->createSession(sessionDesc, (slang::ISession**)&mSession)))
        {
            mInitError = "failed to create Slang session";
        }
    }
    VariantCompiler::~VariantCompiler() {
        if(mSession)
            GET_SESSION->Release();
        if(mCompiledProgram)
            GET_COMPILED_PROGRAM->Release();
    }
    Result<ShaderError, ShaderProgram> VariantCompiler::Compile() {
        if(!mInitError.empty()) {
            return Result<ShaderError, ShaderProgram>(ShaderError(mInitError));
        }
        Slang::ComPtr<slang::IBlob> loadDiagnostics;
        slang::IModule* module = GET_SESSION->loadModuleFromSourceString(mMetadata.name.c_str(), mPath.c_str(), mSource.c_str(), loadDiagnostics.writeRef());
        utils::appendDiagnostics(mDiagnostics, loadDiagnostics);
        if(!module) {
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }

        std::vector<Slang::ComPtr<slang::IEntryPoint>> entryPoints;

        SlangInt32 entryPointCount = module->getDefinedEntryPointCount();
        for (SlangInt32 i = 0; i < entryPointCount; ++i)
        {
            Slang::ComPtr<slang::IEntryPoint> entryPoint;
            if (SLANG_FAILED(module->getDefinedEntryPoint(i, entryPoint.writeRef())))
                continue;
            entryPoints.push_back(std::move(entryPoint));
        }

        if (entryPoints.empty())
        {
            mDiagnostics += "no [shader(\"...\")] entry points found in " + mPath + "\n";
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }
        
        std::vector<slang::IComponentType*> components;
        components.push_back(module);
        for (auto& ep : entryPoints)
            components.push_back(ep.get());
        
            Slang::ComPtr<slang::IComponentType> composite;
        Slang::ComPtr<slang::IBlob> compositeDiagnostics;
        if (SLANG_FAILED(GET_SESSION->createCompositeComponentType(
                components.data(),
                static_cast<SlangInt>(components.size()),
                composite.writeRef(),
                compositeDiagnostics.writeRef())))
        {
            utils::appendDiagnostics(mDiagnostics, compositeDiagnostics);
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }
        utils::appendDiagnostics(mDiagnostics, compositeDiagnostics);
        Slang::ComPtr<slang::IComponentType> linked;
        Slang::ComPtr<slang::IBlob> linkDiagnostics;
        if (SLANG_FAILED(composite->link(linked.writeRef(), linkDiagnostics.writeRef())))
        {
            utils::appendDiagnostics(mDiagnostics, linkDiagnostics);
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }
        utils::appendDiagnostics(mDiagnostics, linkDiagnostics);

        slang::IComponentType* compiledProgram = linked;

        if(!mTypeChoices.empty())
        {
            slang::ProgramLayout* layout = linked->getLayout();
            if (!layout)
            {
                mDiagnostics += "could not get program layout to resolve "
                                       "type permutation arguments for " + mPath + "\n";
                return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
            }
            std::vector<slang::SpecializationArg> specArgs;
            specArgs.reserve(mTypeChoices.size());
            for (const PermutationChoice& choice : mTypeChoices)
            {
                slang::TypeReflection* type = layout->findTypeByName(choice.value.c_str());
                if (!type)
                {
                    mDiagnostics += "unknown type '" + choice.value +
                        "' for type permutation '" + choice.name + "' in " + mPath + "\n";
                    return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
                }
                specArgs.push_back(slang::SpecializationArg::fromType(type));
            }
            Slang::ComPtr<slang::IComponentType> specialized;
            Slang::ComPtr<slang::IBlob> specializeDiagnostics;
            if (SLANG_FAILED(linked->specialize(
                    specArgs.data(),
                    static_cast<SlangInt>(specArgs.size()),
                    specialized.writeRef(),
                    specializeDiagnostics.writeRef())))
            {
                utils::appendDiagnostics(mDiagnostics, specializeDiagnostics);
                return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
            }
            utils::appendDiagnostics(mDiagnostics, specializeDiagnostics);
            compiledProgram = specialized;
        }
        Slang::ComPtr<slang::IBlob> code;
        Slang::ComPtr<slang::IBlob> codeDiagnostics;
        SlangResult codeResult = compiledProgram->getTargetCode(0, code.writeRef(), codeDiagnostics.writeRef());
        utils::appendDiagnostics(mDiagnostics, codeDiagnostics);
        if(SLANG_FAILED(codeResult)) {
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }

        std::vector<EntryPointInfo> entryPointInfos;
        auto layout = compiledProgram->getLayout();
        entryPointInfos.reserve(layout->getEntryPointCount());
        for(int i = 0; i < layout->getEntryPointCount(); i++) {
            auto ep = layout->getEntryPointByIndex(i);
            EntryPointInfo info;
            info.name = ep->getName();
            info.stage = utils::convertSlangStage(ep->getStage());
            entryPointInfos.push_back(info);
        }
        mCompiledProgram = (void*)compiledProgram;

        ShaderProgram program;
        program.target = Target::SPIRV;
        program.code = utils::blobToByteVec(code);
        program.entryPoints = entryPointInfos;
        //Copies the render state but not the name, domain and permutations
        program.metadata = mMetadata;
        compiledProgram->AddRef(); //Add the ref for this class
        

        return extractReflection(program);
    }
    namespace {
        using Shape = Reflection::ScalarShape;
        using Field = Reflection::StructLayout::FieldInfo;

        bool toScalarKind(slang::TypeReflection::ScalarType type, Shape::Kind& kind)
        {
            switch (type)
            {
            case slang::TypeReflection::ScalarType::Bool:    kind = Shape::Bool;   return true;
            case slang::TypeReflection::ScalarType::Int8:
            case slang::TypeReflection::ScalarType::Int16:
            case slang::TypeReflection::ScalarType::Int32:
            case slang::TypeReflection::ScalarType::Int64:
                                                             kind = Shape::Int;    return true;
            case slang::TypeReflection::ScalarType::UInt8:
            case slang::TypeReflection::ScalarType::UInt16:
            case slang::TypeReflection::ScalarType::UInt32:
            case slang::TypeReflection::ScalarType::UInt64:  kind = Shape::Uint;    return true;
            case slang::TypeReflection::ScalarType::Float16: kind = Shape::Half;   return true;
            case slang::TypeReflection::ScalarType::Float32: kind = Shape::Float;  return true;
            case slang::TypeReflection::ScalarType::Float64: kind = Shape::Double; return true;
            default: return false;
            }
        }

        bool isResourceKind(slang::TypeReflection::Kind kind)
        {
            return kind == slang::TypeReflection::Kind::Resource ||
                   kind == slang::TypeReflection::Kind::SamplerState ||
                   kind == slang::TypeReflection::Kind::TextureBuffer ||
                   kind == slang::TypeReflection::Kind::ConstantBuffer ||
                   kind == slang::TypeReflection::Kind::ParameterBlock;
        }

        // Reads [SharedUbo("name")] from a global parameter, empty if absent.
        std::string readSharedName(slang::VariableLayoutReflection* param)
        {
            slang::VariableReflection* var = param->getVariable();
            if (!var) return {};
            unsigned count = var->getUserAttributeCount();
            for (unsigned a = 0; a < count; ++a)
            {
                slang::Attribute* attr = var->getUserAttributeByIndex(a);
                if (!attr || std::strcmp(attr->getName(), "SharedUbo") != 0) continue;
                if (attr->getArgumentCount() != 1) continue;
                size_t size = 0;
                const char* value = attr->getArgumentValueString(0, &size); // null if not a string
                if (value) return std::string(value, size);
            }
            return {};
        }

        struct ReflectionBuilder
        {
            explicit ReflectionBuilder(Reflection& reflection) : out(reflection) {}

            Reflection& out;
            std::unordered_map<slang::TypeReflection*, uint32_t> structIndices;
            std::string error;   // non-empty => failed
            std::string warnings;

            // Scalar: columns = rows = 0. Vector: columns = element count. Matrix: columns/rows + matrixStride.
            bool shapeOf(slang::TypeLayoutReflection* typeLayout, Shape& shape, const std::string& what)
            {
                slang::TypeReflection::Kind kind = typeLayout->getKind();
                if (kind != slang::TypeReflection::Kind::Scalar &&
                    kind != slang::TypeReflection::Kind::Vector &&
                    kind != slang::TypeReflection::Kind::Matrix)
                {
                    error = "unsupported type for '" + what + "'";
                    return false;
                }
                slang::TypeReflection* type = typeLayout->getType();
                if (!toScalarKind(type->getScalarType(), shape.base))
                {
                    error = "unsupported scalar type for '" + what + "'";
                    return false;
                }
                if (kind == slang::TypeReflection::Kind::Vector)
                {
                    shape.columns = static_cast<uint32_t>(type->getElementCount());
                }
                else if (kind == slang::TypeReflection::Kind::Matrix)
                {
                    shape.rows = type->getRowCount();
                    shape.columns = type->getColumnCount();
                    shape.matrixStride = static_cast<uint32_t>(typeLayout->getElementTypeLayout()->getStride());
                }
                return true;
            }

            bool reflectField(slang::VariableLayoutReflection* var, Field& field)
            {
                slang::TypeLayoutReflection* typeLayout = var->getTypeLayout();
                field.name = var->getName() ? var->getName() : "";
                field.offset = static_cast<uint32_t>(var->getOffset(slang::ParameterCategory::Uniform));
                field.size = static_cast<uint32_t>(typeLayout->getSize(slang::ParameterCategory::Uniform));

                if (typeLayout->getKind() == slang::TypeReflection::Kind::Array)
                {
                    field.arrayCount = static_cast<uint32_t>(typeLayout->getElementCount());
                    field.arrayStride = static_cast<uint32_t>(typeLayout->getElementStride(SLANG_PARAMETER_CATEGORY_UNIFORM));
                    typeLayout = typeLayout->getElementTypeLayout(); // unwrap for the shape only
                }

                if (typeLayout->getKind() == slang::TypeReflection::Kind::Struct)
                {
                    field.type = structFor(typeLayout); // nested structs are referenced by index
                    return error.empty();
                }

                Shape shape;
                if (!shapeOf(typeLayout, shape, field.name)) return false;
                field.type = shape;
                return true;
            }

            // Returns the index into out.structs, reflecting the struct the first time it is seen.
            uint32_t structFor(slang::TypeLayoutReflection* typeLayout)
            {
                slang::TypeReflection* identity = typeLayout->getType();
                auto cached = structIndices.find(identity);
                if (cached != structIndices.end()) return cached->second;

                // Reserve the slot first so recursive/repeated references resolve to this index.
                uint32_t index = static_cast<uint32_t>(out.structs.size());
                structIndices.emplace(identity, index);
                out.structs.emplace_back();

                Reflection::StructLayout layout;
                layout.name = identity->getName() ? identity->getName() : "";
                layout.size = static_cast<uint32_t>(typeLayout->getSize(slang::ParameterCategory::Uniform));

                unsigned fieldCount = typeLayout->getFieldCount();
                layout.fields.reserve(fieldCount);
                for (unsigned i = 0; i < fieldCount; ++i)
                {
                    slang::VariableLayoutReflection* var = typeLayout->getFieldByIndex(i);
                    if (!var) continue;

                    slang::TypeLayoutReflection* fieldType = var->getTypeLayout();
                    if (isResourceKind(fieldType->getKind()))
                    {
                        // Resources declared inside a struct are hoisted to the top-level list.
                        addResource(var->getName() ? var->getName() : "", fieldType,
                                    var->getBindingSpace(), var->getBindingIndex(), {});
                        if (!error.empty()) return index;
                        continue;
                    }

                    Field field;
                    if (!reflectField(var, field)) return index;
                    layout.fields.push_back(std::move(field));
                }
                out.structs[index] = std::move(layout);
                return index;
            }

            void addResource(const std::string& name, slang::TypeLayoutReflection* typeLayout,
                             uint32_t set, uint32_t binding, std::string sharedName)
            {
                Reflection::ResourceInfo info;
                switch (typeLayout->getKind())
                {
                case slang::TypeReflection::Kind::SamplerState:
                    info.kind = Reflection::ResourceInfo::Sampler;
                    break;
                case slang::TypeReflection::Kind::ConstantBuffer:
                case slang::TypeReflection::Kind::ParameterBlock:
                case slang::TypeReflection::Kind::TextureBuffer:
                    info.kind = Reflection::ResourceInfo::UniformBuffer;
                    break;
                case slang::TypeReflection::Kind::Resource:
                {
                    SlangResourceShape shape = typeLayout->getResourceShape();
                    switch (static_cast<SlangResourceShape>(shape & SLANG_RESOURCE_BASE_SHAPE_MASK))
                    {
                    case SLANG_STRUCTURED_BUFFER:
                    case SLANG_BYTE_ADDRESS_BUFFER:
                        info.kind = Reflection::ResourceInfo::StorageBuffer;
                        break;
                    case SLANG_TEXTURE_1D:
                    case SLANG_TEXTURE_2D:
                    case SLANG_TEXTURE_3D:
                    case SLANG_TEXTURE_CUBE:
                    case SLANG_TEXTURE_BUFFER:
                        info.kind = Reflection::ResourceInfo::Texture;
                        break;
                    default:
                        warnings += "skipped resource '" + name + "': unsupported resource shape\n";
                        return;
                    }
                    break;
                }
                default:
                    warnings += "skipped resource '" + name + "': unsupported kind\n";
                    return;
                }

                info.name = name;
                info.sharedName = std::move(sharedName);
                info.set = set;
                info.binding = binding;

                if (info.kind == Reflection::ResourceInfo::UniformBuffer ||
                    info.kind == Reflection::ResourceInfo::StorageBuffer)
                {
                    slang::TypeLayoutReflection* element = typeLayout->getElementTypeLayout();
                    if (element && element->getKind() == slang::TypeReflection::Kind::Struct)
                    {
                        info.layoutIndex = structFor(element);
                        if (!error.empty()) return;
                    }
                }
                out.resources.push_back(std::move(info));
            }

            // Collects varying inputs (with their locations) of an entry point parameter, flattening structs.
            void collectVertexInputs(slang::VariableLayoutReflection* var, uint32_t baseLocation)
            {
                slang::TypeLayoutReflection* typeLayout = var->getTypeLayout();
                uint32_t location = baseLocation +
                    static_cast<uint32_t>(var->getOffset(slang::ParameterCategory::VaryingInput));

                slang::TypeReflection::Kind kind = typeLayout->getKind();
                if (kind == slang::TypeReflection::Kind::Struct)
                {
                    unsigned count = typeLayout->getFieldCount();
                    for (unsigned i = 0; i < count && error.empty(); ++i)
                        if (auto* field = typeLayout->getFieldByIndex(i)) collectVertexInputs(field, location);
                    return;
                }
                // Uniform params and system values (SV_*) use no input location: skip them.
                if (typeLayout->getSize(slang::ParameterCategory::VaryingInput) == 0) return;

                Reflection::VertexInput input;
                const char* semantic = var->getSemanticName();
                input.semantic = semantic ? semantic : (var->getName() ? var->getName() : "");
                input.index = static_cast<uint32_t>(var->getSemanticIndex());
                input.location = location;
                if (!shapeOf(typeLayout, input.shape, input.semantic)) return;
                out.vertexInputs.push_back(std::move(input));
            }
        };
    }
    Result<ShaderError, ShaderProgram> VariantCompiler::extractReflection(ShaderProgram& out_program) {
        slang::IComponentType* program = GET_COMPILED_PROGRAM;
        slang::ProgramLayout* layout = program->getLayout(0);
        if (!layout)
        {
            mDiagnostics += "could not get program layout to extract reflection for " + mPath + "\n";
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }

        ReflectionBuilder builder(out_program.reflection);

        // Global resources: constant buffers, structured buffers, textures, samplers.
        unsigned paramCount = layout->getParameterCount();
        for (unsigned i = 0; i < paramCount && builder.error.empty(); ++i)
        {
            slang::VariableLayoutReflection* param = layout->getParameterByIndex(i);
            if (!param) continue;

            slang::TypeLayoutReflection* typeLayout = param->getTypeLayout();
            slang::TypeReflection::Kind kind = typeLayout->getKind();
            if (!isResourceKind(kind)) continue;

            builder.addResource(param->getName() ? param->getName() : "", typeLayout,
                                param->getBindingSpace(), param->getBindingIndex(),
                                kind == slang::TypeReflection::Kind::ConstantBuffer ? readSharedName(param) : std::string());
        }

        // Vertex inputs come from the (first) vertex entry point.
        SlangUInt entryPointCount = layout->getEntryPointCount();
        for (SlangUInt e = 0; e < entryPointCount && builder.error.empty(); ++e)
        {
            slang::EntryPointReflection* entryPoint = layout->getEntryPointByIndex(e);
            if (!entryPoint || entryPoint->getStage() != SLANG_STAGE_VERTEX) continue;

            unsigned inputCount = entryPoint->getParameterCount();
            for (unsigned p = 0; p < inputCount && builder.error.empty(); ++p)
                if (auto* var = entryPoint->getParameterByIndex(p)) builder.collectVertexInputs(var, 0);
            break;
        }

        if (!builder.error.empty())
        {
            mDiagnostics += "reflection failed for " + mPath + ": " + builder.error + "\n";
            return Result<ShaderError, ShaderProgram>(ShaderError(mDiagnostics));
        }

        mDiagnostics += builder.warnings;
        out_program.warnings = mDiagnostics;
        return Result<ShaderError, ShaderProgram>(out_program);
    }
}