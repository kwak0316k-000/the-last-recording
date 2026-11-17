#include "Texture.h"
#include "Resource.h"

#include "vendor/stb_image.h"

#include <iostream>
#include <utility>

Texture::~Texture() { release(); }

Texture::Texture(Texture&& other) noexcept : m_id(other.m_id), m_fromFile(other.m_fromFile)
{
    other.m_id = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other) {
        release();
        std::swap(m_id, other.m_id);
        m_fromFile = other.m_fromFile;
    }
    return *this;
}

void Texture::release()
{
    if (m_id) glDeleteTextures(1, &m_id);
    m_id = 0;
}

bool Texture::loadFromFile(const std::string& path, const glm::vec3& fallbackColor)
{
    std::string resolved = resolvePath(path);

    // OpenGL 텍스처 좌표는 아래가 v=0 이므로 이미지 위아래를 뒤집어서 읽는다
    stbi_set_flip_vertically_on_load(true);
    int w = 0, h = 0, channels = 0;
    unsigned char* data = stbi_load(resolved.c_str(), &w, &h, &channels, 0);
    if (!data) {
        std::cerr << "[Texture] load failed, using solid color: " << path << "\n";
        createSolid(fallbackColor);
        return false;
    }

    GLenum format = GL_RGB;
    if (channels == 1) format = GL_RED;
    else if (channels == 4) format = GL_RGBA;

    release();
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // 폭이 4의 배수가 아닌 RGB 이미지 대비
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    // 흑백(1채널) 이미지는 GL_RED 로 올라가서 셰이더에서 .g/.b 를 읽으면 0이 나온다.
    // 거칠기 맵은 .g 를 읽으므로 R 값을 G·B 에도 복사해서 보이게 한다 (swizzle)
    if (channels == 1) {
        GLint swizzle[4] = { GL_RED, GL_RED, GL_RED, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
    }

    // 큰 벽/바닥에 반복해서 붙이기 위해 GL_REPEAT
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(data);
    m_fromFile = true;
    std::cout << "[Texture] loaded: " << resolved << " (" << w << "x" << h << ", " << channels << "ch)\n";
    return true;
}

void Texture::createSolid(const glm::vec3& color)
{
    unsigned char px[3] = {
        static_cast<unsigned char>(glm::clamp(color.r, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(glm::clamp(color.g, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(glm::clamp(color.b, 0.0f, 1.0f) * 255.0f),
    };
    release();
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_fromFile = false;
}

void Texture::bind(int unit) const
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, m_id);
}
