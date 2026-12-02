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
        bool motionOk = false;
        try { motionOk = parseMotion(ss, part); } catch (...) { motionOk = false; }   // 숫자 형식 오류 대비
        if (!motionOk) { std::cerr << "[Model] bad motion in parts.txt: " << line << "\n"; continue; }
        if (part.motion == Part::Motion::Keys || part.motion == Part::Motion::Move) {
            if (!part.loop) m_seqEnd = std::max(m_seqEnd, part.keys.back().first);
            // 시작 자세 = 시간표의 첫 값 (예: 오르골 뚜껑은 닫힌 각도에서 시작)
            glm::vec3 v0 = part.keys.front().second;
            if (part.motion == Part::Motion::Keys) part.angle = v0.x; else part.offset = v0;
        }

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
                sub.alphaCutoff = m.alphaCutoff;
                sub.emissive = m.ke;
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

// parts.txt 줄의 속도 뒤에 오는 [움직임] 읽기. 아무것도 없으면 spin
bool Model::parseMotion(std::istream& ss, Part& part)
{
    std::string kind;
    if (!(ss >> kind) || kind == "spin" || kind[0] == '#') { part.motion = Part::Motion::Spin; return true; }
    if (kind == "swing") {
        part.motion = Part::Motion::Swing;
        return static_cast<bool>(ss >> part.swingAmp >> part.swingPeriod) && part.swingPeriod > 0.0f;
    }
    if (kind != "keys" && kind != "move") return false;
    part.motion = (kind == "keys") ? Part::Motion::Keys : Part::Motion::Move;
    std::string mode;
    if (!(ss >> mode) || (mode != "loop" && mode != "once")) return false;
    part.loop = (mode == "loop");
    // "시간:값" (keys) 또는 "시간:x,y,z" (move)
    std::string tok;
    while (ss >> tok) {
        if (tok[0] == '#') break;
        size_t c = tok.find(':');
        if (c == std::string::npos) return false;
        float t = std::stof(tok.substr(0, c));
        glm::vec3 v(0.0f);
        std::string rest = tok.substr(c + 1);
        if (part.motion == Part::Motion::Keys) v.x = std::stof(rest);
        else {
            // "x,y,z" (sscanf 는 MSVC SDL 검사에서 오류가 나서 직접 나눔)
            size_t c1 = rest.find(','), c2 = rest.find(',', c1 == std::string::npos ? c1 : c1 + 1);
            if (c1 == std::string::npos || c2 == std::string::npos) return false;
            v = glm::vec3(std::stof(rest.substr(0, c1)), std::stof(rest.substr(c1 + 1, c2 - c1 - 1)), std::stof(rest.substr(c2 + 1)));
        }
        if (!part.keys.empty() && t < part.keys.back().first) return false;   // 시간은 오름차순
        part.keys.emplace_back(t, v);
    }
    return part.keys.size() >= 2 && part.keys.back().first > 0.0f;
}

bool Model::Part::moves() const
{
    switch (motion) {
    case Motion::Spin:  return speed != 0.0f && glm::length(axis) > 0.0f;
    case Motion::Swing: return swingAmp != 0.0f && glm::length(axis) > 0.0f;
    case Motion::Keys:  return glm::length(axis) > 0.0f;
    case Motion::Move:  return true;
    }
    return false;
}

bool Model::hasCutout() const
{
    for (const Part& p : m_parts)
        for (const SubMesh& s : p.subs)
            if (s.alphaCutoff > 0.0f) return true;
    return false;
}

bool Model::hasMovingParts() const
{
    for (const Part& p : m_parts)
        if (p.moves()) return true;
    return false;
}

void Model::setSequenceTime(float t)
{
    m_seqTime = glm::clamp(t, 0.0f, m_seqEnd);
    update(0.0f);   // 자세를 바로 반영
}

glm::vec3 Model::partOffset(const std::string& part) const
{
    for (const Part& p : m_parts)
        if (p.name == part) return p.offset;
    return glm::vec3(0.0f);
}

void Model::setPartAngle(const std::string& part, float deg)
{
    for (Part& p : m_parts)
        if (p.name == part) p.angle = deg;
}

void Model::setPartVisible(const std::string& part, bool visible)
{
    for (Part& p : m_parts)
        if (p.name == part) p.visible = visible;
}

// 시간표에서 t 시점의 값 (키 사이는 smoothstep 으로 부드럽게 가속·감속)
glm::vec3 Model::sampleKeys(const std::vector<std::pair<float, glm::vec3>>& keys, float t)
{
    if (t <= keys.front().first) return keys.front().second;
    for (size_t i = 1; i < keys.size(); ++i) {
        if (t <= keys[i].first) {
            float t0 = keys[i - 1].first, t1 = keys[i].first;
            float u = (t1 > t0) ? (t - t0) / (t1 - t0) : 1.0f;
            u = u * u * (3.0f - 2.0f * u);
            return glm::mix(keys[i - 1].second, keys[i].second, u);
        }
    }
    return keys.back().second;
}

void Model::update(float dt)
{
    // 재생을 누르면 약 0.7초에 걸쳐 최고 속도까지, 멈추면 서서히 멈춤 (프레임 수와 무관)
    float target = m_playing ? 1.0f : 0.0f;
    m_speedFactor += (target - m_speedFactor) * (1.0f - std::exp(-dt * 4.0f));

    // swing·loop 용 시간: 움직이는 동안만 흐름
    if (m_speedFactor > 0.001f) m_time += dt;
    else m_time = 0.0f;
    // once 시간표: 재생 중엔 끝까지 앞으로, 정지하면 처음까지 거꾸로
    if (!m_manualSeq) m_seqTime = glm::clamp(m_seqTime + (m_playing ? dt : -dt), 0.0f, m_seqEnd);

    for (Part& p : m_parts) {
        switch (p.motion) {
        case Part::Motion::Spin:
            if (p.speed != 0.0f) p.angle = std::fmod(p.angle + p.speed * m_speedFactor * dt, 360.0f);
            break;
        case Part::Motion::Swing:
            p.angle = p.swingAmp * m_speedFactor * std::sin(6.2831853f * m_time / p.swingPeriod);
            break;
        case Part::Motion::Keys:
        case Part::Motion::Move: {
            glm::vec3 v;
            if (p.loop) {
                // 반복: 시간표를 돌리고, 멈추면 처음 값 쪽으로 서서히 돌아감
                glm::vec3 v0 = p.keys.front().second;
                float t = std::fmod(m_time, p.keys.back().first);
                v = v0 + (sampleKeys(p.keys, t) - v0) * m_speedFactor;
            } else {
                v = sampleKeys(p.keys, m_seqTime);
            }
            if (p.motion == Part::Motion::Keys) p.angle = v.x; else p.offset = v;
            break;
        }
        }
    }
}

void Model::draw(Shader& shader, bool bindMaterials) const
{
    GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
    if (doubleSided) glDisable(GL_CULL_FACE);

    for (const Part& p : m_parts) {
        if (!p.visible) continue;
        glm::mat4 m = glm::translate(transform, p.pivot + p.offset);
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
                shader.setFloat("uMaterial.alphaCutoff", s.alphaCutoff);   // 0 = 잘라내기 없음
                shader.setVec3("uMaterial.emissive", s.emissive * emissiveScale);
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
