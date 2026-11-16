#pragma once
// 광원 (A, 12주차)
// - 방향광(DirLight), 점광원(PointLight: 복도 전구), 스포트라이트(SpotLight: 손전등)
// - setXxx() 함수가 구조체 값을 basic.frag 의 uniform 으로 넘긴다
//
// 셰이더 쪽 이름 (basic.frag)
//   uDirLight                 : 방향광 1개
//   uPointLights[i], uNumPointLights : 점광원 최대 MAX_POINT_LIGHTS 개
//   uSpotLight                : 스포트라이트 1개 (손전등. 13주차 그림자도 이 빛 기준)
#include <glm/glm.hpp>
#include <random>

class Shader;

// basic.frag 의 #define MAX_POINT_LIGHTS 와 반드시 같은 값
constexpr int MAX_POINT_LIGHTS = 4;

// 거리 감쇠: 1 / (constant + linear*d + quadratic*d^2)
//   기본값은 약 7m 거리에서 거의 0이 되는 정도 (LearnOpenGL 감쇠 표 기준)
struct Attenuation {
    float constant = 1.0f;
    float linear = 0.7f;
    float quadratic = 1.8f;
};

struct DirLight {
    bool enabled = false;
    glm::vec3 direction{ 0.0f, -1.0f, 0.0f }; // 빛이 "가는" 방향
    glm::vec3 color{ 1.0f };
    float intensity = 1.0f;
};

struct PointLight {
    bool enabled = false;
    glm::vec3 position{ 0.0f };
    glm::vec3 color{ 1.0f };
    float intensity = 1.0f;
    Attenuation attenuation;
    float range = 8.0f; // 이 거리에서 빛이 완전히 0이 되도록 부드럽게 잘라냄 (벽 너머로 새는 빛 줄이기)
};

struct SpotLight {
    bool enabled = false;
    glm::vec3 position{ 0.0f };
    glm::vec3 direction{ 0.0f, 0.0f, -1.0f }; // 비추는 방향
    glm::vec3 color{ 1.0f };
    float intensity = 1.0f;
    float innerDeg = 12.0f; // 이 각도 안은 100% 밝기
    float outerDeg = 20.0f; // inner~outer 사이는 부드럽게 어두워짐, 바깥은 0
    Attenuation attenuation;
};

// 복도 깜빡이는 전구 (12주차)
//   평소엔 켜져 있으면서 미세하게 떨리고(hum), 불규칙한 간격으로
//   "빠르게 깜빡임(burst)" 또는 "잠깐 꺼짐(off)" 상태로 넘어간다.
//   간격·길이는 모두 난수 → 매번 다른 패턴으로 깜빡임
class FlickerBulb {
public:
    PointLight light;            // position, color, attenuation, range 는 밖에서 설정
    float baseIntensity = 2.0f;  // 켜져 있을 때 밝기
    bool flickerEnabled = true;
    float flickerSpeed = 1.0f;   // 1 = 기본. 클수록 자주·빠르게 깜빡임

    void update(float dt);

private:
    enum class State { Steady, Burst, Off };
    float random(float lo, float hi);

    State m_state = State::Steady;
    float m_stateTimer = 1.5f;   // 현재 상태가 끝날 때까지 남은 시간
    float m_toggleTimer = 0.0f;  // Burst 중 다음 켜짐/꺼짐 전환까지 남은 시간
    bool m_burstOn = true;
    float m_hum = 1.0f, m_humTarget = 1.0f, m_humTimer = 0.0f; // 켜져 있을 때 미세 떨림
    std::mt19937 m_rng{ 20261116u };
};

// uniform 업로드
void setDirLight(Shader& shader, const DirLight& light);
void setSpotLight(Shader& shader, const SpotLight& light);
// lights 배열 중 enabled 인 것만 앞에서부터 채워서 넘김 (최대 MAX_POINT_LIGHTS 개)
void setPointLights(Shader& shader, const PointLight* lights, int count);
