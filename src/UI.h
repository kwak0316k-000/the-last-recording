#pragma once
// ImGui UI (A)
// 11주차: 디버그 창 (FPS, 카메라 위치, 감도·속도 슬라이더, 임시 조명 on/off)
// 12주차~: 조명 모드 메뉴, 효과(그림자·후처리) 조절이 추가될 예정
struct GLFWwindow;
class Camera;
struct LightingSettings;

class UI {
public:
    bool init(GLFWwindow* window);
    void shutdown();

    void beginFrame();
    void endFrame(); // ImGui 그리기

    // 마우스가 게임 시점 조작에 잡혀 있으면 ImGui가 마우스를 무시하도록
    void setMouseEnabled(bool enabled);
    bool wantsMouse() const;

    // 반환값: "시작 위치로" 버튼이 눌렸으면 true
    bool drawDebugWindow(Camera& camera, LightingSettings& lighting, bool cursorCaptured);
};
