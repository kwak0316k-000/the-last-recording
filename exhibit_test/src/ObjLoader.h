// ObjLoader.h - 직접 만든 OBJ 로더 (외부 라이브러리 없음)
// v / vt / vn / f / usemtl / mtllib 만 읽는다.
// 결과는 CPU 쪽 데이터(MeshData)이고, GPU 업로드는 Mesh.cpp 에서 한다.
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::vec3 tangent;   // Normal mapping 용 (로더에서 계산)
};

struct MaterialInfo {
    std::string name;
    glm::vec3   kd{1.0f};        // 텍스처가 없을 때 쓸 기본색
    std::string diffuseMap;      // map_Kd (OBJ 기준 절대/상대 경로를 합친 최종 경로)
    std::string normalMap;       // norm 또는 map_Bump
};

struct SubMeshData {             // 재질 하나에 해당하는 인덱스 구간
    unsigned int start = 0;
    unsigned int count = 0;
    int material = -1;           // materials 배열 번호, 없으면 -1
};

struct MeshData {
    std::vector<Vertex>       vertices;
    std::vector<unsigned int> indices;
    std::vector<SubMeshData>  subMeshes;
    std::vector<MaterialInfo> materials;
    glm::vec3 bboxMin{0.0f}, bboxMax{0.0f};
};

// 성공하면 true. 실패 이유는 콘솔에 출력.
bool loadOBJ(const std::string& path, MeshData& out);
