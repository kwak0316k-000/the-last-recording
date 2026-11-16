#pragma once
// 손전등 (A, 12~13주차)
// - 카메라 위치·시선 방향을 따라가는 spotlight
// - 처음엔 갖고 있지 않음(꺼져 있음). B의 "손전등 줍기"가 pickUp() 을 호출하면 소유 + 켜짐
// - 소유한 뒤에는 F 키로 켜고 끔
//
// 헤더 파일만 있는 클래스 (.cpp 없음) → Visual Studio 프로젝트에 추가하지 않아도 빌드됨
#include "Camera.h"
#include "Light.h"

class Flashlight {
public:
    // ---------- B(손전등 줍기 인터랙션)가 호출하는 인터페이스 ----------
    void pickUp() { m_owned = true; m_on = true; } // 주우면 바로 켜짐
    bool isOwned() const { return m_owned; }
    // TODO(13주차): void setFlicker(bool) — 전시품 재생 중 손전등 깜빡임 (B가 호출)

    // ---------- 조작 ----------
    void toggle() { if (m_owned) m_on = !m_on; } // F 키
    void setOn(bool on) { m_on = on; }
    bool isOn() const { return m_owned && m_on; }
    void reset() { m_owned = false; m_on = false; } // 디버그용: 다시 안 가진 상태로

    // ---------- 설정 (ImGui에서 조절) ----------
    float intensity = 3.0f;
    float innerDeg = 11.0f; // 가운데 밝은 원
    float outerDeg = 20.0f; // 가장자리가 부드럽게 사라지는 바깥 원
    glm::vec3 color{ 1.0f, 0.93f, 0.80f }; // 살짝 노란 백열 손전등 색
    Attenuation attenuation{ 1.0f, 0.09f, 0.032f }; // 약 15m 앞까지 닿는 정도

    // 매 프레임 카메라를 따라감. 손에 든 느낌이 나게 눈에서 오른쪽 아래로 약간 내림
    void update(const Camera& camera)
    {
        m_position = camera.position + camera.right() * 0.12f + glm::vec3(0.0f, -0.12f, 0.0f);
        m_direction = camera.front();
    }

    // 셰이더에 넘길 spotlight 값 (13주차 그림자 패스도 이 위치·방향을 광원 시점으로 사용)
    SpotLight light() const
    {
        SpotLight s;
        s.enabled = isOn();
        s.position = m_position;
        s.direction = m_direction;
        s.color = color;
        s.intensity = intensity;
        s.innerDeg = innerDeg;
        s.outerDeg = outerDeg;
        s.attenuation = attenuation;
        return s;
    }

private:
    bool m_owned = false;
    bool m_on = false;
    glm::vec3 m_position{ 0.0f };
    glm::vec3 m_direction{ 0.0f, 0.0f, -1.0f };
};
