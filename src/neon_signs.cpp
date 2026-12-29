#include "neon_signs.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

struct Point {
    float x, y;
};
struct Segment {
    Point a, b;
};
struct Rect {
    float x0, y0, x1, y1;  // y는 위쪽이 큼
};

struct Pen {
    std::vector<Segment> segs;

    // 0~1 좌표의 꺾은선을 rect 안에 그립니다.
    void line(Rect r, std::vector<Point> pts) {
        auto map = [&](Point p) { return Point{r.x0 + (r.x1 - r.x0) * p.x, r.y0 + (r.y1 - r.y0) * p.y}; };
        for (size_t i = 1; i < pts.size(); i++) segs.push_back({map(pts[i - 1]), map(pts[i])});
    }
    void ellipse(Rect r, float from = 0, float to = 6.2831853f, int n = 28) {
        std::vector<Point> p;
        for (int i = 0; i <= n; i++) {
            float a = from + (to - from) * i / n;
            p.push_back({0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)});
        }
        line(r, p);
    }

    void consonant(const std::string& c, Rect r) {
        if (c == "ㄴ") line(r, {{0, 1}, {0, 0}, {1, 0}});
        if (c == "ㄹ") line(r, {{0, 1}, {1, 1}, {1, .5f}, {0, .5f}, {0, 0}, {1, 0}});
        if (c == "ㅁ") line(r, {{0, 0}, {0, 1}, {1, 1}, {1, 0}, {0, 0}});
        if (c == "ㅂ") {
            line(r, {{0, 1}, {0, 0}, {1, 0}, {1, 1}});
            line(r, {{0, .52f}, {1, .52f}});
        }
        if (c == "ㅇ") ellipse(r);
        if (c == "ㄱ") line(r, {{0, 1}, {1, 1}, {1, 0}});
        if (c == "ㅋ") {
            line(r, {{0, 1}, {1, 1}, {1, 0}});
            line(r, {{0, .55f}, {1, .55f}});
        }
        if (c == "ㅅ") {
            line(r, {{.5f, 1}, {.5f, .7f}, {0, 0}});
            line(r, {{.5f, .7f}, {1, 0}});
        }
        if (c == "ㅊ") {
            line(r, {{.3f, 1}, {.7f, 1}});
            line(r, {{0, .72f}, {1, .72f}});
            line(r, {{.5f, .72f}, {.5f, .5f}, {0, 0}});
            line(r, {{.5f, .5f}, {1, 0}});
        }
        if (c == "ㅍ") {
            line(r, {{0, 1}, {1, 1}});
            line(r, {{0, 0}, {1, 0}});
            line(r, {{.27f, 1}, {.27f, 0}});
            line(r, {{.73f, 1}, {.73f, 0}});
        }
    }
    void vowel(const std::string& v, Rect r) {
        if (v == "ㅏ") {
            line(r, {{.3f, 0}, {.3f, 1}});
            line(r, {{.3f, .5f}, {1, .5f}});
        }
        if (v == "ㅑ") {
            line(r, {{.3f, 0}, {.3f, 1}});
            for (float y : {.34f, .68f}) line(r, {{.3f, y}, {1, y}});
        }
        if (v == "ㅕ") {
            line(r, {{.8f, 0}, {.8f, 1}});
            line(r, {{.0f, .68f}, {.8f, .68f}});
            line(r, {{.0f, .34f}, {.8f, .34f}});
        }
        if (v == "ㅐ") {
            line(r, {{.2f, 0}, {.2f, 1}});
            line(r, {{.9f, 0}, {.9f, 1}});
            line(r, {{.2f, .5f}, {.9f, .5f}});
        }
        if (v == "ㅓ") {
            line(r, {{.8f, 0}, {.8f, 1}});
            line(r, {{.0f, .5f}, {.8f, .5f}});
        }
        if (v == "ㅣ") line(r, {{.6f, 0}, {.6f, 1}});
        if (v == "ㅜ") {
            line(r, {{0, 1}, {1, 1}});
            line(r, {{.5f, 1}, {.5f, 0}});
        }
        if (v == "ㅗ") {
            line(r, {{0, 0}, {1, 0}});
            line(r, {{.5f, 0}, {.5f, 1}});
        }
    }
    // 초성 + 중성 + (있으면) 종성으로 한 글자를 조립합니다.
    void syllable(Rect r, const std::string& cho, const std::string& jung, const std::string& jong = "") {
        float w = r.x1 - r.x0, h = r.y1 - r.y0;
        auto sub = [&](float x0, float y0, float x1, float y1) {
            return Rect{r.x0 + w * x0, r.y0 + h * y0, r.x0 + w * x1, r.y0 + h * y1};
        };
        if (jung == "ㅗ") {
            consonant(cho, sub(.15f, .50f, .85f, 1));
            vowel(jung, sub(0, .05f, 1, .34f));
        } else if (jung == "ㅜ") {
            bool open = jong.empty();
            consonant(cho, open ? sub(.15f, .52f, .85f, 1) : sub(.15f, .64f, .85f, 1));
            vowel(jung, open ? sub(0, 0, 1, .34f) : sub(0, .33f, 1, .52f));
            if (!open) consonant(jong, sub(.15f, 0, .85f, .22f));
        } else if (jong.empty()) {
            consonant(cho, sub(0, .1f, .55f, .9f));
            vowel(jung, sub(.66f, 0, 1, 1));
        } else {
            consonant(cho, sub(0, .50f, .52f, .98f));
            vowel(jung, sub(.62f, .42f, 1, 1));
            if (jong == "ㅇ") consonant(jong, sub(.27f, 0, .83f, .33f));
            else consonant(jong, sub(.18f, 0, .92f, .30f));
        }
    }
    void letter(char c, Rect r) {
        switch (c) {
            case 'A': line(r, {{0, 0}, {.5f, 1}, {1, 0}}); line(r, {{.2f, .38f}, {.8f, .38f}}); break;
            case 'B':
                line(r, {{0, 0}, {0, 1}, {.75f, 1}, {.95f, .86f}, {.95f, .66f}, {.75f, .53f}, {0, .53f}});
                line(r, {{.75f, .53f}, {1, .38f}, {1, .14f}, {.78f, 0}, {0, 0}});
                break;
            case 'E': line(r, {{1, 1}, {0, 1}, {0, 0}, {1, 0}}); line(r, {{0, .5f}, {.8f, .5f}}); break;
            case 'H': line(r, {{0, 0}, {0, 1}}); line(r, {{1, 0}, {1, 1}}); line(r, {{0, .5f}, {1, .5f}}); break;
            case 'N': line(r, {{0, 0}, {0, 1}, {1, 0}, {1, 1}}); break;
            case 'O': ellipse(r); break;
            case 'P': line(r, {{0, 0}, {0, 1}, {.75f, 1}, {1, .85f}, {1, .62f}, {.75f, .47f}, {0, .47f}}); break;
            case 'R':
                line(r, {{0, 0}, {0, 1}, {.75f, 1}, {1, .85f}, {1, .65f}, {.75f, .5f}, {0, .5f}});
                line(r, {{.5f, .5f}, {1, 0}});
                break;
            case '2': line(r, {{0, .78f}, {.2f, 1}, {.8f, 1}, {1, .8f}, {1, .6f}, {0, 0}, {1, 0}}); break;
            case '4': line(r, {{.75f, 0}, {.75f, 1}, {0, .3f}, {1, .3f}}); break;
        }
    }
    void word(const std::string& s, Rect r, float gap) {
        float w = (r.x1 - r.x0 - gap * (s.size() - 1)) / s.size();
        for (size_t i = 0; i < s.size(); i++) {
            float x = r.x0 + i * (w + gap);
            letter(s[i], {x, r.y0, x + w, r.y1});
        }
    }
};

struct SignDrawing {
    Pen pen;
    float halfW, halfH;  // scene.cpp에서 놓는 간판 크기와 같아야 글자가 찌그러지지 않습니다.
};

SignDrawing draw(int id) {
    Pen p;
    switch (id) {
        case SIGN_RAMYEON:
            p.syllable({-.30f, .12f, .30f, .82f}, "ㄹ", "ㅏ");
            p.syllable({-.30f, -.82f, .30f, -.10f}, "ㅁ", "ㅕ", "ㄴ");
            return {p, .48f, 1.0f};
        case SIGN_NORAEBANG:
            p.syllable({-.30f, .50f, .30f, 1.22f}, "ㄴ", "ㅗ");
            p.syllable({-.30f, -.36f, .30f, .32f}, "ㄹ", "ㅐ");
            p.syllable({-.30f, -1.26f, .30f, -.54f}, "ㅂ", "ㅏ", "ㅇ");
            return {p, .48f, 1.45f};
        case SIGN_BUNSIK:
            p.syllable({-.30f, .10f, .30f, .82f}, "ㅂ", "ㅜ", "ㄴ");
            p.syllable({-.30f, -.82f, .30f, -.10f}, "ㅅ", "ㅣ", "ㄱ");
            return {p, .48f, 1.0f};
        case SIGN_YAKGUK:
            p.syllable({-.30f, .10f, .30f, .82f}, "ㅇ", "ㅑ", "ㄱ");
            p.syllable({-.30f, -.82f, .30f, -.10f}, "ㄱ", "ㅜ", "ㄱ");
            return {p, .48f, 1.0f};
        case SIGN_BAR:
            p.word("BAR", {-.46f, -.2f, .46f, .2f}, .12f);
            return {p, .62f, .36f};
        case SIGN_24H:
            p.word("24H", {-.44f, -.2f, .44f, .2f}, .12f);
            return {p, .60f, .36f};
        case SIGN_STARNIGHT: {
            p.syllable({-.72f, -.62f, .28f, .42f}, "ㅂ", "ㅕ", "ㄹ");
            p.syllable({.56f, -.62f, 1.56f, .42f}, "ㅂ", "ㅏ", "ㅁ");
            std::vector<Point> star;
            for (int i = 0; i <= 10; i++) {
                float a = 1.5707963f + i * 0.62831853f, rad = i % 2 ? .20f : .46f;
                star.push_back({.5f + rad * std::cos(a), .5f + rad * std::sin(a)});
            }
            p.line({-1.72f, -.15f, -.92f, .65f}, star);
            p.line({0, 0, 1, 1}, {{-1.65f, .78f}, {1.65f, .78f}});
            return {p, 1.9f, 1.0f};
        }
        case SIGN_BOWL:
            p.line({0, 0, 1, 1}, {{-.52f, .02f}, {.52f, .02f}});
            p.ellipse({-.46f, -.46f, .46f, .50f}, 3.1415927f, 6.2831853f, 18);
            p.line({0, 0, 1, 1}, {{-.2f, -.48f}, {.2f, -.48f}});
            for (float x : {-.24f, 0.0f, .24f})
                p.line({x - .05f, .12f, x + .05f, .48f}, {{.5f, 0}, {0, .25f}, {.5f, .5f}, {1, .75f}, {.5f, 1}});
            return {p, .75f, .62f};
        case SIGN_OPEN:
            p.word("OPEN", {-.48f, -.14f, .48f, .14f}, .09f);
            return {p, .62f, .26f};
        case SIGN_POCHA:
            p.syllable({-.95f, -.42f, -.12f, .42f}, "ㅍ", "ㅗ");
            p.syllable({.18f, -.42f, .98f, .42f}, "ㅊ", "ㅏ");
            return {p, 1.3f, .75f};
        case SIGN_ORAKSIL:
            p.syllable({-1.62f, -.45f, -.72f, .45f}, "ㅇ", "ㅗ");
            p.syllable({-.42f, -.45f, .48f, .45f}, "ㄹ", "ㅏ", "ㄱ");
            p.syllable({.76f, -.45f, 1.66f, .45f}, "ㅅ", "ㅣ", "ㄹ");
            return {p, 2.0f, .80f};
        case SIGN_COFFEE:
            p.syllable({-.86f, -.38f, -.10f, .38f}, "ㅋ", "ㅓ");
            p.syllable({.16f, -.38f, .90f, .38f}, "ㅍ", "ㅣ");
            return {p, 1.2f, .70f};
        case SIGN_STATION:
            p.syllable({-1.12f, -.30f, -.50f, .30f}, "ㅂ", "ㅕ", "ㄹ");
            p.syllable({-.30f, -.30f, .32f, .30f}, "ㅂ", "ㅏ", "ㅁ");
            p.syllable({.50f, -.30f, 1.12f, .30f}, "ㅇ", "ㅕ", "ㄱ");
            return {p, 1.5f, .50f};
        case SIGN_EXIT:
            p.syllable({-.62f, -.26f, -.10f, .26f}, "ㅊ", "ㅜ", "ㄹ");
            p.syllable({.12f, -.26f, .64f, .26f}, "ㄱ", "ㅜ");
            return {p, .90f, .42f};
        case SIGN_MOON: {
            p.ellipse({-1.5f, -1.5f, 1.5f, 1.5f}, .9f, 5.38f, 40);
            p.ellipse({-.52f, -1.18f, 1.84f, 1.18f}, 1.345f, 4.938f, 30);
            for (int k = 0; k < 2; k++) {
                std::vector<Point> star;
                for (int i = 0; i <= 10; i++) {
                    float a = 1.5707963f + i * 0.62831853f, rad = i % 2 ? .20f : .46f;
                    star.push_back({.5f + rad * std::cos(a), .5f + rad * std::sin(a)});
                }
                p.line(k ? Rect{1.2f, -1.0f, 2.0f, -.2f} : Rect{.5f, .1f, 1.7f, 1.3f}, star);
            }
            return {p, 2.6f, 2.6f};
        }
        case SIGN_ARROW:
        default:
            for (float x : {-.45f, -.1f, .25f})
                p.line({x, -.17f, x + .2f, .17f}, {{0, 1}, {1, .5f}, {0, 0}});
            return {p, .75f, .30f};
    }
}

float distanceTo(const Segment& s, float x, float y) {
    float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
    float len2 = dx * dx + dy * dy;
    float t = len2 > 0 ? std::clamp(((x - s.a.x) * dx + (y - s.a.y) * dy) / len2, 0.0f, 1.0f) : 0.0f;
    return std::hypot(x - s.a.x - dx * t, y - s.a.y - dy * t);
}

}  // namespace

std::vector<uint8_t> buildSignAtlas() {
    const int width = SIGN_CELL * SIGN_COLUMNS, height = SIGN_CELL * SIGN_ROWS;
    std::vector<uint8_t> px(width * height, 255);
    for (int id = 0; id < SIGN_COUNT; id++) {
        SignDrawing d = draw(id);
        int ox = (id % SIGN_COLUMNS) * SIGN_CELL, oy = (id / SIGN_COLUMNS) * SIGN_CELL;
        for (int y = 0; y < SIGN_CELL; y++)
            for (int x = 0; x < SIGN_CELL; x++) {
                float sx = ((x + .5f) / SIGN_CELL * 2 - 1) * d.halfW, sy = ((y + .5f) / SIGN_CELL * 2 - 1) * d.halfH;
                float best = SIGN_MAX_DIST;
                for (const Segment& s : d.pen.segs) best = std::min(best, distanceTo(s, sx, sy));
                px[(oy + y) * width + ox + x] = (uint8_t)std::lround(best / SIGN_MAX_DIST * 255);
            }
    }
    return px;
}
