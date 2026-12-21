#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>
namespace RoxEngine {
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
    enum class BlendMode
    {
        Opaque,
        AlphaBlend,
        Additive,
        Multiply,
        Premultiplied
    };

    enum class CullMode
    {
        None,
        Front,
        Back
    };

    enum class DepthTestMode
    {
        Never,
        Less,
        Equal,
        LessEqual,
        Greater,
        NotEqual,
        GreaterEqual,
        Always
    };
    namespace utils {
        inline const char* toString(BlendMode m)
        {
            switch (m)
            {
                case BlendMode::Opaque:        return "opaque";
                case BlendMode::AlphaBlend:    return "alpha_blend";
                case BlendMode::Additive:      return "additive";
                case BlendMode::Multiply:      return "multiply";
                case BlendMode::Premultiplied: return "premultiplied";
            }
            return "";
        }
    
        inline const char* toString(CullMode m)
        {
            switch (m)
            {
                case CullMode::None:  return "none";
                case CullMode::Front: return "front";
                case CullMode::Back:  return "back";
            }
            return "";
        }
    
        inline const char* toString(DepthTestMode m)
        {
            switch (m)
            {
                case DepthTestMode::Never:        return "never";
                case DepthTestMode::Less:         return "less";
                case DepthTestMode::Equal:        return "equal";
                case DepthTestMode::LessEqual:    return "less_equal";
                case DepthTestMode::Greater:      return "greater";
                case DepthTestMode::NotEqual:     return "not_equal";
                case DepthTestMode::GreaterEqual: return "greater_equal";
                case DepthTestMode::Always:       return "always";
            }
            return "";
        }
    }
    struct EntryPointInfo
    {
        Stage stage;
        std::string name;
    };
    struct ShaderProgram
    {
        struct Metadata {
            struct MaterialTag
            {
                std::string key;
                std::string value;

                bool isFlag() const { return value.empty(); }
            };

            BlendMode blend = BlendMode::Opaque;
            CullMode cull = CullMode::Back;
            DepthTestMode depthTest = DepthTestMode::Less;
            bool depthWrite = true;
            std::vector<MaterialTag> tags;
        };

        Metadata metadata;
        Target target;
        std::vector<uint8_t> code;
        std::vector<EntryPointInfo> entryPoints;
        Reflection reflection;
        std::string warnings;
    };
}