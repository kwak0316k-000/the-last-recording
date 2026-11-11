#pragma once
// 리소스 경로 도우미 (A)
// Visual Studio는 실행 시 작업 디렉터리가 설정에 따라 달라질 수 있으므로
// "shaders/basic.vert" 같은 상대 경로를 몇 군데 후보 위치에서 찾아본다.
#include <fstream>
#include <string>

inline std::string resolvePath(const std::string& relative)
{
    const char* prefixes[] = { "", "../", "../../", "../../../" };
    for (const char* p : prefixes) {
        std::string candidate = std::string(p) + relative;
        std::ifstream f(candidate, std::ios::binary);
        if (f.good()) return candidate;
    }
    return relative; // 못 찾으면 원래 경로 그대로 (호출한 쪽에서 에러 출력)
}
