#pragma once
// Mesh 클래스 (A)
//
// ★ 정점 형식은 프로젝트 전체에서 이 Vertex 하나로 고정한다. ★
//   B의 모델 로더(Assimp)도 이 형식으로 채워서 Mesh를 만들어 주세요.
//   (Assimp: aiProcess_Triangulate | aiProcess_CalcTangentSpace 사용 시
//    mVertices / mNormals / mTextureCoords[0] / mTangents 를 그대로 옮기면 됨)
//
//   layout(location = 0) position  (vec3)
//   layout(location = 1) normal    (vec3)
//   layout(location = 2) uv        (vec2)
//   layout(location = 3) tangent   (vec3)  : normal mapping(B, 13주차)용. UV의 u 증가 방향.
//                                            bitangent = cross(normal, tangent) 로 복원한다.
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::vec3 tangent;
};

class Mesh {
public:
    Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
    ~Mesh();

    // GPU 버퍼를 소유하므로 복사 금지, 이동만 허용
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    void draw() const;

private:
    void release();

    GLuint m_vao = 0, m_vbo = 0, m_ebo = 0;
    GLsizei m_indexCount = 0;
};
