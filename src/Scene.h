#pragma once
// Scene (공통): 방 그리기 + 전시품(B) 자리
#include "Camera.h"
#include "Flashlight.h"
#include "Light.h"
#include "Model.h"
#include "Room.h"
#include "Shader.h"

#include <string>
#include <vector>

// 조명 모드 (ImGui에서 전환)
enum class LightingMode {
    FlashlightOnly,    // 손전등 + 복도 전구만. 환경광 0 → 빛이 안 닿는 곳은 완전히 깜깜
    FlashlightAmbient, // 기본값: 손전등 + 복도 전구 + 아주 약한 환경광 (공포 분위기)
    Debug              // 전체 밝게 (공간·모델 확인용): 밝은 환경광 + 방향광
};

// 조명 설정 (ImGui에서 조절). 손전등·전구 자체 설정은 Flashlight / FlickerBulb 안에 있음
struct LightingSettings {
    LightingMode mode = LightingMode::FlashlightAmbient;

    // 환경광 (FlashlightAmbient 모드). 푸르스름하고 아주 약하게
    float ambientStrength = 0.04f;
    glm::vec3 ambientColor{ 0.60f, 0.65f, 0.90f };

    // 디버그 모드 전용
    float debugAmbient = 0.45f;
    DirLight debugDirLight{ true, { -0.3f, -1.0f, -0.5f }, { 1.0f, 0.95f, 0.85f }, 0.7f };

    // 이후 효과 on/off 자리 (아직 동작 없음)
    bool shadowsEnabled = false;        // TODO(13주차): shadow mapping
    bool postProcessEnabled = false;    // TODO(14주차): 필름 그레인·비네팅
};

class Scene {
public:
    bool init();
    void update(float dt);   // (B) 전시품 애니메이션
    // (A) 손전등이 카메라를 따라가게 하고, 복도 전구 깜빡임을 진행
    void updateLights(const Camera& camera, float dt);
    void render(const Camera& camera, float aspect, const LightingSettings& lighting);

    // (B) 가까이 있는 전시품 재생/정지 (E 키). 12주차 마우스 피킹이 생기면 대체될 임시 조작
    //     반환값: 토글된 전시품 이름 (없으면 빈 문자열)
    std::string interact(const Camera& camera);

    Room& room() { return m_room; }
    const Room& room() const { return m_room; }
    // (B) 방의 걷기 영역 + 전시품 자리를 막은 영역. camera.move 에는 이걸 넘긴다
    const WalkArea& walkArea() const { return m_walkArea; }

    // (A) 손전등: B의 "손전등 줍기"는 scene.flashlight().pickUp() 을 호출
    Flashlight& flashlight() { return m_flashlight; }
    FlickerBulb& corridorBulb() { return m_corridorBulb; }

private:
    // 형상만 그리는 함수 (13주차 shadow depth 패스에서도 같은 함수를 재사용할 예정)
    void drawGeometry(Shader& shader, bool bindMaterials);

    Room m_room;
    Shader m_basicShader;

    // (A) 조명. 샹들리에는 꺼진 장식이라 광원 없음
    Flashlight m_flashlight;
    FlickerBulb m_corridorBulb;

    // (B) 전시품과 받침대. 지금은 축음기 + 둥근 테이블, 나머지 5종은 같은 방식으로 추가
    Model m_gramophone;
    Model m_gramophoneTable;
    std::vector<Model*> m_exhibits;   // 재생할 수 있는 전시품 (interact 대상)
    std::vector<Model*> m_allModels;  // 그릴 모델 전부 (전시품 + 받침대·소품)
    WalkArea m_walkArea;
};
