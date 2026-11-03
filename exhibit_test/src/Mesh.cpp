// Mesh.cpp
#include "Mesh.h"
#include "Shader.h"

#include <cstddef>
#include <iostream>
#include <map>

// 프로젝트에 이미 STB_IMAGE_IMPLEMENTATION 을 정의한 .cpp 가 있으면 아래 줄을 지우세요 (한 곳에만 있어야 함)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

GLuint loadTextureCached(const std::string& path) {
    static std::map<std::string, GLuint> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return it->second;

    stbi_set_flip_vertically_on_load(true);          // OBJ의 vt는 아래가 0
    int w, h, c;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &c, 0);
    if (!px) { std::cerr << "[TEX] load failed: " << path << "\n"; cache[path] = 0; return 0; }

    GLenum fmt = c == 4 ? GL_RGBA : (c == 3 ? GL_RGB : GL_RED);
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(px);

    std::cout << "[TEX] " << path << " (" << w << "x" << h << ")\n";
    cache[path] = tex;
    return tex;
}

bool Mesh::load(const std::string& objPath) {
    MeshData data;
    if (!loadOBJ(objPath, data)) return false;
    upload(data);
    return true;
}

void Mesh::upload(const MeshData& d) {
    bboxMin = d.bboxMin; bboxMax = d.bboxMax;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, d.vertices.size() * sizeof(Vertex), d.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, d.indices.size() * sizeof(unsigned int), d.indices.data(), GL_STATIC_DRAW);

    // location 0: 위치, 1: 법선, 2: UV, 3: 탄젠트
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
    glBindVertexArray(0);

    subs.clear();
    for (const auto& sm : d.subMeshes) {
        SubMesh s;
        s.start = sm.start; s.count = sm.count;
        if (sm.material >= 0) {
            const MaterialInfo& m = d.materials[sm.material];
            s.kd = m.kd;
            if (!m.diffuseMap.empty()) s.diffuseTex = loadTextureCached(m.diffuseMap);
            if (!m.normalMap.empty())  s.normalTex  = loadTextureCached(m.normalMap);
        }
        subs.push_back(s);
    }
}

void Mesh::draw(Shader& shader) const {
    glBindVertexArray(vao);
    for (const auto& s : subs) {
        shader.setInt("uHasTexture", s.diffuseTex ? 1 : 0);
        shader.setVec3("uBaseColor", s.kd);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s.diffuseTex);
        glDrawElements(GL_TRIANGLES, s.count, GL_UNSIGNED_INT, (void*)(size_t(s.start) * sizeof(unsigned int)));
    }
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = vbo = ebo = 0;
}
