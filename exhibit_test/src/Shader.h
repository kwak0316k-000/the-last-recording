// Shader.h - 셰이더 파일을 읽어 컴파일/링크하는 작은 클래스
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

class Shader {
public:
    GLuint id = 0;

    bool load(const std::string& vertPath, const std::string& fragPath) {
        std::string vs = readFile(vertPath), fs = readFile(fragPath);
        if (vs.empty() || fs.empty()) return false;
        GLuint v = compile(GL_VERTEX_SHADER, vs, vertPath);
        GLuint f = compile(GL_FRAGMENT_SHADER, fs, fragPath);
        if (!v || !f) return false;
        id = glCreateProgram();
        glAttachShader(id, v); glAttachShader(id, f);
        glLinkProgram(id);
        glDeleteShader(v); glDeleteShader(f);
        GLint ok; glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[2048]; glGetProgramInfoLog(id, sizeof(log), nullptr, log);
            std::cerr << "[SHADER] link failed:\n" << log << "\n";
            return false;
        }
        return true;
    }
    void use() const { glUseProgram(id); }

    void setInt(const char* n, int v)               { glUniform1i(glGetUniformLocation(id, n), v); }
    void setFloat(const char* n, float v)           { glUniform1f(glGetUniformLocation(id, n), v); }
    void setVec3(const char* n, const glm::vec3& v) { glUniform3fv(glGetUniformLocation(id, n), 1, glm::value_ptr(v)); }
    void setMat4(const char* n, const glm::mat4& m) { glUniformMatrix4fv(glGetUniformLocation(id, n), 1, GL_FALSE, glm::value_ptr(m)); }

private:
    static std::string readFile(const std::string& p) {
        std::ifstream f(p);
        if (!f) { std::cerr << "[SHADER] cannot open: " << p << "  (check the working directory)\n"; return {}; }
        std::stringstream ss; ss << f.rdbuf(); return ss.str();
    }
    static GLuint compile(GLenum type, const std::string& src, const std::string& name) {
        GLuint s = glCreateShader(type);
        const char* c = src.c_str();
        glShaderSource(s, 1, &c, nullptr);
        glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[2048]; glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[SHADER] compile failed (" << name << "):\n" << log << "\n";
            glDeleteShader(s); return 0;
        }
        return s;
    }
};
