// Mesh.h - MeshData를 GPU(VAO/VBO/EBO)에 올리고 그리는 클래스
#pragma once
#include <glad/glad.h>
#include <string>
#include <vector>
#include "ObjLoader.h"

class Shader;

struct SubMesh {
    unsigned int start = 0, count = 0;
    GLuint diffuseTex = 0;       // 0이면 텍스처 없음 -> kd 색 사용
    GLuint normalTex  = 0;       // Normal mapping 단계에서 사용
    glm::vec3 kd{1.0f};
};

class Mesh {
public:
    bool load(const std::string& objPath);           // OBJ 읽기 + GPU 업로드
    void upload(const MeshData& data);               // 코드로 만든 데이터도 올릴 수 있게
    void draw(Shader& shader) const;
    void destroy();

    glm::vec3 bboxMin{0.0f}, bboxMax{0.0f};

private:
    GLuint vao = 0, vbo = 0, ebo = 0;
    std::vector<SubMesh> subs;
};

// 같은 텍스처를 여러 부품이 쓰면 한 번만 읽도록 캐시
GLuint loadTextureCached(const std::string& path);
