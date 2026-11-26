#include "Room.h"
#include "Shader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <vector>

using namespace RoomDims;

namespace {

const glm::vec3 UP(0, 1, 0);
const glm::vec3 PX(1, 0, 0), NX(-1, 0, 0);
const glm::vec3 PZ(0, 0, 1), NZ(0, 0, -1);

// 사각형들을 모아 하나의 Mesh로 만드는 도우미
struct MeshBuilder {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    float texMeters = 2.0f; // 텍스처 한 장이 덮는 실제 크기

    // 사각형 하나 추가
    //   origin : 면을 "안쪽에서 바라봤을 때" 왼쪽 아래 모서리
    //   uDir   : 안쪽에서 봤을 때 오른쪽 방향 (단위벡터)  → 텍스처 u, tangent
    //   vDir   : 안쪽에서 봤을 때 위쪽 방향 (단위벡터)    → 텍스처 v
    //   법선 = cross(uDir, vDir) 이 자동으로 방 안쪽(보는 사람 쪽)을 향하고,
    //   정점 순서도 그쪽에서 봤을 때 반시계(CCW)가 된다.
    //   uvOffsetM : 같은 벽을 여러 조각으로 나눌 때 무늬가 이어지도록 주는 시작 좌표(m)
    void addQuad(const glm::vec3& origin, const glm::vec3& uDir, const glm::vec3& vDir,
                 float w, float h, glm::vec2 uvOffsetM = glm::vec2(0.0f))
    {
        if (w <= 1e-4f || h <= 1e-4f) return;
        glm::vec3 n = glm::normalize(glm::cross(uDir, vDir));
        unsigned int base = static_cast<unsigned int>(vertices.size());

        const glm::vec2 corners[4] = { {0, 0}, {w, 0}, {w, h}, {0, h} };
        for (const glm::vec2& c : corners) {
            Vertex v;
            v.position = origin + uDir * c.x + vDir * c.y;
            v.normal = n;
            v.uv = (uvOffsetM + c) / texMeters; // 실제 크기(m) 기준 UV → 큰 면도 늘어나지 않음
            v.tangent = uDir;
            vertices.push_back(v);
        }
        indices.insert(indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
    }

    // 개구부(문 구멍)가 있는 벽: 왼쪽 / 오른쪽 / 위(인방) 3조각으로 나눈다
    //   openStart : 벽 왼쪽 끝에서 개구부 시작까지 거리
    void addWallWithOpening(const glm::vec3& origin, const glm::vec3& uDir, float w, float h,
                            float openStart, float openW, float openH)
    {
        float openEnd = openStart + openW;
        addQuad(origin, uDir, UP, openStart, h, { 0.0f, 0.0f });                          // 왼쪽
        addQuad(origin + uDir * openEnd, uDir, UP, w - openEnd, h, { openEnd, 0.0f });   // 오른쪽
        addQuad(origin + uDir * openStart + UP * openH, uDir, UP, openW, h - openH,
                { openStart, openH });                                                  // 위
    }

    std::unique_ptr<Mesh> build() const { return std::make_unique<Mesh>(vertices, indices); }
};

} // namespace

bool Room::build()
{
    // 주요 좌표
    const float exX0 = 0.0f, exX1 = EXHIBIT_W;          // 전시실 X 범위
    const float exZ0 = -EXHIBIT_D * 0.5f, exZ1 = EXHIBIT_D * 0.5f;
    const float coX1 = -WALL_T, coX0 = coX1 - CORRIDOR_L; // 복도 X 범위
    const float coZ0 = -CORRIDOR_W * 0.5f, coZ1 = CORRIDOR_W * 0.5f;
    const float drZ0 = -DOOR_W * 0.5f, drZ1 = DOOR_W * 0.5f; // 개구부 Z 범위 (중앙 정렬)

    MeshBuilder walls;   walls.texMeters = WALL_TEX_M;
    MeshBuilder floor;   floor.texMeters = FLOOR_TEX_M;
    MeshBuilder ceiling; ceiling.texMeters = CEILING_TEX_M;

    // ---------------- 전시실 ----------------
    // 바닥 (법선 +Y): u=+X, v=-Z
    floor.addQuad({ exX0, 0, exZ1 }, PX, NZ, EXHIBIT_W, EXHIBIT_D);
    // 천장 (법선 -Y): u=+X, v=+Z
    ceiling.addQuad({ exX0, EXHIBIT_H, exZ0 }, PX, PZ, EXHIBIT_W, EXHIBIT_D);
    // 위쪽 벽 z=exZ0 (법선 +Z)
    walls.addQuad({ exX0, 0, exZ0 }, PX, UP, EXHIBIT_W, EXHIBIT_H);
    // 오른쪽 벽 x=exX1 (법선 -X)
    walls.addQuad({ exX1, 0, exZ0 }, PZ, UP, EXHIBIT_D, EXHIBIT_H);
    // 아래쪽 벽 z=exZ1 (법선 -Z)
    walls.addQuad({ exX1, 0, exZ1 }, NX, UP, EXHIBIT_W, EXHIBIT_H);
    // 왼쪽 벽 x=exX0 (법선 +X), 가운데에 복도로 통하는 개구부
    //   안쪽에서 보면 오른쪽 = -Z 방향, 왼쪽 끝은 z=exZ1
    walls.addWallWithOpening({ exX0, 0, exZ1 }, NZ, EXHIBIT_D, EXHIBIT_H,
                             exZ1 - drZ1, DOOR_W, DOOR_H);

    // ---------------- 복도 ----------------
    floor.addQuad({ coX0, 0, coZ1 }, PX, NZ, CORRIDOR_L, CORRIDOR_W);
    ceiling.addQuad({ coX0, CORRIDOR_H, coZ0 }, PX, PZ, CORRIDOR_L, CORRIDOR_W);
    // 위쪽 벽 (법선 +Z)
    walls.addQuad({ coX0, 0, coZ0 }, PX, UP, CORRIDOR_L, CORRIDOR_H);
    // 아래쪽 벽 (법선 -Z)
    walls.addQuad({ coX1, 0, coZ1 }, NX, UP, CORRIDOR_L, CORRIDOR_H);
    // 서쪽 끝 막힌 벽 (법선 +X)
    walls.addQuad({ coX0, 0, coZ1 }, NZ, UP, CORRIDOR_W, CORRIDOR_H);
    // 동쪽 끝 벽 (법선 -X), 전시실로 통하는 개구부
    //   안쪽에서 보면 오른쪽 = +Z 방향, 왼쪽 끝은 z=coZ0
    walls.addWallWithOpening({ coX1, 0, coZ0 }, PZ, CORRIDOR_W, CORRIDOR_H,
                             drZ0 - coZ0, DOOR_W, DOOR_H);

    // ---------------- 연결 통로 (벽 두께 부분) ----------------
    floor.addQuad({ coX1, 0, drZ1 }, PX, NZ, WALL_T, DOOR_W);
    ceiling.addQuad({ coX1, DOOR_H, drZ0 }, PX, PZ, WALL_T, DOOR_W);
    walls.addQuad({ coX1, 0, drZ0 }, PX, UP, WALL_T, DOOR_H); // 위쪽 옆면 (법선 +Z)
    walls.addQuad({ exX0, 0, drZ1 }, NX, UP, WALL_T, DOOR_H); // 아래쪽 옆면 (법선 -Z)

    m_walls.mesh = walls.build();
    m_floor.mesh = floor.build();
    m_ceiling.mesh = ceiling.build();

    // ---------------- 텍스처 (Poly Haven, CC0) ----------------
    // 파일이 없으면 단색으로 대체된다.
    m_walls.diffuse.loadFromFile("assets/textures/decrepit_wallpaper_diff_1k.jpg", { 0.35f, 0.30f, 0.25f });
    m_floor.diffuse.loadFromFile("assets/textures/old_wood_floor_diff_1k.jpg", { 0.30f, 0.20f, 0.12f });
    m_ceiling.diffuse.loadFromFile("assets/textures/ceiling_interior_diff_1k.jpg", { 0.50f, 0.50f, 0.48f });
    // 거칠기 맵 (12주차): 반사광 세기·퍼짐을 결정. 없으면 "완전히 거침(1.0)" → 반사광 없음
    m_walls.roughness.loadFromFile("assets/textures/decrepit_wallpaper_rough_1k.jpg", { 1.0f, 1.0f, 1.0f });
    m_floor.roughness.loadFromFile("assets/textures/old_wood_floor_rough_1k.jpg", { 1.0f, 1.0f, 1.0f });
    m_ceiling.roughness.loadFromFile("assets/textures/ceiling_interior_rough_1k.jpg", { 1.0f, 1.0f, 1.0f });
    // 노멀 맵 (13주차 B): Poly Haven 의 "Normal (GL)" 맵. 없으면 (0.5, 0.5, 1) = 평평 → 노멀 매핑 효과 없음
    const glm::vec3 flatNormal(0.5f, 0.5f, 1.0f);
    m_walls.normal.loadFromFile("assets/textures/decrepit_wallpaper_nor_gl_1k.jpg", flatNormal);
    m_floor.normal.loadFromFile("assets/textures/old_wood_floor_nor_gl_1k.jpg", flatNormal);
    m_ceiling.normal.loadFromFile("assets/textures/ceiling_interior_nor_gl_1k.jpg", flatNormal);

    // ---------------- 걸을 수 있는 영역 (충돌) ----------------
    // 각 공간을 플레이어 반지름만큼 안쪽으로 줄인 사각형들의 합집합
    const float r = PLAYER_RADIUS;
    m_walkArea.clear();
    m_walkArea.addBox({ exX0 + r, exX1 - r, exZ0 + r, exZ1 - r }); // 전시실
    m_walkArea.addBox({ coX0 + r, coX1 - r, coZ0 + r, coZ1 - r }); // 복도
    // 연결 통로: X 방향으로는 양쪽 공간에 겹치게 길게 잡아서 자연스럽게 넘어가게 함
    m_walkArea.addBox({ coX1 - 1.0f, exX0 + 1.0f, drZ0 + r, drZ1 - r });
    // TODO(B): 받침대·전시품이 놓이면 그 자리를 막는 처리가 필요할 수 있음

    return true;
}

void Room::draw(Shader& shader, bool bindMaterials) const
{
    // 방은 월드 좌표로 바로 만들었으므로 model = 단위행렬
    shader.setMat4("uModel", glm::mat4(1.0f));
    shader.setMat3("uNormalMatrix", glm::mat3(1.0f));

    const Surface* surfaces[] = { &m_floor, &m_walls, &m_ceiling };
    for (const Surface* s : surfaces) {
        if (!s->mesh) continue;
        if (bindMaterials) {
            s->diffuse.bind(0);
            shader.setInt("uMaterial.diffuseMap", 0);
            // 유닛 1에도 반드시 방의 거칠기 맵을 묶는다.
            // 안 묶으면 직전에 그린 모델의 거칠기 텍스처가 남아 있어서 바닥이 엉뚱하게 번들거림
            s->roughness.bind(1);
            shader.setInt("uMaterial.roughnessMap", 1);
            // 유닛 2(노멀 맵)도 같은 이유로 방 것을 묶는다 (13주차 B)
            s->normal.bind(2);
            shader.setInt("uMaterial.normalMap", 2);
            shader.setVec3("uMaterial.tint", s->tint);
        }
        s->mesh->draw();
    }
}

glm::vec2 Room::spawnXZ() const
{
    const float coX0 = -WALL_T - CORRIDOR_L;
    return { coX0 + 0.8f, 0.0f };
}

glm::vec3 Room::corridorBulbPosition() const
{
    return { -WALL_T - CORRIDOR_L * 0.5f, CORRIDOR_H - 0.3f, 0.0f };
}

glm::vec3 Room::chandelierPosition() const
{
    return { EXHIBIT_W * 0.5f, EXHIBIT_H - 0.8f, 0.0f };
}
