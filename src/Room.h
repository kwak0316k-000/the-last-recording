#pragma once
// 방 생성 (A): 입구 복도 + 전시실 + 연결 통로
//
// 좌표계 (1 unit = 1m, 평면도 기준)
//   +X : 평면도 오른쪽 (복도 → 전시실 방향)
//   +Z : 평면도 아래쪽,  -Z : 평면도 위쪽
//   +Y : 위
//
//   z=-4  ┌──────────── 위쪽 벽 (1 턴테이블, 2 축음기, 3 괘종시계) ───┐
//         │                                                          │
//  ┌──────┘ 연결 통로                                                 │ 오른쪽 벽
//  │ 복도   ═══════     전시실 (가운데 샹들리에)                       │ (4 전화기)
//  └──────┐ (x=-0.2~0)                                               │
//         │                                                          │
//   z=+4  └──────────── 아래쪽 벽 (6 카세트, 5 오르골) ──────────────┘
//      x=-6.2   x=0                                                x=10
//
// 모든 면의 법선은 방 안쪽을 향한다. (바깥에서 보면 back-face culling으로 안 보임)
#include "Camera.h"
#include "Mesh.h"
#include "Texture.h"

#include <memory>

class Shader;

// 치수 상수 (발표 자료 권장값, 여기만 바꾸면 전체가 따라 바뀜)
namespace RoomDims {
    // 전시실
    constexpr float EXHIBIT_W = 10.0f; // X 방향 (가로)
    constexpr float EXHIBIT_D = 8.0f;  // Z 방향 (세로)
    constexpr float EXHIBIT_H = 3.5f;
    // 복도
    constexpr float CORRIDOR_L = 10.0f; // X 방향 길이
    constexpr float CORRIDOR_W = 3.0f; // Z 방향 폭
    constexpr float CORRIDOR_H = 3.5f;
    // 복도-전시실 연결 개구부
    constexpr float DOOR_W = 2.4f;
    constexpr float DOOR_H = 2.8f;
    // 두 공간 사이 벽 두께 (개구부가 종이처럼 얇아 보이지 않게)
    constexpr float WALL_T = 0.2f;

    // 텍스처 한 장이 덮는 실제 크기(m). UV = 실제 길이 / 이 값 → GL_REPEAT로 반복
    constexpr float WALL_TEX_M = 2.0f;
    constexpr float FLOOR_TEX_M = 2.0f;
    constexpr float CEILING_TEX_M = 2.0f;

    // 플레이어 충돌 반지름 (벽에서 이만큼 떨어져 멈춤)
    constexpr float PLAYER_RADIUS = 0.3f;
}

class Room {
public:
    bool build(); // 메쉬 생성 + 텍스처 로드

    // bindMaterials=false 이면 텍스처 바인딩 없이 형상만 그림 (13주차 shadow depth 패스용)
    void draw(Shader& shader, bool bindMaterials = true) const;

    const WalkArea& walkArea() const { return m_walkArea; }

    // 시작 위치: 복도 서쪽 끝에서 전시실 쪽(+X)을 바라봄
    glm::vec2 spawnXZ() const;
    float spawnYaw() const { return 0.0f; }

    // 12주차 이후 조명 배치용 참고 위치
    glm::vec3 corridorBulbPosition() const;   // 복도 전구 (12주차 point light)
    glm::vec3 chandelierPosition() const;     // 전시실 중앙 샹들리에 (꺼진 장식)

private:
    struct Surface {
        std::unique_ptr<Mesh> mesh;
        Texture diffuse;
        Texture roughness;          // 텍스처 유닛 1 (G 채널 = 거칠기). 모델(B)과 같은 규칙
        Texture normal;             // 텍스처 유닛 2 (노멀 맵, 13주차 B). 파일이 없으면 평평한 법선
        glm::vec3 tint{ 1.0f };
    };

    Surface m_walls, m_floor, m_ceiling;
    WalkArea m_walkArea;
};
