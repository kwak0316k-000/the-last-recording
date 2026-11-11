#pragma once
// Texture 클래스 (A)
// - stb_image로 이미지 로드, GL_REPEAT + mipmap
// - 파일이 없거나 읽기 실패 시 1x1 단색 텍스처로 대체 → 셰이더 쪽은 항상 같은 경로로 그림
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    // 성공하면 true. 실패하면 fallbackColor 단색 텍스처를 만들고 false.
    bool loadFromFile(const std::string& path, const glm::vec3& fallbackColor);
    void createSolid(const glm::vec3& color);

    void bind(int unit) const;
    GLuint id() const { return m_id; }
    bool isFromFile() const { return m_fromFile; }

private:
    void release();

    GLuint m_id = 0;
    bool m_fromFile = false;
};
