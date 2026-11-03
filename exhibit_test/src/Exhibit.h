// Exhibit.h - 전시품 하나 = 부품들(몸체 + 움직이는 부품) + 재생 상태
//
// assets/exhibits/<이름>/parts.txt 를 읽는다. 한 줄 형식:
//   부품이름 파일.obj  pivotX pivotY pivotZ  axisX axisY axisZ  속도(도/초)
// - 각 OBJ는 회전 중심(pivot)이 원점에 오도록 저장되어 있다.
// - 그래서 부품의 모델 행렬 = 전시품 위치 * translate(pivot) * rotate(angle, axis) 만 하면 된다.
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "Mesh.h"

class Shader;

struct Part {
    std::string name;
    Mesh      mesh;
    glm::vec3 pivot{0.0f};
    glm::vec3 axis{0.0f};        // (0,0,0) 이면 움직이지 않는 부품
    float     speed = 0.0f;      // 도/초
    float     angle = 0.0f;      // 현재 회전 각도(도)
};

class Exhibit {
public:
    std::string name;
    glm::mat4   transform{1.0f}; // 방 안에서의 위치/회전 (나중에 배치할 때 사용)
    bool        playing = false;

    bool load(const std::string& dir);   // 예: "assets/exhibits/gramophone"
    void togglePlay() { playing = !playing; }
    void update(float dt);
    void draw(Shader& shader) const;
    void destroy();

private:
    std::vector<Part> parts;
    float speedFactor = 0.0f;            // 0~1, 재생/정지 때 부드럽게 가속·감속
};
