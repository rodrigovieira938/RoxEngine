#pragma once

#include <string>
#include <vector>
namespace RoxEngine::shader {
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

    enum class PermutationKind
    {
        Macro,
        Type
    };

    struct PermutationDef
    {
        std::string name;
        PermutationKind kind = PermutationKind::Macro;

        std::string interfaceName;

        std::vector<std::string> values;
    };

    struct MaterialTag
    {
        std::string key;
        std::string value;

        bool isFlag() const { return value.empty(); }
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
        inline const char* toString(PermutationKind k)
        {
            switch (k)
            {
                case PermutationKind::Macro: return "macro";
                case PermutationKind::Type:  return "type";
            }
            return "";
        }
    }

    struct Metadata
    {
        std::string name;
        std::string domain;

        BlendMode blend = BlendMode::Opaque;
        CullMode cull = CullMode::Back;
        DepthTestMode depthTest = DepthTestMode::Less;
        bool depthWrite = true;

        std::vector<PermutationDef> permutations;
        std::vector<MaterialTag> tags;
    };
    struct ParseError
    {
        size_t line = 0;
        std::string directive;
        std::string message;
    };
    struct MetadataResult {
        Metadata metadata;
        std::vector<std::string> unknownDirectives;
        std::vector<ParseError> errors;
    };
    namespace MetadataParser {
        MetadataResult Parse(std::string_view source);
    };
}