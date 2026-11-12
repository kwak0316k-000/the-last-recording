#pragma once
// Shader 클래스 (A)
// - 파일에서 vertex/fragment 셰이더를 읽어 컴파일·링크
// - 컴파일/링크 에러는 콘솔에 출력
// - uniform setter 제공 (위치는 캐시해서 매 프레임 glGetUniformLocation 호출을 줄임)
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

class Shader {
public:
    Shader() = default;
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // 성공하면 true. 실패해도 프로그램은 계속 돌 수 있게 false만 반환한다.
    bool load(const std::string& vertPath, const std::string& fragPath);

    void use() const { glUseProgram(m_id); }
    GLuint id() const { return m_id; }
    bool isValid() const { return m_id != 0; }

    void setBool(const std::string& name, bool v);
    void setInt(const std::string& name, int v);
    void setFloat(const std::string& name, float v);
    void setVec2(const std::string& name, const glm::vec2& v);
    void setVec3(const std::string& name, const glm::vec3& v);
    void setVec4(const std::string& name, const glm::vec4& v);
    void setMat3(const std::string& name, const glm::mat3& m);
    void setMat4(const std::string& name, const glm::mat4& m);

private:
    GLint location(const std::string& name);

    GLuint m_id = 0;
    std::unordered_map<std::string, GLint> m_locationCache;
};
