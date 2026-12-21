#pragma once

#include <RoxEngine/core/base/Errors.hpp>
#include <RoxEngine/core/base/Result.hpp>
#include <RoxEngine/core/renderer/ShaderProgram.hpp>
#include <RoxEngine/shader/MetadataParser.hpp>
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