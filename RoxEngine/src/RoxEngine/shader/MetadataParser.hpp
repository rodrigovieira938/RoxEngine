#pragma once

#include <RoxEngine/core/renderer/ShaderProgram.hpp>
#include <string>
#include <vector>
namespace RoxEngine::shader {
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

    namespace utils {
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

    struct Metadata : ShaderProgram::Metadata
    {
        std::string name;
        std::string domain;

        std::vector<PermutationDef> permutations;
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