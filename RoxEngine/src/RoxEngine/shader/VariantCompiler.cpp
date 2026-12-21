#include <RoxEngine/core/base/Result.hpp>
#include <RoxEngine/shader/MetadataParser.hpp>
#include <RoxEngine/shader/VariantCompiler.hpp>
#include <slang-com-ptr.h>
#include <slang.h>
#include <fstream>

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
        GET_SESSION->Release();
        GET_COMPILED_PROGRAM->Release();
    }
    Result<ShaderError, ShaderProgram> VariantCompiler::Compile() {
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
        compiledProgram->AddRef(); //Add the ref for this class
        
        return extractReflection(program);
    }
    Result<ShaderError, ShaderProgram> VariantCompiler::extractReflection(ShaderProgram& out_program) {
        slang::IComponentType* program = (slang::IComponentType*)mCompiledProgram;
        auto layout = program->getLayout();
        //TODO: extract reflection

        out_program.warnings = mDiagnostics;
        return Result<ShaderError, ShaderProgram>(out_program);
    }
}