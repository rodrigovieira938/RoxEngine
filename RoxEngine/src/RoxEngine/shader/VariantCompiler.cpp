#include <RoxEngine/shader/MetadataParser.hpp>
#include <RoxEngine/shader/VariantCompiler.hpp>
#include <slang-com-ptr.h>
#include <slang.h>

#define GET_SESSION ((slang::ISession*)mSession)

namespace RoxEngine::shader {
    namespace utils {
        std::string blobToString(slang::IBlob* blob)
        {
            if (!blob) return {};
            return std::string(static_cast<const char*>(blob->getBufferPointer()),
                                blob->getBufferSize());
        }
        void appendDiagnostics(std::string& out, slang::IBlob* diagnostics)
        {
            if (!diagnostics) return;
            std::string text = blobToString(diagnostics);
            if (!text.empty()) out += text;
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
    bool VariantCompiler::Compile() {
        Slang::ComPtr<slang::IBlob> loadDiagnostics;
        slang::IModule* module = GET_SESSION->loadModuleFromSourceString(mMetadata.name.c_str(), mPath.c_str(), mSource.c_str(), loadDiagnostics.writeRef());
        utils::appendDiagnostics(mDiagnostics, loadDiagnostics);
        if(!module) {
            return false;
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
            return false;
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
            return false;
        }
        utils::appendDiagnostics(mDiagnostics, compositeDiagnostics);
        Slang::ComPtr<slang::IComponentType> linked;
        Slang::ComPtr<slang::IBlob> linkDiagnostics;
        if (SLANG_FAILED(composite->link(linked.writeRef(), linkDiagnostics.writeRef())))
        {
            utils::appendDiagnostics(mDiagnostics, linkDiagnostics);
            return false;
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
                return false;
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
                    return false;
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
                return false;
            }
            utils::appendDiagnostics(mDiagnostics, specializeDiagnostics);
            compiledProgram = specialized;
        }
        slang::IBlob* code;
        slang::IBlob* codeDiagnostics;
        SlangResult codeResult = compiledProgram->getTargetCode(0, &code, &codeDiagnostics);
        utils::appendDiagnostics(mDiagnostics, codeDiagnostics);
        if(SLANG_FAILED(codeResult)) {
            return false;
        }

        compiledProgram->AddRef(); //Add the ref for this class
        mCompiledProgram = (void*)compiledProgram;
        return true;
    }
}