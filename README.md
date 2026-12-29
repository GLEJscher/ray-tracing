# Neon Alley

**[웹에서 바로 걸어 보기](https://glejscher.github.io/ray-tracing/)** (키보드와 마우스가 있는 컴퓨터용. 느리면 숫자 1을 눌러 화질을 낮추세요.)

비 온 뒤의 네온 골목, 지하철역, 달빛 정원을 걷거나 날아다니며 둘러보는 **실시간 레이 트레이서**입니다. C++와 GLSL로 만들었고, 같은 코드가 데스크톱과 웹 브라우저에서 모두 실행됩니다.

![비에 젖은 네온 골목](docs/alley.png)

## 맵

| 맵 | 볼거리 |
|---|---|
| 네온 골목 (실외) | 젖은 골목을 지나 "별밤" 건물 통로를 빠져나오면 포장마차와 거울 공이 있는 광장 |
| 지하철역 (실내) | 버려진 승강장, 문이 열린 옛 열차, 계단 위의 개찰구 |
| 달빛 정원 (실외) | 등불을 켠 밤의 신사. 삼나무 숲속 붉은 문이 늘어선 젖은 돌길, 돌사자, 연못과 다리, 3층 탑 |

![네온 골목의 광장](docs/plaza.png)
![지하철역](docs/station.png)
![달빛 정원](docs/garden.png)

## 조작

| 키 | 동작 |
|---|---|
| 화면 클릭 후 마우스 | 둘러보기 |
| W A S D | 이동 (Shift: 달리기) |
| M | 다음 맵 |
| F | 날기 켜고 끄기 |
| C (데스크톱은 왼쪽 Ctrl도) | 앉기 (다시 누르면 일어서기), 나는 중에는 내려가기 |
| Space | 나는 중에 올라가기 |
| 방향키 | 앞뒤 이동, 좌우 회전 |
| 1 ~ 4 | 화질 (1이 가장 빠름) |
| R | 처음 위치로 |
| Esc | 마우스 놓기 (데스크톱에서는 한 번 더 누르면 종료) |

멈춰 서 있으면 광선이 계속 쌓이면서 화면이 점점 선명해집니다. 모니터 주사율에 맞춰 계산 해상도가 자동으로 조절되고, 현재 값은 창 제목(웹은 오른쪽 위)에 나옵니다. 아주 느린 컴퓨터에서는 화질 단계도 자동으로 낮아집니다.

## 빌드

### 데스크톱

C++17 컴파일러와 CMake 3.16 이상, OpenGL 3.3을 지원하는 그래픽카드가 필요합니다. Windows와 macOS에서는 GLFW가 없으면 자동으로 내려받습니다. Ubuntu/Debian에서는 먼저 패키지를 설치하세요.

```bash
sudo apt install g++ cmake libglfw3-dev
```

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

실행 파일은 `build/neon_alley`에 생깁니다. Visual Studio로 빌드하면 `build\Release\neon_alley.exe`입니다. 옆에 생기는 `textures` 폴더도 함께 있어야 사진 질감이 나옵니다.

### 웹

[Emscripten](https://emscripten.org/docs/getting_started/downloads.html)이 필요합니다. HTML 파일을 직접 열면 동작하지 않으므로 간단한 서버를 띄워서 봅니다.

```bash
emcmake cmake -B build-web
cmake --build build-web
python3 -m http.server -d build-web 8000
```

그다음 브라우저에서 `http://localhost:8000`을 엽니다.

## 어떻게 동작하나요?

현실에서는 빛이 광원에서 나와 물체에 부딪히고 눈에 들어옵니다. 레이 트레이싱은 이 과정을 거꾸로 따라갑니다. 픽셀마다 눈에서 광선을 쏘고, 부딪힌 곳에서 튕기며 어떤 빛을 만나는지 계산합니다.

한 프레임은 일곱 단계로 그려집니다.

1. **광선 추적** (`trace.frag`): 픽셀마다 광선 하나를 쏴서 반사, 굴절, 그림자를 계산합니다. 표면 무늬와 빛을 따로 내보냅니다.
2. **누적** (`accumulate.frag`): 이전 프레임까지 모은 빛을 현재 시점으로 옮겨 와 평균을 냅니다. 반사는 반사된 상을 따라 옮깁니다.
3. **잡음 제거** (`denoise.frag`): 같은 표면에 있는 이웃 픽셀끼리 빛만 섞습니다. 무늬는 섞지 않아서 또렷하게 남습니다.
4. **합치기** (`composite.frag`): 빛에 무늬를 곱하고, 물건이 맞닿은 구석을 어둡게 한 뒤 안개를 더합니다.
5. **복원** (`resolve.frag`): 낮은 해상도로 추적한 여러 프레임을 모아 화면 해상도의 그림을 만듭니다.
6. **빛 번짐** (`bloom.frag`): 밝은 네온이 주변으로 번지게 합니다.
7. **출력** (`present.frag`): 넓은 밝기 범위를 모니터 색으로 바꾸고, 맵에 따라 색감을 보정하고, 윤곽을 또렷하게 다듬습니다.

RTX 같은 전용 하드웨어는 쓰지 않습니다. 3D 모델과 글꼴 파일도 없습니다. 네온 골목의 벽, 바닥, 셔터, 나무, 녹은 실물을 촬영한 사진 질감이고, 나머지 질감은 프로그램을 켤 때 그래픽카드가 수식으로 그립니다. 물체는 코드로 만든 상자, 관, 삼각형입니다. 창 너머의 방은 보는 방향에 맞춰 안쪽 벽을 계산해 깊이를 냅니다. 한글 네온은 자모를 선분으로 조립합니다.

## 코드 구조

| 파일 | 내용 |
|---|---|
| `src/map_alley.cpp`, `map_station.cpp`, `map_garden.cpp` | 맵별 건물, 조명, 소품 배치. **장면을 바꾸고 싶다면 여기부터** |
| `src/scene_builder.h`, `src/kit.cpp` | 상자, 간판, 조명을 놓는 도구와 창문, 자판기, 전봇대, 나무 같은 부품 |
| `src/materials.cpp`, `src/textures.h` | 재질마다 쓰는 질감과 반사율 |
| `src/photos.cpp`, `assets/textures/` | 사진 질감 읽기, 질감 파일(데스크톱 1024, 웹 512) |
| `src/scene.cpp` | 맵 목록, 광선 탐색용 묶음과 구역별 조명 목록 |
| `src/neon_signs.cpp` | 네온 글자와 그림 |
| `src/player.cpp` | 걷기, 웅크리기, 날기, 계단과 벽 충돌 |
| `src/renderer.cpp` | 일곱 단계를 차례로 실행 |
| `src/main_desktop.cpp`, `src/main_web.cpp` | 플랫폼별 창과 입력 |
| `shaders/scene.glsl` | 광선과 도형의 교차 계산 |
| `shaders/bake.frag` | 시작할 때 질감을 그리는 코드 |
| `shaders/materials.glsl` | 재질 |

## 라이선스

코드는 [MIT](LICENSE)입니다. 사진 질감은 [Poly Haven](https://polyhaven.com)의 CC0 자료(Brick Wall 001, Asphalt 02, Dirty Concrete, Damaged Plaster, Rusty Metal 02, Painted Metal Shutter, Weathered Brown Planks)이고, JPG는 [stb_image](https://github.com/nothings/stb)(퍼블릭 도메인)로 읽습니다.
