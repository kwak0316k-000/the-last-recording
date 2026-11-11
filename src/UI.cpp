#include "UI.h"
#include "Camera.h"
#include "Scene.h"

#include "../imgui/imgui.h"
#include "../imgui/imgui_impl_glfw.h"
#include "../imgui/imgui_impl_opengl3.h"

bool UI::init(GLFWwindow* window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) return false;
    if (!ImGui_ImplOpenGL3_Init("#version 330")) return false;
    return true;
}

void UI::shutdown()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void UI::beginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void UI::endFrame()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void UI::setMouseEnabled(bool enabled)
{
    ImGuiIO& io = ImGui::GetIO();
    if (enabled) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
    else         io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
}

bool UI::wantsMouse() const
{
    return ImGui::GetIO().WantCaptureMouse;
}

bool UI::drawDebugWindow(Camera& camera, LightingSettings& lighting, bool cursorCaptured)
{
    bool resetRequested = false;

    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(330, 0), ImGuiCond_FirstUseEver);
    ImGui::Begin("Debug");

    ImGuiIO& io = ImGui::GetIO();
    ImGui::Text("FPS: %.1f (%.2f ms)", io.Framerate, 1000.0f / (io.Framerate > 0 ? io.Framerate : 1.0f));
    ImGui::Text("Mouse: %s", cursorCaptured ? "look (ESC/Tab: release)" : "UI (ESC/Tab or click: look)");

    if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("Pos  x=%.2f  y=%.2f  z=%.2f", camera.position.x, camera.position.y, camera.position.z);
        ImGui::Text("Yaw %.1f  Pitch %.1f", camera.yaw, camera.pitch);
        ImGui::SliderFloat("Mouse sensitivity", &camera.mouseSensitivity, 0.01f, 0.5f, "%.3f");
        ImGui::SliderFloat("Walk speed (m/s)", &camera.walkSpeed, 0.5f, 6.0f, "%.2f");
        ImGui::SliderFloat("Run multiplier", &camera.runMultiplier, 1.0f, 3.0f, "%.2f");
        ImGui::SliderFloat("FOV", &camera.fovDeg, 40.0f, 90.0f, "%.0f");
        if (ImGui::Button("Reset to spawn")) resetRequested = true;
    }

    if (ImGui::CollapsingHeader("Lighting (temp, week 11)", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ambient", &lighting.ambientOn);
        ImGui::SliderFloat("Ambient strength", &lighting.ambientStrength, 0.0f, 1.0f);
        ImGui::Checkbox("Directional light", &lighting.dirLightOn);
        ImGui::SliderFloat("Dir intensity", &lighting.dirLightIntensity, 0.0f, 2.0f);
        ImGui::SliderFloat3("Dir direction", &lighting.dirLightDir.x, -1.0f, 1.0f);
        // TODO(12주차): 조명 모드 전환, 손전등 세기·각도, 전구 깜빡임 속도
        // TODO(13~14주차): 그림자 / 후처리 on/off
    }

    ImGui::Separator();
    ImGui::TextDisabled("WASD: move  Shift: run  Mouse: look");
    ImGui::End();

    return resetRequested;
}
