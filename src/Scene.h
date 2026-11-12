#pragma once
// Scene (공통): 방 그리기 + 전시품(B) 자리
#include "Camera.h"
#include "Room.h"
#include "Shader.h"

// 11주차 임시 조명 설정 (ImGui에서 조절)
//   12주차에 손전등 spotlight, 복도 전구 point light, 조명 모드가 여기에 추가될 예정
struct LightingSettings {
    bool ambientOn = true;
    float ambientStrength = 0.35f;
    glm::vec3 ambientColor{ 0.85f, 0.85f, 1.0f };

    bool dirLightOn = true;
    float dirLightIntensity = 0.7f;
    glm::vec3 dirLightDir{ -0.3f, -1.0f, -0.5f }; // 빛이 "가는" 방향
    glm::vec3 dirLightColor{ 1.0f, 0.95f, 0.85f };

    // TODO(12주차): 조명 모드(손전등만 / 손전등+환경광 / 디버그), 손전등, 전구 설정
};

class Scene {
public:
    bool init();
    void render(const Camera& camera, float aspect, const LightingSettings& lighting);

    Room& room() { return m_room; }
    const Room& room() const { return m_room; }

private:
    // 형상만 그리는 함수 (13주차 shadow depth 패스에서도 같은 함수를 재사용할 예정)
    void drawGeometry(Shader& shader, bool bindMaterials);

    Room m_room;
    Shader m_basicShader;

    // TODO(B): 전시품 6종 모델 멤버 (Model 클래스는 B 담당)
};
