#pragma once
// Shadow map (A, 13주차)
// - 손전등(spotlight) 시점에서 본 깊이(depth)만 텍스처에 그려두는 프레임버퍼
// - 본 렌더링 때 "이 픽셀이 손전등에서 보이는가?"를 이 텍스처와 비교해서 그림자를 판단
//
// 헤더 파일만 있는 클래스 (.cpp 없음) → Visual Studio 프로젝트에 추가하지 않아도 빌드됨
#include <glad/glad.h>
#include <iostream>

class ShadowMap {
public:
    ShadowMap() = default;
    ~ShadowMap() { release(); }
    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    // size x size 크기의 깊이 텍스처 + FBO 생성. 이미 같은 크기면 아무것도 안 함
    bool create(int size)
    {
        if (size == m_size && m_fbo) return true;
        release();

        glGenTextures(1, &m_depthTex);
        glBindTexture(GL_TEXTURE_2D, m_depthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        // PCF는 셰이더에서 직접 여러 칸을 읽어 평균내므로 NEAREST
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        // 맵 바깥은 "가장 먼 깊이(1.0)" → 그림자 없음으로 판정
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const float border[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
        glBindTexture(GL_TEXTURE_2D, 0);

        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glGenFramebuffers(1, &m_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTex, 0);
        glDrawBuffer(GL_NONE); // 색은 안 그리고 깊이만
        glReadBuffer(GL_NONE);
        bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));

        if (!ok) {
            std::cerr << "[ShadowMap] framebuffer incomplete (size " << size << ")\n";
            release();
            return false;
        }
        m_size = size;
        return true;
    }

    // 깊이 패스 시작: 이 FBO에 그리도록 바꾸고 깊이만 지움
    // (지금 묶여 있는 FBO·viewport를 기억했다가 end()에서 되돌림 → 14주차 후처리 FBO와도 안전)
    void begin()
    {
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &m_prevFbo);
        glGetIntegerv(GL_VIEWPORT, m_prevViewport);
        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
        glViewport(0, 0, m_size, m_size);
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    void end()
    {
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(m_prevFbo));
        glViewport(m_prevViewport[0], m_prevViewport[1], m_prevViewport[2], m_prevViewport[3]);
    }

    void bindTexture(int unit) const
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, m_depthTex);
    }

    bool isValid() const { return m_fbo != 0; }
    int size() const { return m_size; }

private:
    void release()
    {
        if (m_fbo) glDeleteFramebuffers(1, &m_fbo);
        if (m_depthTex) glDeleteTextures(1, &m_depthTex);
        m_fbo = 0;
        m_depthTex = 0;
        m_size = 0;
    }

    GLuint m_fbo = 0;
    GLuint m_depthTex = 0;
    int m_size = 0;
    GLint m_prevFbo = 0;
    GLint m_prevViewport[4] = { 0, 0, 0, 0 };
};
