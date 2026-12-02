#include "ObjLoader.h"
#include "Resource.h"

#include <sstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <unordered_map>

namespace {

std::string dirOf(const std::string& path)
{
    size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? std::string() : path.substr(0, p + 1);
}

std::string trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// "map_Kd -o 1 1 1 textures/a.png" 처럼 옵션이 붙어도 마지막 토큰(파일명)만 쓴다
std::string lastToken(const std::string& s)
{
    std::string t = trim(s);
    size_t p = t.find_last_of(" \t");
    return p == std::string::npos ? t : t.substr(p + 1);
}

// relDir: 텍스처 경로 앞에 붙일 폴더 (resolvePath 하기 전의 상대 경로 기준)
void loadMTL(const std::string& relPath, std::vector<ObjMaterial>& mats)
{
    std::ifstream f(resolvePath(relPath));
    if (!f) { std::cerr << "[OBJ] cannot open MTL: " << relPath << "\n"; return; }
    std::string dir = dirOf(relPath), line;
    ObjMaterial* cur = nullptr;
    while (std::getline(f, line)) {
        size_t hash = line.find('#');            // 줄 끝 주석 제거 ("map_Pr a.jpg  # 설명")
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = trim(line);
        if (line.empty()) continue;
        if (line.rfind("newmtl ", 0) == 0) {
            mats.push_back(ObjMaterial{});
            cur = &mats.back();
            cur->name = trim(line.substr(7));
        } else if (!cur) {
            continue;
        } else if (line.rfind("Kd ", 0) == 0) {
            std::sscanf(line.c_str() + 3, "%f %f %f", &cur->kd.x, &cur->kd.y, &cur->kd.z);
        } else if (line.rfind("map_Kd ", 0) == 0) {
            cur->diffuseMap = dir + lastToken(line.substr(7));
        } else if (line.rfind("norm ", 0) == 0) {
            cur->normalMap = dir + lastToken(line.substr(5));
        } else if (line.rfind("map_Bump ", 0) == 0 && cur->normalMap.empty()) {
            cur->normalMap = dir + lastToken(line.substr(9));
        } else if (line.rfind("map_Pr ", 0) == 0) {
            cur->roughnessMap = dir + lastToken(line.substr(7));
        } else if (line.rfind("Ke ", 0) == 0) {
            std::istringstream ks(line.substr(3));
            ks >> cur->ke.x >> cur->ke.y >> cur->ke.z;
        } else if (line.rfind("alpha_cutoff ", 0) == 0) {
            cur->alphaCutoff = std::stof(lastToken(line.substr(13)));
        }
    }
}

// OBJ 인덱스는 1부터 시작하고, 음수면 뒤에서부터 센다
int fixIndex(long i, size_t n) { return i > 0 ? int(i - 1) : (i < 0 ? int(n + i) : -1); }

struct Key {
    int v, t, n;
    bool operator==(const Key& o) const { return v == o.v && t == o.t && n == o.n; }
};
struct KeyHash {
    size_t operator()(const Key& k) const
    {
        return (size_t(k.v) * 73856093u) ^ (size_t(k.t) * 19349663u) ^ (size_t(k.n) * 83492791u);
    }
};

// 삼각형의 두 변과 UV 차이로 tangent(UV의 u 증가 방향)를 구하고, 법선과 직교하게 정리
void computeTangents(ObjData& d)
{
    std::vector<glm::vec3> tan(d.vertices.size(), glm::vec3(0.0f));
    for (const ObjSubMesh& sm : d.subMeshes) {
        const std::vector<unsigned int>& idx = sm.indices;
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const Vertex& a = d.vertices[idx[i]];
            const Vertex& b = d.vertices[idx[i + 1]];
            const Vertex& c = d.vertices[idx[i + 2]];
            glm::vec3 e1 = b.position - a.position, e2 = c.position - a.position;
            glm::vec2 d1 = b.uv - a.uv, d2 = c.uv - a.uv;
            float det = d1.x * d2.y - d2.x * d1.y;
            if (std::fabs(det) < 1e-12f) continue;           // UV가 찌그러진 삼각형은 건너뜀
            glm::vec3 t = (e1 * d2.y - e2 * d1.y) / det;
            tan[idx[i]] += t; tan[idx[i + 1]] += t; tan[idx[i + 2]] += t;
        }
    }
    for (size_t i = 0; i < d.vertices.size(); ++i) {
        glm::vec3 n = d.vertices[i].normal;
        glm::vec3 t = tan[i] - n * glm::dot(n, tan[i]);      // Gram-Schmidt
        float len = glm::length(t);
        if (len < 1e-8f) {                                    // UV가 없으면 법선과 수직인 아무 벡터
            t = std::fabs(n.x) < 0.9f ? glm::cross(n, glm::vec3(1, 0, 0)) : glm::cross(n, glm::vec3(0, 1, 0));
            len = glm::length(t);
        }
        d.vertices[i].tangent = t / len;
    }
}

} // namespace

bool loadOBJ(const std::string& path, ObjData& out)
{
    std::ifstream f(resolvePath(path));
    if (!f) { std::cerr << "[OBJ] cannot open file: " << path << "\n"; return false; }

    std::vector<glm::vec3> P, N;
    std::vector<glm::vec2> T;
    std::unordered_map<Key, unsigned int, KeyHash> cache;
    std::map<int, std::vector<unsigned int>> byMaterial;   // 재질별로 삼각형을 모음
    std::map<std::string, int> matIndex;
    int curMat = -1;
    out = ObjData{};

    std::string line, dir = dirOf(path);
    while (std::getline(f, line)) {
        const char* s = line.c_str();
        while (*s == ' ' || *s == '\t') ++s;
        if (s[0] == 'v' && s[1] == ' ') {
            glm::vec3 v; char* e;
            v.x = std::strtof(s + 2, &e); v.y = std::strtof(e, &e); v.z = std::strtof(e, &e);
            P.push_back(v);
        } else if (s[0] == 'v' && s[1] == 't') {
            glm::vec2 v; char* e;
            v.x = std::strtof(s + 3, &e); v.y = std::strtof(e, &e);
            T.push_back(v);
        } else if (s[0] == 'v' && s[1] == 'n') {
            glm::vec3 v; char* e;
            v.x = std::strtof(s + 3, &e); v.y = std::strtof(e, &e); v.z = std::strtof(e, &e);
            N.push_back(v);
        } else if (s[0] == 'f' && s[1] == ' ') {
            // "a/b/c", "a//c", "a/b", "a" 모두 지원. 사각형 이상은 부채꼴로 삼각형 분할
            std::vector<unsigned int> poly;
            const char* p = s + 2;
            while (*p) {
                while (*p == ' ' || *p == '\t') ++p;
                if (!*p || *p == '\r' || *p == '\n') break;
                char* e;
                long vi = std::strtol(p, &e, 10), ti = 0, ni = 0;
                p = e;
                if (*p == '/') {
                    ++p;
                    if (*p != '/') { ti = std::strtol(p, &e, 10); p = e; }
                    if (*p == '/') { ++p; ni = std::strtol(p, &e, 10); p = e; }
                }
                Key k{ fixIndex(vi, P.size()), fixIndex(ti, T.size()), fixIndex(ni, N.size()) };
                if (k.v < 0 || k.v >= int(P.size())) { std::cerr << "[OBJ] bad vertex index: " << line << "\n"; return false; }
                auto it = cache.find(k);
                if (it == cache.end()) {
                    Vertex vx{};
                    vx.position = P[k.v];
                    if (k.t >= 0 && k.t < int(T.size())) vx.uv = T[k.t];
                    if (k.n >= 0 && k.n < int(N.size())) vx.normal = N[k.n];
                    unsigned int id = unsigned(out.vertices.size());
                    out.vertices.push_back(vx);
                    it = cache.emplace(k, id).first;
                }
                poly.push_back(it->second);
                while (*p && *p != ' ' && *p != '\t') ++p;
            }
            std::vector<unsigned int>& dst = byMaterial[curMat];
            for (size_t i = 1; i + 1 < poly.size(); ++i) {
                dst.push_back(poly[0]); dst.push_back(poly[i]); dst.push_back(poly[i + 1]);
            }
        } else if (std::strncmp(s, "usemtl", 6) == 0) {
            std::string name = trim(std::string(s + 6));
            auto it = matIndex.find(name);
            curMat = it == matIndex.end() ? -1 : it->second;
            if (it == matIndex.end()) std::cerr << "[OBJ] material not in MTL: " << name << "\n";
        } else if (std::strncmp(s, "mtllib", 6) == 0) {
            loadMTL(dir + trim(std::string(s + 6)), out.materials);
            for (size_t i = 0; i < out.materials.size(); ++i) matIndex[out.materials[i].name] = int(i);
        }
    }
    if (out.vertices.empty()) { std::cerr << "[OBJ] no vertices: " << path << "\n"; return false; }

    for (auto& kv : byMaterial) {
        ObjSubMesh sm;
        sm.material = kv.first;
        sm.indices = std::move(kv.second);
        out.subMeshes.push_back(std::move(sm));
    }

    // 파일에 법선이 없으면 면 법선으로 만들어 줌
    if (N.empty()) {
        for (const ObjSubMesh& sm : out.subMeshes)
            for (size_t i = 0; i + 2 < sm.indices.size(); i += 3) {
                Vertex& a = out.vertices[sm.indices[i]];
                Vertex& b = out.vertices[sm.indices[i + 1]];
                Vertex& c = out.vertices[sm.indices[i + 2]];
                glm::vec3 fn = glm::cross(b.position - a.position, c.position - a.position);
                a.normal += fn; b.normal += fn; c.normal += fn;
            }
        for (Vertex& v : out.vertices) v.normal = glm::normalize(v.normal);
    }
    computeTangents(out);

    out.bboxMin = out.bboxMax = out.vertices[0].position;
    for (const Vertex& v : out.vertices) {
        out.bboxMin = glm::min(out.bboxMin, v.position);
        out.bboxMax = glm::max(out.bboxMax, v.position);
    }
    std::cout << "[OBJ] " << path << " : verts " << out.vertices.size()
              << ", materials " << out.subMeshes.size() << "\n";
    return true;
}
