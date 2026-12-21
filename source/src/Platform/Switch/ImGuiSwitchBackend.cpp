#include <backends/imgui_impl_glfw.h>
#include "SwitchPlatform.h"
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <algorithm>

namespace {
    GLFWwindow *g_imguiWindow = nullptr;
    double g_lastTime = 0.0;
    bool g_prevDebugKey = false;
} // namespace

bool ImGui_ImplGlfw_InitForOpenGL(GLFWwindow *window, bool /*install_callbacks*/) {
    g_imguiWindow = window;
    g_lastTime = glfwGetTime();
    ImGuiIO &io = ImGui::GetIO();
    io.BackendPlatformName = "imgui_impl_switch";
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    return true;
}

bool ImGui_ImplGlfw_InitForVulkan(GLFWwindow *window, bool install_callbacks) {
    return ImGui_ImplGlfw_InitForOpenGL(window, install_callbacks);
}

bool ImGui_ImplGlfw_InitForOther(GLFWwindow *window, bool install_callbacks) {
    return ImGui_ImplGlfw_InitForOpenGL(window, install_callbacks);
}

void ImGui_ImplGlfw_Shutdown() {
    g_imguiWindow = nullptr;
}

void ImGui_ImplGlfw_NewFrame() {
    ImGuiIO &io = ImGui::GetIO();
    int w = 1280, h = 720;
    if (g_imguiWindow) {
        glfwGetFramebufferSize(g_imguiWindow, &w, &h);
    }
    io.DisplaySize = ImVec2(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h)));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    double const now = glfwGetTime();
    float dt = static_cast<float>(now - g_lastTime);
    if (dt <= 0.0f || dt > 0.25f) dt = 1.0f / 60.0f;
    io.DeltaTime = dt;
    g_lastTime = now;

    auto const &analog = OpenNFS::SwitchPlatform::GetAnalogInput();
    if (analog.touchDown) {
        io.AddMousePosEvent(static_cast<float>(analog.touchX), static_cast<float>(analog.touchY));
        io.AddMouseButtonEvent(0, true);
    } else {
        io.AddMouseButtonEvent(0, false);
    }

    // 把 Switch 调试组合键映射到 F1，无缝复用 Renderer.cpp 的 ImGui::IsKeyPressed(ImGuiKey_F1)
    bool const dbgNow = analog.debugTogglePressed;
    if (dbgNow != g_prevDebugKey) {
        io.AddKeyEvent(ImGuiKey_F1, dbgNow);
        g_prevDebugKey = dbgNow;
    }
}
