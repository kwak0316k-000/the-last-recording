#include "UI.h"
#include "Camera.h"
#include "Scene.h"

#include "../imgui/imgui.h"
#include "../imgui/imgui_impl_glfw.h"
#include "../imgui/imgui_impl_opengl3.h"

#include <fstream>

bool UI::init(GLFWwindow* window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // (B) 글꼴: 0번 = 창(Debug, Layout)용 기본 글꼴 그대로
    //           1번 = 게임 안 안내 글씨(조준 안내, 전화 다이얼)용 큰 글꼴 (기본의 3배). Scene::drawAimHud 가 사용
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->AddFontDefault();
    const char* winFont = "C:/Windows/Fonts/segoeui.ttf";   // 크게 써도 또렷한 Windows 기본 글꼴
    if (!(std::ifstream(winFont).good() && io.Fonts->AddFontFromFileTTF(winFont, 13.0f * 3.0f * 1.15f))) {
        ImFontConfig cfg;
        cfg.SizePixels = 13.0f * 3.0f;
        io.Fonts->AddFontDefault(&cfg);
    }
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

bool UI::drawDebugWindow(Camera& camera, LightingSettings& lighting, Scene& scene, bool cursorCaptured)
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

    // ---------------- 조명 모드 ----------------
    if (ImGui::CollapsingHeader("Lighting mode", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* modes[] = { "Flashlight only", "Flashlight + ambient", "Debug (bright)" };
        int mode = static_cast<int>(lighting.mode);
        if (ImGui::Combo("Mode", &mode, modes, IM_ARRAYSIZE(modes)))
            lighting.mode = static_cast<LightingMode>(mode);

        if (lighting.mode == LightingMode::FlashlightAmbient)
            ImGui::SliderFloat("Ambient strength", &lighting.ambientStrength, 0.0f, 0.2f, "%.3f");
        if (lighting.mode == LightingMode::Debug) {
            ImGui::SliderFloat("Debug ambient", &lighting.debugAmbient, 0.0f, 1.0f);
            ImGui::SliderFloat("Debug dir light", &lighting.debugDirLight.intensity, 0.0f, 2.0f);
        }
    }

    // ---------------- 손전등 ----------------
    if (ImGui::CollapsingHeader("Flashlight", ImGuiTreeNodeFlags_DefaultOpen)) {
        Flashlight& fl = scene.flashlight();
        if (!fl.isOwned()) {
            ImGui::TextDisabled("Not picked up yet");
            // B의 "손전등 줍기"가 들어오기 전 테스트용
            if (ImGui::Button("Give flashlight (debug)")) fl.pickUp();
        } else {
            bool on = fl.isOn();
            if (ImGui::Checkbox("On (F)", &on)) fl.setOn(on);
            ImGui::SameLine();
            if (ImGui::SmallButton("Drop (debug)")) fl.reset();
        }
        ImGui::SliderFloat("Intensity", &fl.intensity, 0.0f, 8.0f);
        ImGui::SliderFloat("Inner angle", &fl.innerDeg, 2.0f, 40.0f, "%.1f deg");
        ImGui::SliderFloat("Outer angle", &fl.outerDeg, 2.0f, 60.0f, "%.1f deg");
        if (fl.outerDeg < fl.innerDeg + 0.5f) fl.outerDeg = fl.innerDeg + 0.5f; // 바깥 원은 항상 안쪽보다 크게
        // 손에 든 위치 (13주차): 눈에서 떨어질수록 그림자가 잘 보임. 오른쪽은 충돌 반지름(0.3m)보다 작게
        ImGui::SliderFloat("Offset right", &fl.offsetRight, 0.0f, 0.28f, "%.2f m");
        ImGui::SliderFloat("Offset down", &fl.offsetDown, 0.0f, 0.6f, "%.2f m");
        // 재생 중 깜빡임 테스트용 (실제로는 B의 재생 코드가 setFlicker 호출)
        bool flicker = fl.isFlickering();
        if (ImGui::Checkbox("Flicker (debug)", &flicker)) fl.setFlicker(flicker);
    }

    // ---------------- 복도 전구 ----------------
    if (ImGui::CollapsingHeader("Corridor bulb", ImGuiTreeNodeFlags_DefaultOpen)) {
        FlickerBulb& bulb = scene.corridorBulb();
        ImGui::Checkbox("Bulb on", &bulb.light.enabled);
        ImGui::SliderFloat("Bulb intensity", &bulb.baseIntensity, 0.0f, 5.0f);
        ImGui::Checkbox("Flicker", &bulb.flickerEnabled);
        ImGui::SliderFloat("Flicker speed", &bulb.flickerSpeed, 0.2f, 3.0f, "x%.1f");
    }

    // ---------------- 효과 (이후 주차) ----------------
    if (ImGui::CollapsingHeader("Effects", ImGuiTreeNodeFlags_DefaultOpen)) {
        // (B, 13주차) Normal mapping
        ImGui::Checkbox("Normal mapping", &lighting.normalMapping);
        ImGui::BeginDisabled(!lighting.normalMapping);
        ImGui::SliderFloat("Normal strength", &lighting.normalStrength, 0.0f, 2.0f, "%.2f");
        ImGui::EndDisabled();
        // 손전등 그림자 (13주차)
        ImGui::Checkbox("Flashlight shadows", &lighting.shadowsEnabled);
        ImGui::SliderFloat("Bias min", &lighting.shadowBiasMin, 0.0f, 0.005f, "%.4f");
        ImGui::SliderFloat("Bias max", &lighting.shadowBiasMax, 0.0f, 0.02f, "%.4f");
        ImGui::SliderFloat("Shadow strength", &lighting.shadowStrength, 0.0f, 1.0f, "%.2f");
        ImGui::Checkbox("Soft shadows (PCSS)", &lighting.softShadows);
        if (lighting.softShadows) {
            ImGui::SliderFloat("Light size", &lighting.lightSize, 0.005f, 0.15f, "%.3f");
        } else {
            ImGui::SliderInt("PCF radius", &lighting.pcfRadius, 0, 3);
            ImGui::SameLine(); ImGui::TextDisabled("(%dx%d)", lighting.pcfRadius * 2 + 1, lighting.pcfRadius * 2 + 1);
        }
        const int sizes[] = { 1024, 2048, 4096 };
        const char* sizeNames[] = { "1024", "2048", "4096" };
        int sizeIdx = lighting.shadowMapSize >= 4096 ? 2 : (lighting.shadowMapSize >= 2048 ? 1 : 0);
        if (ImGui::Combo("Shadow map size", &sizeIdx, sizeNames, IM_ARRAYSIZE(sizeNames)))
            lighting.shadowMapSize = sizes[sizeIdx];

        // 후처리 (14주차): 낡은 필름 느낌
        ImGui::SeparatorText("Post-processing");
        PostProcessSettings& pp = lighting.post;
        ImGui::Checkbox("Post-processing on", &pp.enabled);
        ImGui::BeginDisabled(!pp.enabled);
        ImGui::Checkbox("Film grain", &pp.grain);
        ImGui::SliderFloat("Grain strength", &pp.grainStrength, 0.0f, 0.3f, "%.3f");
        ImGui::SliderFloat("Grain size", &pp.grainSize, 1.0f, 4.0f, "%.1f px");
        ImGui::Checkbox("Vignette", &pp.vignette);
        ImGui::SliderFloat("Vignette strength", &pp.vignetteStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Vignette radius", &pp.vignetteRadius, 0.2f, 1.0f);
        ImGui::SliderFloat("Vignette softness", &pp.vignetteSoftness, 0.05f, 0.8f);
        ImGui::Checkbox("Chromatic aberration", &pp.chromatic);
        ImGui::SliderFloat("Chromatic strength", &pp.chromaticStrength, 0.0f, 0.01f, "%.4f");
        ImGui::Checkbox("Sepia", &pp.sepia);
        ImGui::SliderFloat("Sepia amount", &pp.sepiaAmount, 0.0f, 1.0f);
        ImGui::Checkbox("Film flicker", &pp.filmFlicker);
        ImGui::SliderFloat("Flicker strength", &pp.flickerStrength, 0.0f, 0.15f, "%.3f");
        ImGui::EndDisabled();
    }

    ImGui::Separator();
    ImGui::TextDisabled("WASD: move  Shift: run  Mouse: look");
    ImGui::TextDisabled("F: flashlight  E: play exhibit");
    ImGui::End();

    return resetRequested;
}
