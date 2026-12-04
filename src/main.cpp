// The Last Recording: 버려진 음향 박물관 - 메인 (공통 뼈대)
// 창 생성, GLAD 초기화, 메인 루프, 입력 처리
#include <glad/glad.h>   // 반드시 GLFW보다 먼저 include
#include <GLFW/glfw3.h>

#include "Camera.h"
#include "Scene.h"
#include "UI.h"

#include "../imgui/imgui.h"
#include <iostream>
#include <memory>

namespace {

constexpr int WINDOW_W = 1280;
constexpr int WINDOW_H = 720;
const char* WINDOW_TITLE = "The Last Recording";

// 마우스 시점 조작 상태
struct InputState {
    bool cursorCaptured = true;  // true: 마우스로 시점 회전 / false: ImGui 조작
    bool firstMouse = true;      // 캡처 직후 커서 점프로 시점이 튀지 않게
    double lastX = 0.0, lastY = 0.0;
    bool escWasDown = false, tabWasDown = false;
    bool eWasDown = false;       // (B) E: 조준한 전시품 재생/정지, 손전등 줍기
    bool clickWasDown = false;   // (B) 시점 조작 중 왼쪽 클릭: E와 같은 동작
    bool fWasDown = false;       // (A) F: 손전등 켜기/끄기
    bool digitWasDown[10] = {}, keypadWasDown[10] = {}, enterWasDown = false, kpEnterWasDown = false; // (B) 전화 다이얼
    bool rWasDown = false;       // (B) R: 통화 중 강제로 끊고 나오기
};

void setCursorCaptured(GLFWwindow* window, InputState& input, UI& ui, bool captured)
{
    input.cursorCaptured = captured;
    input.firstMouse = true;
    glfwSetInputMode(window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    ui.setMouseEnabled(!captured);
}

// 키를 "누른 순간"만 감지 (누르고 있는 동안 계속 토글되지 않게)
bool pressedOnce(GLFWwindow* window, int key, bool& wasDown)
{
    bool down = glfwGetKey(window, key) == GLFW_PRESS;
    bool pressed = down && !wasDown;
    wasDown = down;
    return pressed;
}

void glfwErrorCallback(int code, const char* desc)
{
    std::cerr << "[GLFW] error " << code << ": " << desc << "\n";
}

} // namespace

int main()
{
    // ---------------- GLFW / 창 ----------------
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, WINDOW_TITLE, nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync

    // ---------------- GLAD ----------------
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwTerminate();
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << "\n";

    // ---------------- GL 상태 ----------------
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);   // 방 바깥면은 안 그림 (모든 면 법선이 안쪽)
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // ---------------- 초기화 ----------------
    UI ui;
    if (!ui.init(window)) {
        std::cerr << "Failed to initialize ImGui\n";
        return -1;
    }

    // Scene은 GPU 리소스를 갖고 있으므로 glfwTerminate() 전에 해제되도록 unique_ptr 사용
    auto scenePtr = std::make_unique<Scene>();
    Scene& scene = *scenePtr;
    if (!scene.init()) {
        std::cerr << "Scene init failed (check shaders folder / working directory)\n";
    }

    // (A, 14주차) 후처리 (필름 그레인·비네팅). 셰이더를 못 읽으면 후처리 없이 화면에 바로 그림
    auto postPtr = std::make_unique<PostProcess>();
    PostProcess& post = *postPtr;
    post.init();

    Camera camera;
    glm::vec2 spawn = scene.room().spawnXZ();
    camera.placeAt(spawn.x, spawn.y, scene.room().spawnYaw());

    LightingSettings lighting;
    InputState input;
    setCursorCaptured(window, input, ui, true);

    double lastTime = glfwGetTime();

    // ---------------- 메인 루프 ----------------
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime);
        lastTime = now;
        if (dt > 0.1f) dt = 0.1f; // 창 드래그 등으로 멈췄다가 큰 dt가 들어와 벽을 넘지 않게

        glfwPollEvents();
        const bool wasCaptured = input.cursorCaptured; // (B) 커서를 다시 잡는 클릭은 상호작용으로 치지 않기 위해

        // --- 마우스 캡처 토글: ESC 또는 Tab ---
        bool escPressed = pressedOnce(window, GLFW_KEY_ESCAPE, input.escWasDown);
        bool tabPressed = pressedOnce(window, GLFW_KEY_TAB, input.tabWasDown);
        if (escPressed || tabPressed)
            setCursorCaptured(window, input, ui, !input.cursorCaptured);

        // 커서가 풀린 상태에서 ImGui 밖을 클릭하면 다시 시점 조작으로
        if (!input.cursorCaptured && !ui.wantsMouse() &&
            glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
            setCursorCaptured(window, input, ui, true);

        // --- 마우스 시점 회전 (콜백 대신 매 프레임 커서 위치를 읽음 → ImGui 콜백과 충돌 없음) ---
        // (B) 통화 중(수화기 들기 ~ 내려놓기)에는 R(끊기)·숫자 키·Enter 말고는 안 먹게: 시점·이동·E·클릭·F 잠금
        const bool callLock = scene.phoneCallActive();

        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        if (input.cursorCaptured && !callLock) {
            if (input.firstMouse) {
                input.lastX = mx; input.lastY = my;
                input.firstMouse = false;
            }
            camera.rotate(static_cast<float>(mx - input.lastX), static_cast<float>(my - input.lastY));
        }
        input.lastX = mx; input.lastY = my;

        // --- 키보드 이동 (ImGui 텍스트 입력 중이 아닐 때만) ---
        MoveInput move;
        if ((input.cursorCaptured || !ImGui::GetIO().WantCaptureKeyboard) && !callLock) {
            move.forward = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
            move.back    = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
            move.left    = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
            move.right   = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
            move.run     = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
        }
        camera.move(move, dt, &scene.walkArea());   // (B) 전시품 자리까지 막은 걷기 영역

        // --- (B) 조준한 대상 상호작용: E 키 또는 왼쪽 클릭 (시점 조작 중일 때만) ---
        bool ePressed = pressedOnce(window, GLFW_KEY_E, input.eWasDown);
        bool clickDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        bool clicked = clickDown && !input.clickWasDown && wasCaptured;
        input.clickWasDown = clickDown;
        if ((ePressed || clicked) && input.cursorCaptured && !callLock)
            scene.interact(scene.view());   // (B) 숙여서 보는 중이면 숙인 시선 기준
        // --- (B) 통화 중 R: 중간에 끊고 나오기 ---
        bool rPressed = pressedOnce(window, GLFW_KEY_R, input.rWasDown);
        if (rPressed && input.cursorCaptured && callLock) scene.hangUpPhoneKey();
        // --- (B) 전화 다이얼: 수화기를 든 동안 숫자 키(위쪽 줄·키패드) / Enter ---
        for (int d = 0; d < 10; ++d) {
            bool top = pressedOnce(window, GLFW_KEY_0 + d, input.digitWasDown[d]);
            bool pad = pressedOnce(window, GLFW_KEY_KP_0 + d, input.keypadWasDown[d]);
            if ((top || pad) && input.cursorCaptured && scene.phoneWantsDigits()) scene.phoneKey(char('0' + d));
        }
        bool enter = pressedOnce(window, GLFW_KEY_ENTER, input.enterWasDown);
        bool kpEnter = pressedOnce(window, GLFW_KEY_KP_ENTER, input.kpEnterWasDown);
        if ((enter || kpEnter) && input.cursorCaptured && scene.phoneWantsDigits()) scene.phoneKey('\n');
        scene.update(dt);
        // (B) 숙여서 보기: 전화기·오르골·카세트 재생 중엔 시야가 전시품 앞으로 (WASD 로 움직이면 일어섬)
        scene.updateView(camera, move.forward || move.back || move.left || move.right, dt);
        const Camera& view = scene.view();

        // --- (A) 손전등 켜기/끄기: F 키 (주운 뒤에만 동작) ---
        bool fPressed = pressedOnce(window, GLFW_KEY_F, input.fWasDown);
        if (fPressed && input.cursorCaptured && !callLock)
            scene.flashlight().toggle();
        scene.updateLights(view, dt); // 손전등이 시선을 따라가고, 복도 전구가 깜빡임 (B: 숙인 시선 포함)

        // --- UI ---
        ui.beginFrame();
        if (ui.drawDebugWindow(camera, lighting, scene, input.cursorCaptured))
            camera.placeAt(spawn.x, spawn.y, scene.room().spawnYaw());
        scene.drawLayoutWindow(camera); // (B) 배치 편집 창
        scene.drawAimHud(view, input.cursorCaptured); // (B) 조준점 + 대상 안내

        // --- 렌더링 ---
        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        // (A, 14주차) 후처리가 켜져 있으면 장면을 FBO 텍스처에 그림 (꺼져 있으면 화면에 바로)
        post.begin(fbW, fbH, lighting.post);

        if (fbW > 0 && fbH > 0) // 최소화 상태에서는 aspect 계산 불가
            scene.render(view, static_cast<float>(fbW) / fbH, lighting);   // (B) 숙인 시선으로 그림

        // (A, 14주차) FBO 텍스처 → 그레인·비네팅 등 적용 → 화면. ImGui 는 이 다음에 그려서 효과가 안 먹음
        post.end(static_cast<float>(now), lighting.post);

        ui.endFrame();
        glfwSwapBuffers(window);
    }

    postPtr.reset();  // (A, 14주차) 후처리 FBO 도 GL 컨텍스트가 살아있을 때 삭제
    scenePtr.reset(); // GL 컨텍스트가 살아있을 때 버퍼/텍스처 삭제
    ui.shutdown();
    glfwTerminate();
    return 0;
}
