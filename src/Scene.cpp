#include "Scene.h"
#include "../imgui/imgui.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <iostream>

bool Scene::init()
{
    if (!m_basicShader.load("shaders/basic.vert", "shaders/basic.frag")) {
        std::cerr << "[Scene] failed to load basic shader\n";
        return false;
    }
    m_room.build();

    // (A, 13주차) 그림자 깊이 패스 셰이더. 실패해도 그림자만 꺼지고 나머지는 동작
    if (!m_depthShader.load("shaders/shadow_depth.vert", "shaders/shadow_depth.frag"))
        std::cerr << "[Scene] shadow depth shader failed - shadows disabled\n";

    // ---------------- (A) 복도 깜빡이는 전구 ----------------
    m_corridorBulb.light.enabled = true;
    m_corridorBulb.light.position = m_room.corridorBulbPosition();
    m_corridorBulb.light.color = { 1.0f, 0.75f, 0.45f };      // 낡은 백열전구의 주황빛
    m_corridorBulb.light.attenuation = { 1.0f, 0.22f, 0.20f }; // 복도 양 끝(약 5m)까지 희미하게 닿음
    m_corridorBulb.light.range = 7.0f;
    m_corridorBulb.baseIntensity = 2.0f;

    // ---------------- (B) 모델 로딩 ----------------
    // 모든 모델은 tools/gltf2obj.py 로 변환: 단위 미터, +Y 위, 바닥 y = 0, 가로·세로 중심이 원점
    bool ok = true;
    ok &= m_turntable.load("assets/exhibits/turntable");
    ok &= m_gramophone.load("assets/exhibits/gramophone");
    ok &= m_clock.load("assets/exhibits/clock");
    ok &= m_phone.load("assets/exhibits/phone");
    ok &= m_musicbox.load("assets/exhibits/musicbox");
    ok &= m_cassette.load("assets/exhibits/cassette");
    ok &= m_turntableTable.load("assets/exhibits/round_table");
    ok &= m_gramophoneTable.load("assets/exhibits/round_table");
    ok &= m_phoneStand.load("assets/props/side_table_tall");
    ok &= m_musicboxStand.load("assets/props/side_table_tall");
    ok &= m_cassetteStand.load("assets/props/wooden_table");
    ok &= m_cabinet.load("assets/props/vintage_cabinet");
    ok &= m_flashlightModel.load("assets/props/flashlight");
    // (B, 14주차) 천장 조명 모델: 복도 랜턴(전구 빛 자리), 전시실 샹들리에(꺼진 장식). 위치는 A의 Room 이 정한 곳
    ok &= m_lantern.load("assets/props/lantern");
    ok &= m_chandelier.load("assets/props/chandelier");
    {
        using namespace RoomDims;
        // 랜턴: 0.8배 (높이 0.70m), 윗부분을 복도 천장에 붙임 → 안의 전구가 A의 전구 빛 위치(천장 0.3m 아래) 근처
        glm::vec3 b = m_room.corridorBulbPosition();
        const float lanternScale = 0.8f;
        float lanternH = m_lantern.localMax().y * lanternScale;
        m_lantern.transform = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(b.x, CORRIDOR_H - lanternH, b.z)), glm::vec3(lanternScale));
        // 샹들리에: 윗부분을 전시실 천장 가운데에
        glm::vec3 c = m_room.chandelierPosition();
        m_chandelier.transform = glm::translate(glm::mat4(1.0f), glm::vec3(c.x, EXHIBIT_H - m_chandelier.localMax().y, c.z));
    }
    if (!ok) std::cerr << "[Scene] some models failed to load (check assets/exhibits, assets/props)\n";

    m_exhibits = { &m_turntable, &m_gramophone, &m_clock, &m_phone, &m_musicbox, &m_cassette };
    m_allModels = { &m_turntableTable, &m_gramophoneTable, &m_phoneStand, &m_musicboxStand, &m_cassetteStand,
                    &m_cabinet, &m_lantern, &m_chandelier,
                    &m_turntable, &m_gramophone, &m_clock, &m_phone, &m_musicbox, &m_cassette };

    // ---------------- (B) 배치 ----------------
    // 기본 배치표를 만들고 → assets/layout.txt 가 있으면 그 값으로 덮어쓰고 → 모델 행렬·걷기 영역에 적용
    // (배치표·저장·편집 창은 SceneLayout.cpp)
    setupDefaultLayout();
    loadLayout();
    // (14주차) 주변 소품: 종류 목록(assets/props/catalog.txt) → 놓인 소품(assets/props_layout.txt)
    loadPropCatalog();
    loadProps();
    applyLayout();

    return true;
}

void Scene::update(float dt)
{
    for (Model* m : m_exhibits) m->update(dt);
    updatePhoneCall(dt);

    // (B, 14주차) 전시품이 하나라도 재생 중이면 손전등 깜빡임 (A의 setFlicker). 모두 멈추면 끔
    //   E 로 정지할 때, 전화가 끝나서 저절로 멈출 때, 여러 개가 동시에 켜져 있을 때 모두 같은 규칙
    bool anyPlaying = false;
    for (const Model* m : m_exhibits) anyPlaying = anyPlaying || m->isPlaying();
    m_flashlight.setFlicker(anyPlaying);
}

// ---------------- (B) 전화 통화 ----------------
// 수화기 들기 → 번호 입력(숫자 키, 최대 3자리) → 신호음 → 딸깍 → 지지직 → 내려놓기
// 수화기 위치: phone/parts.txt 의 handset 시간표 (0~0.5초 들기, 0.5~1.0초 내려놓기)를 여기서 직접 넘김
// 다이얼 각도: 입력한 숫자에 맞춰 여기서 계산 (parts.txt 의 dial 은 움직임 없음)
namespace {
constexpr float kLiftTime = 0.5f;       // 수화기 들어 올리는 시간
constexpr float kHangTime = 0.5f;       // 내려놓는 시간
constexpr int kMaxDigits = 3;
// 신호가 간 뒤 (Calling 단계 시작부터)
constexpr float kRing1 = 0.3f, kRing2 = 3.3f, kAnswer = 5.1f, kStatic = 5.3f, kCallEnd = 8.3f;
constexpr float kAutoCall = 4.0f;       // 번호를 하나라도 돌렸으면, 마지막 다이얼 후 이 시간 지나면 자동으로 걸림
constexpr float kNoNumber = 12.0f;      // 아무 번호도 안 돌리면 이 시간 뒤 내려놓음
// 수화기 줄의 두 끝 (phone 모델 기준 좌표, 변환기로 원래 줄의 끝을 잰 값)
const glm::vec3 kCordAnchor(-0.0487f, 0.0078f, -0.0210f);   // 본체 쪽
const glm::vec3 kCordTop(-0.0806f, 0.1533f, -0.0164f);      // 수화기(송화구) 쪽

// 숫자별 다이얼을 돌리는 각도 (도). 실제 다이얼처럼 1이 가장 짧고 0이 가장 김
float dialAngle(char d)
{
    int n = (d == '0') ? 10 : d - '0';
    return 55.0f + 27.0f * n;            // 1: 82도 ... 9: 298도, 0: 325도
}

// 늘어난 꼬불꼬불 줄: +Y 방향으로 길이 len 인 나선 관
std::unique_ptr<Mesh> buildCordMesh(float len)
{
    const float pitch = 0.018f;      // 늘어난 코일 간격
    const float coilR = 0.0055f;     // 코일 반지름
    const float tubeR = 0.0016f;     // 줄 굵기
    const int perCoil = 12, sides = 6;
    int rings = std::max(2, int(len / pitch * perCoil));
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    for (int i = 0; i <= rings; ++i) {
        float s = float(i) / rings;
        float a = 6.2831853f * (len / pitch) * s;
        glm::vec3 c(coilR * std::cos(a), len * s, coilR * std::sin(a));
        glm::vec3 T = glm::normalize(glm::vec3(-coilR * std::sin(a) * 6.2831853f / pitch, 1.0f, coilR * std::cos(a) * 6.2831853f / pitch));
        glm::vec3 N0 = glm::normalize(glm::vec3(std::cos(a), 0.0f, std::sin(a)));
        N0 = glm::normalize(N0 - T * glm::dot(N0, T));
        glm::vec3 B = glm::cross(T, N0);
        for (int k = 0; k < sides; ++k) {
            float b = 6.2831853f * k / sides;
            glm::vec3 n = N0 * std::cos(b) + B * std::sin(b);
            v.push_back({ c + n * tubeR, n, glm::vec2(float(k) / sides, s * 20.0f), T });
        }
    }
    for (int i = 0; i < rings; ++i)
        for (int k = 0; k < sides; ++k) {
            unsigned a0 = i * sides + k, a1 = i * sides + (k + 1) % sides;
            unsigned b0 = a0 + sides, b1 = a1 + sides;
            idx.insert(idx.end(), { a0, b0, a1, a1, b0, b1 });
        }
    return std::make_unique<Mesh>(v, idx);
}
} // namespace

void Scene::phoneCue(const char* what)
{
    // TODO(B): 소리 넣으면 여기서 재생 (발신음, 다이얼 소리, 신호음, 딸깍, 지지직)
    std::cout << "[Phone] " << what << "\n";
}

void Scene::startPhoneCall()
{
    m_phone.setManualSequence(true);
    m_phone.setPlaying(true);
    m_phonePhase = PhonePhase::Lifting;
    m_phonePhaseT = 0.0f;
    m_dialDigits.clear();
    m_dialQueue.clear();
    m_dialBusy = false;
    m_dialEnter = false;
    m_dialIdleT = 0.0f;
    phoneCue("pick up handset");
}

void Scene::hangUpPhone(const char* why)
{
    if (m_phonePhase == PhonePhase::Idle || m_phonePhase == PhonePhase::HangingUp) return;
    // 들어 올리는 중이었으면 그 높이에서 바로 내려옴
    float seq = m_phone.sequenceTime();
    m_phonePhaseT = (m_phonePhase == PhonePhase::Lifting) ? (kLiftTime - seq) : 0.0f;
    m_phonePhase = PhonePhase::HangingUp;
    m_dialQueue.clear();
    phoneCue(why);
}

void Scene::phoneKey(char key)
{
    if (m_phonePhase != PhonePhase::Dialing) return;
    if (key >= '0' && key <= '9') {
        if (int(m_dialDigits.size()) >= kMaxDigits) return;
        m_dialDigits += key;
        m_dialQueue += key;
    } else if (key == '\n') {
        if (m_dialDigits.empty()) hangUpPhone("hang up (no number)");
        else m_dialEnter = true;
    }
}

void Scene::updatePhoneCall(float dt)
{
    m_phoneCooldown = std::max(0.0f, m_phoneCooldown - dt);
    if (m_phonePhase == PhonePhase::Idle) {
        m_handsetInHand = m_cordActive = false;
        m_phone.setPartVisible("handset", true);
        m_phone.setPartVisible("cord", true);
        return;
    }
    m_phonePhaseT += dt;
    float prevT = m_phonePhaseT - dt;
    auto passed = [&](float c) { return prevT < c && c <= m_phonePhaseT; };

    switch (m_phonePhase) {
    case PhonePhase::Lifting:
        m_phone.setSequenceTime(std::min(m_phonePhaseT, kLiftTime));
        if (m_phonePhaseT >= kLiftTime) { m_phonePhase = PhonePhase::Dialing; m_phonePhaseT = 0.0f; phoneCue("dial tone"); }
        break;

    case PhonePhase::Dialing: {
        // 다이얼 한 칸: 손가락으로 끝까지 돌림(빠르게) → 잠깐 멈춤 → 스프링으로 되돌아옴(일정한 속도)
        if (!m_dialBusy && !m_dialQueue.empty()) {
            char d = m_dialQueue[0];
            m_dialQueue.erase(0, 1);
            m_dialCur = dialAngle(d);
            m_dialT = 0.0f;
            m_dialBusy = true;
            std::string cue = std::string("dial ") + d;
            phoneCue(cue.c_str());
        }
        if (m_dialBusy) {
            m_dialT += dt;
            float pull = m_dialCur / 380.0f, hold = 0.12f, ret = m_dialCur / 280.0f;
            float a;
            if (m_dialT < pull) { float u = m_dialT / pull; a = m_dialCur * u * u * (3.0f - 2.0f * u); }
            else if (m_dialT < pull + hold) a = m_dialCur;
            else if (m_dialT < pull + hold + ret) a = m_dialCur * (1.0f - (m_dialT - pull - hold) / ret);
            else { a = 0.0f; m_dialBusy = false; m_dialIdleT = 0.0f; }
            m_phone.setPartAngle("dial", -a);   // 앞에서 봐서 시계 방향
        } else {
            m_dialIdleT += dt;
        }
        bool dialDone = !m_dialBusy && m_dialQueue.empty();
        bool ready = !m_dialDigits.empty() && dialDone &&
                     ((int(m_dialDigits.size()) >= kMaxDigits || m_dialEnter) ? m_dialIdleT > 0.6f : m_dialIdleT > kAutoCall);
        if (ready) {
            m_phonePhase = PhonePhase::Calling; m_phonePhaseT = 0.0f;
            std::string cue = "calling " + m_dialDigits;
            phoneCue(cue.c_str());
        } else if (m_dialDigits.empty() && m_phonePhaseT > kNoNumber) {
            hangUpPhone("hang up (no number)");
        }
        break;
    }

    case PhonePhase::Calling:
        if (passed(kRing1) || passed(kRing2)) phoneCue("ringback tone");
        if (passed(kAnswer)) phoneCue("click (answered)");
        if (passed(kStatic)) phoneCue("static noise");
        if (m_phonePhaseT >= kCallEnd) hangUpPhone("hang up");
        break;

    case PhonePhase::HangingUp: {
        m_phone.setSequenceTime(kLiftTime + std::min(m_phonePhaseT, kHangTime));
        // 다이얼이 돌아가는 중이었으면 제자리로
        float a = std::max(0.0f, m_dialBusy ? m_dialCur - 600.0f * m_phonePhaseT : 0.0f);
        m_phone.setPartAngle("dial", -a);
        if (m_phonePhaseT >= kHangTime + 0.2f) {
            m_phonePhase = PhonePhase::Idle;
            m_dialBusy = false;
            m_phone.setPartAngle("dial", 0.0f);
            m_phone.setPlaying(false);
            m_phone.setSequenceTime(0.0f);
            m_phoneCooldown = 1.0f;   // 끊자마자 한 번 더 누른 E·클릭으로 다시 걸리지 않게
            phoneCue("call ended");
        }
        break;
    }
    case PhonePhase::Idle: break;
    }

    // 손에 든 동안: 받침 위 수화기 숨김. 통화 중엔 원래 줄 대신 늘어난 줄
    m_handsetInHand = (m_phonePhase == PhonePhase::Dialing || m_phonePhase == PhonePhase::Calling);
    m_cordActive = (m_phonePhase != PhonePhase::Idle);
    m_phone.setPartVisible("handset", !m_handsetInHand);
    m_phone.setPartVisible("cord", !m_cordActive);
}

void Scene::updateCord()
{
    if (!m_cordActive) return;
    if (!m_cordDiffuse.id()) {   // 처음 한 번: 단색 재질
        m_cordDiffuse.createSolid({ 0.62f, 0.60f, 0.55f });   // 원래 줄처럼 밝은 은회색
        m_cordRough.createSolid({ 0.5f, 0.5f, 0.5f });
        m_cordNormal.createSolid({ 0.5f, 0.5f, 1.0f });
    }
    // 줄 끝: 손에 들었으면 왼손 = 눈에서 왼쪽 16cm, 눈높이보다 약간 위 (수화기를 왼쪽 귀에 댄 자세)
    //        → 화면에서는 전화기에서 왼쪽 위로 줄이 늘어져 보임
    //        아니면 올라가거나 내려오는 수화기의 송화구 쪽 끝
    glm::vec3 hand = m_handsetInHand
        ? m_view.position - m_view.right() * 0.16f + glm::vec3(0.0f, 0.05f, 0.0f) - m_view.front() * 0.02f
        : glm::vec3(m_phone.transform * glm::vec4(kCordTop + m_phone.partOffset("handset"), 1.0f));
    glm::vec3 anchor = glm::vec3(m_phone.transform * glm::vec4(kCordAnchor, 1.0f));
    glm::vec3 d = hand - anchor;
    float len = glm::length(d);
    if (len < 0.02f) return;
    if (!m_cordMesh || std::fabs(len - m_cordLen) > 0.01f) { m_cordMesh = buildCordMesh(len); m_cordLen = len; }

    // +Y 로 만든 줄을 anchor → hand 방향으로 돌림
    glm::vec3 y(0, 1, 0), dir = d / len;
    glm::mat4 R(1.0f);
    glm::vec3 axis = glm::cross(y, dir);
    float c = glm::clamp(glm::dot(y, dir), -1.0f, 1.0f);
    if (glm::length(axis) > 1e-5f) R = glm::rotate(glm::mat4(1.0f), std::acos(c), glm::normalize(axis));
    else if (c < 0.0f) R = glm::rotate(glm::mat4(1.0f), 3.1415927f, glm::vec3(1, 0, 0));
    m_cordModel = glm::translate(glm::mat4(1.0f), anchor) * R * glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, m_cordLen > 0 ? len / m_cordLen : 1.0f, 1.0f));
}

// ---------------- (B) 조준(시선) 선택 ----------------
namespace {
// 광선(origin + t * dir)과 축 정렬 상자의 교차 (slab 방법). 맞으면 들어가는 거리 t
bool rayHitsBox(const glm::vec3& o, const glm::vec3& d, const glm::vec3& mn, const glm::vec3& mx, float& tHit)
{
    float t0 = 0.0f, t1 = 1e9f;
    for (int k = 0; k < 3; ++k) {
        if (std::fabs(d[k]) < 1e-8f) {                 // 이 축과 평행 → 상자 두께 안에 있어야 함
            if (o[k] < mn[k] || o[k] > mx[k]) return false;
            continue;
        }
        float a = (mn[k] - o[k]) / d[k], b = (mx[k] - o[k]) / d[k];
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
        if (t0 > t1) return false;
    }
    tHit = t0;
    return true;
}
// "2 Gramophone" → "Gramophone" (화면 안내용)
const char* shortLabel(const char* label)
{
    return (label[0] >= '0' && label[0] <= '9' && label[1] == ' ') ? label + 2 : label;
}
} // namespace

int Scene::aimTarget(const Camera& camera) const
{
    // 눈 위치에서 시선 방향으로 광선을 쏴서, 손 닿는 거리(3m) 안에서 가장 먼저 맞는 대상
    //   전시품: 전시품 + 받침대를 합친 상자 (작은 전화기·오르골도 받침대째 조준하면 됨)
    //   바닥 손전등: 작아서 상자를 15cm 넉넉하게
    const float reach = 3.0f;
    const glm::vec3 o = camera.position, d = camera.front();
    int best = -1;
    float bestT = reach;
    for (int i = 0; i < int(m_layout.size()); ++i) {
        const Placement& p = m_layout[i];
        bool isFlashlight = (p.item == &m_flashlightModel);
        bool isExhibit = std::find(m_exhibits.begin(), m_exhibits.end(), p.item) != m_exhibits.end();
        if (isFlashlight && (!m_flashlightOnFloor || m_flashlight.isOwned())) continue;
        if (!isFlashlight && !isExhibit) continue;     // 찬장 같은 소품은 조준 대상 아님

        glm::vec3 mn, mx;
        p.item->worldBounds(mn, mx);
        if (p.stand) {
            glm::vec3 smn, smx;
            p.stand->worldBounds(smn, smx);
            mn = glm::min(mn, smn); mx = glm::max(mx, smx);
        }
        if (isFlashlight) { mn -= glm::vec3(0.15f); mx += glm::vec3(0.15f); }

        float t;
        if (rayHitsBox(o, d, mn, mx, t) && t < bestT) { bestT = t; best = i; }
    }
    return best;
}

std::string Scene::interact(const Camera& camera)
{
    // E 키 또는 시점 조작 중 마우스 클릭: 조준한 대상에 반응
    int i = aimTarget(camera);
    if (i < 0) return {};
    const Placement& p = m_layout[i];

    // 0) 통화 중엔 E·클릭이 막혀 있음 (main.cpp). 끊기는 R 키 → hangUpPhoneKey()
    if (p.item == &m_phone && m_phone.isPlaying()) return {};
    // 방금 끊은 전화기: 일어서는 동안(1초) 누른 E·클릭은 무시 (연타로 다시 걸리는 것 방지)
    if (p.item == &m_phone && m_phoneCooldown > 0.0f) return {};

    // 1) 바닥 손전등 → A의 Flashlight 에 넘김 (줍자마자 켜짐)
    if (p.item == &m_flashlightModel) {
        m_flashlight.pickUp();
        m_flashlightOnFloor = false;
        std::cout << "[Scene] flashlight picked up\n";
        return "flashlight";
    }
    // 2) 전시품 → 재생/정지 (움직임은 각 전시품 parts.txt 에 정의, Model::update 가 진행)
    if (p.item == &m_phone) startPhoneCall();   // 전화기: 수화기 들기부터 시작 (번호는 숫자 키)
    else p.item->togglePlay();
    std::cout << "[Scene] " << p.item->name() << (p.item->isPlaying() ? " : play\n" : " : stop\n");

    // 3) 작은 전시품(전화기·오르골·카세트)은 재생하면 숙여서 보기, 정지하면 일어서기
    glm::vec3 eye; float yaw, pitch;
    if (p.item->isPlaying() && leanEnabled && leanPose(i, camera, eye, yaw, pitch)) m_leanIndex = i;
    else if (m_leanIndex == i) m_leanIndex = -1;
    return p.item->name();
}

// 숙였을 때의 눈 위치·시선. 숙여서 볼 전시품이 아니면 false
// 숙여서 볼 때 바라볼 점: 경계 상자 중심. 전화기는 줄 때문에 상자가 왼쪽으로 치우쳐서 다이얼 쪽으로
glm::vec3 Scene::leanFocus(int index) const
{
    const Placement& p = m_layout[index];
    if (p.item == &m_phone) return glm::vec3(m_phone.transform * glm::vec4(0.0234f, 0.075f, 0.03f, 1.0f));
    glm::vec3 mn, mx;
    p.item->worldBounds(mn, mx);
    return (mn + mx) * 0.5f;
}

bool Scene::leanPose(int index, const Camera& player, glm::vec3& eye, float& yaw, float& pitch) const
{
    // 전시품별: 전시품 중심에서 얼마나 떨어져서(dist), 얼마나 위에서(height) 볼지 (미터)
    struct Lean { const Model* item; float dist, height; };
    const Lean leans[] = {
        { &m_phone,    0.34f, 0.14f },   // 다이얼이 앞쪽으로 기울어 있어서 거의 정면
        { &m_musicbox, 0.40f, 0.24f },   // 뚜껑 안쪽 실린더가 보이게 약간 위에서
        { &m_cassette, 0.30f, 0.34f },   // 누워 있어서 위에서 내려다보기
    };
    const Placement& p = m_layout[index];
    const Lean* l = nullptr;
    for (const Lean& c : leans) if (c.item == p.item) l = &c;
    if (!l) return false;

    glm::vec3 center = leanFocus(index);
    float s = std::max(p.itemScale, 0.3f);   // 배치 창에서 키웠으면 그만큼 멀리

    // 보는 방향: 전시품 정면(배치 회전 0도 = +Z). 플레이어가 뒤쪽에 있으면 플레이어 쪽에서
    float yr = glm::radians(p.yawDeg);
    glm::vec3 front(std::sin(yr), 0.0f, std::cos(yr));
    glm::vec3 toPlayer(player.position.x - center.x, 0.0f, player.position.z - center.z);
    float lenP = glm::length(toPlayer);
    toPlayer = (lenP > 1e-4f) ? toPlayer / lenP : front;
    glm::vec3 dir = (glm::dot(front, toPlayer) > 0.0f) ? glm::normalize(front * 0.7f + toPlayer * 0.3f) : toPlayer;

    eye = center + dir * (l->dist * s) + glm::vec3(0.0f, l->height * s, 0.0f);
    glm::vec3 to = center - eye;
    yaw = glm::degrees(std::atan2(to.z, to.x));
    pitch = glm::degrees(std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))));
    return true;
}

void Scene::updateView(const Camera& player, bool playerMoved, float dt)
{
    // WASD 로 움직이거나, 전시품이 멈췄거나, 기능을 껐으면 일어섬
    if (m_leanIndex >= 0 && (playerMoved || !leanEnabled || !m_layout[m_leanIndex].item->isPlaying()))
        m_leanIndex = -1;
    if (m_leanIndex >= 0) leanPose(m_leanIndex, player, m_leanEye, m_leanYaw, m_leanPitch);

    // 약 0.8초에 걸쳐 숙이고 / 일어섬
    float target = (m_leanIndex >= 0) ? 1.0f : 0.0f;
    float step = dt / 0.8f;
    m_leanBlend = (m_leanBlend < target) ? std::min(target, m_leanBlend + step) : std::max(target, m_leanBlend - step);
    float w = m_leanBlend * m_leanBlend * (3.0f - 2.0f * m_leanBlend);   // smoothstep: 천천히 시작해서 천천히 멈춤

    m_view = player;
    if (w <= 0.0f) { updateCord(); return; }
    m_view.position = glm::mix(player.position, m_leanEye, w);
    float dyaw = std::fmod(m_leanYaw - player.yaw + 540.0f, 360.0f) - 180.0f;   // 가까운 쪽으로 돌기
    m_view.yaw = player.yaw + dyaw * w;
    m_view.pitch = glm::mix(player.pitch, m_leanPitch, w);
    updateCord();   // 손에 든 수화기 줄은 시야(왼손 위치)를 따라감
}

void Scene::drawAimHud(const Camera& camera, bool cursorCaptured) const
{
    // 시점 조작 중일 때만: 화면 가운데 조준점 + 조준한 대상 안내 문구
    if (!cursorCaptured) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    // 게임 안 안내 글씨는 크게: UI 가 만들어 둔 큰 글꼴(1번, 기본의 3배). 없으면 기본 글꼴을 3배로
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    ImFont* font = (atlas->Fonts.Size > 1) ? atlas->Fonts[1] : ImGui::GetFont();
    const float fs = 13.0f * 3.0f;
    const float k = fs / 13.0f;   // 조준점 크기도 같이 키움
    auto textSize = [&](const char* s) { return font->CalcTextSizeA(fs, FLT_MAX, 0.0f, s); };
    auto text = [&](ImVec2 p, ImU32 col, const char* s) { dl->AddText(font, fs, p, col, s); };
    const ImVec2 c(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);

    // 전화 거는 중: 화면 아래쪽에 번호 입력 안내
    if (m_phonePhase == PhonePhase::Dialing || m_phonePhase == PhonePhase::Calling) {
        char line1[64], line2[96];
        if (m_phonePhase == PhonePhase::Dialing) {
            std::string shown;
            for (int k = 0; k < kMaxDigits; ++k) { shown += (k < int(m_dialDigits.size())) ? m_dialDigits[k] : '_'; shown += ' '; }
            std::snprintf(line1, sizeof(line1), "Dial:  %s", shown.c_str());
            std::snprintf(line2, sizeof(line2), "[0-9] number (up to %d)   [Enter] call   [R] hang up", kMaxDigits);
        } else {
            std::snprintf(line1, sizeof(line1), "Calling %s ...", m_dialDigits.c_str());
            std::snprintf(line2, sizeof(line2), "[R] hang up");
        }
        const char* lines[2] = { line1, line2 };
        float y = ImGui::GetIO().DisplaySize.y * 0.70f;
        for (const char* s : lines) {
            ImVec2 sz = textSize(s);
            ImVec2 pos(c.x - sz.x * 0.5f, y);
            dl->AddRectFilled(ImVec2(pos.x - 8 * k, pos.y - 3 * k), ImVec2(pos.x + sz.x + 8 * k, pos.y + sz.y + 3 * k), IM_COL32(0, 0, 0, 140), 4.0f * k);
            text(pos, IM_COL32(237, 229, 214, 240), s);
            y += sz.y + 10.0f * k;
        }
    }

    int i = aimTarget(camera);
    if (i < 0) {
        dl->AddCircleFilled(c, 2.5f * k * 0.6f, IM_COL32(230, 230, 230, 150));   // 평소: 작은 점
        return;
    }
    dl->AddCircle(c, 7.0f * k * 0.6f, IM_COL32(226, 169, 59, 230), 24, 2.0f * k * 0.6f);   // 조준 중: 호박색 고리
    dl->AddCircleFilled(c, 2.5f * k * 0.6f, IM_COL32(226, 169, 59, 230));

    const Placement& p = m_layout[i];
    // 전화 거는 중엔 아래쪽 다이얼 안내에 [E] hang up 이 있으니 가운데 문구는 생략 (다이얼을 가리지 않게)
    if (p.item == &m_phone && (m_phonePhase == PhonePhase::Dialing || m_phonePhase == PhonePhase::Calling)) return;
    char label[128];
    if (p.item == &m_flashlightModel)
        std::snprintf(label, sizeof(label), "[E] Pick up flashlight");
    else if (!p.item->hasMovingParts())
        std::snprintf(label, sizeof(label), "[E] %s", shortLabel(p.label));   // 움직이는 부품이 없는 모델
    else if (p.item == &m_phone)
        std::snprintf(label, sizeof(label), "[E] %s - %s", shortLabel(p.label), p.item->isPlaying() ? "hang up" : "call");
    else
        std::snprintf(label, sizeof(label), "[E] %s - %s", shortLabel(p.label), p.item->isPlaying() ? "stop" : "play");

    ImVec2 size = textSize(label);
    ImVec2 pos(c.x - size.x * 0.5f, c.y + 18.0f * k * 0.6f);
    text(ImVec2(pos.x + 2, pos.y + 2), IM_COL32(0, 0, 0, 200), label);   // 그림자
    text(pos, IM_COL32(237, 229, 214, 240), label);
}

void Scene::drawGeometry(Shader& shader, bool bindMaterials)
{
    // (B, 14주차) 알파 잘라내기·발광 값은 Model 이 재질마다 정함 → 방(A)을 그리기 전엔 꺼 둠
    if (bindMaterials) { shader.setFloat("uMaterial.alphaCutoff", 0.0f); shader.setVec3("uMaterial.emissive", glm::vec3(0.0f)); }
    m_room.draw(shader, bindMaterials);

    // (B) 전시품·받침대·소품 그리기 (uModel, uNormalMatrix, uMaterial.* 는 Model::draw 가 설정)
    for (const Model* m : m_allModels) m->draw(shader, bindMaterials);
    // 바닥 손전등은 주우면(디버그 버튼으로 받아도) 안 그림
    if (m_flashlightOnFloor && !m_flashlight.isOwned()) m_flashlightModel.draw(shader, bindMaterials);

    // (B, 14주차) 주변 소품: 같은 종류 모델을 위치만 바꿔 가며 여러 번 그림 (그림자 패스도 이 함수라 그림자 자동)
    for (const PropInst& q : m_props) {
        Model& m = *m_propTypes[q.type].model;
        if (!bindMaterials && m.hasCutout()) continue;   // 거미줄: 깊이 패스는 알파를 몰라서 네모 그림자가 생김 → 그림자 없음
        m.transform = propMatrix(q);
        m.draw(shader, bindMaterials);
    }

    // (B) 손에 든 수화기 줄
    if (m_cordActive && m_cordMesh) {
        shader.setMat4("uModel", m_cordModel);
        shader.setMat3("uNormalMatrix", glm::transpose(glm::inverse(glm::mat3(m_cordModel))));
        if (bindMaterials) {
            m_cordDiffuse.bind(0); shader.setInt("uMaterial.diffuseMap", 0);
            m_cordRough.bind(1);   shader.setInt("uMaterial.roughnessMap", 1);
            m_cordNormal.bind(2);  shader.setInt("uMaterial.normalMap", 2);
            shader.setVec3("uMaterial.tint", glm::vec3(1.0f));
            shader.setFloat("uMaterial.alphaCutoff", 0.0f);
            shader.setVec3("uMaterial.emissive", glm::vec3(0.0f));
        }
        m_cordMesh->draw();
    }
}

void Scene::updateLights(const Camera& camera, float dt)
{
    // (B) 숙여서 볼 때: 손전등은 눈 오른쪽 아래(A의 offsetRight / offsetDown)에서 화면 가운데 aimDistance 앞을 향함
    //     전시품 앞 30~40cm 까지 숙이면 빛 원이 화면 가운데에서 벗어남
    //     → 숙인 만큼 오프셋을 0 쪽으로 줄여서 (다 숙이면 손전등이 눈 위치) 빛 원이 화면 가운데 오게
    //       조준점은 손전등에 넘긴 카메라 그대로라 시선 방향과 같아짐
    //     A의 설정값은 이 프레임 계산에만 잠깐 바꾸고 바로 되돌림 (ImGui 슬라이더 값은 그대로)
    const float oRight = m_flashlight.offsetRight, oDown = m_flashlight.offsetDown;
    if (m_leanBlend > 0.0f) {
        float w = m_leanBlend * m_leanBlend * (3.0f - 2.0f * m_leanBlend);
        m_flashlight.offsetRight = oRight * (1.0f - w);
        m_flashlight.offsetDown = oDown * (1.0f - w);
    }
    m_flashlight.update(camera, dt);
    m_flashlight.offsetRight = oRight; m_flashlight.offsetDown = oDown;
    m_corridorBulb.update(dt);
    // (B, 14주차) 랜턴 안 전구가 복도 전구 깜빡임에 맞춰 밝아졌다 어두워짐
    const PointLight& bl = m_corridorBulb.light;
    m_lantern.emissiveScale = (bl.enabled && m_corridorBulb.baseIntensity > 0.0f) ? bl.intensity / m_corridorBulb.baseIntensity : 0.0f;
}

bool Scene::renderShadowPass(const LightingSettings& lighting, glm::mat4& lightSpace)
{
    // 그림자가 꺼져 있거나 손전등 빛이 없으면(꺼짐·깜빡임 꺼진 순간) 깊이 패스 생략
    if (!lighting.shadowsEnabled || !m_flashlight.isLit() || !m_depthShader.isValid()) return false;
    if (!m_shadowMap.create(lighting.shadowMapSize)) return false;

    lightSpace = m_flashlight.lightSpaceMatrix();
    m_shadowMap.begin();
    m_depthShader.use();
    m_depthShader.setMat4("uLightSpace", lightSpace);
    drawGeometry(m_depthShader, false); // 방 + 전시품 형상만 (본 렌더링과 같은 함수)
    m_shadowMap.end();
    return true;
}

void Scene::render(const Camera& camera, float aspect, const LightingSettings& lighting)
{
    // ---- 1) 그림자 깊이 패스 (손전등 시점) ----
    glm::mat4 lightSpace(1.0f);
    bool shadows = renderShadowPass(lighting, lightSpace);

    // ---- 2) 본 렌더링 ----
    Shader& s = m_basicShader;
    s.use();
    s.setMat4("uView", camera.view());
    s.setMat4("uProj", camera.projection(aspect));
    s.setVec3("uViewPos", camera.position);
    // (B, 13주차) Normal mapping on/off
    s.setInt("uUseNormalMap", lighting.normalMapping ? 1 : 0);
    s.setFloat("uNormalStrength", lighting.normalStrength);

    // ---- 조명 모드에 따라 환경광·방향광 결정 ----
    glm::vec3 ambient(0.0f);
    DirLight dir; // 기본: 꺼짐
    switch (lighting.mode) {
    case LightingMode::FlashlightOnly:
        break; // 환경광 0, 방향광 없음
    case LightingMode::FlashlightAmbient:
        ambient = lighting.ambientColor * lighting.ambientStrength;
        break;
    case LightingMode::Debug:
        ambient = glm::vec3(lighting.debugAmbient);
        dir = lighting.debugDirLight;
        break;
    }
    s.setVec3("uAmbient", ambient);
    setDirLight(s, dir);

    // ---- 손전등(spot) + 복도 전구(point): 모든 모드에서 켜짐 ----
    setSpotLight(s, m_flashlight.light());
    setPointLights(s, &m_corridorBulb.light, 1);

    // ---- 손전등 그림자 ----
    s.setBool("uShadowsEnabled", shadows);
    s.setMat4("uLightSpace", lightSpace);
    s.setFloat("uShadowBiasMin", lighting.shadowBiasMin);
    s.setFloat("uShadowBiasMax", lighting.shadowBiasMax);
    s.setInt("uPcfRadius", lighting.pcfRadius);
    s.setBool("uSoftShadows", lighting.softShadows);
    s.setFloat("uLightSize", lighting.lightSize);
    s.setFloat("uShadowStrength", lighting.shadowStrength);
    s.setFloat("uShadowNear", Flashlight::kShadowNear);
    s.setFloat("uShadowFar", Flashlight::kShadowFar);
    s.setInt("uShadowMap", kShadowUnit);
    if (shadows) m_shadowMap.bindTexture(kShadowUnit);

    drawGeometry(s, true);
}
