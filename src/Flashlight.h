#pragma once
// 손전등 (A, 12~13주차)
// - 카메라 위치·시선 방향을 따라가는 spotlight
// - 처음엔 갖고 있지 않음(꺼져 있음). B의 "손전등 줍기"가 pickUp() 을 호출하면 소유 + 켜짐
// - 소유한 뒤에는 F 키로 켜고 끔
// - 13주차: 그림자(광원 시점 행렬 lightSpaceMatrix), 재생 중 깜빡임 setFlicker()
//
// 헤더 파일만 있는 클래스 (.cpp 없음) → Visual Studio 프로젝트에 추가하지 않아도 빌드됨
#include "Camera.h"
#include "Light.h"

#include <glm/gtc/matrix_transform.hpp>
#include <random>

class Flashlight {
public:
    // ---------- B가 호출하는 인터페이스 ----------
    void pickUp() { m_owned = true; m_on = true; } // 손전등 줍기: 주우면 바로 켜짐
    bool isOwned() const { return m_owned; }
    // 전시품 재생 중 깜빡임: 재생 시작 때 setFlicker(true), 정지 때 setFlicker(false)
    void setFlicker(bool on)
    {
        if (on && !m_flicker) { m_flickerOn = true; m_flickerTimer = 0.3f; } // 시작은 잠깐 켜진 상태에서
        m_flicker = on;
    }
    bool isFlickering() const { return m_flicker; }

    // ---------- 조작 ----------
    void toggle() { if (m_owned) m_on = !m_on; } // F 키
    void setOn(bool on) { m_on = on; }
    bool isOn() const { return m_owned && m_on; }
    void reset() { m_owned = false; m_on = false; m_flicker = false; } // 디버그용: 다시 안 가진 상태로

    // 실제로 빛이 나고 있는가 (켜져 있고, 깜빡임 중 꺼진 순간이 아님) → 그림자 패스도 이때만
    bool isLit() const { return isOn() && (!m_flicker || m_flickerOn); }

    // ---------- 설정 (ImGui에서 조절) ----------
    float intensity = 3.0f;
    float innerDeg = 11.0f; // 가운데 밝은 원
    float outerDeg = 35.0f; // 가장자리가 부드럽게 사라지는 바깥 원
    glm::vec3 color{ 1.0f, 0.93f, 0.80f }; // 살짝 노란 백열 손전등 색
    Attenuation attenuation{ 1.0f, 0.09f, 0.032f }; // 약 15m 앞까지 닿는 정도

    // 손에 든 위치: 눈에서 오른쪽·아래로 떨어뜨림.
    // 광원이 눈과 같은 곳에 있으면 그림자가 물체 바로 뒤에 가려져 안 보이므로 일부러 오프셋을 줌.
    // (오른쪽 값은 플레이어 충돌 반지름 0.3m 보다 작게 → 손전등이 벽을 뚫고 나가지 않음)
    float offsetRight = 0.25f;
    float offsetDown = 0.30f;
    float aimDistance = 4.0f; // 이 거리에서 빛의 중심이 화면 중앙(조준점)과 만나도록 방향을 모음

    // 매 프레임 카메라를 따라감 + 깜빡임 진행
    void update(const Camera& camera, float dt)
    {
        m_position = camera.position + camera.right() * offsetRight + glm::vec3(0.0f, -offsetDown, 0.0f);
        glm::vec3 aimPoint = camera.position + camera.front() * aimDistance;
        m_direction = glm::normalize(aimPoint - m_position);
        updateFlicker(dt);
    }

    // 셰이더에 넘길 spotlight 값
    SpotLight light() const
    {
        SpotLight s;
        s.enabled = isLit();
        s.position = m_position;
        s.direction = m_direction;
        s.color = color;
        s.intensity = intensity;
        s.innerDeg = innerDeg;
        s.outerDeg = outerDeg;
        s.attenuation = attenuation;
        return s;
    }

    // 그림자용 광원 시점 행렬 = projection * view
    //   - 시야각: 빛의 바깥 원(outerDeg)을 덮도록 2*outer + 여유 5도
    //   - far: 방 전체를 덮을 만큼 (복도 + 전시실 대각선보다 넉넉히)
    static constexpr float kShadowNear = 0.1f;  // 셰이더에서 깊이를 거리로 바꿀 때도 같은 값 사용
    static constexpr float kShadowFar = 30.0f;
    glm::mat4 lightSpaceMatrix() const
    {
        float fov = glm::clamp(outerDeg * 2.0f + 5.0f, 10.0f, 170.0f);
        glm::mat4 proj = glm::perspective(glm::radians(fov), 1.0f, kShadowNear, kShadowFar);
        // 빛이 거의 수직(위/아래)을 향하면 up 벡터와 평행해지므로 다른 up 사용
        glm::vec3 up = std::abs(m_direction.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        glm::mat4 view = glm::lookAt(m_position, m_position + m_direction, up);
        return proj * view;
    }

private:
    // 재생 중 깜빡임: 켜짐(0.08~0.6초)과 꺼짐(0.03~0.25초)을 불규칙하게 반복
    void updateFlicker(float dt)
    {
        if (!m_flicker) { m_flickerOn = true; return; }
        m_flickerTimer -= dt;
        if (m_flickerTimer <= 0.0f) {
            m_flickerOn = !m_flickerOn;
            std::uniform_real_distribution<float> onTime(0.08f, 0.6f), offTime(0.03f, 0.25f);
            m_flickerTimer = m_flickerOn ? onTime(m_rng) : offTime(m_rng);
        }
    }

    bool m_owned = false;
    bool m_on = false;
    glm::vec3 m_position{ 0.0f };
    glm::vec3 m_direction{ 0.0f, 0.0f, -1.0f };

    bool m_flicker = false;   // 깜빡임 모드 (B가 켜고 끔)
    bool m_flickerOn = true;  // 깜빡임 중 지금 켜진 순간인가
    float m_flickerTimer = 0.0f;
    std::mt19937 m_rng{ 13u };
};
