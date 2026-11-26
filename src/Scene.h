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

    // (B, 13주차) Normal mapping: 노멀 맵으로 표면 요철을 빛에 반영
    bool normalMapping = true;
    float normalStrength = 1.0f;        // 0 = 평평, 1 = 원래 세기, 2 = 과장 (발표 비교용)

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

    // (B) 상호작용: E 키 또는 시점 조작 중 마우스 클릭
    //     화면 가운데 조준점으로 바라보는 대상(손 닿는 거리 3m 안)에 반응
    //       바닥 손전등 → 줍기 (m_flashlight.pickUp()) / 전시품 → 재생·정지
    //     반환값: 주운/토글한 대상 이름 (없으면 빈 문자열)
    std::string interact(const Camera& camera);
    // (B) 조준점 + "[E] Gramophone - play" 같은 안내 (ImGui 전경에 그림). ui.beginFrame() 뒤에 호출
    void drawAimHud(const Camera& camera, bool cursorCaptured) const;

    Room& room() { return m_room; }
    const Room& room() const { return m_room; }
    // (B) 방의 걷기 영역 + 전시품 자리를 막은 영역. camera.move 에는 이걸 넘긴다
    const WalkArea& walkArea() const { return m_walkArea; }

    // (A) 손전등: B의 "손전등 줍기"는 scene.flashlight().pickUp() 을 호출
    Flashlight& flashlight() { return m_flashlight; }
    FlickerBulb& corridorBulb() { return m_corridorBulb; }

    // (B) 배치 편집 창 (ImGui). main.cpp 에서 ui.beginFrame() 과 ui.endFrame() 사이에 호출
    //     전시품(받침대와 한 묶음)·찬장·바닥 손전등의 위치·회전·크기를 실행 중에 바꾸고 assets/layout.txt 에 저장
    //     camera: 옮긴 물건이 플레이어 자리를 덮으면 플레이어를 가까운 빈 곳으로 밀어내기 위해 받음
    void drawLayoutWindow(Camera& camera);

private:
    // ---------------- (B) 배치 (SceneLayout.cpp) ----------------
    // 한 줄 = 화면에서 같이 움직이는 묶음 (전시품 + 받침대, 또는 소품 하나)
    struct Placement {
        const char* key;          // layout.txt 에 쓰는 이름
        const char* label;        // 편집 창에 보이는 이름 (ImGui 기본 글꼴에 한글이 없어서 영어)
        Model* item;              // 전시품 / 소품
        Model* stand;             // 받침대 (없으면 nullptr)
        float standTop;           // 받침대 윗면 높이 (받침대 크기 1배 기준, 모델 실측)
        float yawOffset;          // 모델 정면을 "회전 0도 = 방 안쪽 +Z" 에 맞추는 보정 (괘종시계 -90)
        bool inCorridor;          // true: 복도 안에서만 움직임 (바닥 손전등)
        // 편집 값
        float x, z, yawDeg, itemScale, standScale;
        // 기본값 (Reset 버튼용)
        float dx, dz, dYaw, dItem, dStand;
    };
    // 조준한 배치표 항목 번호 (전시품·바닥 손전등만, 없으면 -1)
    int aimTarget(const Camera& camera) const;

    void setupDefaultLayout();
    void applyLayout();                 // 배치표 → 모델 행렬 + 걷기 영역(받침대 자리 막기)
    bool loadLayout();                  // assets/layout.txt → 배치표 (없으면 false, 기본값 유지)
    bool saveLayout();                  // 배치표 → assets/layout.txt
    std::vector<Placement> m_layout;
    int m_layoutSelected = 0;
    std::string m_layoutStatus;         // 편집 창 아래 상태 문구 (저장됨 등)

    // 형상만 그리는 함수 (13주차 shadow depth 패스에서도 같은 함수를 재사용할 예정)
    void drawGeometry(Shader& shader, bool bindMaterials);

    Room m_room;
    Shader m_basicShader;

    // (A) 조명. 샹들리에는 꺼진 장식이라 광원 없음
    Flashlight m_flashlight;
    FlickerBulb m_corridorBulb;

    // (B) 전시품 6종 (관람 순서: 1 턴테이블 · 2 축음기 · 3 괘종시계 · 4 전화기 · 5 오르골 · 6 카세트)
    Model m_turntable, m_gramophone, m_clock, m_phone, m_musicbox, m_cassette;
    // (B) 받침대 (괘종시계는 바닥에 바로 섬)
    Model m_turntableTable, m_gramophoneTable;   // 둥근 테이블 x2
    Model m_phoneStand, m_musicboxStand;         // 키 큰 사이드 테이블 x2
    Model m_cassetteStand;                       // 작은 나무 테이블
    // (B) 소품
    Model m_cabinet;                             // 전시실 왼쪽 벽 찬장 (장식)
    Model m_flashlightModel;                     // 복도 바닥에 떨어진 손전등 (주우면 안 그림)
    bool m_flashlightOnFloor = true;

    std::vector<Model*> m_exhibits;   // 재생할 수 있는 전시품 (interact 대상)
    std::vector<Model*> m_allModels;  // 항상 그리는 모델 (전시품 + 받침대 + 소품, 바닥 손전등 제외)
    WalkArea m_walkArea;
};
