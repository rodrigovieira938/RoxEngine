#pragma once
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
struct GLFWwindow;
namespace RoxEngine {
    class ImGuiLayer {
    private:
        friend class Engine;

        static void Init(GLFWwindow* window);
        static void NewFrame();
        static void Render(GLFWwindow* window);
        static void Shutdown();        
    };
}