#pragma once
// Model (B): 전시품·소품 하나 = 부품들(몸체 + 움직이는 부품) + 재생 상태
//
// assets/exhibits/<이름>/parts.txt 를 읽는다. 한 줄 형식:
//   부품이름  파일.obj  pivotX pivotY pivotZ  axisX axisY axisZ  속도(도/초)
// - 각 OBJ는 회전 중심(pivot)이 원점에 오도록 저장되어 있다 (tools/gltf2obj.py로 변환).
// - 부품의 모델 행렬 = transform * translate(pivot) * rotate(angle, axis)
// - axis 가 (0,0,0) 이면 움직이지 않는 부품 (테이블 같은 소품은 body 하나뿐)
#include "Camera.h"   // Box2D
#include "Mesh.h"
#include "Texture.h"

#include <glm/glm.hpp>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Shader;

class Model {
public:
    glm::mat4 transform{ 1.0f };  // 방 안에서의 위치/회전/크기
    bool doubleSided = true;      // 원본 glTF 재질이 양면(doubleSided) → 그릴 때 back-face culling 끔

    bool load(const std::string& dir);            // 예: "assets/exhibits/gramophone"
    void update(float dt);                        // 재생 중이면 부품 회전
    // bindMaterials=false 이면 형상만 그림 (shadow depth 패스용, Room::draw 와 같은 규칙)
    void draw(Shader& shader, bool bindMaterials) const;

    void setPlaying(bool p) { m_playing = p; }
    void togglePlay() { m_playing = !m_playing; }
    bool isPlaying() const { return m_playing; }
    bool hasMovingParts() const;

    const std::string& name() const { return m_name; }
    glm::vec3 position() const { return glm::vec3(transform[3]); }
    // 모델 기준 경계 상자 (모든 부품, 회전 전)
    glm::vec3 localMin() const { return m_min; }
    glm::vec3 localMax() const { return m_max; }
    // 바닥(XZ)에서 차지하는 영역 + pad 만큼 넓힌 사각형 → 걷기 영역에서 막을 때 사용
    Box2D footprint(float pad) const;
    // 월드 좌표 경계 상자 (경계 상자 8개 모서리를 transform 으로 옮겨서 감싼 상자) → 조준(광선) 검사용
    void worldBounds(glm::vec3& outMin, glm::vec3& outMax) const;

private:
    struct SubMesh {
        std::unique_ptr<Mesh> mesh;
        std::shared_ptr<Texture> diffuse;     // 텍스처 유닛 0: uMaterial.diffuseMap
        std::shared_ptr<Texture> roughness;   // 텍스처 유닛 1: uMaterial.roughnessMap (G = 거칠기)
        std::shared_ptr<Texture> normal;      // 텍스처 유닛 2: uMaterial.normalMap (13주차 Normal mapping)
        glm::vec3 tint{ 1.0f };
    };
    struct Part {
        std::string name;
        std::vector<SubMesh> subs;
        glm::vec3 pivot{ 0.0f };
        glm::vec3 axis{ 0.0f };
        float speed = 0.0f;   // 도/초
        float angle = 0.0f;   // 현재 각도(도)
    };

    std::shared_ptr<Texture> texture(const std::string& path, const glm::vec3& fallback);

    std::string m_name;
    std::vector<Part> m_parts;
    std::map<std::string, std::shared_ptr<Texture>> m_textures; // 같은 텍스처는 한 번만 읽기
    glm::vec3 m_min{ 0.0f }, m_max{ 0.0f };
    bool m_playing = false;
    float m_speedFactor = 0.0f; // 0~1, 재생/정지 때 부드럽게 가속·감속
};
