#pragma once
// Model (B): 전시품·소품 하나 = 부품들(몸체 + 움직이는 부품) + 재생 상태
//
// assets/exhibits/<이름>/parts.txt 를 읽는다. 한 줄 형식:
//   부품이름  파일.obj  pivotX pivotY pivotZ  axisX axisY axisZ  속도(도/초)  [움직임]
// - 각 OBJ는 회전 중심(pivot)이 원점에 오도록 저장되어 있다 (tools/gltf2obj.py로 변환).
// - 부품의 모델 행렬 = transform * translate(pivot) * rotate(angle, axis)
// - axis 가 (0,0,0) 이면 움직이지 않는 부품 (테이블 같은 소품은 body 하나뿐)
//
// [움직임] (13주차, 줄 끝에 생략 가능. 생략하면 spin)
//   spin                       재생 중 속도(도/초)로 계속 회전 (턴테이블 판, 시곗바늘, 톱니)
//   swing 진폭(도) 주기(초)     좌우로 흔들림 (괘종시계 진자). 멈추면 서서히 멈춤
//   keys loop|once 시간:각도 ...   정해진 시간표대로 회전 (사이는 부드럽게 보간)
//   move loop|once 시간:x,y,z ...  정해진 시간표대로 이동 (미터, 모델 기준 좌표)
//     loop: 재생 중 반복 (전화 다이얼 돌았다 돌아오기). 멈추면 0 으로 서서히 돌아감
//     once: 재생하면 끝까지 한 번 진행하고 그 자세 유지, 정지하면 거꾸로 되감김
//           (오르골 뚜껑 열기, 턴테이블 톤암, 카세트 문 열기·테이프 넣기)
#include "Camera.h"   // Box2D
#include "Mesh.h"
#include "Texture.h"

#include <glm/glm.hpp>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Shader;

class Model {
public:
    glm::mat4 transform{ 1.0f };  // 방 안에서의 위치/회전/크기
    bool doubleSided = true;      // 원본 glTF 재질이 양면(doubleSided) → 그릴 때 back-face culling 끔
    float emissiveScale = 1.0f;   // (14주차) 발광 세기 배율 (랜턴 전구가 복도 전구 깜빡임을 따라가게)

    bool load(const std::string& dir);            // 예: "assets/exhibits/gramophone"
    void update(float dt);                        // 재생 중이면 부품 회전
    // bindMaterials=false 이면 형상만 그림 (shadow depth 패스용, Room::draw 와 같은 규칙)
    void draw(Shader& shader, bool bindMaterials) const;

    void setPlaying(bool p) { m_playing = p; }
    void togglePlay() { m_playing = !m_playing; }
    bool isPlaying() const { return m_playing; }
    bool hasMovingParts() const;
    // 알파로 잘라내는 재질(거미줄 등)이 있는지. 있으면 그림자 패스에서 뺌 (깊이 셰이더는 알파를 모름)
    bool hasCutout() const;
    // 부품의 지금 이동량 (move). 없는 부품이면 (0,0,0)
    glm::vec3 partOffset(const std::string& part) const;

    // (B, 전화 통화) once 시간표를 밖에서 조절 / 부품 숨기기
    float sequenceTime() const { return m_seqTime; }
    float sequenceEnd() const { return m_seqEnd; }
    void setSequenceTime(float t);
    void setManualSequence(bool manual) { m_manualSeq = manual; }   // true: 재생 중에도 시간표가 저절로 안 흐름
    void setPartAngle(const std::string& part, float deg);          // spin 속도 0 인 부품을 직접 돌리기 (전화 다이얼)
    void setPartVisible(const std::string& part, bool visible);

    const std::string& name() const { return m_name; }
    glm::vec3 position() const { return glm::vec3(transform[3]); }
    // 모델 기준 경계 상자 (모든 부품, 회전 전)
    glm::vec3 localMin() const { return m_min; }
    glm::vec3 localMax() const { return m_max; }
    // 바닥(XZ)에서 차지하는 영역 + pad 만큼 넓힌 사각형 → 걷기 영역에서 막을 때 사용
    Box2D footprint(float pad) const;
    // 월드 좌표 경계 상자 (경계 상자 8개 모서리를 transform 으로 옮겨서 감싼 상자) → 조준(광선) 검사용
    void worldBounds(glm::vec3& outMin, glm::vec3& outMax) const;

private:
    struct SubMesh {
        std::unique_ptr<Mesh> mesh;
        std::shared_ptr<Texture> diffuse;     // 텍스처 유닛 0: uMaterial.diffuseMap
        std::shared_ptr<Texture> roughness;   // 텍스처 유닛 1: uMaterial.roughnessMap (G = 거칠기)
        std::shared_ptr<Texture> normal;      // 텍스처 유닛 2: uMaterial.normalMap (13주차 Normal mapping)
        glm::vec3 tint{ 1.0f };
        float alphaCutoff = 0.0f;             // >0: 알파 잘라내기 (거미줄). 그림자 패스에서는 안 그림
        glm::vec3 emissive{ 0.0f };           // 스스로 빛나 보이는 색 (MTL Ke)
    };
    struct Part {
        std::string name;
        std::vector<SubMesh> subs;
        glm::vec3 pivot{ 0.0f };
        glm::vec3 axis{ 0.0f };
        float speed = 0.0f;   // 도/초
        float angle = 0.0f;   // 현재 각도(도)
        glm::vec3 offset{ 0.0f }; // 현재 이동량 (move)
        bool visible = true;      // false 면 안 그림 (전화 수화기를 들었을 때)

        enum class Motion { Spin, Swing, Keys, Move } motion = Motion::Spin;
        float swingAmp = 0.0f, swingPeriod = 1.0f;
        bool loop = false;
        std::vector<std::pair<float, glm::vec3>> keys;   // (시간, 값). Keys 는 값.x = 각도
        bool moves() const;
    };
    static bool parseMotion(std::istream& ss, Part& part);   // parts.txt 줄 끝의 [움직임]
    static glm::vec3 sampleKeys(const std::vector<std::pair<float, glm::vec3>>& keys, float t);

    std::shared_ptr<Texture> texture(const std::string& path, const glm::vec3& fallback);

    std::string m_name;
    std::vector<Part> m_parts;
    std::map<std::string, std::shared_ptr<Texture>> m_textures; // 같은 텍스처는 한 번만 읽기
    glm::vec3 m_min{ 0.0f }, m_max{ 0.0f };
    bool m_playing = false;
    float m_speedFactor = 0.0f; // 0~1, 재생/정지 때 부드럽게 가속·감속
    float m_time = 0.0f;        // 재생 시간 (swing, loop 용)
    float m_seqTime = 0.0f;     // once 시간표 위치: 재생 중엔 앞으로, 정지하면 뒤로
    float m_seqEnd = 0.0f;      // once 시간표 중 가장 긴 것
    bool m_manualSeq = false;
};
