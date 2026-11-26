#include "Model.h"
#include "ObjLoader.h"
#include "Resource.h"
#include "Shader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
constexpr float kRoughDefault = 0.8f; // 거칠기 맵이 없는 재질의 기본 거칠기 (0 = 매끈, 1 = 거침)
// 노멀 맵이 없는 재질: (0.5, 0.5, 1) = 접선 공간에서 똑바로 위 → 원래 법선 그대로
const glm::vec3 kFlatNormal(0.5f, 0.5f, 1.0f);
}

std::shared_ptr<Texture> Model::texture(const std::string& path, const glm::vec3& fallback)
{
    // 단색은 색깔별로 따로 캐시
    std::string key = path.empty()
        ? "#solid " + std::to_string(fallback.r) + " " + std::to_string(fallback.g) + " " + std::to_string(fallback.b)
        : path;
    auto it = m_textures.find(key);
    if (it != m_textures.end()) return it->second;
    auto tex = std::make_shared<Texture>();
    if (path.empty()) tex->createSolid(fallback);   // 텍스처 없는 재질
    else tex->loadFromFile(path, fallback);         // 실패하면 fallback 단색
    m_textures[key] = tex;
    return tex;
}

bool Model::load(const std::string& dir)
{
    std::ifstream f(resolvePath(dir + "/parts.txt"));
    if (!f) { std::cerr << "[Model] cannot open parts.txt in: " << dir << "\n"; return false; }
    m_name = dir.substr(dir.find_last_of("/\\") + 1);

    bool first = true;
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        Part part;
        std::string file;
        ss >> part.name >> file >> part.pivot.x >> part.pivot.y >> part.pivot.z
           >> part.axis.x >> part.axis.y >> part.axis.z >> part.speed;
        if (!ss) { std::cerr << "[Model] bad line in parts.txt: " << line << "\n"; continue; }
        if (glm::length(part.axis) > 0.0f) part.axis = glm::normalize(part.axis);

        ObjData data;
        if (!loadOBJ(dir + "/" + file, data)) return false;

        for (ObjSubMesh& sm : data.subMeshes) {
            SubMesh sub;
            sub.mesh = std::make_unique<Mesh>(data.vertices, sm.indices);
            glm::vec3 kd(1.0f);
            if (sm.material >= 0) {
                const ObjMaterial& m = data.materials[sm.material];
                kd = m.kd;
                if (!m.diffuseMap.empty()) sub.diffuse = texture(m.diffuseMap, kd);
                if (!m.roughnessMap.empty()) sub.roughness = texture(m.roughnessMap, glm::vec3(kRoughDefault));
                if (!m.normalMap.empty()) sub.normal = texture(m.normalMap, kFlatNormal);
            }
            if (!sub.diffuse) sub.diffuse = texture("", kd);  // 텍스처 없는 재질 → kd 단색
            // 거칠기 맵이 없으면 꽤 거친(광택 거의 없는) 단색으로
            if (!sub.roughness) sub.roughness = texture("", glm::vec3(kRoughDefault));
            if (!sub.normal) sub.normal = texture("", kFlatNormal);   // 노멀 맵 없음 → 평평
            part.subs.push_back(std::move(sub));
        }

        // 경계 상자 (부품 OBJ는 pivot 기준이므로 pivot 만큼 되돌려서 모델 기준으로)
        glm::vec3 lo = data.bboxMin + part.pivot, hi = data.bboxMax + part.pivot;
        if (first) { m_min = lo; m_max = hi; first = false; }
        else { m_min = glm::min(m_min, lo); m_max = glm::max(m_max, hi); }

        m_parts.push_back(std::move(part));
    }
    std::cout << "[Model] " << m_name << " : parts " << m_parts.size() << "\n";
    return !m_parts.empty();
}

bool Model::hasMovingParts() const
{
    for (const Part& p : m_parts)
        if (p.speed != 0.0f && glm::length(p.axis) > 0.0f) return true;
    return false;
}

void Model::update(float dt)
{
    // 재생을 누르면 약 0.7초에 걸쳐 최고 속도까지, 멈추면 서서히 멈춤 (프레임 수와 무관)
    float target = m_playing ? 1.0f : 0.0f;
    m_speedFactor += (target - m_speedFactor) * (1.0f - std::exp(-dt * 4.0f));

    for (Part& p : m_parts) {
        if (p.speed == 0.0f) continue;
        p.angle = std::fmod(p.angle + p.speed * m_speedFactor * dt, 360.0f);
    }
}

void Model::draw(Shader& shader, bool bindMaterials) const
{
    GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
    if (doubleSided) glDisable(GL_CULL_FACE);

    for (const Part& p : m_parts) {
        glm::mat4 m = glm::translate(transform, p.pivot);
        if (glm::length(p.axis) > 0.0f)
            m = glm::rotate(m, glm::radians(p.angle), p.axis);
        shader.setMat4("uModel", m);
        shader.setMat3("uNormalMatrix", glm::transpose(glm::inverse(glm::mat3(m))));

        for (const SubMesh& s : p.subs) {
            if (bindMaterials) {
                s.diffuse->bind(0);
                shader.setInt("uMaterial.diffuseMap", 0);
                s.roughness->bind(1);
                shader.setInt("uMaterial.roughnessMap", 1); // 셰이더에 아직 없으면 무시됨 (A 12주차)
                s.normal->bind(2);
                shader.setInt("uMaterial.normalMap", 2);
                shader.setVec3("uMaterial.tint", s.tint);
            }
            s.mesh->draw();
        }
    }

    if (doubleSided && cullWasOn) glEnable(GL_CULL_FACE);
}

Box2D Model::footprint(float pad) const
{
    // 경계 상자의 바닥 네 모서리를 transform 으로 옮긴 뒤 XZ 범위를 구함 (회전돼 있어도 감싸도록)
    float xs[2] = { m_min.x, m_max.x }, zs[2] = { m_min.z, m_max.z };
    Box2D b{ 1e9f, -1e9f, 1e9f, -1e9f };
    for (float x : xs)
        for (float z : zs) {
            glm::vec3 w = glm::vec3(transform * glm::vec4(x, 0.0f, z, 1.0f));
            b.minX = std::min(b.minX, w.x); b.maxX = std::max(b.maxX, w.x);
            b.minZ = std::min(b.minZ, w.z); b.maxZ = std::max(b.maxZ, w.z);
        }
    b.minX -= pad; b.maxX += pad; b.minZ -= pad; b.maxZ += pad;
    return b;
}

void Model::worldBounds(glm::vec3& outMin, glm::vec3& outMax) const
{
    outMin = glm::vec3(1e9f);
    outMax = glm::vec3(-1e9f);
    for (int i = 0; i < 8; ++i) {
        glm::vec3 c((i & 1) ? m_max.x : m_min.x, (i & 2) ? m_max.y : m_min.y, (i & 4) ? m_max.z : m_min.z);
        glm::vec3 w = glm::vec3(transform * glm::vec4(c, 1.0f));
        outMin = glm::min(outMin, w);
        outMax = glm::max(outMax, w);
    }
}
