#include "Scene.h"
#include "../imgui/imgui.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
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
    if (!ok) std::cerr << "[Scene] some models failed to load (check assets/exhibits, assets/props)\n";

    m_exhibits = { &m_turntable, &m_gramophone, &m_clock, &m_phone, &m_musicbox, &m_cassette };
    m_allModels = { &m_turntableTable, &m_gramophoneTable, &m_phoneStand, &m_musicboxStand, &m_cassetteStand,
                    &m_cabinet,
                    &m_turntable, &m_gramophone, &m_clock, &m_phone, &m_musicbox, &m_cassette };

    // ---------------- (B) 배치 ----------------
    // 기본 배치표를 만들고 → assets/layout.txt 가 있으면 그 값으로 덮어쓰고 → 모델 행렬·걷기 영역에 적용
    // (배치표·저장·편집 창은 SceneLayout.cpp)
    setupDefaultLayout();
    loadLayout();
    applyLayout();

    return true;
}

void Scene::update(float dt)
{
    for (Model* m : m_exhibits) m->update(dt);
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

    // 1) 바닥 손전등 → A의 Flashlight 에 넘김 (줍자마자 켜짐)
    if (p.item == &m_flashlightModel) {
        m_flashlight.pickUp();
        m_flashlightOnFloor = false;
        std::cout << "[Scene] flashlight picked up\n";
        return "flashlight";
    }
    // 2) 전시품 → 재생/정지 (지금 움직이는 부품이 있는 건 축음기뿐. 나머지는 13·14주차)
    p.item->togglePlay();
    std::cout << "[Scene] " << p.item->name() << (p.item->isPlaying() ? " : play\n" : " : stop\n");
    return p.item->name();
}

void Scene::drawAimHud(const Camera& camera, bool cursorCaptured) const
{
    // 시점 조작 중일 때만: 화면 가운데 조준점 + 조준한 대상 안내 문구
    if (!cursorCaptured) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 c(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);

    int i = aimTarget(camera);
    if (i < 0) {
        dl->AddCircleFilled(c, 2.5f, IM_COL32(230, 230, 230, 150));   // 평소: 작은 점
        return;
    }
    dl->AddCircle(c, 7.0f, IM_COL32(226, 169, 59, 230), 20, 2.0f);   // 조준 중: 호박색 고리
    dl->AddCircleFilled(c, 2.5f, IM_COL32(226, 169, 59, 230));

    const Placement& p = m_layout[i];
    char text[128];
    if (p.item == &m_flashlightModel)
        std::snprintf(text, sizeof(text), "[E] Pick up flashlight");
    else if (!p.item->hasMovingParts())
        std::snprintf(text, sizeof(text), "[E] %s", shortLabel(p.label));   // 애니메이션은 13·14주차
    else
        std::snprintf(text, sizeof(text), "[E] %s - %s", shortLabel(p.label), p.item->isPlaying() ? "stop" : "play");

    ImVec2 size = ImGui::CalcTextSize(text);
    ImVec2 pos(c.x - size.x * 0.5f, c.y + 18.0f);
    dl->AddText(ImVec2(pos.x + 1, pos.y + 1), IM_COL32(0, 0, 0, 200), text);   // 그림자
    dl->AddText(pos, IM_COL32(237, 229, 214, 240), text);
}

void Scene::drawGeometry(Shader& shader, bool bindMaterials)
{
    m_room.draw(shader, bindMaterials);

    // (B) 전시품·받침대·소품 그리기 (uModel, uNormalMatrix, uMaterial.* 는 Model::draw 가 설정)
    for (const Model* m : m_allModels) m->draw(shader, bindMaterials);
    // 바닥 손전등은 주우면(디버그 버튼으로 받아도) 안 그림
    if (m_flashlightOnFloor && !m_flashlight.isOwned()) m_flashlightModel.draw(shader, bindMaterials);
}

void Scene::updateLights(const Camera& camera, float dt)
{
    m_flashlight.update(camera);
    m_corridorBulb.update(dt);
}

void Scene::render(const Camera& camera, float aspect, const LightingSettings& lighting)
{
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

    drawGeometry(s, true);
}
