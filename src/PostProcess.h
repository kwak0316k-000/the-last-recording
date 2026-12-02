#pragma once
// 후처리 (A, 14주차)
// 1) begin(): 장면을 화면 대신 프레임버퍼(FBO)의 색 텍스처에 그리도록 바꿈
// 2) 장면 렌더링 (Scene::render — 그림자 패스 포함, 기존 코드 그대로)
// 3) end():  화면 전체를 덮는 삼각형 하나에 그 텍스처를 입혀 출력하면서
//            필름 그레인 · 비네팅 · 색수차 · 세피아를 셰이더에서 적용
// ImGui 창과 조준 안내 글씨는 end() 다음에 그려지므로 효과가 적용되지 않음
//
// 헤더 파일만 있는 클래스 (.cpp 없음) → Visual Studio 프로젝트에 추가하지 않아도 빌드됨
#include "Shader.h"

#include <glad/glad.h>
#include <iostream>

// 후처리 설정 (ImGui에서 조절)
struct PostProcessSettings {
    bool enabled = true;

    bool grain = true;
    float grainStrength = 0.08f;  // 필름 그레인 세기
    float grainSize = 1.5f;       // 알갱이 크기(픽셀). 클수록 굵은 입자

    bool vignette = true;
    float vignetteStrength = 0.8f;  // 가장자리가 얼마나 어두워지는지
    float vignetteRadius = 0.9f;    // 이 거리에서 가장 어두워짐 (화면 중심 0, 좌우 끝 약 0.9, 모서리 약 1.0)
    float vignetteSoftness = 0.6f;  // 어두워지기 시작하는 곳까지의 폭 (radius - softness 부터 어두워짐)

    bool chromatic = true;
    float chromaticStrength = 0.0025f; // 가장자리 색 번짐 (렌즈 색수차)

    bool sepia = false;
    float sepiaAmount = 0.5f;          // 낡은 필름의 누런 톤

    bool filmFlicker = true;
    float flickerStrength = 0.04f;     // 오래된 영사기처럼 화면 전체 밝기가 미세하게 떨림
};

class PostProcess {
public:
    PostProcess() = default;
    ~PostProcess() { release(); if (m_vao) glDeleteVertexArrays(1, &m_vao); }
    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;

    bool init()
    {
        if (!m_shader.load("shaders/post.vert", "shaders/post.frag")) {
            std::cerr << "[PostProcess] shader load failed - post-processing disabled\n";
            return false;
        }
        // 화면 전체를 덮는 삼각형: 정점 좌표는 셰이더가 gl_VertexID 로 만들어서 VBO가 필요 없음
        // (Core profile 은 그릴 때 VAO가 묶여 있어야 하므로 빈 VAO 하나만 만듦)
        glGenVertexArrays(1, &m_vao);
        return true;
    }

    // 장면을 그리기 전에 호출. 후처리가 꺼져 있거나 준비가 안 되면 화면에 바로 그림
    void begin(int width, int height, const PostProcessSettings& s)
    {
        m_active = s.enabled && m_shader.isValid() && resize(width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, m_active ? m_fbo : 0);
        glViewport(0, 0, width, height);
        glClearColor(0.01f, 0.01f, 0.012f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    // 장면을 다 그린 뒤 호출: FBO 텍스처 → 효과 적용 → 화면
    void end(float timeSec, const PostProcessSettings& s)
    {
        if (!m_active) return;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, m_width, m_height);

        GLboolean depthWasOn = glIsEnabled(GL_DEPTH_TEST);
        GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST); // 화면 사각형 하나만 그리므로 깊이 비교 불필요
        glDisable(GL_CULL_FACE);

        m_shader.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_colorTex);
        m_shader.setInt("uScene", 0);
        m_shader.setVec2("uResolution", glm::vec2(static_cast<float>(m_width), static_cast<float>(m_height)));
        m_shader.setFloat("uTime", timeSec);

        m_shader.setFloat("uGrain", s.grain ? s.grainStrength : 0.0f);
        m_shader.setFloat("uGrainSize", s.grainSize);
        m_shader.setFloat("uVignette", s.vignette ? s.vignetteStrength : 0.0f);
        m_shader.setFloat("uVignetteRadius", s.vignetteRadius);
        m_shader.setFloat("uVignetteSoftness", s.vignetteSoftness);
        m_shader.setFloat("uChromatic", s.chromatic ? s.chromaticStrength : 0.0f);
        m_shader.setFloat("uSepia", s.sepia ? s.sepiaAmount : 0.0f);
        m_shader.setFloat("uFlicker", s.filmFlicker ? s.flickerStrength : 0.0f);

        glBindVertexArray(m_vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        if (depthWasOn) glEnable(GL_DEPTH_TEST);
        if (cullWasOn) glEnable(GL_CULL_FACE);
    }

    bool isActive() const { return m_active; }

private:
    // 창 크기가 바뀌면 같은 크기로 FBO를 다시 만듦
    bool resize(int width, int height)
    {
        if (width <= 0 || height <= 0) return false;
        if (m_fbo && width == m_width && height == m_height) return true;
        release();

        // 색 텍스처: 장면이 여기에 그려짐 (나중에 셰이더에서 읽음)
        glGenTextures(1, &m_colorTex);
        glBindTexture(GL_TEXTURE_2D, m_colorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); // 색수차가 가장자리 밖을 읽어도 안전
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        // 깊이 버퍼: 장면을 그릴 때 깊이 테스트용 (읽을 일이 없어서 renderbuffer)
        glGenRenderbuffers(1, &m_depthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, m_depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);

        glGenFramebuffers(1, &m_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTex, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthRbo);
        bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        if (!ok) {
            std::cerr << "[PostProcess] framebuffer incomplete (" << width << "x" << height << ")\n";
            release();
            return false;
        }
        m_width = width;
        m_height = height;
        return true;
    }

    void release()
    {
        if (m_fbo) glDeleteFramebuffers(1, &m_fbo);
        if (m_colorTex) glDeleteTextures(1, &m_colorTex);
        if (m_depthRbo) glDeleteRenderbuffers(1, &m_depthRbo);
        m_fbo = m_colorTex = m_depthRbo = 0;
        m_width = m_height = 0;
    }

    Shader m_shader;
    GLuint m_vao = 0;
    GLuint m_fbo = 0, m_colorTex = 0, m_depthRbo = 0;
    int m_width = 0, m_height = 0;
    bool m_active = false;
};
