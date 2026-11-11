# The Last Recording: 버려진 음향 박물관 (팀 Pixelz)

컴퓨터그래픽스 기말 프로젝트. 공포 컨셉의 1인칭 가상 박물관이에요.
이 문서는 **Visual Studio에서 프로젝트를 세팅하고 실행하는 방법**을 정리한 거예요.

---

## 1. 필요한 것

| 항목 | 내용 |
|---|---|
| IDE | Visual Studio 2019 또는 2022 ("C++를 사용한 데스크톱 개발" 워크로드) |
| 플랫폼 | **x64** (Debug / Release 둘 다 가능) |
| OpenGL | 3.3 Core 이상을 지원하는 그래픽 드라이버 |
| GLFW | 3.3 이상 (Windows 64-bit 미리 빌드된 버전) |
| GLAD | OpenGL 3.3용 (glad 1, `gladLoadGLLoader` 쓰는 버전) |
| GLM | 헤더만 있으면 됨 |
| Dear ImGui | `imgui*.cpp` + 백엔드 `imgui_impl_glfw`, `imgui_impl_opengl3` |
| stb_image | 저장소에 포함됨 (`src/vendor/stb_image.h`), 따로 설치 필요 없음 |

> 수업 실습 프로젝트(GLFW, GLAD, GLM, ImGui가 이미 설정된 것)가 있으면 **2-A**만 따라 하면 돼요.

---

## 2-A. 수업 실습 프로젝트를 복사해서 쓰는 경우 (추천)

### 폴더 구조
실습 프로젝트 폴더를 통째로 복사한 뒤, 저장소의 `src`, `shaders`, `assets`를 **`.vcxproj`가 있는 폴더**에 넣어요.

```
프로젝트폴더/
  example.vcxproj        ← 실습 프로젝트 파일 (이름은 달라도 됨)
  glad.c                 ← 실습 환경에 원래 있던 것
  imgui/                 ← ImGui 소스 + 백엔드 파일 (imgui.h, imgui_impl_glfw.h ... 가 이 폴더에 바로 있음)
  src/                   ← 저장소에서 복사
  shaders/               ← 저장소에서 복사
  assets/                ← 저장소에서 복사
```

### 순서
1. 솔루션 탐색기에서 실습 때 쓰던 **기존 `main.cpp`를 우클릭 → 제거**해요. (`main()`이 두 개면 빌드 실패)
   - `glad.c`, `imgui*.cpp` 파일은 그대로 둬요.
2. **소스 파일 우클릭 → 추가 → 기존 항목** → `src` 폴더에서 `.cpp`, `.h` 파일을 **전부 선택**해서 추가해요.
   - `src/vendor` 폴더 안의 파일은 추가하지 않아도 돼요.
3. 프로젝트 우클릭 → **속성 → 디버깅 → 작업 디렉터리**가 `$(ProjectDir)`인지 확인해요. (기본값)
4. **빌드 → 솔루션 다시 빌드** → 성공하면 **F5**.

창 제목이 **"The Last Recording"**으로 뜨면 성공이에요.
> 실행했는데 예전 실습 화면이 뜨면 빌드가 실패해서 옛날 exe가 실행된 거예요. **빌드 → 솔루션 정리** 후 다시 빌드하고 오류 목록을 확인하세요.

---

## 2-B. 새 프로젝트를 처음부터 만드는 경우

1. VS에서 **빈 프로젝트(C++)** 생성, 플랫폼 **x64**.
2. 위 2-A의 폴더 구조대로 `src`, `shaders`, `assets`, `imgui`, `glad.c`를 배치하고, `.cpp` 파일을 전부 프로젝트에 추가해요.
   - `glad.c`, `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp`, `imgui_impl_glfw.cpp`, `imgui_impl_opengl3.cpp`, 그리고 `src/*.cpp`
3. 프로젝트 속성 (구성: **모든 구성**, 플랫폼: **x64**)
   - **C/C++ → 일반 → 추가 포함 디렉터리**: GLFW `include`, GLAD `include`(안에 `glad/`, `KHR/`가 있는 폴더), GLM 폴더
   - **링커 → 일반 → 추가 라이브러리 디렉터리**: GLFW `lib-vc2022` (VS 버전에 맞는 폴더)
   - **링커 → 입력 → 추가 종속성**: `glfw3.lib; opengl32.lib;` 추가
   - **C/C++ → 언어 → C++ 언어 표준**: C++14 이상 (기본값이면 OK)
4. 2-A의 3~4단계와 같아요.

---

## 3. 조작법

| 키 | 동작 |
|---|---|
| W A S D | 이동 |
| Shift | 달리기 |
| 마우스 | 시점 회전 |
| ESC 또는 Tab | 마우스 커서 해제 (ImGui 창 조작용) / 다시 누르면 시점 조작 |
| 화면 클릭 | 커서가 풀린 상태에서 다시 시점 조작으로 |
| 창 X 버튼 / Alt+F4 | 종료 |

왼쪽 위 **Debug 창**: FPS, 카메라 위치, 마우스 감도·이동 속도·FOV 슬라이더, 임시 조명 on/off, 시작 위치로 돌아가기.

---

## 4. 자주 나는 문제

| 증상 | 원인 / 해결 |
|---|---|
| 에러가 수백 개, `C4819 현재 코드 페이지(949)에서 표시할 수 없는 문자` 경고 | 소스 파일 인코딩 문제. `src`의 `.cpp/.h`는 **UTF-8 (BOM 있음)**으로 저장돼 있어야 해요. 파일을 수정·저장할 때 인코딩이 바뀌지 않게 주의 (VS: 파일 → 다른 이름으로 저장 → 저장 버튼 옆 ▼ → 인코딩하여 저장 → "유니코드(서명 있는 UTF-8) - 코드 페이지 65001") |
| `imgui.h`를 열 수 없음 | ImGui가 `프로젝트폴더/imgui/`에 없는 경우. 위치가 다르면 `src/main.cpp`, `src/UI.cpp`의 imgui include 줄을 실제 위치에 맞게 고치거나, ImGui 폴더(와 백엔드 폴더)를 추가 포함 디렉터리에 넣어요 |
| `glad/glad.h` 또는 `GLFW/glfw3.h`를 열 수 없음 | 추가 포함 디렉터리 설정 확인 (2-B 3번) |
| `gladLoadGLLoader`를 찾을 수 없음 | glad 2 버전을 쓰는 경우. `main.cpp`의 해당 줄을 `gladLoadGL(glfwGetProcAddress)`로 바꿔요 |
| `stbi_...` 이미 정의됨 (링크 에러) | 프로젝트에 다른 stb_image 구현이 이미 있는 경우. `src/stb_image_impl.cpp`를 프로젝트에서 제거 |
| 창이 까맣고 콘솔에 `[Shader] cannot open file` | `shaders` 폴더 위치 또는 작업 디렉터리 확인 (`.vcxproj` 옆에 있어야 함) |
| 벽이 단색이고 콘솔에 `[Texture] load failed` | `assets/textures` 폴더 위치 확인 (단색이어도 실행은 됨) |
| 마우스는 되는데 WASD가 안 먹음 | 한글 입력 상태 문제. 창을 클릭하고 **한/영 키**로 영어로 바꿔요 |
| 셰이더 컴파일 에러 | 셰이더 파일(`.vert`, `.frag`)에 한글을 넣으면 일부 드라이버에서 에러가 나요. **셰이더 주석은 영어로만** |

---

## 5. 코드 구조

```
src/
  main.cpp              창, 메인 루프, 입력 처리
  Shader.h/.cpp         셰이더 로드·컴파일, uniform setter
  Mesh.h/.cpp           정점 형식(Vertex) 정의 + VAO/VBO/EBO   ← 공유
  Texture.h/.cpp        stb_image 텍스처 로드 (실패 시 단색 대체)
  Camera.h/.cpp         1인칭 카메라 + 걸을 수 있는 영역(벽 충돌)
  Room.h/.cpp           복도 + 전시실 메쉬 생성, 치수 상수(RoomDims)
  Scene.h/.cpp          방 그리기 + 전시품 자리(TODO(B))
  UI.h/.cpp             ImGui 디버그 창
  ImGuiIncludes.h       ImGui 헤더 include 모음
  stb_image_impl.cpp    stb_image 구현부 (프로젝트에 딱 하나만)
  vendor/stb_image.h
shaders/
  basic.vert / basic.frag
assets/
  textures/             Poly Haven 텍스처 (CC0)
  CREDITS.md            외부 에셋 출처
```

### 오브젝트·인터랙션 작업과 맞물리는 부분
- **정점 형식 고정**: `Mesh.h`의 `Vertex` = `position, normal, uv, tangent` (location 0~3).
  모델 로더도 이 형식으로 채워서 `Mesh`를 만들면 돼요. (Assimp: `aiProcess_Triangulate | aiProcess_CalcTangentSpace`)
- **전시품 로딩/그리기 자리**: `Scene.cpp`의 `TODO(B)` 주석.
- **셰이더 uniform**: `uModel`, `uNormalMatrix`(= `transpose(inverse(mat3(model)))`),
  `uMaterial.diffuseMap`(텍스처 유닛 0), `uMaterial.tint`.

### 좌표계 (1 unit = 1m)
- **+X** = 평면도 오른쪽 (복도 → 전시실 방향), **-Z** = 평면도 위쪽, **+Y** = 위
- 기본 치수: 전시실 x 0 ~ 10, z -4 ~ 4, 높이 3.5 / 복도는 전시실 왼쪽(x < 0)
  - 위쪽 벽 z = -4 (턴테이블, 축음기, 괘종시계)
  - 오른쪽 벽 x = 10 (다이얼 전화기)
  - 아래쪽 벽 z = +4 (카세트 플레이어, 오르골)
- 치수를 바꾸려면 `src/Room.h`의 `RoomDims` 숫자만 바꾸면 벽·충돌·시작 위치가 같이 바뀌어요.
  (실제 값은 `Room.h`를 기준으로 확인)

---

## 6. 에셋 출처
`assets/CREDITS.md` 참고. 텍스처는 Poly Haven (CC0).
