#include "Scene.h"
#include <glm/gtc/matrix_transform.hpp>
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

    // ---------------- (B) 전시품 로딩 ----------------
    // 남은 전시품(턴테이블, 괘종시계, 다이얼 전화기, 오르골, 카세트)도 같은 방식으로 추가
    bool ok = true;
    ok &= m_gramophoneTable.load("assets/exhibits/round_table");
    ok &= m_gramophone.load("assets/exhibits/gramophone");
    if (!ok) std::cerr << "[Scene] some exhibits failed to load (check assets/exhibits)\n";

    // ---------------- (B) 배치 ----------------
    // 위쪽 벽(z = -EXHIBIT_D/2) 앞, 왼쪽부터 1 턴테이블 · 2 축음기 · 3 괘종시계
    //   x 위치는 전시실 가로를 4등분: 1/4, 2/4, 3/4 지점
    using namespace RoomDims;
    const float wallZ = -EXHIBIT_D * 0.5f;

    // 크기 조절: 원본 테이블은 지름 1.4m, 높이 1.0m로 큼 → 0.75배 (지름 약 1.05m, 높이 약 0.75m)
    //            축음기는 변환 때 높이 0.55m로 맞춤 → 1.2배 (약 0.66m, 실제 나팔 축음기 크기)
    const float tableScale = 0.75f;
    const float gramophoneScale = 1.2f;
    const float tableHalf = 0.7f * tableScale;    // 테이블 반지름 (원본 0.7m)
    const float tableTop = 1.005f * tableScale;   // 테이블 윗면 높이 (원본 실측 1.005m)
    const glm::vec3 slot2(EXHIBIT_W * 0.50f, 0.0f, wallZ + tableHalf + 0.4f); // 벽에서 0.4m 띄움

    m_gramophoneTable.transform = glm::scale(glm::translate(glm::mat4(1.0f), slot2), glm::vec3(tableScale));
    // 축음기 나팔은 모델 기준 +Z(방 안쪽)를 보고 있어서 회전 없이 테이블 위에 올림
    m_gramophone.transform = glm::scale(glm::translate(glm::mat4(1.0f), slot2 + glm::vec3(0.0f, tableTop, 0.0f)),
                                        glm::vec3(gramophoneScale));

    m_exhibits = { &m_gramophone };
    m_allModels = { &m_gramophoneTable, &m_gramophone };

    // ---------------- (B) 걷기 영역: 받침대 자리는 못 지나가게 ----------------
    m_walkArea = m_room.walkArea();
    m_walkArea.addBlocker(m_gramophoneTable.footprint(PLAYER_RADIUS));

    return true;
}

void Scene::update(float dt)
{
    for (Model* m : m_exhibits) m->update(dt);
}

std::string Scene::interact(const Camera& camera)
{
    // 카메라(발 위치)에서 가장 가까운 전시품을 찾고, 손 닿는 거리(2m) 안이면 재생/정지
    const float reach = 2.0f;
    Model* best = nullptr;
    float bestDist = reach;
    for (Model* m : m_exhibits) {
        glm::vec2 d(m->position().x - camera.position.x, m->position().z - camera.position.z);
        float dist = glm::length(d);
        if (dist < bestDist) { bestDist = dist; best = m; }
    }
    if (!best) return {};
    best->togglePlay();
    std::cout << "[Scene] " << best->name() << (best->isPlaying() ? " : play\n" : " : stop\n");
    return best->name();
}

void Scene::drawGeometry(Shader& shader, bool bindMaterials)
{
    m_room.draw(shader, bindMaterials);

    // (B) 전시품·받침대 그리기 (uModel, uNormalMatrix, uMaterial.* 는 Model::draw 가 설정)
    for (const Model* m : m_allModels) m->draw(shader, bindMaterials);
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
