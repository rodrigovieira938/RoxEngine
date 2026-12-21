#pragma once

#include <RoxEngine/core/base/Errors.hpp>
#include <RoxEngine/core/base/Result.hpp>
#include <RoxEngine/shader/MetadataParser.hpp>
#include <cstdint>
#include <optional>
#include <variant>
namespace RoxEngine::shader {    
    class MaterialVariants{
    public:
        ~MaterialVariants();
    private:
        MaterialVariants();
    };
    struct PermutationChoice
    {
        std::string name;
        std::string value;
    };
    struct Reflection
    {
        struct ResourceInfo
        {
            enum Kind {
                UniformBuffer,
                StorageBuffer,
                Texture,
                Sampler
            };
            Kind kind;
            std::string name;
            std::string sharedName;
            uint32_t set = 0, binding = 0;
            std::optional<uint32_t> layoutIndex;
        };
        struct ScalarShape
            {
                enum Kind {
                    Float,
                    Int,
                    Uint,
                    Bool,
                    Double,
                    Half
                };
                Kind base;
                uint32_t columns = 0, rows = 0;
                uint32_t matrixStride = 0;
        };
        struct StructLayout
        {
            struct FieldInfo
            {
                std::string name;
                uint32_t size = 0;
                uint32_t offset = 0;
                std::vector<FieldInfo> fields = {};
                //Either a scalar shape or a struct index
                std::variant<ScalarShape, uint32_t> type = (uint32_t)-1;
                //TODO: multidimensional arrays
                uint32_t arrayCount = 0;
                uint32_t arrayStride = 0;
            };
            std::string name;
            uint32_t size;
            std::vector<FieldInfo> fields;
        };
        struct VertexInput
        {
            std::string semantic;
            uint32_t index = 0;
            uint32_t location = 0;
            ScalarShape shape;
        };
        std::vector<ResourceInfo> resources;
        std::vector<StructLayout> structs;
        std::vector<VertexInput> vertexInputs;
    };
    enum class Target {
        SPIRV
    };
    //TODO: add support for compute shaders
    enum class Stage {
        Vertex,
        Fragment,
        Unknowed
    };
    struct EntryPointInfo
    {
        Stage stage;
        std::string name;
    };
    struct ShaderProgram
    {
        Target target;
        std::vector<uint8_t> code;
        std::vector<EntryPointInfo> entryPoints;
        Reflection reflection;
        std::string warnings;
    };
    class ShaderError : IError{
    public:
        ShaderError(std::string diag) : mDiagnostics(diag) {}
        std::string_view GetError() {return mDiagnostics;}    
    private:
        std::string mDiagnostics;
    };
    //TODO: maybe add targets
    class VariantCompiler {
    public:
        VariantCompiler(Metadata metadata, const std::string& source, const std::string& path, const std::vector<PermutationChoice>& typeChoices = {}, const std::vector<PermutationChoice>& macroChoices = {});
        ~VariantCompiler();
        Result<ShaderError, ShaderProgram> Compile();
        bool IsOk() {
            return mInitError.empty();
        }
        const std::string& initError() const { return mInitError; }
    private:
        Result<ShaderError, ShaderProgram> extractReflection(ShaderProgram&);

        Metadata mMetadata;
        const std::string& mSource;
        const std::string& mPath;
        const std::vector<PermutationChoice>& mTypeChoices;
        const std::vector<PermutationChoice>& mMacroChoices;
        std::string mInitError;
        std::string mDiagnostics;
        void* mSession;
        void* mCompiledProgram;
    };
}