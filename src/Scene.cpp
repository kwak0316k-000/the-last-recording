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

std::string Scene::interact(const Camera& camera)
{
    // 1) 손전등 줍기: 아직 바닥에 있고 1.5m 안이면 → A의 Flashlight 에 넘김 (줍자마자 켜짐)
    if (m_flashlightOnFloor && !m_flashlight.isOwned()) {
        glm::vec3 p = m_flashlightModel.position();
        if (glm::length(glm::vec2(p.x - camera.position.x, p.z - camera.position.z)) < 1.5f) {
            m_flashlight.pickUp();
            m_flashlightOnFloor = false;
            std::cout << "[Scene] flashlight picked up\n";
            return "flashlight";
        }
    }

    // 2) 전시품: 카메라(발 위치)에서 가장 가까운 전시품을 찾고, 손 닿는 거리(2m) 안이면 재생/정지
    //    (지금 움직이는 부품이 있는 건 축음기뿐. 나머지는 13주차에 부품 분리·애니메이션 추가)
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
