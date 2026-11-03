// main.cpp - 전시품 단독 테스트 (방 없이 전시품 하나만 띄워서 애니메이션 확인)
//
// 조작
//   마우스 왼쪽 드래그 : 카메라 회전 (전시품 주위를 돎)
//   마우스 휠         : 확대/축소
//   Space            : 재생 / 정지
//   ESC              : 종료
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

#include "Exhibit.h"
#include "Shader.h"

// 테스트할 전시품 폴더 (다른 전시품도 같은 구조로 넣고 이 줄만 바꾸면 됨)
static const char* kExhibitDir = "assets/exhibits/gramophone";

static int   gWidth = 1280, gHeight = 720;
static float gYaw = 35.0f, gPitch = 20.0f, gDist = 1.2f;   // 궤도 카메라
static bool  gDragging = false;
static double gLastX = 0, gLastY = 0;
static Exhibit* gExhibit = nullptr;

static void onResize(GLFWwindow*, int w, int h) { gWidth = w; gHeight = h; glViewport(0, 0, w, h); }

static void onMouseButton(GLFWwindow* win, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        gDragging = (action == GLFW_PRESS);
        glfwGetCursorPos(win, &gLastX, &gLastY);
    }
}

static void onCursor(GLFWwindow*, double x, double y) {
    if (!gDragging) return;
    gYaw   += float(x - gLastX) * 0.3f;
    gPitch += float(y - gLastY) * 0.3f;
    gPitch = glm::clamp(gPitch, -10.0f, 85.0f);
    gLastX = x; gLastY = y;
}

static void onScroll(GLFWwindow*, double, double dy) {
    gDist = glm::clamp(gDist * (dy > 0 ? 0.9f : 1.1f), 0.3f, 6.0f);
}

static void onKey(GLFWwindow* win, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(win, true);
    if (key == GLFW_KEY_SPACE && gExhibit) {
        gExhibit->togglePlay();
        std::cout << (gExhibit->playing ? "> play\n" : "[] stop\n");
    }
}

// 크기 감을 잡기 위한 1m x 1m 바닥판
static MeshData makeFloor(float half) {
    MeshData d;
    glm::vec3 n(0, 1, 0), t(1, 0, 0);
    d.vertices = {
        {{-half, 0, -half}, n, {0, 0}, t}, {{ half, 0, -half}, n, {1, 0}, t},
        {{ half, 0,  half}, n, {1, 1}, t}, {{-half, 0,  half}, n, {0, 1}, t},
    };
    d.indices = {0, 2, 1, 0, 3, 2};
    MaterialInfo m; m.name = "floor"; m.kd = glm::vec3(0.18f, 0.16f, 0.14f);
    d.materials.push_back(m);
    d.subMeshes.push_back({0, 6, 0});
    d.bboxMin = {-half, 0, -half}; d.bboxMax = {half, 0, half};
    return d;
}

int main() {
    if (!glfwInit()) { std::cerr << "GLFW init failed\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    GLFWwindow* win = glfwCreateWindow(gWidth, gHeight, "Exhibit Test - Space: play/stop", nullptr, nullptr);
    if (!win) { std::cerr << "window creation failed\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "GLAD init failed\n"; return -1; }

    glfwSetFramebufferSizeCallback(win, onResize);
    glfwSetMouseButtonCallback(win, onMouseButton);
    glfwSetCursorPosCallback(win, onCursor);
    glfwSetScrollCallback(win, onScroll);
    glfwSetKeyCallback(win, onKey);
    glfwGetFramebufferSize(win, &gWidth, &gHeight);
    glViewport(0, 0, gWidth, gHeight);
    glEnable(GL_DEPTH_TEST);

    Shader shader;
    if (!shader.load("shaders/basic.vert", "shaders/basic.frag")) { glfwTerminate(); return -1; }

    Exhibit exhibit;
    if (!exhibit.load(kExhibitDir)) { glfwTerminate(); return -1; }
    gExhibit = &exhibit;

    Mesh floor;
    floor.upload(makeFloor(0.5f));

    std::cout << "\n[controls] drag: orbit | wheel: zoom | Space: play/stop | ESC: quit\n";

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(win)) {
        double now = glfwGetTime();
        float dt = float(now - last);
        last = now;

        exhibit.update(dt);

        // 궤도 카메라: 전시품 중심(높이 0.25m)을 바라봄
        glm::vec3 target(0.0f, 0.25f, 0.0f);
        float yaw = glm::radians(gYaw), pitch = glm::radians(gPitch);
        glm::vec3 eye = target + gDist * glm::vec3(std::cos(pitch) * std::sin(yaw),
                                                   std::sin(pitch),
                                                   std::cos(pitch) * std::cos(yaw));
        glm::mat4 view = glm::lookAt(eye, target, glm::vec3(0, 1, 0));
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), float(gWidth) / float(std::max(gHeight, 1)), 0.01f, 50.0f);

        glClearColor(0.08f, 0.07f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();
        shader.setMat4("uView", view);
        shader.setMat4("uProj", proj);
        shader.setVec3("uViewPos", eye);
        shader.setVec3("uLightDir", glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f)));
        shader.setInt("uDiffuse", 0);

        shader.setMat4("uModel", glm::mat4(1.0f));
        floor.draw(shader);
        exhibit.draw(shader);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    exhibit.destroy();
    floor.destroy();
    glfwTerminate();
    return 0;
}
