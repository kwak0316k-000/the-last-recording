// Exhibit.cpp
#include "Exhibit.h"
#include "Shader.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <glm/gtc/matrix_transform.hpp>

bool Exhibit::load(const std::string& dir) {
    std::ifstream f(dir + "/parts.txt");
    if (!f) { std::cerr << "[EXHIBIT] cannot open parts.txt in: " << dir << "\n"; return false; }
    name = dir.substr(dir.find_last_of("/\\") + 1);

    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        Part p;
        std::string file;
        ss >> p.name >> file >> p.pivot.x >> p.pivot.y >> p.pivot.z
           >> p.axis.x >> p.axis.y >> p.axis.z >> p.speed;
        if (!ss) { std::cerr << "[EXHIBIT] bad line: " << line << "\n"; continue; }
        if (!p.mesh.load(dir + "/" + file)) return false;
        parts.push_back(std::move(p));
    }
    std::cout << "[EXHIBIT] " << name << " : parts " << parts.size() << "\n";
    return !parts.empty();
}

void Exhibit::update(float dt) {
    // 재생을 누르면 약 0.7초에 걸쳐 최고 속도까지, 멈추면 서서히 멈춤
    float target = playing ? 1.0f : 0.0f;
    float k = 1.0f - std::exp(-dt * 4.0f);
    speedFactor += (target - speedFactor) * k;

    for (auto& p : parts) {
        if (p.speed == 0.0f) continue;
        p.angle = std::fmod(p.angle + p.speed * speedFactor * dt, 360.0f);
    }
}

void Exhibit::draw(Shader& shader) const {
    for (const auto& p : parts) {
        glm::mat4 m = glm::translate(transform, p.pivot);
        if (glm::length(p.axis) > 0.0f)
            m = glm::rotate(m, glm::radians(p.angle), glm::normalize(p.axis));
        shader.setMat4("uModel", m);
        p.mesh.draw(shader);
    }
}

void Exhibit::destroy() {
    for (auto& p : parts) p.mesh.destroy();
    parts.clear();
}
