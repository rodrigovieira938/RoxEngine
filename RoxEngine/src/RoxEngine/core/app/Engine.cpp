#include <GLFW/glfw3.h>
#include <RoxEngine/core/profiler/profiler.hpp>
#include <RoxEngine/core/app/Engine.hpp>
#include <RoxEngine/core/input/Input.hpp>
#include <RoxEngine/backend/GLFW/GLFWWindow.hpp>
#include <RoxEngine/ui/imgui.hpp>
namespace RoxEngine {
    static Engine* sEngine = nullptr;
    Engine* Engine::Get() {
        if(!sEngine)
            sEngine = new Engine();
        return sEngine;
    }
    int Engine::Run(Scope<Game> game) {
        //TODO: add the option to change the folder at initialization not runtime
        PROFILER_BEGIN_SESSION("RoxEngine");
        if(!glfwInit()) return 1;
        mWindow = CreateRef<GLFW::Window>();
        GLFWwindow* nativeWindow = static_cast<GLFWwindow*>(std::static_pointer_cast<GLFW::Window>(mWindow)->mWindow);
        ImGuiLayer::Init(nativeWindow);
        Input::Init();
        game->Init();
        while(mWindow->IsOpen()) {
            PROFILER_SCOPE("Frame");
            Input::Update();
            mWindow->PollEvents();
            game->Update();
            ImGuiLayer::NewFrame();
            game->Render();
            DrawDebugInfo();
            ImGuiLayer::Render(nativeWindow);
            glfwSwapBuffers(nativeWindow);
        }
        game.reset();
        Input::Shutdown();
        ImGuiLayer::Shutdown();
        glfwTerminate();
        delete sEngine;
        PROFILER_END_SESSION();
        return 0; // OK
    }
    void Engine::DrawDebugInfo() {
    }
}
