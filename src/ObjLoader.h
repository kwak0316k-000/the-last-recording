#pragma once
// OBJ 로더 (B)
// - v / vt / vn / f / usemtl / mtllib 만 읽는 직접 작성한 로더 (외부 라이브러리 없음)
// - 결과는 CPU 데이터(ObjData). 정점 형식은 Mesh.h 의 Vertex 를 그대로 쓴다.
// - 재질(usemtl)마다 인덱스를 따로 모아 SubMesh 로 나눈다 → 재질별로 Mesh 하나씩 만들면 됨
// - tangent 는 UV 로부터 계산해서 채운다 (Normal mapping 용)
#include "Mesh.h"
#include <string>
#include <vector>

struct ObjMaterial {
    std::string name;
    glm::vec3   kd{ 1.0f };    // 텍스처가 없을 때 쓸 기본색
    std::string diffuseMap;    // map_Kd  (OBJ 파일 기준 경로를 붙인 최종 경로, 없으면 빈 문자열)
    std::string normalMap;     // norm / map_Bump
    std::string roughnessMap;  // map_Pr  (G 채널 = 거칠기. glTF metallicRoughness / Poly Haven ARM)
    float alphaCutoff = 0.0f;  // alpha_cutoff (14주차): >0 이면 map_Kd 알파가 이보다 작은 곳은 안 그림 (거미줄)
    glm::vec3   ke{ 0.0f };    // Ke (14주차): 스스로 빛나 보이는 색 (랜턴 전구). 0 = 없음
};

struct ObjSubMesh {
    std::vector<unsigned int> indices; // 이 재질에 속한 삼각형들
    int material = -1;                 // ObjData::materials 번호, 없으면 -1
};

struct ObjData {
    std::vector<Vertex>      vertices;
    std::vector<ObjSubMesh>  subMeshes;
    std::vector<ObjMaterial> materials;
    glm::vec3 bboxMin{ 0.0f }, bboxMax{ 0.0f };
};

// 성공하면 true. 실패 이유는 콘솔에 출력.
bool loadOBJ(const std::string& path, ObjData& out);
