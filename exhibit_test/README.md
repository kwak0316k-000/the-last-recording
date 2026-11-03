# 전시품 단독 테스트 (축음기)

방이 없어도 전시품 하나만 띄워서 **불러오기 + 재생 애니메이션**을 확인하는 테스트 코드예요.
Assimp 없이 **직접 만든 OBJ 로더**로 동작해요. 외부 라이브러리는 수업에서 쓰는 GLFW · GLAD · GLM · stb_image 만 써요.

## 폴더 구조

```
exhibit_test/
├─ src/
│  ├─ main.cpp        창, 카메라, 메인 루프
│  ├─ ObjLoader.h/.cpp 직접 만든 OBJ 로더 (v/vt/vn/f/usemtl/mtllib, 탄젠트 계산 포함)
│  ├─ Mesh.h/.cpp      GPU 업로드(VAO/VBO/EBO), 텍스처 읽기, 그리기
│  ├─ Exhibit.h/.cpp   전시품 = 부품들 + 재생 상태 (parts.txt 읽기, 회전 애니메이션)
│  └─ Shader.h         셰이더 파일 컴파일
├─ shaders/basic.vert, basic.frag
├─ assets/exhibits/gramophone/
│  ├─ body.obj  disc.obj  crank.obj   (몸체 / 판 / 크랭크)
│  ├─ gramophone.mtl
│  ├─ parts.txt                       (부품별 회전 중심·회전축·속도)
│  └─ textures/                       (baseColor, normal, metallicRoughness · 4096px)
└─ tools/gltf2obj.py, cfg_gramophone.json   (glTF → 부품별 OBJ 변환기)
```

## Visual Studio에 넣는 법

1. `src/` 안의 `.cpp`, `.h` 파일을 프로젝트에 추가해요 (솔루션 탐색기 › 소스 파일 › 추가 › 기존 항목).
   새 프로젝트로 따로 테스트하려면 실습 때 쓰던 프로젝트 설정(GLFW·GLAD·GLM 경로, `glad.c`)을 그대로 복사하면 돼요.
2. `stb_image.h`가 include 경로에 있어야 해요 (실습 때 쓴 파일 그대로).
   **이미 다른 .cpp에 `#define STB_IMAGE_IMPLEMENTATION`이 있으면** `Mesh.cpp` 위쪽의 같은 줄을 지워요. 한 곳에만 있어야 해요.
3. `shaders/`와 `assets/` 폴더를 **프로젝트 폴더(.vcxproj가 있는 곳)**에 복사해요.
   VS는 기본적으로 프로젝트 폴더에서 실행해요 (프로젝트 속성 › 디버깅 › 작업 디렉터리 = `$(ProjectDir)`).
4. (권장) 프로젝트 속성 › C/C++ › 명령줄 › 추가 옵션에 `/utf-8` 을 넣어요. 소스 파일은 한글 주석이 깨지지 않게 UTF-8(BOM)으로 저장되어 있어요.
5. 실행! 콘솔에 `[OBJ] ... verts ...`, `[EXHIBIT] gramophone : parts 3` 이 나오면 성공이에요.

에러가 나면 콘솔 메시지를 보면 돼요. `cannot open ...`이면 대부분 3번(작업 디렉터리) 문제예요.

## 조작

| 입력 | 동작 |
|---|---|
| 마우스 왼쪽 드래그 | 카메라가 전시품 주위를 돎 |
| 마우스 휠 | 확대 / 축소 |
| Space | 재생 / 정지 (서서히 빨라지고 서서히 멈춤) |
| ESC | 종료 |

## 핵심 아이디어: 회전 중심을 원점에 두고 저장

변환할 때 **각 부품의 회전 중심(pivot)이 원점(0,0,0)에 오도록** 꼭짓점을 옮겨서 저장했어요.
그래서 코드에서는 "제자리에서 돌리고 → 원래 위치로 옮기기"만 하면 돼요.

```cpp
// Exhibit::draw
glm::mat4 m = glm::translate(transform, p.pivot);              // 전시품 위치 → 부품 위치
m = glm::rotate(m, glm::radians(p.angle), p.axis);             // 제자리 회전
```

`parts.txt` (단위: 미터, +Y가 위):

```
body  body.obj   0.00000 0.00000  0.00000   0  0 0   0.0     ← 안 움직임
disc  disc.obj  -0.02254 0.16341 -0.01138   0 -1 0   180.0   ← 수직축, 초당 180°(30rpm)
crank crank.obj  0.10638 0.13447  0.01513  -1  0 0   160.0   ← 옆으로 난 축
```

- 크기는 **실제 높이 0.55m**로 맞췄어요. 바닥이 y=0, 가운데가 x=z=0이에요.
- 회전축과 속도는 원본 glTF에 들어 있던 애니메이션(Gramofon_Anim)에서 뽑았어요.
  원본 애니메이션과 비교했을 때 위치 오차가 0.03mm 이하예요.
- 원본의 크랭크는 빨라졌다 느려졌다 하는데, 여기서는 일정한 속도로 돌려요.

## 방에 놓을 때

`Exhibit::transform`에 방 안의 위치/회전을 넣으면 돼요. 부품은 자동으로 따라와요.

```cpp
gramophone.transform = glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, 0.8f, -3.0f))   // 받침대 위 (높이 0.8m)
                     * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0, 1, 0));
```

## 다음 단계로 이어지는 것

- **Normal mapping:** 로더가 이미 탄젠트를 계산해서 `location = 3`으로 넘겨요. `Mesh`의 `SubMesh::normalTex`에 노멀 텍스처도 이미 읽혀 있어요. 셰이더에서 TBN만 만들면 돼요.
- **피킹(오브젝트 선택):** `Mesh::bboxMin/bboxMax`가 있어서 광선-박스 교차로 시작할 수 있어요.
- **다른 전시품:** 같은 구조(`부품.obj` + `parts.txt`)로 변환하면 `main.cpp`의 `kExhibitDir`만 바꿔서 바로 테스트할 수 있어요.

## 변환기 (tools/)

```
python gltf2obj.py cfg_gramophone.json
```

numpy만 있으면 돼요. config에 부품 이름과 glTF 노드 이름, 목표 높이를 적으면 부품별 OBJ와 `parts.txt`를 만들어요.
변환기는 우리가 직접 짠 스크립트라서 라이브러리 승인 대상이 아니에요. 보고서에는 생성형 AI(Claude)로 작성했다고 적어야 해요.

## 출처

- 모델: "Old Gramophone" by KIFIR, Sketchfab, **CC BY 4.0** — 형식만 OBJ로 바꾸고 크기를 조절했어요 (변형 사실을 출처와 함께 적기).
