#include <RoxEngine/shader/MetadataParser.hpp>
#include <format>

namespace RoxEngine::shader::MetadataParser {
    namespace utils {
        inline std::vector<std::string_view> splitLines(std::string_view source)
        {
            std::vector<std::string_view> lines;
            size_t start = 0;
            for (size_t i = 0; i <= source.size(); ++i)
            {
                if (i == source.size() || source[i] == '\n')
                {
                    std::string_view line = source.substr(start, i - start);
                    if (!line.empty() && line.back() == '\r')
                        line.remove_suffix(1);
                    lines.push_back(line);
                    start = i + 1;
                }
            }
            return lines;
        }
        inline bool isIdentChar(char c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
        }
        inline std::string_view trim(const std::string_view s)
        {
            size_t start = 0;
            size_t end = s.size();
            while (start < end && std::isspace(s[start])) ++start;
            while (end > start && std::isspace(s[end - 1])) --end;
            return s.substr(start, end - start);
        }
        inline std::string toLower(std::string_view s) {
            std::string out;
            out.reserve(s.size());
            for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        }
        inline bool splitOnce(const std::string_view s, char delim,
                           std::string_view& left, std::string_view& right)
        {
            size_t pos = s.find(delim);
            if (pos == std::string::npos) return false;
            left = trim(s.substr(0, pos));
            right = trim(s.substr(pos + 1));
            return true;
        }
        inline bool splitAtFirstWhitespace(std::string_view s, std::string_view& first, std::string_view& rest)
        {
            std::string_view t = trim(s);
            if (t.empty()) return false;
            size_t i = 0;
            size_t n = t.size();
            while (i < n && !std::isspace(t[i])) ++i;
            first = t.substr(0, i);
            rest = trim(t.substr(i));
            return true;
        }
        inline std::vector<std::string> splitChar(std::string_view s, char delim)
        {
            std::vector<std::string> out;
            size_t start = 0;
            for (size_t i = 0; i <= s.size(); ++i)
            {
                if (i == s.size() || s[i] == delim)
                {
                    out.push_back(std::string(trim(s.substr(start, i - start))));
                    start = i + 1;
                }
            }
            return out;
        }
        inline std::vector<std::string> splitWhitespace(std::string_view s)
        {
            std::vector<std::string> out;
            size_t i = 0;
            size_t n = s.size();
            while (i < n)
            {
                while (i < n && std::isspace(s[i])) ++i;
                if (i >= n) break;
                size_t start = i;
                while (i < n && !std::isspace(s[i])) ++i;
                out.push_back(std::string(s.substr(start, i - start)));
            }
            return out;
        }
    }
    namespace details {
        inline bool tryParseBlendMode(std::string_view value, BlendMode& out)
        {
            std::string v = utils::toLower(utils::trim(value));
            if (v == "opaque")            { out = BlendMode::Opaque; return true; }
            if (v == "alpha_blend")       { out = BlendMode::AlphaBlend; return true; }
            if (v == "additive")          { out = BlendMode::Additive; return true; }
            if (v == "multiply")          { out = BlendMode::Multiply; return true; }
            if (v == "premultiplied")     { out = BlendMode::Premultiplied; return true; }
            return false;
        }

        inline bool tryParseCullMode(std::string_view value, CullMode& out)
        {
            std::string v = utils::toLower(utils::trim(value));
            if (v == "none")  { out = CullMode::None; return true; }
            if (v == "front") { out = CullMode::Front; return true; }
            if (v == "back")  { out = CullMode::Back; return true; }
            return false;
        }

        inline bool tryParseDepthTestMode(std::string_view value, DepthTestMode& out)
        {
            std::string v = utils::toLower(utils::trim(value));
            if (v == "never")         { out = DepthTestMode::Never; return true; }
            if (v == "less")          { out = DepthTestMode::Less; return true; }
            if (v == "equal")         { out = DepthTestMode::Equal; return true; }
            if (v == "less_equal")    { out = DepthTestMode::LessEqual; return true; }
            if (v == "greater")       { out = DepthTestMode::Greater; return true; }
            if (v == "not_equal")     { out = DepthTestMode::NotEqual; return true; }
            if (v == "greater_equal") { out = DepthTestMode::GreaterEqual; return true; }
            if (v == "always")        { out = DepthTestMode::Always; return true; }
            return false;
        }

        inline bool tryParseBool(std::string_view value, bool& out)
        {
            std::string v = utils::toLower(utils::trim(value));
            if (v == "true" || v == "1" || v == "on" || v == "yes")  { out = true; return true; }
            if (v == "false" || v == "0" || v == "off" || v == "no") { out = false; return true; }
            return false;
        }

        inline PermutationDef parsePermutationValue(std::string_view rawValue)
        {
            PermutationDef def;
            std::string_view value = utils::trim(rawValue);

            std::string_view firstToken, afterFirstToken;
            if (utils::splitAtFirstWhitespace(value, firstToken, afterFirstToken) && firstToken == "type")
            {
                def.kind = PermutationKind::Type;
                value = afterFirstToken;
            }

            std::string_view beforeEquals, afterEquals;
            if (utils::splitOnce(value, '=', beforeEquals, afterEquals))
                def.values = utils::splitChar(afterEquals, ',');
            else
                beforeEquals = value;

            if (def.kind == PermutationKind::Type)
            {
                std::string_view name, interfaceName;
                if (utils::splitOnce(beforeEquals, ':', name, interfaceName))
                {
                    def.name = name;
                    def.interfaceName = interfaceName;
                }
                else
                {
                    // No ':' - name is present but interfaceName stays empty,
                    // which the caller reports as an error. Still capture the
                    // name so the error message can reference it.
                    def.name = utils::trim(beforeEquals);
                }
            }
            else
            {
                // Macro form: a stray ':' here almost always means the author
                // meant a type permutation and forgot "type". Surface it as
                // part of the name so the caller's error message can point at
                // exactly what's wrong, rather than silently keeping only the
                // text before the ':' and losing the rest.
                def.name = utils::trim(beforeEquals);
            }

            return def;
        }

        // "category=metal transparent=false lowpoly" ->
        //   {category, metal}, {transparent, false}, {lowpoly, ""}
        inline std::vector<MaterialTag> parseTagValue(std::string_view value)
        {
            std::vector<MaterialTag> tags;
            for (const std::string& token : utils::splitWhitespace(value))
            {
                MaterialTag tag;
                std::string_view key, val;
                if (utils::splitOnce(token, '=', key, val))
                {
                    tag.key = key;
                    tag.value = val;
                }
                else
                {
                    tag.key = token;
                    tag.value.clear();
                }
                tags.push_back(std::move(tag));
            }
            return tags;
        }
    }
    bool parseDirectiveLine(std::string_view rawLine, std::string_view& directive, std::string_view value) {
        std::string_view line = utils::trim(rawLine);
        if(!line.starts_with("//")) return false;

        size_t i = 2;
        size_t n = line.size();
        while (i < n && std::isspace(line[i])) ++i;

        if (i >= n || line[i] != '@') return false;
        i++; // skip '@'

        size_t directiveStart = i;
        while (i < n && utils::isIdentChar(line[i])) ++i;
        if (i == directiveStart) return false; // bare "@" with no name

        directive = line.substr(directiveStart, i - directiveStart);
        value = utils::trim(line.substr(i));
        return true;
    }
    MetadataResult Parse(std::string_view source) {
        MetadataResult res;

        std::vector<std::string_view> lines = utils::splitLines(source);

        for(size_t lineIndex = 0; lineIndex < lines.size(); lineIndex++) {
            size_t lineNumber = lineIndex+1;
            std::string_view line = lines[lineIndex];
            std::string_view directive, value;
            if(!parseDirectiveLine(line, directive, value))
                continue;
            if(directive == "material")
            {
                res.metadata.name = value;
            } else if(directive == "domain") {
                res.metadata.domain = value;
            } else if(directive == "blend") {
                BlendMode mode;
                if (details::tryParseBlendMode(value, mode))
                {
                    res.metadata.blend = mode;
                }
                else
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        std::format("invalid value '{}'for @blend (expected: opaque, alpha_blend, additive, multiply, premultiplied", value)});
                }
            } else if (directive == "cull") {
                CullMode mode;
                if (details::tryParseCullMode(value, mode))
                {
                    res.metadata.cull = mode;
                }
                else
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        std::format("invalid value '{}' for @cull (expected: none, front, back)", value)});
                }
            } else if (directive == "depth_test") {
                DepthTestMode mode;
                if (details::tryParseDepthTestMode(value, mode))
                {
                    res.metadata.depthTest = mode;
                }
                else
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        std::format("invalid value '{}' for @depth_test (expected: never, less, equal, less_equal, greater,"
                        "not_equal, greater_equal, always)", value)
                    });
                }
            } else if (directive == "depth_write") {
                bool flag;
                if (details::tryParseBool(value, flag))
                {
                    res.metadata.depthWrite = flag;
                }
                else
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        std::format("invalid value '{}' for @depth_write "
                            "(expected: true, false, on, off, yes, no, 1, 0)", value)
                        });
                }
            } else if (directive == "permutation") {
                PermutationDef def = details::parsePermutationValue(value);

                if (def.name.empty())
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        "@permutation requires a name"});
                }
                else if (def.kind == PermutationKind::Type && def.interfaceName.empty())
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        "type permutation '" + def.name + "' requires a constraining "
                        "interface: @permutation type " + def.name + " : IInterfaceName = ..."});
                }
                else if (def.kind == PermutationKind::Macro && def.name.find(':') != std::string::npos)
                {
                    std::string_view macroName, afterColon;
                    utils::splitOnce(def.name, ':', macroName, afterColon);
                    res.errors.push_back({lineNumber, std::string(directive),
                        std::format("unexpected ':' in macro permutation '{}' ", 
                            "- did you mean '@permutation type {} : ",
                            macroName, macroName, afterColon)
                        });
                }
                else
                {
                    res.metadata.permutations.push_back(std::move(def));
                }
            } else if (directive == "tag") {
                if (value.empty())
                {
                    res.errors.push_back({lineNumber, std::string(directive),
                        "@tag requires at least one key=value or flag token"});
                }
                else
                {
                    std::vector<MaterialTag> parsed = details::parseTagValue(value);
                    res.metadata.tags.insert(res.metadata.tags.end(), parsed.begin(), parsed.end());
                }
            } else {
                res.unknownDirectives.push_back(std::string(directive));
                res.errors.push_back({lineNumber, std::string(directive),
                    std::format("unknown directive '@{}'", directive)
                });
            }
        }

        return res;
    }
};