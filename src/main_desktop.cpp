// 데스크톱 실행 파일: GLFW로 창을 띄우고 입력을 받습니다.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "player.h"
#include "quality.h"
#include "renderer.h"

#ifdef _WIN32  // windows.h는 OpenGL 선언과 겹치므로 필요한 함수만 적습니다.
extern "C" __declspec(dllimport) unsigned long __stdcall GetConsoleProcessList(unsigned long*, unsigned long);
extern "C" __declspec(dllimport) int __stdcall FreeConsole(void);
#endif

namespace {

// 더블클릭으로 켜면 Windows가 검은 콘솔 창을 함께 띄우고, 그 창을 닫으면 게임도 꺼집니다.
// 게임만 쓰는 콘솔이면 미리 떼어 내 닫습니다. 터미널에서 실행했다면 그대로 둡니다.
void closeOwnConsole() {
#ifdef _WIN32
    unsigned long ids[2];
    if (GetConsoleProcessList(ids, 2) == 1) FreeConsole();
#endif
}

struct Options {
    std::string shot;  // --shot 파일.ppm : 화면을 저장하고 종료
    int frames = 200, w = 1280, h = 720, level = Quality::LEVELS - 1;
    float move = 0, side = 0, turn = 0;  // --motion: 이 속도로 움직이다가 --view 위치에 도착한 순간을 저장
    float x = 0, y = 0, z = 0, yaw = 0, pitch = 0;
    bool placed = false;
    int map = 0;
};

Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        auto is = [&](const char* name, int values) { return !std::strcmp(argv[i], name) && i + values < argc; };
        if (is("--shot", 1)) o.shot = argv[++i];
        else if (is("--frames", 1)) o.frames = std::atoi(argv[++i]);
        else if (is("--size", 2)) o.w = std::atoi(argv[++i]), o.h = std::atoi(argv[++i]);
        else if (is("--quality", 1)) o.level = std::max(1, std::min(std::atoi(argv[++i]), (int)Quality::LEVELS)) - 1;
        else if (is("--map", 1)) o.map = std::max(1, std::min(std::atoi(argv[++i]), MAP_COUNT)) - 1;
        else if (is("--motion", 3)) {  // 앞(m/s) 옆(m/s) 회전(도/s)
            float* v[] = {&o.move, &o.side, &o.turn};
            for (float* p : v) *p = (float)std::atof(argv[++i]);
        } else if (is("--view", 5)) {  // x y z 좌우각 상하각(도)
            float* v[] = {&o.x, &o.y, &o.z, &o.yaw, &o.pitch};
            for (float* p : v) *p = (float)std::atof(argv[++i]);
            o.placed = true;
        }
    }
    return o;
}

bool saveScreen(const std::string& path, int w, int h) {
    std::vector<unsigned char> px(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; y--) std::fwrite(&px[y * w * 3], 1, w * 3, f);
    std::fclose(f);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options opt = parse(argc, argv);
    glfwSetErrorCallback([](int, const char* msg) { std::fprintf(stderr, "GLFW: %s\n", msg); });
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1);  // macOS에 필요
    if (!opt.shot.empty()) glfwWindowHint(GLFW_VISIBLE, 0);
    GLFWwindow* win = glfwCreateWindow(opt.w, opt.h, "Neon Alley", nullptr, nullptr);
    if (!win) {
        std::fprintf(stderr, "OpenGL 3.3을 지원하는 창을 만들 수 없습니다.\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(win);
    if (!loadGL([](const char* n) { return (void*)glfwGetProcAddress(n); })) {
        std::fprintf(stderr, "OpenGL 함수를 불러오지 못했습니다.\n");
        return 1;
    }

    int map = opt.map;
    Scene scene = buildMap(map);
    Renderer renderer;
    // 질감은 실행 파일 옆의 textures 폴더에 있습니다.
    const std::string self = argv[0];
    const size_t slash = self.find_last_of("/\\");
    if (!renderer.init((slash == std::string::npos ? std::string() : self.substr(0, slash + 1)) + "textures/")) {
        std::fprintf(stderr, "%s\n", renderer.error().c_str());
        return 1;
    }
    renderer.load(scene);
    Player player;
    player.reset(scene);
    if (opt.placed) player.place({opt.x, opt.y, opt.z}, opt.yaw * 0.0174533f, opt.pitch * 0.0174533f);

    if (!opt.shot.empty()) {
        Quality q;
        q.choose(opt.level);
        renderer.setBounces(q.bounces());
        const int warmup = std::min(20, opt.frames / 2);
        double start = 0;
        unsigned char sync[4];
        for (int i = 0; i < opt.frames; i++) {
            if (i == warmup) {  // 셰이더 준비가 끝난 뒤부터 시간을 잽니다.
                glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sync);
                start = glfwGetTime();
            }
            float t = (i - opt.frames + 1) / 60.0f, yaw = opt.yaw * 0.0174533f;
            Vec3 pos{opt.x + (std::sin(yaw) * opt.move + std::cos(yaw) * opt.side) * t, opt.y,
                     opt.z + (-std::cos(yaw) * opt.move + std::sin(yaw) * opt.side) * t};
            if (opt.placed) player.place(pos, yaw + opt.turn * 0.0174533f * t, opt.pitch * 0.0174533f);
            renderer.render(player.camera(), opt.w, opt.h, q.scale());
        }
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sync);
        std::printf("%.2f ms/frame\n", (glfwGetTime() - start) * 1000 / std::max(1, opt.frames - warmup));
        bool ok = renderer.error().empty() && saveScreen(opt.shot, opt.w, opt.h);
        if (!ok) std::fprintf(stderr, "저장 실패 %s\n", renderer.error().c_str());
        glfwTerminate();
        return ok ? 0 : 1;
    }

    closeOwnConsole();
    const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
    const float refresh = mode && mode->refreshRate > 0 ? (float)mode->refreshRate : 60.0f;
    glfwSwapInterval(1);
    Quality quality;
    struct Events {
        Quality* quality;
        bool nextMap, toggleFly, toggleCrouch;
    } events{&quality, false, false, false};
    glfwSetWindowUserPointer(win, &events);
    glfwSetKeyCallback(win, [](GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS) return;
        if (key == GLFW_KEY_ESCAPE) {
            // 처음 누르면 마우스를 놓고, 한 번 더 누르면 종료
            if (glfwGetInputMode(w, GLFW_CURSOR) == GLFW_CURSOR_DISABLED) glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            else glfwSetWindowShouldClose(w, 1);
        }
        if (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + Quality::LEVELS)
            ((Events*)glfwGetWindowUserPointer(w))->quality->choose(key - GLFW_KEY_1);
        if (key == GLFW_KEY_M) ((Events*)glfwGetWindowUserPointer(w))->nextMap = true;
        if (key == GLFW_KEY_F) ((Events*)glfwGetWindowUserPointer(w))->toggleFly = true;
        if (key == GLFW_KEY_C || key == GLFW_KEY_LEFT_CONTROL) ((Events*)glfwGetWindowUserPointer(w))->toggleCrouch = true;
    });
    glfwSetMouseButtonCallback(win, [](GLFWwindow* w, int, int action, int) {
        if (action == GLFW_PRESS) glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    });

    double last = glfwGetTime(), mx = 0, my = 0, titleTime = last;
    int titleFrames = 0;
    bool captured = false;
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        double now = glfwGetTime();
        float dt = (float)(now - last);
        last = now;

        auto down = [&](int k) { return glfwGetKey(win, k) == GLFW_PRESS; };
        Input in;
        in.forward = down(GLFW_KEY_W) || down(GLFW_KEY_UP);
        in.back = down(GLFW_KEY_S) || down(GLFW_KEY_DOWN);
        in.left = down(GLFW_KEY_A);
        in.right = down(GLFW_KEY_D);
        in.turnLeft = down(GLFW_KEY_LEFT);
        in.turnRight = down(GLFW_KEY_RIGHT);
        in.run = down(GLFW_KEY_LEFT_SHIFT);
        in.up = down(GLFW_KEY_SPACE);
        in.down = down(GLFW_KEY_C) || down(GLFW_KEY_LEFT_CONTROL);
        if (events.nextMap) {
            map = (map + 1) % MAP_COUNT;
            scene = buildMap(map);
            renderer.load(scene);
            player.reset(scene);
        }
        if (events.toggleFly) player.toggleFly(scene);
        if (events.toggleCrouch) player.toggleCrouch();
        events.nextMap = events.toggleFly = events.toggleCrouch = false;
        if (down(GLFW_KEY_R)) player.reset(scene);
        double x, y;
        glfwGetCursorPos(win, &x, &y);
        bool cap = glfwGetInputMode(win, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
        if (cap && captured) {
            in.mouseX = (float)(x - mx);
            in.mouseY = (float)(y - my);
        }
        captured = cap;
        mx = x;
        my = y;

        player.update(in, scene, dt);
        quality.update(dt);
        // 멈춰 있을 때는 해상도를 건드리지 않습니다. 쌓아 둔 빛이 아깝고, 바뀌는 순간이 눈에 띕니다.
        quality.fit(renderer.gpuMs(), 1000.0f / refresh, renderer.samples() > 60, dt);
        renderer.setBounces(quality.bounces());
        int w, h;
        glfwGetFramebufferSize(win, &w, &h);
        renderer.render(player.camera(), w, h, quality.scale());
        if (!renderer.error().empty()) {
            std::fprintf(stderr, "%s\n", renderer.error().c_str());
            break;
        }
        glfwSwapBuffers(win);

        titleFrames++;
        if (now - titleTime > 0.5) {
            char title[256];
            std::snprintf(title, sizeof title, "%s | %.0f fps | 화질 %d (1-4), 계산 %dx%d | M: 다음 맵 | F: %s | C: %s | R: 처음 위치", mapName(map),
                          titleFrames / (now - titleTime), quality.level + 1, renderer.traceWidth(), renderer.traceHeight(), player.flying() ? "걷기" : "날기",
                          player.flying() ? "내려가기, Space: 올라가기" : "앉기/일어서기");
            glfwSetWindowTitle(win, title);
            titleTime = now;
            titleFrames = 0;
        }
    }
    glfwTerminate();
    return 0;
}
