#pragma once
// 1인칭 카메라 + 이동 제한 (A)
// - WASD 이동, 마우스 시점 회전 (pitch ±89° 제한)
// - 눈높이 고정(걷는 시점): y는 항상 eyeHeight, 위아래로 날지 않음
// - WalkArea: 걸을 수 있는 영역(XZ 평면 AABB들의 합집합)으로 위치를 제한 → 벽 통과 방지
#include <glm/glm.hpp>
#include <vector>

// XZ 평면 위의 축 정렬 사각형
struct Box2D {
    float minX, maxX, minZ, maxZ;
    bool contains(float x, float z) const { return x >= minX && x <= maxX && z >= minZ && z <= maxZ; }
};

// 걸을 수 있는 영역 = 여러 Box2D의 합집합
class WalkArea {
public:
    void clear() { m_boxes.clear(); m_blockers.clear(); }
    void addBox(const Box2D& b) { m_boxes.push_back(b); }
    // (B) 걸을 수 있는 영역 안에서 막을 곳 (받침대·테이블 등). 여기 안에는 설 수 없음
    void addBlocker(const Box2D& b) { m_blockers.push_back(b); }
    bool canStand(float x, float z) const;
private:
    std::vector<Box2D> m_boxes;
    std::vector<Box2D> m_blockers;
};

struct MoveInput {
    bool forward = false, back = false, left = false, right = false;
    bool run = false; // Shift
};

class Camera {
public:
    // 발 위치(x, z). 눈 위치는 (x, eyeHeight, z)
    glm::vec3 position{ 0.0f, 1.6f, 0.0f };
    float yaw = 0.0f;   // 도(degree). 0° = +X 방향
    float pitch = 0.0f; // 도. ±89°로 제한

    float eyeHeight = 1.6f;
    float walkSpeed = 2.0f;       // m/s
    float runMultiplier = 1.8f;   // Shift 달리기 배율
    float mouseSensitivity = 0.1f; // 픽셀당 회전 각도(도)
    float fovDeg = 60.0f;
    float nearPlane = 0.05f;
    float farPlane = 100.0f;

    void placeAt(float x, float z, float yawDeg);
    void rotate(float dxPixels, float dyPixels);
    // walkArea가 nullptr이면 제한 없이 이동
    void move(const MoveInput& in, float dt, const WalkArea* walkArea);

    glm::vec3 front() const;     // 시선 방향 (pitch 포함)
    glm::vec3 flatFront() const; // 이동용 수평 전방 (pitch 무시)
    glm::vec3 right() const;

    glm::mat4 view() const;
    glm::mat4 projection(float aspect) const;
};
