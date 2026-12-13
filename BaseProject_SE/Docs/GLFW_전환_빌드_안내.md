# GLFW 전환·빌드 안내 (2026-11-04)

## 빌드 준비
- CMake 3.21 이상과 C++17 컴파일러, OpenGL 3.3을 지원하는 드라이버가 필요하다. 최신 Visual Studio를 사용하면 해당 버전을 인식하는 최신 CMake를 사용한다.
- GLFW 3.4, GLEW 2.2.0의 빌드용 소스와 헤더, stb_truetype 및 한글 글꼴을 저장소에 포함했다. configure/build 단계에서 FetchContent·온라인 다운로드·Perl 코드 생성은 하지 않는다.
- GLFW/GLEW는 정적 라이브러리로 빌드한다. MSVC 런타임도 /MT(/MTd)로 연결하므로 별도의 freeglut.dll/glew32.dll/glfw3.dll 복사는 필요 없다. OS의 그래픽 드라이버와 개발 SDK는 별도 설치 대상이다.

### Windows / Visual Studio
Visual Studio Installer에서 C++ 데스크톱 개발, Windows SDK, C++ CMake 도구를 설치한다. 기존 SimpleGame.sln을 열어 빌드/F5를 사용한다. 기존 프로젝트는 동일 GUID의 Makefile 프로젝트로 전환했고, 내부에서 같은 CMake 빌드를 호출한다. 특정 PC의 lib/DLL 절대 경로는 사용하지 않는다.

또는 저장소 루트에서:
```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-release
.\build\windows-x64\bin\Release\SimpleGame.exe
```
솔루션으로 빌드한 실행 파일은 build/vs-x64/bin/Debug 또는 Release에 생성된다(Win32는 vs-Win32). 이전 x64/Debug 실행 파일과 구분한다. 기존 Debug/Release·Win32/x64 구성은 유지한다.

### Linux (X11)
C++ 컴파일러·CMake·make와 OpenGL/X11 개발 패키지가 필요하다. Ubuntu/Debian 예:
```sh
sudo apt install build-essential cmake xorg-dev libgl1-mesa-dev
cmake --preset linux-release
cmake --build --preset linux-release -j
./build/linux-release/bin/Release/SimpleGame
```
기본 백엔드는 X11이다. GLFW의 Wayland 백엔드는 비활성화했으므로 wayland-scanner나 프로토콜 다운로드가 필요 없다. 헤드리스 환경 대신 그래픽 세션과 OpenGL 드라이버가 필요하다.

### macOS
Xcode Command Line Tools와 CMake, C++17 filesystem 지원 환경이 필요하다. OpenGL은 호환 Core 컨텍스트로 요청하며 셰이더/렌더 타깃은 그대로 사용한다.
```sh
cmake --preset macos-release
cmake --build --preset macos-release -j
./build/macos-release/bin/Release/SimpleGame
```

빌드 시 Resource/Baked·Resource/Fonts·Monitor·licenses가 실행 파일 옆으로 자동 복사된다. 실행 파일의 재링크가 없어도 리소스가 바뀌거나 출력 파일이 없으면 복사한다. 입력과 출력이 그대로인 반복 빌드에서는 폴더 전체 복사를 건너뛴다. 다른 PC로 옮길 때도 이 디렉터리를 함께 복사한다. 캐시가 포함되어 있어 일반 게임 빌드에 Blender·numpy·Pillow가 필요하지 않다. 원본 리소스를 재변환하는 경우만 기존 Resource 도구를 사용한다.

## 바꾼 부분과 유지한 부분
- FreeGLUT 초기화·콜백·타이머를 GLFW 창/입력/이벤트 처리로 교체했다. 물리 키 W/A/S/D, 숫자·Space·E·Tab·Esc·마우스 왼쪽 클릭을 기존 KeyDown/KeyUp/AttackAt에 전달한다. 키 자동 반복은 무시하고 포커스를 잃으면 입력 상태를 해제한다.
- 1280×800 내부 캔버스, OpenGL 3.3 Core, MSAA 0, RGB(A) 8비트와 기존 셰이더·FBO·후처리·리소스 아틀라스는 유지한다. Renderer.cpp/렌더 모델·월드 데이터는 변경하지 않는다.
- 16ms 타이머 간격을 steady_clock과 glfwWaitEventsTimeout으로 구현했다. busy loop를 피하고 별도의 VSync 대기를 더하지 않도록 swap interval은 0이다. 창을 최소화하면 렌더·swap만 생략하고 기존 시뮬레이션 갱신은 유지한다.
- framebuffer 크기로 렌더링하고 커서의 창 좌표를 framebuffer 좌표로 변환한다. Retina/DPI 배율과 레터박스에서 공격 위치가 어긋나지 않도록 한다. GPU 객체는 현재 컨텍스트가 존재할 때 해제한다.
- Win32 GDI 글꼴을 stb_truetype + 동봉 NanumGothic-Regular.ttf로 교체했다. UTF-8을 유니코드 코드포인트로 해석하고 글리프는 최초 사용 시만 캐시한다. 32px em·48px 셀·기존 배율/줄 간격은 유지한다. 맑은고딕과 글꼴 모양·일부 글자 폭/안티앨리어싱은 달라지므로 픽셀 단위 동일성을 보장하지 않는다.
- 파일 경로는 실행 파일 기준 filesystem::path로 통일했다. Windows/Linux/macOS에서 체크섬 저장 형식과 원자적 JSON 교체를 지원한다. 스탯 저장/불러오기와 튜토리얼 시작의 비활성화는 유지한다.
- 모니터 자동 시작은 Windows CreateProcess, Unix posix_spawn으로 처리한다. 모니터만 Python 3가 추가로 필요하며 설치되지 않아도 게임은 실행한다. Unix의 서버 종료 감시도 지원한다. 직접 실행한 동일 경로 서버는 기존처럼 재사용한다.

## 확인한 범위와 수동 검증
정적 확인: 솔루션/프로젝트 XML·CMake 프리셋 인식·소스 구조·Python 문법, 의존 소스 파일/라이선스, 동봉 TTF의 현재 사용 한글 459자 지원. 게임·라이브러리 컴파일, CMake configure/compiler 검사, 실행, 다른 OS 실제 빌드는 수행하지 않았다. 성능이나 화면 동일성을 검증 완료로 간주하지 않는다.

수동 확인:
1. Debug/Release와 x64/Win32, 사용하려는 다른 OS에서 빌드한다. IDE 출력의 첫 CMake/컴파일 오류를 확인한다.
2. 정상/최대화/다른 DPI 모니터/최소화·복귀에서 화면 비율, 텍스트 줄바꿈·잘림·한글, 클릭 공격 위치를 확인한다.
3. WASD·누른 상태·포커스 전환·Space 연속 공격·E·Tab·Esc와 창 닫기/F5 종료를 확인한다.
4. 같은 빌드 구성·시점·화면 크기로 CPU/GPU 프레임 시간과 평균/P95를 비교한다. 라이브러리 변경만으로 FPS 개선 또는 동일성을 주장하지 않는다.
5. Python 모니터 실행·JSON 갱신·게임 종료 후 서버 종료, 한글이 포함된 실행 경로에서 리소스 로딩을 확인한다.

## 의존성 출처
- GLFW: https://www.glfw.org/docs/3.4/quick.html / https://www.glfw.org/docs/3.4/build_guide.html
- GLEW 2.2.0: https://github.com/nigels-com/glew/releases/tag/glew-2.2.0
- stb: dependency-lock.json에 고정 커밋·파일 SHA256 기록.
- Nanum Gothic: https://github.com/google/fonts/tree/main/ofl/nanumgothic (SIL OFL 원문 동봉).
- 정적 링크 코드의 재배포 라이선스는 licenses에 동봉한다. 원본 third_party 라이선스를 삭제하지 않는다.

## 반복 빌드 비용 개선

MSVC의 게임 소스는 기본 `/MP4`로 컴파일하고 솔루션의 CMake 호출과 Windows 빌드 프리셋도 작업 수 4를 사용한다. `SIMPLEGAME_COMPILE_JOBS` CMake 설정으로 컴파일 프로세스 수를 조정할 수 있다. 표준 헤더만 `Precompiled.h`로 사전 컴파일하며 LevelOne·LevelMap·생성 리소스 헤더는 포함하지 않는다.

리소스는 디렉터리별 입력 파일과 구성별 출력·완료 표시를 추적해 바뀐 폴더만 복사한다. 출력 리소스를 지웠을 때도 다시 복사할 수 있도록 각 출력 파일을 등록한다.

설정 변경 직후 첫 빌드는 사전 컴파일 헤더 생성과 전체 재컴파일이 필요할 수 있다. 이후에는 보통 ‘빌드’를 사용하고, 필요할 때만 ‘다시 빌드’를 사용한다. 공용 헤더를 바꾸면 그 헤더를 사용하는 소스가 다시 컴파일되는 것은 정상이다. C4244 경고는 이 빌드 지연의 직접 원인으로 확인된 것이 아니며 이번 변경에서 숨기지 않는다.

빌드·CMake 구성·실행은 수행하지 않았다. 병렬 작업 수·출력 경로·CMake/프로젝트/프리셋 연결만 정적으로 확인했으며 실제 빌드 단축 시간은 미측정이다.

### 한글 경로의 사전 컴파일 헤더

PCH 항목은 `<Precompiled.h>`로 지정하고 기존 SimpleGame include 경로에서 찾는다. 상대 파일 경로를 직접 지정하면 CMake가 한글 절대 경로를 로컬 코드페이지로 생성해 `/utf-8`과 충돌할 수 있다. 생성된 `cmake_pch.hxx`는 직접 고치지 않고 다음 일반 빌드의 CMake 재구성에서 다시 생성한다.
