// SceneLayout.cpp (B): 전시품·받침대·소품 배치표, 저장/불러오기, 배치 편집 창(ImGui)
//
// 배치표 한 줄 = 같이 움직이는 묶음 (전시품 + 받침대, 또는 소품 하나)
//   x, z     : 바닥 위 위치 (미터). 전시실은 x 0 ~ 14, z -5.5(위쪽 벽) ~ +5.5(아래쪽 벽)
//   회전(도) : 0 = 정면이 +Z(아래쪽 벽 방향), 90 = +X(오른쪽 벽 방향), 180 = -Z, -90 = -X
//   크기     : 전시품 크기, 받침대 크기 (받침대가 커지면 윗면 높이도 같이 올라가고 전시품이 그 위에 놓임)
// 높이(y)는 받침대 윗면에 맞춰 자동 계산
//
// assets/layout.txt 형식 (편집 창의 Save 버튼이 만들어 줌)
//   # 주석
//   이름  x  z  회전  전시품크기  받침대크기
#include "Scene.h"
#include "Resource.h"
#include "../imgui/imgui.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
const char* kLayoutPath = "assets/layout.txt";
const char* kPropCatalogPath = "assets/props/catalog.txt";   // (14주차) 소품 종류 목록
const char* kPropsPath = "assets/props_layout.txt";           // (14주차) 놓인 소품 저장

// 전시실 / 복도 안에서만 움직이도록 범위 (벽에서 약간 띄움)
struct Bounds { float x0, x1, z0, z1; };
Bounds exhibitBounds()
{
    using namespace RoomDims;
    return { 0.2f, EXHIBIT_W - 0.2f, -EXHIBIT_D * 0.5f + 0.2f, EXHIBIT_D * 0.5f - 0.2f };
}
Bounds corridorBounds()
{
    using namespace RoomDims;
    return { -WALL_T - CORRIDOR_L + 0.2f, -WALL_T - 0.2f, -CORRIDOR_W * 0.5f + 0.15f, CORRIDOR_W * 0.5f - 0.15f };
}
} // namespace

void Scene::setupDefaultLayout()
{
    using namespace RoomDims;
    const float wallUp = -EXHIBIT_D * 0.5f, wallDown = EXHIBIT_D * 0.5f, wallRight = EXHIBIT_W;
    const float gap = 0.4f;                     // 받침대와 벽 사이

    // 받침대 실측값 (크기 1배 기준)
    const float roundHalf = 0.7f, roundTop = 1.005f;   // 둥근 테이블 (지름 1.4m, 높이 1.0m)
    const float sideHalf = 0.192f, sideTop = 0.761f;   // 키 큰 사이드 테이블 (지름 0.38m, 높이 0.76m)
    const float woodHalf = 0.15f, woodTop = 0.418f;    // 작은 나무 테이블 (0.3m, 높이 0.42m)
    const float roundScale = 0.75f, woodScale = 1.6f;

    const glm::vec3 bulb = m_room.corridorBulbPosition();

    // key, label, item, stand, standTop, yawOffset, inCorridor, x, z, yaw, itemScale, standScale
    auto add = [this](const char* key, const char* label, Model* item, Model* stand, float standTop,
                      float yawOffset, bool inCorridor, float x, float z, float yaw, float itemScale, float standScale) {
        m_layout.push_back({ key, label, item, stand, standTop, yawOffset, inCorridor,
                             x, z, yaw, itemScale, standScale,
                             x, z, yaw, itemScale, standScale });
    };
    m_layout.clear();
    // 위쪽 벽: 1 턴테이블 · 2 축음기 · 3 괘종시계 (방 안쪽 +Z를 봄 = 회전 0)
    add("turntable",  "1 Turntable",   &m_turntable,  &m_turntableTable,  roundTop, 0.0f, false,
        EXHIBIT_W * 0.25f, wallUp + roundHalf * roundScale + gap, 0.0f, 1.0f, roundScale);
    add("gramophone", "2 Gramophone",  &m_gramophone, &m_gramophoneTable, roundTop, 0.0f, false,
        EXHIBIT_W * 0.50f, wallUp + roundHalf * roundScale + gap, 0.0f, 1.2f, roundScale);
    add("clock",      "3 Clock",       &m_clock,      nullptr,            0.0f,   -90.0f, false, // 모델 정면이 +X
        EXHIBIT_W * 0.75f, wallUp + 0.189f + 0.05f, 0.0f, 1.0f, 1.0f);
    // 오른쪽 벽: 4 전화기 (방 안쪽 -X를 봄 = 회전 -90)
    add("phone",      "4 Phone",       &m_phone,      &m_phoneStand,      sideTop, 0.0f, false,
        wallRight - sideHalf - gap, 0.0f, -90.0f, 1.0f, 1.0f);
    // 아래쪽 벽: 5 오르골 · 6 카세트 (방 안쪽 -Z를 봄 = 회전 180)
    add("musicbox",   "5 Music box",   &m_musicbox,   &m_musicboxStand,   sideTop, 0.0f, false,
        EXHIBIT_W * 0.75f, wallDown - sideHalf - gap, 180.0f, 1.0f, 1.0f);
    add("cassette",   "6 Cassette",    &m_cassette,   &m_cassetteStand,   woodTop, 0.0f, false,
        EXHIBIT_W * 0.50f, wallDown - woodHalf * woodScale - gap, 180.0f, 1.0f, woodScale);
    // 소품: 찬장 (왼쪽 벽, 문 위쪽 칸, +X를 봄) / 복도 바닥 손전등 (전구 아래)
    // 찬장: 문 위쪽 가장자리(z = -DOOR_W/2)에서 0.2m 띄운 곳부터 위쪽으로 (찬장 가로 2.02m의 절반 = 1.01m)
    //       방 크기가 바뀌어도 문 옆에 붙어 있게 문 폭 기준으로 계산
    add("cabinet",    "Cabinet (prop)",          &m_cabinet,         nullptr, 0.0f, 0.0f, false,
        0.335f + 0.05f, -DOOR_W * 0.5f - 0.2f - 1.01f, 90.0f, 1.0f, 1.0f);
    add("flashlight", "Flashlight (corridor)",   &m_flashlightModel, nullptr, 0.0f, 0.0f, true,
        bulb.x, 0.35f, 30.0f, 1.0f, 1.0f);
}

void Scene::applyLayout()
{
    using namespace RoomDims;
    for (Placement& p : m_layout) {
        Bounds b = p.inCorridor ? corridorBounds() : exhibitBounds();
        p.x = glm::clamp(p.x, b.x0, b.x1);
        p.z = glm::clamp(p.z, b.z0, b.z1);
        p.itemScale = glm::clamp(p.itemScale, 0.2f, 3.0f);
        p.standScale = glm::clamp(p.standScale, 0.2f, 3.0f);

        float y = 0.0f;
        if (p.stand) {
            glm::mat4 s = glm::translate(glm::mat4(1.0f), glm::vec3(p.x, 0.0f, p.z));
            s = glm::rotate(s, glm::radians(p.yawDeg), glm::vec3(0, 1, 0));
            p.stand->transform = glm::scale(s, glm::vec3(p.standScale));
            y = p.standTop * p.standScale;                  // 받침대 윗면 위에 올림
        }
        glm::mat4 t = glm::translate(glm::mat4(1.0f), glm::vec3(p.x, y, p.z));
        t = glm::rotate(t, glm::radians(p.yawDeg + p.yawOffset), glm::vec3(0, 1, 0));
        p.item->transform = glm::scale(t, glm::vec3(p.itemScale));
    }

    // 걷기 영역: 방 + 받침대·시계·찬장 자리 막기 (바닥 손전등은 밟고 지나갈 수 있게 제외)
    m_walkArea = m_room.walkArea();
    for (const Placement& p : m_layout) {
        if (p.inCorridor) continue;
        const Model* base = p.stand ? p.stand : p.item;
        m_walkArea.addBlocker(base->footprint(PLAYER_RADIUS));
    }
    // (14주차) 주변 소품: "막기" 를 켠 것만 (바닥에 흩어진 책 같은 건 밟고 지나가게)
    for (const PropInst& q : m_props) {
        if (!q.collide || q.type < 0 || q.type >= int(m_propTypes.size())) continue;
        Model& m = *m_propTypes[q.type].model;
        m.transform = propMatrix(q);
        m_walkArea.addBlocker(m.footprint(PLAYER_RADIUS));
    }
}

bool Scene::loadLayout()
{
    std::ifstream f(resolvePath(kLayoutPath));
    if (!f) return false;   // 파일 없으면 기본 배치 그대로
    std::string line;
    int count = 0;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string key;
        float x, z, yaw, itemScale, standScale;
        if (!(ss >> key >> x >> z >> yaw >> itemScale >> standScale)) continue;
        for (Placement& p : m_layout)
            if (key == p.key) { p.x = x; p.z = z; p.yawDeg = yaw; p.itemScale = itemScale; p.standScale = standScale; ++count; }
    }
    std::cout << "[Layout] loaded " << count << " entries from " << kLayoutPath << "\n";
    return count > 0;
}

// 저장할 경로: 파일이 이미 있으면 그 자리, 없으면 assets 폴더가 있는 자리 (작업 디렉터리 기준 후보 중)
static std::string writablePath(const char* relative)
{
    std::string path = resolvePath(relative);
    std::ifstream exists(path);
    if (!exists) {
        const std::string probe = "assets/exhibits/gramophone/parts.txt";
        std::string found = resolvePath(probe);
        path = found.substr(0, found.size() - probe.size()) + relative;
    }
    return path;
}

bool Scene::saveLayout()
{
    // 이미 있는 layout.txt 자리, 없으면 assets 폴더가 있는 자리(작업 디렉터리 기준 후보)에 저장
    std::string path = resolvePath(kLayoutPath);
    {
        std::ifstream exists(path);
        if (!exists) {
            const std::string probe = "assets/exhibits/gramophone/parts.txt";
            std::string found = resolvePath(probe);
            path = found.substr(0, found.size() - probe.size()) + kLayoutPath;
        }
    }
    std::ofstream f(path);
    if (!f) { std::cerr << "[Layout] cannot write " << path << "\n"; return false; }
    f << "# The Last Recording - exhibit layout (saved from the Layout (B) window)\n";
    f << "# name  x  z  rotation(deg)  itemScale  standScale\n";
    char buf[160];
    for (const Placement& p : m_layout) {
        std::snprintf(buf, sizeof(buf), "%-11s %8.3f %8.3f %7.1f %6.3f %6.3f\n",
                      p.key, p.x, p.z, p.yawDeg, p.itemScale, p.standScale);
        f << buf;
    }
    std::cout << "[Layout] saved " << path << "\n";
    return true;
}

void Scene::drawLayoutWindow(Camera& camera)
{
    if (m_layout.empty()) return;
    ImGui::SetNextWindowPos(ImVec2(10, 470), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(340, 0), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Layout (B)")) { ImGui::End(); return; }

    ImGui::TextDisabled("ESC or Tab: free the cursor, then edit here");

    // 고를 대상
    m_layoutSelected = std::min(m_layoutSelected, int(m_layout.size()) - 1);
    if (ImGui::BeginCombo("Object", m_layout[m_layoutSelected].label)) {
        for (int i = 0; i < int(m_layout.size()); ++i)
            if (ImGui::Selectable(m_layout[i].label, i == m_layoutSelected)) m_layoutSelected = i;
        ImGui::EndCombo();
    }
    Placement& p = m_layout[m_layoutSelected];
    Bounds b = p.inCorridor ? corridorBounds() : exhibitBounds();

    bool changed = false;
    changed |= ImGui::DragFloat("x (m)", &p.x, 0.01f, b.x0, b.x1, "%.2f");
    changed |= ImGui::DragFloat("z (m)", &p.z, 0.01f, b.z0, b.z1, "%.2f");
    changed |= ImGui::SliderFloat("rotation", &p.yawDeg, -180.0f, 180.0f, "%.0f deg");
    // 회전 빠른 버튼: 각 벽에서 방 안쪽을 보게
    if (ImGui::Button("0"))   { p.yawDeg = 0.0f;   changed = true; } ImGui::SameLine();
    if (ImGui::Button("90"))  { p.yawDeg = 90.0f;  changed = true; } ImGui::SameLine();
    if (ImGui::Button("180")) { p.yawDeg = 180.0f; changed = true; } ImGui::SameLine();
    if (ImGui::Button("-90")) { p.yawDeg = -90.0f; changed = true; }
    changed |= ImGui::DragFloat(p.stand ? "item scale" : "scale", &p.itemScale, 0.005f, 0.2f, 3.0f, "%.2f");
    if (p.stand)
        changed |= ImGui::DragFloat("stand scale", &p.standScale, 0.005f, 0.2f, 3.0f, "%.2f");
    if (ImGui::Button("Reset this")) {
        p.x = p.dx; p.z = p.dz; p.yawDeg = p.dYaw; p.itemScale = p.dItem; p.standScale = p.dStand;
        changed = true;
    }

    ImGui::Separator();
    if (ImGui::Button("Save layout")) {
        bool ok = saveLayout();
        ok = saveProps() && ok;   // (14주차) 주변 소품도 같이 저장 (assets/props_layout.txt)
        m_layoutStatus = ok ? "Saved (layout.txt + props_layout.txt)" : "Save failed (see console)";
    }
    ImGui::SameLine();
    if (ImGui::Button("Reload")) {
        bool ok = loadLayout();
        ok = loadProps() || ok;
        m_layoutStatus = ok ? "Reloaded from file" : "No layout file yet";
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset all")) {
        for (Placement& q : m_layout) {
            q.x = q.dx; q.z = q.dz; q.yawDeg = q.dYaw; q.itemScale = q.dItem; q.standScale = q.dStand;
        }
        m_layoutStatus = "Reset to defaults (not saved yet)";
        changed = true;
    }
    if (!m_layoutStatus.empty()) ImGui::TextUnformatted(m_layoutStatus.c_str());
    ImGui::Separator();
    ImGui::Checkbox("Lean in when playing (phone, music box, cassette)", &leanEnabled);

    // (14주차) 주변 소품: 추가·복제·삭제·위치·높이·회전·크기·막기
    ImGui::Separator();
    changed |= drawPropsEditor(camera);

    if (changed) {
        applyLayout();
        // 옮긴 물건이 플레이어 자리를 덮었으면 가까운 빈 곳으로 밀어냄 (안 그러면 그 자리에 갇힘)
        if (!m_walkArea.canStand(camera.position.x, camera.position.z)) {
            for (float r = 0.1f; r <= 3.0f; r += 0.1f) {
                bool moved = false;
                for (int k = 0; k < 16 && !moved; ++k) {
                    float a = k * 6.2831853f / 16.0f;
                    float nx = camera.position.x + r * std::cos(a), nz = camera.position.z + r * std::sin(a);
                    if (m_walkArea.canStand(nx, nz)) { camera.position.x = nx; camera.position.z = nz; moved = true; }
                }
                if (moved) break;
            }
        }
    }
    ImGui::End();
}

// ================= (B, 14주차 추가 작업) 주변 소품 =================
//
// assets/props/catalog.txt (소품 종류 목록, 직접 편집)
//   # 이름  폴더  막기(1/0)  편집 창 표시 이름
//   crate   assets/props/wooden_crate   1   Wooden crate
// assets/props_layout.txt (놓인 소품, 편집 창의 Save layout 이 만들어 줌)
//   # 이름  x  y(높이)  z  회전  크기  막기
void Scene::loadPropCatalog()
{
    m_propTypes.clear();
    std::ifstream f(resolvePath(kPropCatalogPath));
    if (!f) { std::cout << "[Props] no " << kPropCatalogPath << " (no extra props)\n"; return; }
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        PropType t;
        std::string dir;
        int collide = 1;
        if (!(ss >> t.key >> dir >> collide)) continue;
        std::getline(ss >> std::ws, t.label);
        if (t.label.empty()) t.label = t.key;
        t.collideDefault = collide != 0;
        t.model = std::make_unique<Model>();
        if (!t.model->load(dir)) { std::cerr << "[Props] failed to load " << dir << "\n"; continue; }
        m_propTypes.push_back(std::move(t));
    }
    std::cout << "[Props] " << m_propTypes.size() << " prop types\n";
}

bool Scene::loadProps()
{
    std::ifstream f(resolvePath(kPropsPath));
    if (!f) return false;
    m_props.clear();
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string key;
        PropInst q;
        int collide = 1;
        if (!(ss >> key >> q.x >> q.y >> q.z >> q.yawDeg >> q.scale >> collide)) continue;
        q.type = -1;
        for (int i = 0; i < int(m_propTypes.size()); ++i)
            if (m_propTypes[i].key == key) q.type = i;
        if (q.type < 0) { std::cerr << "[Props] unknown prop type in props_layout.txt: " << key << "\n"; continue; }
        q.collide = collide != 0;
        m_props.push_back(q);
    }
    m_propSel = m_props.empty() ? -1 : 0;
    std::cout << "[Props] loaded " << m_props.size() << " props from " << kPropsPath << "\n";
    return true;
}

bool Scene::saveProps()
{
    std::string path = writablePath(kPropsPath);
    std::ofstream f(path);
    if (!f) { std::cerr << "[Props] cannot write " << path << "\n"; return false; }
    f << "# The Last Recording - extra props (saved from the Layout (B) window)\n";
    f << "# type  x  y(height)  z  rotation(deg)  scale  blocks(1/0)\n";
    char buf[192];
    for (const PropInst& q : m_props) {
        std::snprintf(buf, sizeof(buf), "%-14s %8.3f %7.3f %8.3f %7.1f %6.3f %d\n",
                      m_propTypes[q.type].key.c_str(), q.x, q.y, q.z, q.yawDeg, q.scale, q.collide ? 1 : 0);
        f << buf;
    }
    std::cout << "[Props] saved " << path << "\n";
    return true;
}

glm::mat4 Scene::propMatrix(const PropInst& p) const
{
    glm::mat4 t = glm::translate(glm::mat4(1.0f), glm::vec3(p.x, p.y, p.z));
    t = glm::rotate(t, glm::radians(p.yawDeg), glm::vec3(0, 1, 0));
    return glm::scale(t, glm::vec3(p.scale));
}

void Scene::propBounds(const PropInst& p, glm::vec3& mn, glm::vec3& mx) const
{
    Model& m = *m_propTypes[p.type].model;
    m.transform = propMatrix(p);
    m.worldBounds(mn, mx);
}

float Scene::surfaceBelow(int index) const
{
    // 이 소품의 바닥 사각형과 겹치는 물건(다른 소품, 받침대, 전시품, 찬장) 중 윗면이 가장 높은 것
    // 단, 이 소품의 지금 바닥보다 많이 높은 것(위에 올라탄 것)은 제외
    const PropInst& me = m_props[index];
    glm::vec3 a0, a1;
    propBounds(me, a0, a1);
    float myBottom = a0.y;
    auto overlaps = [&](const glm::vec3& b0, const glm::vec3& b1) {
        return a0.x < b1.x && a1.x > b0.x && a0.z < b1.z && a1.z > b0.z;
    };
    float best = 0.0f;
    for (int i = 0; i < int(m_props.size()); ++i) {
        if (i == index) continue;
        glm::vec3 b0, b1;
        propBounds(m_props[i], b0, b1);
        if (overlaps(b0, b1) && b1.y <= myBottom + 0.05f + (a1.y - a0.y)) best = std::max(best, b1.y);
    }
    for (const Placement& pl : m_layout) {
        if (pl.inCorridor) continue;
        const Model* ms[2] = { pl.stand, pl.item };
        for (const Model* m : ms) {
            if (!m) continue;
            glm::vec3 b0, b1;
            m->worldBounds(b0, b1);
            if (overlaps(b0, b1)) best = std::max(best, b1.y);
        }
    }
    return best;
}

bool Scene::drawPropsEditor(Camera& camera)
{
    using namespace RoomDims;
    if (!ImGui::CollapsingHeader("Extra props")) return false;
    if (m_propTypes.empty()) {
        ImGui::TextDisabled("No prop types (assets/props/catalog.txt)");
        return false;
    }
    bool changed = false;

    // 1) 종류 고르고 추가 (플레이어 앞 1.2m 바닥에)
    m_propTypeSel = std::min(m_propTypeSel, int(m_propTypes.size()) - 1);
    if (ImGui::BeginCombo("Prop type", m_propTypes[m_propTypeSel].label.c_str())) {
        for (int i = 0; i < int(m_propTypes.size()); ++i)
            if (ImGui::Selectable(m_propTypes[i].label.c_str(), i == m_propTypeSel)) m_propTypeSel = i;
        ImGui::EndCombo();
    }
    if (ImGui::Button("Add in front of me")) {
        PropInst q;
        q.type = m_propTypeSel;
        glm::vec3 f = camera.front();
        glm::vec2 dir = glm::length(glm::vec2(f.x, f.z)) > 1e-3f ? glm::normalize(glm::vec2(f.x, f.z)) : glm::vec2(1, 0);
        q.x = camera.position.x + dir.x * 1.2f;
        q.z = camera.position.z + dir.y * 1.2f;
        q.yawDeg = 0.0f;
        q.collide = m_propTypes[q.type].collideDefault;
        m_props.push_back(q);
        m_propSel = int(m_props.size()) - 1;
        changed = true;
    }

    // 2) 놓인 소품 목록
    ImGui::Text("Placed: %d", int(m_props.size()));
    if (ImGui::BeginListBox("##props", ImVec2(-1.0f, ImGui::GetTextLineHeightWithSpacing() * 5.5f))) {
        for (int i = 0; i < int(m_props.size()); ++i) {
            char name[96];
            std::snprintf(name, sizeof(name), "%2d  %s##p%d", i + 1, m_propTypes[m_props[i].type].label.c_str(), i);
            if (ImGui::Selectable(name, i == m_propSel)) m_propSel = i;
        }
        ImGui::EndListBox();
    }
    if (m_propSel < 0 || m_propSel >= int(m_props.size())) return changed;

    // 3) 고른 소품 편집
    if (ImGui::Button("Duplicate")) {
        PropInst q = m_props[m_propSel];
        q.x += 0.3f;   // 겹치지 않게 옆으로
        m_props.push_back(q);
        m_propSel = int(m_props.size()) - 1;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete")) {
        m_props.erase(m_props.begin() + m_propSel);
        m_propSel = std::min(m_propSel, int(m_props.size()) - 1);
        return true;
    }
    PropInst& q = m_props[m_propSel];
    // 전시실 / 복도 중 지금 있는 곳 안에서 움직임
    Bounds b = (q.x < -WALL_T) ? corridorBounds() : exhibitBounds();
    b.x0 = corridorBounds().x0;   // 문을 지나 복도로도 옮길 수 있게 x 는 전체
    changed |= ImGui::DragFloat("x (m)##prop", &q.x, 0.01f, b.x0, b.x1, "%.2f");
    changed |= ImGui::DragFloat("z (m)##prop", &q.z, 0.01f, b.z0, b.z1, "%.2f");
    changed |= ImGui::DragFloat("height (m)", &q.y, 0.005f, 0.0f, RoomDims::EXHIBIT_H, "%.3f");   // 천장까지 (거미줄)
    if (ImGui::Button("Put on what's below")) {   // 아래에 있는 상자·테이블 윗면에 올리기 (없으면 바닥)
        q.y = surfaceBelow(m_propSel);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Floor")) { q.y = 0.0f; changed = true; }
    changed |= ImGui::SliderFloat("rotation##prop", &q.yawDeg, -180.0f, 180.0f, "%.0f deg");
    if (ImGui::Button("0##pr"))   { q.yawDeg = 0.0f;   changed = true; } ImGui::SameLine();
    if (ImGui::Button("90##pr"))  { q.yawDeg = 90.0f;  changed = true; } ImGui::SameLine();
    if (ImGui::Button("180##pr")) { q.yawDeg = 180.0f; changed = true; } ImGui::SameLine();
    if (ImGui::Button("-90##pr")) { q.yawDeg = -90.0f; changed = true; }
    changed |= ImGui::DragFloat("scale##prop", &q.scale, 0.005f, 0.1f, 5.0f, "%.2f");
    changed |= ImGui::Checkbox("Blocks the player", &q.collide);
    q.x = glm::clamp(q.x, b.x0, b.x1);
    q.z = glm::clamp(q.z, b.z0, b.z1);
    q.scale = glm::clamp(q.scale, 0.1f, 5.0f);
    return changed;
}
