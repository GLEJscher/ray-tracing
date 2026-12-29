// 웹 버전: 브라우저의 화면 갱신과 입력 이벤트에 연결합니다.
#include <emscripten.h>
#include <emscripten/html5.h>

#include <cstring>

#include "player.h"
#include "quality.h"
#include "renderer.h"

EM_JS(void, showError, (const char* msg), { window.neonAlley.error(UTF8ToString(msg)); });
EM_JS(void, showStatus, (const char* map, int fps, int level, bool flying), {
    window.neonAlley.status(UTF8ToString(map), fps, level, flying);
});

namespace {

Scene scene;
Renderer renderer;
Player player;
Quality quality;
Input input;
double lastTime = 0, statusTime = 0;
int statusFrames = 0, map = 0;

void enterMap(int m) {
    map = m;
    scene = buildMap(map);
    renderer.load(scene);
    player.reset(scene);
}

// 한/영 상태와 상관없이 동작하도록 글자가 아니라 키의 위치(code)로 판단합니다.
bool onKey(int type, const EmscriptenKeyboardEvent* e, void*) {
    bool down = type == EMSCRIPTEN_EVENT_KEYDOWN;
    if (down && (e->ctrlKey || e->metaKey || e->altKey)) return false;  // 브라우저 단축키는 그대로
    auto is = [&](const char* c) { return !std::strcmp(e->code, c); };
    if (is("KeyW") || is("ArrowUp")) input.forward = down;
    else if (is("KeyS") || is("ArrowDown")) input.back = down;
    else if (is("KeyA")) input.left = down;
    else if (is("KeyD")) input.right = down;
    else if (is("ArrowLeft")) input.turnLeft = down;
    else if (is("ArrowRight")) input.turnRight = down;
    else if (is("ShiftLeft") || is("ShiftRight")) input.run = down;
    else if (is("KeyR")) { if (down) player.reset(scene); }
    else if (is("Space")) input.up = down;
    else if (is("KeyC")) { input.down = down; if (down && !e->repeat) player.toggleCrouch(); }  // Ctrl은 브라우저 단축키(Ctrl+W 등)와 겹쳐서 쓰지 않습니다.
    else if (is("KeyF")) { if (down && !e->repeat) player.toggleFly(scene); }
    else if (is("KeyM")) { if (down && !e->repeat) enterMap((map + 1) % MAP_COUNT); }
    else if (std::strlen(e->code) == 6 && !std::strncmp(e->code, "Digit", 5) && e->code[5] >= '1' && e->code[5] <= '4') {
        if (down) quality.choose(e->code[5] - '1');
    } else return false;
    return true;
}

bool onMouseMove(int, const EmscriptenMouseEvent* e, void*) {
    EmscriptenPointerlockChangeEvent lock;
    if (emscripten_get_pointerlock_status(&lock) == EMSCRIPTEN_RESULT_SUCCESS && lock.isActive) {
        input.mouseX += e->movementX;
        input.mouseY += e->movementY;
    }
    return true;
}

bool onBlur(int, const EmscriptenFocusEvent*, void*) {
    input = Input{};  // 창을 벗어난 사이 키를 떼도 계속 걷지 않게
    return true;
}

void frame() {
    double now = emscripten_get_now() / 1000;
    float dt = (float)(now - lastTime);
    lastTime = now;

    double cssW, cssH;
    emscripten_get_element_css_size("#canvas", &cssW, &cssH);
    int w = (int)cssW, h = (int)cssH, cw, ch;
    emscripten_get_canvas_element_size("#canvas", &cw, &ch);
    if (w != cw || h != ch) emscripten_set_canvas_element_size("#canvas", w, h);

    player.update(input, scene, dt);
    input.mouseX = input.mouseY = 0;
    quality.update(dt);
    renderer.setBounces(quality.bounces());
    renderer.render(player.camera(), w, h, quality.scale());
    if (!renderer.error().empty()) {
        showError(renderer.error().c_str());
        emscripten_cancel_main_loop();
        return;
    }
    statusFrames++;
    if (now - statusTime > 0.5) {
        showStatus(mapName(map), (int)(statusFrames / (now - statusTime) + 0.5), quality.level + 1, player.flying());
        statusTime = now;
        statusFrames = 0;
    }
}

}  // namespace

int main() {
    EmscriptenWebGLContextAttributes attr;
    emscripten_webgl_init_context_attributes(&attr);
    attr.majorVersion = 2;
    attr.alpha = attr.depth = attr.antialias = false;
    attr.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx = emscripten_webgl_create_context("#canvas", &attr);
    if (ctx <= 0) {
        showError("이 브라우저에서는 WebGL2를 사용할 수 없습니다.");
        return 1;
    }
    emscripten_webgl_make_context_current(ctx);
    if (!emscripten_webgl_enable_extension(ctx, "EXT_color_buffer_float")) {
        showError("이 기기의 그래픽카드는 실수형 화면 버퍼를 지원하지 않습니다.");
        return 1;
    }
    if (!renderer.init("/textures/")) {
        showError(renderer.error().c_str());
        return 1;
    }
    enterMap(0);
    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onKey);
    emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onKey);
    emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, nullptr, true, onMouseMove);
    emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onBlur);
    lastTime = statusTime = emscripten_get_now() / 1000;
    emscripten_set_main_loop(frame, 0, false);
    return 0;
}
