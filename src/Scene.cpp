#include "Scene.h"
#include <iostream>

bool Scene::init()
{
    if (!m_basicShader.load("shaders/basic.vert", "shaders/basic.frag")) {
        std::cerr << "[Scene] failed to load basic shader\n";
        return false;
    }
    m_room.build();

    // TODO(B): 전시품 로딩 (턴테이블, 축음기, 괘종시계, 다이얼 전화기, 오르골, 카세트 플레이어)
    //          Mesh.h 의 Vertex 형식을 그대로 사용할 것

    return true;
}

void Scene::drawGeometry(Shader& shader, bool bindMaterials)
{
    m_room.draw(shader, bindMaterials);

    // TODO(B): 전시품 그리기
    //   - model 행렬은 "uModel", 법선 행렬은 "uNormalMatrix" (= transpose(inverse(mat3(model))))
    //   - 재질은 uMaterial.diffuseMap(텍스처 유닛 0), uMaterial.tint 사용
    //   - bindMaterials == false 일 땐 형상만 그리기 (그림자 depth 패스용)
}

void Scene::render(const Camera& camera, float aspect, const LightingSettings& lighting)
{
    Shader& s = m_basicShader;
    s.use();
    s.setMat4("uView", camera.view());
    s.setMat4("uProj", camera.projection(aspect));
    s.setVec3("uViewPos", camera.position);

    // 환경광: 꺼져 있으면 0
    glm::vec3 ambient = lighting.ambientOn ? lighting.ambientColor * lighting.ambientStrength : glm::vec3(0.0f);
    s.setVec3("uAmbient", ambient);

    // 임시 방향광
    s.setBool("uDirLight.enabled", lighting.dirLightOn);
    s.setVec3("uDirLight.direction", glm::normalize(lighting.dirLightDir));
    s.setVec3("uDirLight.color", lighting.dirLightColor * lighting.dirLightIntensity);

    drawGeometry(s, true);
}
