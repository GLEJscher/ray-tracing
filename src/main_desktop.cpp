// 데스크톱 실행 파일: GLFW로 창을 띄우고 입력을 받습니다.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "player.h"
#include "quality.h"
#include "renderer.h"

namespace {

struct Options {
    std::string shot;  // --shot 파일.ppm : 화면을 저장하고 종료
    int frames = 200, w = 1280, h = 720;
    float x = 0, y = 0, z = 0, yaw = 0, pitch = 0;
    bool placed = false;
};

Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        auto is = [&](const char* name, int values) { return !std::strcmp(argv[i], name) && i + values < argc; };
        if (is("--shot", 1)) o.shot = argv[++i];
        else if (is("--frames", 1)) o.frames = std::atoi(argv[++i]);
        else if (is("--size", 2)) o.w = std::atoi(argv[++i]), o.h = std::atoi(argv[++i]);
        else if (is("--view", 5)) {  // x y z 좌우각 상하각(도)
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

    Scene scene = buildAlley();
    Renderer renderer;
    if (!renderer.init(scene)) {
        std::fprintf(stderr, "%s\n", renderer.error().c_str());
        return 1;
    }
    Player player;
    if (opt.placed) player.place({opt.x, opt.y, opt.z}, opt.yaw * 0.0174533f, opt.pitch * 0.0174533f);

    if (!opt.shot.empty()) {
        renderer.setBounces(6);
        for (int i = 0; i < opt.frames; i++) renderer.render(player.camera(), opt.w, opt.h, 1.0f);
        bool ok = renderer.error().empty() && saveScreen(opt.shot, opt.w, opt.h);
        if (!ok) std::fprintf(stderr, "저장 실패 %s\n", renderer.error().c_str());
        glfwTerminate();
        return ok ? 0 : 1;
    }

    glfwSwapInterval(1);
    Quality quality;
    glfwSetWindowUserPointer(win, &quality);
    glfwSetKeyCallback(win, [](GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS) return;
        if (key == GLFW_KEY_ESCAPE) {
            // 처음 누르면 마우스를 놓고, 한 번 더 누르면 종료
            if (glfwGetInputMode(w, GLFW_CURSOR) == GLFW_CURSOR_DISABLED) glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            else glfwSetWindowShouldClose(w, 1);
        }
        if (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + Quality::LEVELS)
            ((Quality*)glfwGetWindowUserPointer(w))->choose(key - GLFW_KEY_1);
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
        if (down(GLFW_KEY_R)) player.reset();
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
            char title[160];
            std::snprintf(title, sizeof title, "Neon Alley | %.0f fps | quality %d (keys 1-4) | click: look, WASD: move, R: reset",
                          titleFrames / (now - titleTime), quality.level + 1);
            glfwSetWindowTitle(win, title);
            titleTime = now;
            titleFrames = 0;
        }
    }
    glfwTerminate();
    return 0;
}
