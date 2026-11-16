#pragma once
// Scene (공통): 방 그리기 + 전시품(B) 자리
#include "Camera.h"
#include "Model.h"
#include "Room.h"
#include "Shader.h"

#include <string>
#include <vector>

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
    void update(float dt);   // (B) 전시품 애니메이션
    void render(const Camera& camera, float aspect, const LightingSettings& lighting);

    // (B) 가까이 있는 전시품 재생/정지 (E 키). 12주차 마우스 피킹이 생기면 대체될 임시 조작
    //     반환값: 토글된 전시품 이름 (없으면 빈 문자열)
    std::string interact(const Camera& camera);

    Room& room() { return m_room; }
    const Room& room() const { return m_room; }
    // (B) 방의 걷기 영역 + 전시품 자리를 막은 영역. camera.move 에는 이걸 넘긴다
    const WalkArea& walkArea() const { return m_walkArea; }

private:
    // 형상만 그리는 함수 (13주차 shadow depth 패스에서도 같은 함수를 재사용할 예정)
    void drawGeometry(Shader& shader, bool bindMaterials);

    Room m_room;
    Shader m_basicShader;

    // (B) 전시품과 받침대. 지금은 축음기 + 둥근 테이블, 나머지 5종은 같은 방식으로 추가
    Model m_gramophone;
    Model m_gramophoneTable;
    std::vector<Model*> m_exhibits;   // 재생할 수 있는 전시품 (interact 대상)
    std::vector<Model*> m_allModels;  // 그릴 모델 전부 (전시품 + 받침대·소품)
    WalkArea m_walkArea;
};
