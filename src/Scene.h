#pragma once
// Scene (공통): 방 그리기 + 전시품(B) 자리
#include "Camera.h"
#include "Flashlight.h"
#include "Light.h"
#include "Model.h"
#include "PostProcess.h"
#include "Room.h"
#include "ShadowMap.h"
#include "Shader.h"

#include <memory>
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

    // 손전등 그림자 (13주차)
    bool shadowsEnabled = true;
    float shadowBiasMin = 0.0005f;  // 빛을 정면으로 받는 면의 bias
    float shadowBiasMax = 0.005f;   // 비스듬한 면의 bias (기울기에 비례해서 키움 → shadow acne 방지)
    int pcfRadius = 1;              // 0 = 딱딱한 그림자, 1 = 3x3, 2 = 5x5 (부드러운 가장자리) — PCSS 끌 때 사용
    bool softShadows = true;        // PCSS: 물체에 닿는 곳은 선명, 멀어질수록 넓고 흐린 그림자 (실제 그림자처럼)
    float lightSize = 0.015f;       // 손전등 발광부 크기 (실제 손전등 약 3cm 기준). 클수록 그림자가 더 흐려짐
    float shadowStrength = 0.85f;   // 그림자 진하기 (1 = 새까맣게, 실제로는 반사광 때문에 완전히 검지 않음)
    int shadowMapSize = 2048;       // 그림자 맵 해상도 (클수록 선명, 느림)

    // 후처리 (14주차): 필름 그레인 · 비네팅 · 색수차 · 세피아 · 필름 깜빡임
    PostProcessSettings post;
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

    // (B) 숙여서 보기: 전화기·오르골·카세트를 재생하면 시야가 그 전시품 앞으로 스윽 내려감
    //     player = 실제 플레이어 카메라 (걷기·충돌은 그대로), 결과는 view() 로 받아서 렌더링·손전등·조준에 사용
    //     정지하거나 WASD 로 움직이면 다시 일어섬
    void updateView(const Camera& player, bool playerMoved, float dt);
    const Camera& view() const { return m_view; }

    // (B) 전화 다이얼: 수화기를 든 동안 숫자 키('0'~'9') → 그 숫자만큼 다이얼 돌리기 (최대 3자리)
    //     '\n'(Enter) → 바로 걸기 (번호가 없으면 끊기). main.cpp 에서 키를 넘겨줌
    void phoneKey(char key);
    bool phoneWantsDigits() const { return m_phonePhase == PhonePhase::Dialing; }
    // 통화 중(수화기 들기 ~ 내려놓기 끝): main.cpp 가 R·숫자·Enter 말고 다른 입력을 막음
    bool phoneCallActive() const { return m_phonePhase != PhonePhase::Idle; }
    void hangUpPhoneKey() { hangUpPhone("hang up (R)"); }   // R 키: 중간에 끊고 나오기
    bool leanEnabled = true;   // 배치 창에서 끄고 켜기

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
    // ---------------- (B) 전화 통화 (전화기 E: 수화기 들기 → 9-1-1 → 신호음 → 딸깍 → 지지직 → 내려놓기) ----------------
    // 움직임 시간표는 assets/exhibits/phone/parts.txt (handset 의 move, dial 의 keys). 여기서는
    // 그 시간표 위의 사건(수화기 숨기기, 소리 신호, 끝나면 멈추기)과 늘어난 수화기줄을 맡는다
    enum class PhonePhase { Idle, Lifting, Dialing, Calling, HangingUp };
    void startPhoneCall();
    void hangUpPhone(const char* why);
    void updatePhoneCall(float dt);
    void phoneCue(const char* what);    // 소리 자리 (지금은 콘솔 출력)
    void updateCord();                  // 손에 든 수화기 줄: 전화기 → 왼손(시야 왼쪽 위)
    PhonePhase m_phonePhase = PhonePhase::Idle;
    float m_phoneCooldown = 0.0f;       // 통화가 끝난 직후 잠깐 다시 못 걸게 (초)
    float m_phonePhaseT = 0.0f;         // 지금 단계에 들어온 뒤 지난 시간
    std::string m_dialDigits;           // 입력한 번호 (최대 3자리)
    std::string m_dialQueue;            // 아직 다이얼을 안 돌린 숫자
    bool m_dialBusy = false, m_dialEnter = false;
    float m_dialCur = 0.0f, m_dialT = 0.0f, m_dialIdleT = 0.0f;
    bool m_handsetInHand = false;      // 수화기를 손에 듦 (받침 위 수화기 숨김)
    bool m_cordActive = false;         // 늘어난 줄을 그림 (원래 줄 숨김)
    std::unique_ptr<Mesh> m_cordMesh;   // 늘어난 줄 (길이가 바뀌면 다시 만듦)
    float m_cordLen = -1.0f;
    glm::mat4 m_cordModel{ 1.0f };
    Texture m_cordDiffuse, m_cordRough, m_cordNormal;

    // 숙여서 보기 상태
    int m_leanIndex = -1;          // 숙여서 보고 있는 배치표 항목 (-1 = 서 있음)
    float m_leanBlend = 0.0f;      // 0 = 서 있음, 1 = 완전히 숙임
    glm::vec3 m_leanEye{ 0.0f };   // 숙였을 때 눈 위치
    float m_leanYaw = 0.0f, m_leanPitch = 0.0f;
    Camera m_view;
    glm::vec3 leanFocus(int index) const;
    bool leanPose(int index, const Camera& player, glm::vec3& eye, float& yaw, float& pitch) const;

    // 조준한 배치표 항목 번호 (전시품·바닥 손전등만, 없으면 -1)
    int aimTarget(const Camera& camera) const;

    void setupDefaultLayout();
    void applyLayout();                 // 배치표 → 모델 행렬 + 걷기 영역(받침대 자리 막기)
    bool loadLayout();                  // assets/layout.txt → 배치표 (없으면 false, 기본값 유지)
    bool saveLayout();                  // 배치표 → assets/layout.txt
    std::vector<Placement> m_layout;

    // ---------------- (B, 14주차 추가 작업) 주변 소품 (SceneLayout.cpp) ----------------
    // 종류(PropType): assets/props/catalog.txt 에 적힌 모델들. 종류마다 모델은 한 번만 불러옴
    // 놓인 소품(PropInst): 같은 종류를 여러 개 놓을 수 있음. assets/props_layout.txt 에 저장
    //   그릴 때 그 종류 모델의 transform 을 소품마다 바꿔 가며 그림 → 그림자 패스(drawGeometry)도 자동으로 포함
    struct PropType {
        std::string key, label;
        bool collideDefault = true;      // 새로 놓을 때 기본으로 막을지 (상자 O, 바닥의 책 X)
        std::unique_ptr<Model> model;
    };
    struct PropInst {
        int type = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;   // y = 바닥에서 띄운 높이 (상자 위에 책 올리기 등)
        float yawDeg = 0.0f, scale = 1.0f;
        bool collide = true;                  // 플레이어가 못 지나가게 막을지
    };
    std::vector<PropType> m_propTypes;
    std::vector<PropInst> m_props;
    int m_propTypeSel = 0, m_propSel = -1;
    void loadPropCatalog();
    bool loadProps();
    bool saveProps();
    glm::mat4 propMatrix(const PropInst& p) const;
    void propBounds(const PropInst& p, glm::vec3& mn, glm::vec3& mx) const;
    float surfaceBelow(int index) const;      // 이 소품 아래에 있는 가장 높은 윗면 (없으면 바닥 0)
    bool drawPropsEditor(Camera& camera);     // 배치 창 안의 소품 칸. 바뀌었으면 true
    int m_layoutSelected = 0;
    std::string m_layoutStatus;         // 편집 창 아래 상태 문구 (저장됨 등)

    // 형상만 그리는 함수 (13주차 shadow depth 패스에서도 같은 함수를 재사용할 예정)
    void drawGeometry(Shader& shader, bool bindMaterials);
    // (A, 13주차) 손전등 시점 깊이 패스. 그림자를 그렸으면 true
    bool renderShadowPass(const LightingSettings& lighting, glm::mat4& lightSpace);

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
    Model m_lantern, m_chandelier;               // (14주차) 복도 천장 랜턴, 전시실 샹들리에
    bool m_flashlightOnFloor = true;

    // (A, 13주차) 손전등 그림자: 손전등 시점 깊이 패스 → basic 셰이더에서 비교
    Shader m_depthShader;
    ShadowMap m_shadowMap;
    static constexpr int kShadowUnit = 3; // 텍스처 유닛 3 (0 색, 1 거칠기, 2 노멀맵(B))

    std::vector<Model*> m_exhibits;   // 재생할 수 있는 전시품 (interact 대상)
    std::vector<Model*> m_allModels;  // 항상 그리는 모델 (전시품 + 받침대 + 소품, 바닥 손전등 제외)
    WalkArea m_walkArea;
};
