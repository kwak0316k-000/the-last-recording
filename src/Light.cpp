#include "Light.h"
#include "Shader.h"

#include <glm/gtc/constants.hpp>
#include <string>

namespace {

glm::vec3 attenuationVec(const Attenuation& a)
{
    return { a.constant, a.linear, a.quadratic };
}

} // namespace

void setDirLight(Shader& s, const DirLight& l)
{
    s.setBool("uDirLight.enabled", l.enabled);
    s.setVec3("uDirLight.direction", glm::normalize(l.direction));
    s.setVec3("uDirLight.color", l.color * l.intensity);
}

void setSpotLight(Shader& s, const SpotLight& l)
{
    s.setBool("uSpotLight.enabled", l.enabled);
    s.setVec3("uSpotLight.position", l.position);
    s.setVec3("uSpotLight.direction", glm::normalize(l.direction));
    s.setVec3("uSpotLight.color", l.color * l.intensity);
    // 셰이더에서는 각도 대신 cos 값으로 비교 (dot 결과와 바로 비교할 수 있어서 acos 계산이 필요 없음)
    float inner = l.innerDeg;
    float outer = l.outerDeg > inner ? l.outerDeg : inner + 0.01f; // outer <= inner 이면 0으로 나누기 방지
    s.setFloat("uSpotLight.cosInner", glm::cos(glm::radians(inner)));
    s.setFloat("uSpotLight.cosOuter", glm::cos(glm::radians(outer)));
    s.setVec3("uSpotLight.attenuation", attenuationVec(l.attenuation));
}

void setPointLights(Shader& s, const PointLight* lights, int count)
{
    int n = 0;
    for (int i = 0; i < count && n < MAX_POINT_LIGHTS; ++i) {
        const PointLight& l = lights[i];
        if (!l.enabled || l.intensity <= 0.0f) continue;
        std::string base = "uPointLights[" + std::to_string(n) + "].";
        s.setVec3(base + "position", l.position);
        s.setVec3(base + "color", l.color * l.intensity);
        s.setVec3(base + "attenuation", attenuationVec(l.attenuation));
        s.setFloat(base + "range", l.range);
        ++n;
    }
    s.setInt("uNumPointLights", n);
}

// ---------------- 복도 깜빡이는 전구 ----------------

float FlickerBulb::random(float lo, float hi)
{
    std::uniform_real_distribution<float> dist(lo, hi);
    return dist(m_rng);
}

void FlickerBulb::update(float dt)
{
    if (!flickerEnabled) {
        light.intensity = baseIntensity;
        return;
    }
    const float t = dt * flickerSpeed; // 속도 배율을 시간에 곱해서 전체 패턴을 빠르게/느리게

    // 미세 떨림: 0.05~0.15초마다 새 목표 밝기(85~100%)를 정하고 부드럽게 따라감
    m_humTimer -= t;
    if (m_humTimer <= 0.0f) {
        m_humTarget = random(0.85f, 1.0f);
        m_humTimer = random(0.05f, 0.15f);
    }
    m_hum += (m_humTarget - m_hum) * glm::min(1.0f, t * 20.0f);

    float factor = 1.0f; // 0 = 꺼짐, 1 = 완전히 켜짐
    m_stateTimer -= t;

    switch (m_state) {
    case State::Steady: // 평소: 켜져 있음
        factor = 1.0f;
        if (m_stateTimer <= 0.0f) {
            if (random(0.0f, 1.0f) < 0.75f) { // 75%: 빠르게 깜빡임
                m_state = State::Burst;
                m_stateTimer = random(0.2f, 0.8f);
                m_toggleTimer = 0.0f;
            } else {                          // 25%: 잠깐 완전히 꺼짐
                m_state = State::Off;
                m_stateTimer = random(0.3f, 1.2f);
            }
        }
        break;

    case State::Burst: // 짧은 간격으로 켜짐/꺼짐 반복
        m_toggleTimer -= t;
        if (m_toggleTimer <= 0.0f) {
            m_burstOn = !m_burstOn;
            m_toggleTimer = random(0.02f, 0.12f);
        }
        factor = m_burstOn ? 1.0f : 0.05f;
        if (m_stateTimer <= 0.0f) {
            m_state = State::Steady;
            m_stateTimer = random(1.0f, 4.0f);
            m_burstOn = true;
        }
        break;

    case State::Off: // 꺼져 있다가 더듬거리며(짧은 burst) 다시 켜짐
        factor = 0.03f;
        if (m_stateTimer <= 0.0f) {
            m_state = State::Burst;
            m_stateTimer = random(0.1f, 0.3f);
            m_toggleTimer = 0.0f;
        }
        break;
    }

    light.intensity = baseIntensity * factor * m_hum;
}
