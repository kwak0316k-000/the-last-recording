#include "Camera.h"
#include <glm/gtc/matrix_transform.hpp>

bool WalkArea::canStand(float x, float z) const
{
    for (const Box2D& b : m_blockers)   // (B) 전시품 자리는 먼저 막음
        if (b.contains(x, z)) return false;
    for (const Box2D& b : m_boxes)
        if (b.contains(x, z)) return true;
    return false;
}

void Camera::placeAt(float x, float z, float yawDeg)
{
    position = glm::vec3(x, eyeHeight, z);
    yaw = yawDeg;
    pitch = 0.0f;
}

void Camera::rotate(float dxPixels, float dyPixels)
{
    yaw += dxPixels * mouseSensitivity;
    pitch -= dyPixels * mouseSensitivity; // 화면 y는 아래로 증가하므로 부호 반대
    if (pitch > 89.0f) pitch = 89.0f;     // 정확히 90°면 lookAt의 up 벡터와 평행해져 뒤집힘
    if (pitch < -89.0f) pitch = -89.0f;
    if (yaw > 360.0f) yaw -= 360.0f;
    if (yaw < -360.0f) yaw += 360.0f;
}

glm::vec3 Camera::front() const
{
    float y = glm::radians(yaw), p = glm::radians(pitch);
    return glm::normalize(glm::vec3(cos(y) * cos(p), sin(p), sin(y) * cos(p)));
}

glm::vec3 Camera::flatFront() const
{
    float y = glm::radians(yaw);
    return glm::vec3(cos(y), 0.0f, sin(y));
}

glm::vec3 Camera::right() const
{
    return glm::normalize(glm::cross(flatFront(), glm::vec3(0, 1, 0)));
}

void Camera::move(const MoveInput& in, float dt, const WalkArea* walkArea)
{
    // 수평 방향으로만 이동 → 위를 보고 W를 눌러도 날아오르지 않음
    glm::vec3 dir(0.0f);
    if (in.forward) dir += flatFront();
    if (in.back)    dir -= flatFront();
    if (in.right)   dir += right();
    if (in.left)    dir -= right();
    if (glm::dot(dir, dir) < 1e-6f) return;
    dir = glm::normalize(dir); // 대각선 이동이 더 빨라지지 않게

    float speed = walkSpeed * (in.run ? runMultiplier : 1.0f);
    glm::vec3 delta = dir * speed * dt;

    float nx = position.x + delta.x;
    float nz = position.z + delta.z;

    if (!walkArea || walkArea->canStand(nx, nz)) {
        position.x = nx;
        position.z = nz;
    } else {
        // 벽에 부딪히면 축별로 따로 시도 → 벽을 따라 미끄러지듯 이동
        if (walkArea->canStand(nx, position.z)) position.x = nx;
        else if (walkArea->canStand(position.x, nz)) position.z = nz;
    }
    position.y = eyeHeight; // 눈높이 고정
}

glm::mat4 Camera::view() const
{
    return glm::lookAt(position, position + front(), glm::vec3(0, 1, 0));
}

glm::mat4 Camera::projection(float aspect) const
{
    return glm::perspective(glm::radians(fovDeg), aspect, nearPlane, farPlane);
}
