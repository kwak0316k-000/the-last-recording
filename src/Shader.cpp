#include "Shader.h"
#include "Resource.h"

#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

bool readFile(const std::string& path, std::string& out)
{
    std::string resolved = resolvePath(path);
    std::ifstream file(resolved);
    if (!file.is_open()) {
        std::cerr << "[Shader] cannot open file: " << path << "\n";
        return false;
    }
    std::stringstream ss;
    ss << file.rdbuf();
    out = ss.str();
    return true;
}

GLuint compile(GLenum type, const std::string& source, const std::string& path)
{
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "[Shader] compile error (" << path << ")\n" << log << "\n";
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

} // namespace

Shader::~Shader()
{
    if (m_id) glDeleteProgram(m_id);
}

bool Shader::load(const std::string& vertPath, const std::string& fragPath)
{
    std::string vertSrc, fragSrc;
    if (!readFile(vertPath, vertSrc) || !readFile(fragPath, fragSrc)) return false;

    GLuint vs = compile(GL_VERTEX_SHADER, vertSrc, vertPath);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragSrc, fragPath);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "[Shader] link error (" << vertPath << ", " << fragPath << ")\n" << log << "\n";
        glDeleteProgram(program);
        return false;
    }

    if (m_id) glDeleteProgram(m_id);
    m_id = program;
    m_locationCache.clear();
    return true;
}

GLint Shader::location(const std::string& name)
{
    auto it = m_locationCache.find(name);
    if (it != m_locationCache.end()) return it->second;
    // 셰이더에서 쓰이지 않아 최적화로 사라진 uniform은 -1 → glUniform* 이 무시하므로 안전
    GLint loc = glGetUniformLocation(m_id, name.c_str());
    m_locationCache[name] = loc;
    return loc;
}

void Shader::setBool(const std::string& name, bool v) { glUniform1i(location(name), v ? 1 : 0); }
void Shader::setInt(const std::string& name, int v) { glUniform1i(location(name), v); }
void Shader::setFloat(const std::string& name, float v) { glUniform1f(location(name), v); }
void Shader::setVec2(const std::string& name, const glm::vec2& v) { glUniform2fv(location(name), 1, glm::value_ptr(v)); }
void Shader::setVec3(const std::string& name, const glm::vec3& v) { glUniform3fv(location(name), 1, glm::value_ptr(v)); }
void Shader::setVec4(const std::string& name, const glm::vec4& v) { glUniform4fv(location(name), 1, glm::value_ptr(v)); }
void Shader::setMat3(const std::string& name, const glm::mat3& m) { glUniformMatrix3fv(location(name), 1, GL_FALSE, glm::value_ptr(m)); }
void Shader::setMat4(const std::string& name, const glm::mat4& m) { glUniformMatrix4fv(location(name), 1, GL_FALSE, glm::value_ptr(m)); }
