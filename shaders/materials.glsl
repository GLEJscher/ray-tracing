// 표면의 색, 거칠기, 요철, 빛 세기를 정합니다. 질감 그림은 bake.frag가 미리 구워 둔 것을 읽습니다.
struct Surface {
    vec3 albedo;
    vec3 emission;
    vec3 n;
    float rough;
    float f0;       // 정면에서 볼 때의 반사율
    bool metal;
};
uniform float uWet;      // 비에 젖은 정도
uniform float uAge;      // 녹, 때, 닳은 모서리의 세기
uniform float uRust;     // 녹 사진이 든 층. 0이면 사진 질감을 쓰지 않는 맵
const float TEX_GRIME = 17.0;

float hash21(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    return 0.5 * noise(p) + 0.27 * noise(p * 2.03 + 7.1) + 0.15 * noise(p * 4.1 + 3.7) + 0.08 * noise(p * 8.3);
}
vec4 grimeAt(vec2 m, float spread) {   // m = 미터 좌표
    return textureLod(uTexA, vec3(m / 16.0, TEX_GRIME), log2(max(spread * float(textureSize(uTexA, 0).x) / 16.0, 1.0)));
}

// 젖은 아스팔트의 웅덩이. 낮은 곳에 물이 고여 거울 같은 면이 됩니다.
void puddles(vec3 p, float spread, float dry, inout Surface s) {
    float depth = grimeAt(p.xz, 0.0).a + 0.10 * (grimeAt(p.zx * 0.31, 0.0).a - 0.5) + dry;
    float damp = smoothstep(0.62, 0.42, depth), puddle = smoothstep(0.435, 0.415, depth);
    s.albedo *= mix(1.0, 0.45, damp);
    s.rough = mix(s.rough * mix(0.85, 0.42, damp), 0.004, puddle);
    s.f0 = 0.035;
    vec2 ripple = vec2(noise(p.xz * 3.0 + 40.0) - 0.5, noise(p.xz * 3.0 + 71.0) - 0.5) * 0.010;
    s.n = normalize(mix(s.n, vec3(ripple.x, 1.0, ripple.y), max(puddle, 0.5 * damp)));
}

// 세월의 흔적: 쇠붙이에는 녹이 번지고, 벽에는 그을음과 녹물이 흘러내립니다.
void weather(int mat, vec2 m, bool wall, vec4 g, float streak, float worn, float iron, float spread, float age, inout Surface s) {
    vec4 f = grimeAt(m * 2.3 + 5.0, spread * 2.3);
    bool painted = mat == MAT_PAINT || mat == MAT_AIRCON || mat == MAT_SHUTTER || mat == MAT_GRATE;
    if (painted || mat == 5) {
        float k = f.b * 0.55 + f.r * 0.30 + g.b * 0.15 + 0.17 * worn * (0.3 + g.r) + (wall ? 0.16 * (streak - 0.5) : 0.0);
        float edge = (mat == 5 ? 0.585 : 0.555) + (uFloor == MAT_GRAVEL ? 0.028 : (uFloor == MAT_GARDEN ? 0.082 : 0.0)), rust = smoothstep(edge, edge + 0.045, k) * iron * uAge;
        float rim = smoothstep(edge - 0.03, edge, k) * iron * uAge * (1.0 - rust);   // 칠이 들뜬 테두리
        vec3 brown = mix(vec3(0.095, 0.041, 0.019), vec3(0.20, 0.085, 0.032), smoothstep(0.35, 0.7, f.r)) * (0.6 + 0.9 * g.b);
        if (uRust > 0.0 && rust > 0.0) {   // 녹의 결은 사진에서 가져옵니다.
            vec3 photo = textureLod(uTexA, vec3(m, uRust), log2(max(spread * float(textureSize(uTexA, 0).x), 1.0))).rgb;
            photo *= photo;
            brown = mix(brown, photo * vec3(0.36, 0.40, 0.55), 0.65) * (0.55 + 1.1 * smoothstep(0.55, 0.15, photo.g));
        }
        if (uFloor == MAT_GARDEN && mat != 5) {   // 신사의 기둥은 나무라서, 칠이 벗겨지면 회갈색 나뭇결이 드러납니다.
            float grain = noise(vec2(m.x * 90.0, m.y * 5.0)) * 0.6 + noise(vec2(m.x * 31.0, m.y * 2.0)) * 0.4;
            brown = mix(vec3(0.045, 0.030, 0.020), vec3(0.16, 0.115, 0.080), grain) * (0.6 + 0.8 * g.r);
        }
        s.albedo = mix(s.albedo * (1.0 - 0.35 * rim), brown, rust);
        s.rough = mix(s.rough, 0.92, rust);
        if (rust > 0.5) { s.metal = false; s.f0 = 0.03; }
        return;
    }
    if (mat == MAT_WOOD || mat == MAT_POSTER || mat == MAT_PANE) return;
    // 벽과 바닥: 색이 빠진 큰 얼룩, 위에서 흘러내린 검은 자국, 군데군데 녹물
    float tone = dot(s.albedo, vec3(0.3, 0.6, 0.1)), stain = smoothstep(0.42, 0.68, f.r * 0.6 + g.r * 0.4);
    s.albedo = mix(s.albedo, tone * vec3(1.02, 0.80, 0.58), 0.55 * age * stain);
    if (!wall) { s.albedo *= 1.0 - 0.35 * age * smoothstep(0.5, 0.7, f.b); return; }
    float run = smoothstep(0.52, 0.70, streak) * smoothstep(0.35, 0.6, g.r + 0.25 * (f.b - 0.5));
    s.albedo *= 1.0 - 0.62 * age * run;
    float tea = smoothstep(0.60, 0.72, f.g) * smoothstep(0.50, 0.62, f.b);
    s.albedo = mix(s.albedo, tone * vec3(1.5, 0.62, 0.22), 0.6 * age * tea);
    s.rough = min(s.rough + 0.12 * age * stain, 1.0);
    if (uFloor == MAT_GRAVEL && mat == 2) {   // 지하 벽에 스민 물이 남긴 흰 석회 자국
        float lime = smoothstep(0.60, 0.72, grimeAt(vec2(m.x * 1.7, m.y * 0.45) + 9.0, spread * 1.7).g) * smoothstep(0.50, 0.62, g.b);
        s.albedo = mix(s.albedo, vec3(0.46, 0.45, 0.41), 0.75 * age * lime);
    }
}

// ---- 유리창 너머의 방. 실제로는 평평한 판이지만, 보는 방향에 맞춰 안쪽 벽과 바닥을 계산해 깊이를 만듭니다. ----
// p = 창 위의 위치(미터), d = 안쪽으로 들어가는 방향(z가 깊이), size = 방의 (너비 절반, 바닥, 천장, 깊이)
vec3 roomWall(vec3 p, vec3 d, vec4 size, out vec3 at, out int side) {
    vec3 t = vec3(((d.x > 0.0 ? size.x : -size.x) - p.x) / (abs(d.x) < 1e-4 ? 1e-4 : d.x),
                  ((d.y > 0.0 ? size.z : size.y) - p.y) / (abs(d.y) < 1e-4 ? 1e-4 : d.y), size.w / max(d.z, 1e-3));
    float k = min(t.x, min(t.y, t.z));
    at = p + d * k;
    side = k == t.z ? 2 : (k == t.x ? 0 : (d.y > 0.0 ? 1 : 3));
    return side == 2 ? vec3(0.0, 0.0, -1.0) : (side == 0 ? vec3(-sign(d.x), 0.0, 0.0) : vec3(0.0, -sign(d.y), 0.0));
}
// 방 안의 한 점이 천장등에서 받는 빛
float roomLight(vec3 at, vec3 n, vec3 lamp) {
    vec3 l = lamp - at;
    float d2 = dot(l, l);
    return 0.22 + 1.5 * (0.25 + max(dot(n, l) / sqrt(d2), 0.0)) / (0.6 + d2);
}
vec3 livingRoom(vec2 p, vec2 half_, vec3 d, float seed, vec3 tint) {
    float h1 = hash21(vec2(seed, 3.0)), h2 = hash21(vec2(seed, 7.0)), h3 = hash21(vec2(seed, 13.0));
    // 커튼과 블라인드는 유리 바로 안쪽에 있습니다.
    vec2 c = p + d.xy / max(d.z, 0.2) * 0.10;
    float open = h1 < 0.30 ? 0.02 : (h1 < 0.65 ? 0.35 + 0.35 * h2 : 2.0);
    if (h1 > 0.82) {   // 블라인드
        float slat = fract(c.y / 0.045);
        if (c.y > half_.y - 2.0 * half_.y * (0.35 + 0.65 * h2)) return tint * vec3(0.95, 0.9, 0.8) * (0.28 + 0.30 * slat) * (slat < 0.12 ? 0.4 : 1.0);
    } else if (abs(c.x) > half_.x * open) {
        float fold = 0.5 + 0.5 * sin(c.x * 62.0 + 2.0 * sin(c.x * 17.0 + seed));
        vec3 cloth = mix(vec3(0.95, 0.88, 0.76), h3 > 0.6 ? vec3(0.55, 0.65, 0.75) : vec3(0.85, 0.62, 0.45), h3);
        return tint * cloth * (0.20 + 0.30 * fold) * (0.7 + 0.5 * smoothstep(-half_.y, half_.y, c.y));
    }
    vec3 at, n, lamp = vec3(0.3 * (h2 - 0.5), 1.25, 1.6);
    int side;
    vec4 size = vec4(half_.x + 0.5 + h3, -1.25, 1.45, 2.6 + 1.6 * h2);
    n = roomWall(vec3(p, 0.0), d, size, at, side);
    vec3 wall = mix(vec3(0.62, 0.56, 0.48), vec3(0.50, 0.56, 0.56), h2);
    if (side == 3) wall = vec3(0.26, 0.16, 0.09);
    if (side == 1) {
        wall = vec3(0.72);
        if (length((at - lamp).xz) < 0.24) return tint * 3.0;
    }
    if (side == 2) {   // 안쪽 벽: 액자, 문, 책장
        vec2 q = at.xy - vec2((h1 - 0.5) * size.x, 0.35);
        if (abs(q.x) < 0.32 && abs(q.y) < 0.24) wall = max(abs(q.x) - 0.28, abs(q.y) - 0.20) > 0.0 ? vec3(0.08) : 0.5 + 0.4 * cos(vec3(0, 2, 4) + h2 * 20.0 + q.y * 9.0);
        q = at.xy - vec2((h3 - 0.5) * 1.8 * size.x, -0.35);
        if (abs(q.x) < 0.42 && q.y < 0.9) {
            vec2 cell = vec2(floor(q.x / 0.05), floor(q.y / 0.30));
            wall = fract(q.y / 0.30) < 0.12 ? vec3(0.13, 0.08, 0.05) : 0.12 + 0.4 * hash21(cell + seed) * (0.6 + 0.4 * cos(vec3(0, 2, 4) + 30.0 * hash21(cell)));
        }
    }
    if (at.y < -0.55 && at.z > 1.2) wall *= vec3(0.55, 0.45, 0.40);   // 낮은 가구가 있는 부분
    return tint * wall * roomLight(at, n, lamp);
}
// 가게 안: 진열대가 늘어선 밝은 방
vec3 goods(vec2 q, float seed) {   // 선반 위의 물건들
    float level = floor(q.y / 0.34), y = fract(q.y / 0.34) * 0.34, wide = 0.07 + 0.05 * hash21(vec2(level, seed));
    float slot = floor(q.x / wide), h = hash21(vec2(slot, level + seed * 7.0)), x = abs(fract(q.x / wide) - 0.5);
    if (y < 0.025) return vec3(0.75, 0.74, 0.70) * (y < 0.018 ? 1.0 : 0.3);
    float tall = 0.12 + 0.15 * h;
    if (y > tall || x > 0.46) return vec3(0.10, 0.09, 0.08);
    vec3 c = 0.05 + 0.75 * pow(0.5 + 0.5 * cos(6.2831 * (floor(h * 9.0) / 9.0 + vec3(0.0, 0.25, 0.55))), vec3(1.6));    c = mix(c, vec3(0.35, 0.30, 0.24), 0.45);
    float label = step(0.25, y / tall) * step(y / tall, 0.7);
    return mix(c, vec3(0.88, 0.86, 0.80), label * step(0.4, hash21(vec2(slot, 5.0))) * 0.8) * (1.0 - 1.1 * x * x);
}
vec3 shopRoom(vec2 p, vec2 half_, vec3 d, float seed, vec3 tint) {
    // 창틀
    vec2 rim = half_ - abs(p);
    float pane = abs(fract(p.x / 1.1 + 0.5) - 0.5) * 1.1;
    if (min(rim.x, rim.y) < 0.045 || (pane < 0.02 && half_.x > 0.8)) return vec3(0.0);
    vec4 size = vec4(half_.x + 0.2, -half_.y - 0.25, half_.y + 0.5, 4.2);
    vec3 at, n;
    // 창가의 낮은 진열대
    float k = 0.75 / max(d.z, 1e-3);
    vec3 front = vec3(p + d.xy * k, 0.75);
    if (front.y < -0.18 * half_.y && abs(front.x) < half_.x * 0.8 && front.y > size.y) {
        vec3 g = goods(vec2(front.x, front.y - size.y), seed + 3.0);
        if (g.r + g.g + g.b > 0.35 || front.y < -0.5 * half_.y) return tint * g * 0.75;
    }
    int side;
    n = roomWall(vec3(p, 0.0), d, size, at, side);
    vec3 wall = vec3(0.70, 0.68, 0.64);
    if (side == 1) {   // 천장의 긴 형광등
        vec2 q = vec2(abs(fract(at.x / 1.6) - 0.5) * 1.6, at.z);
        if (q.x < 0.07 && fract(at.z / 1.5) < 0.8) return tint * 4.0;
    } else if (side == 3) wall = vec3(0.42, 0.41, 0.39) * (0.85 + 0.15 * step(0.03, min(fract(at.x / 0.5), fract(at.z / 0.5))));
    else if (at.y < half_.y * 0.75) wall = goods(vec2(side == 2 ? at.x : at.z, at.y - size.y), seed + float(side));
    return tint * wall * (0.75 + 0.35 * (at.y - size.y) / (size.z - size.y)) * (side == 3 ? 0.6 : 1.0);
}

// ---- 간판과 인쇄물 ----
float signDistance(int row, vec2 uv) {   // 글자의 획까지의 거리(미터)
    int id = int(fetchRow(1, row).w) % 1000;
    // 이웃 칸이 섞이지 않게 가장자리를 살짝 줄입니다.
    vec2 cell = (vec2(id % 4, id / 4) + clamp(uv * 0.5 + 0.5, 0.004, 0.996)) / vec2(textureSize(uSigns, 0) / 256);
    return textureLod(uSigns, cell, 0.0).r * 0.25;
}
vec3 neon(int row, vec2 uv, vec3 color) {
    float d = signDistance(row, uv);
    float core = smoothstep(0.024, 0.010, d), glow = exp(-d * 26.0);
    return color * (0.015 + 2.4 * glow) + mix(color, vec3(1.0), 0.45) * 9.0 * core;
}
// 아크릴 간판: 안에 든 등이 고르게 비추고 글자는 진한 색
vec3 boxSign(int row, vec2 uv, vec2 half_, vec3 color) {
    vec2 rim = half_ * (1.0 - abs(uv));
    if (min(rim.x, rim.y) < 0.025) return vec3(0.004);
    float d = signDistance(row, uv), tubes = 0.80 + 0.20 * cos(uv.y * half_.y * 22.0);
    vec3 ink = dot(color, vec3(1.0)) > 2.0 ? vec3(0.75, 0.03, 0.03) : vec3(1.0, 0.97, 0.9);
    return mix(ink, color, smoothstep(0.030, 0.040, d)) * tubes * (0.75 + 0.25 * smoothstep(0.0, 0.25, min(rim.x, rim.y)));
}
// 벽에 붙은 낡은 역 이름판: 칠이 벗겨진 흰 법랑판에 초록 테두리와 글자
void plate(int row, vec2 uv, vec2 half_, vec2 m, vec4 g, inout Surface s) {
    vec2 p = uv * half_;
    float r = half_.y * 0.86, d = length(vec2(max(abs(p.x) - (half_.x * 0.97 - r), 0.0), p.y)) - r;
    vec3 steel = vec3(0.075, 0.055, 0.042) * (0.6 + 0.8 * g.r), green = vec3(0.03, 0.17, 0.09), c = vec3(0.50, 0.47, 0.38);
    if (d > -0.055) c = green;
    vec2 badge = p - vec2(-half_.x * 0.97 + r, 0.0);
    if (length(badge) < r * 0.72) c = green * 1.2;
    if (length(badge) < r * 0.40) c = vec3(0.50, 0.47, 0.38);
    vec2 t = vec2((p.x - r * 0.75) / (half_.x - r * 1.1), p.y / (half_.y * 0.95));
    if (max(abs(t.x), abs(t.y)) < 1.0) c = mix(vec3(0.035), c, smoothstep(0.026, 0.034, signDistance(row, t)));
    float peel = grimeAt(m * 2.9 + 3.0, 0.0).b * 0.6 + grimeAt(m * 5.3, 0.0).r * 0.4;
    c *= 0.45 + 0.8 * g.r;
    s.albedo = mix(c, steel, max(step(0.0, d), smoothstep(0.572, 0.585, peel)));
    s.rough = d > 0.0 ? 0.9 : 0.45;
}
// 글줄처럼 보이는 얇은 띠
float textLines(vec2 q, float size, float seed) {
    if (uFloor == MAT_GRAVEL) {   // 한글처럼 네모 칸에 획이 모인 글자
        vec2 c = vec2(q.x / (size * 0.62), q.y / size), id = floor(c), f = (fract(c) - vec2(0.12, 0.26)) / vec2(0.76, 0.54);
        if (min(f.x, f.y) < 0.0 || max(f.x, f.y) > 1.0 || hash21(id + seed) < 0.24) return 0.0;
        vec2 k = floor(f * vec2(4.0, 5.0));
        float stem = step(2.5, k.x) * step(k.x, 3.5) * step(0.35, hash21(id + 3.0)), bar = step(abs(k.y - 4.0), 0.1) + step(abs(k.y - floor(3.0 * hash21(id + 7.0))), 0.1);
        return max(stem, max(min(bar, 1.0), step(0.62, hash21(id * 7.0 + k)))) * step(0.12, fract(f.x * 4.0));
    }
    float line = floor(q.y / size), y = fract(q.y / size), word = hash21(vec2(floor(q.x / size * 1.4), line + seed));
    return step(0.35, y) * step(y, 0.80) * step(0.22, word) * step(0.15, fract(q.x / size * 2.8));
}
// 광고와 벽보. q = 0~1 좌표, aspect = 가로 / 세로
vec3 poster(vec2 q, float aspect, float seed) {
    float a = hash21(vec2(seed, 1.0)), b = hash21(vec2(seed, 2.0)), kind = floor(hash21(vec2(seed, 5.0)) * 3.0);
    vec3 main = 0.5 + 0.38 * cos(6.2831 * (a + vec3(0.0, 0.33, 0.67))), second = 0.5 + 0.4 * cos(6.2831 * (a + 0.3 + 0.3 * b + vec3(0.0, 0.33, 0.67)));
    vec2 p = vec2((q.x - 0.5) * aspect, q.y - 0.5);
    vec3 c;
    if (kind == 0.0) {         // 풍경 사진
        c = mix(vec3(0.95, 0.72, 0.52), vec3(0.28, 0.46, 0.72), smoothstep(0.35, 1.0, q.y + 0.05 * fbm(p * 5.0)));
        c = mix(c, vec3(1.0, 0.95, 0.8), 1.0 - smoothstep(0.055, 0.065, length(p - vec2(0.18, 0.17))));
        for (int i = 0; i < 3; i++) {
            float ridge = 0.52 - 0.12 * float(i) + 0.20 * (fbm(vec2(p.x * (2.0 + float(i)) + seed + float(i) * 9.0, 1.0)) - 0.5);
            c = mix(c, mix(vec3(0.42, 0.52, 0.62), vec3(0.08, 0.16, 0.13), float(i) * 0.5) * (0.8 + 0.4 * fbm(p * 22.0)), step(q.y, ridge));
        }
    } else if (kind == 1.0) {  // 제품 광고
        c = mix(main, vec3(0.96), 0.35 + 0.45 * smoothstep(0.75, 0.0, length(p)));
        float w = 0.10 - 0.055 * smoothstep(0.12, 0.24, p.y), body = max(abs(p.x + 0.20 * aspect) - w, abs(p.y + 0.03) - 0.32);
        if (body < 0.0) c = second * (0.35 + 0.9 * smoothstep(0.12, -0.05, abs(p.x + 0.20 * aspect - 0.03))) * (abs(p.y + 0.08) < 0.10 ? 1.7 : 1.0);
        c = mix(c, vec3(0.05), textLines(vec2(p.x - 0.02, p.y - 0.12), 0.05, seed) * step(0.03, p.x) * step(abs(p.y), 0.20) * step(p.x, 0.42 * aspect));
    } else {                   // 글이 많은 안내문
        c = vec3(0.90, 0.88, 0.82);
        if (q.y > 0.74) c = mix(main * 0.8, vec3(0.97), textLines(p - vec2(0.0, 0.29), 0.11, seed) * step(abs(p.x), 0.40 * aspect));
        else c = mix(c, vec3(0.10), textLines(p, 0.042, seed) * step(abs(p.x), 0.42 * aspect) * step(0.08, q.y));
        if (abs(p.x - 0.25 * aspect) < 0.16 * aspect && abs(p.y + 0.12) < 0.15) c = second * (0.6 + 0.5 * fbm(p * 14.0));
    }
    if (uFloor == MAT_GRAVEL) c = mix(vec3(dot(c, vec3(0.3, 0.6, 0.1))), c, 0.50) * vec3(1.0, 0.96, 0.86);   // 오래되어 바랜 인쇄
    return c * c;
}

// 창호지 문: 나무 창살과 은은하게 비치는 종이
vec3 shoji(vec2 uv, vec2 half_, vec3 color) {
    vec2 p = uv * half_, g = abs(fract(p / vec2(0.24, 0.30)) - 0.5) * vec2(0.24, 0.30);
    float bar = smoothstep(0.008, 0.012, 0.12 - g.x) * smoothstep(0.008, 0.012, 0.15 - g.y);
    vec2 rim = half_ - abs(p);
    bar *= step(0.045, min(rim.x, rim.y)) * smoothstep(0.03, 0.036, abs(p.x));
    return color * (0.62 + 0.30 * noise(p * 60.0) * noise(p * 9.0) + 0.45 * exp(-dot(p, p) * 0.7)) * mix(0.02, 1.15, bar);
}

// 실외기: 둥근 팬과 철망. 넓은 옆면에만 그립니다.
void aircon(vec2 p, vec2 half_, vec3 n, inout Surface s) {
    if (abs(n.y) > 0.5 || half_.x < 0.35) return;
    vec2 q = p - vec2(-0.09, 0.0);
    float r = length(q), a = atan(q.y, q.x);
    if (r < 0.265) {
        float ring = smoothstep(0.35, 0.5, abs(fract(r / 0.021) - 0.5) * 2.0), spoke = step(abs(sin(a * 4.0)) * r, 0.006);
        float blade = 0.5 + 0.5 * sin(a * 3.0 + r * 9.0);
        vec3 deep = vec3(0.012) + 0.03 * blade * smoothstep(0.05, 0.2, r);
        s.albedo = r < 0.045 ? s.albedo * 0.8 : mix(s.albedo * (r > 0.25 ? 0.35 : 0.9), deep, (1.0 - max(1.0 - ring, spoke)) * step(r, 0.25));
    } else if (p.x > 0.22) s.albedo *= fract(p.y / 0.028) < 0.35 ? 0.35 : 1.0;
}

// 셔터: 물결 모양으로 골이 진 금속판
void shutter(vec3 p, inout Surface s) {
    float a = p.y / 0.075 * 2.0 * PI;
    s.n = normalize(s.n + vec3(0.0, 0.45 * cos(a), 0.0));
    s.albedo *= 0.45 + 0.55 * smoothstep(-1.0, -0.5, sin(a));
    s.rough = 0.42;
}

// 연못: 물결, 물에 뜬 꽃잎, 자갈이 비치는 물가
bool pond(vec3 p, float spread, inout Surface s) {
    vec2 uv = p.xz;
    float shore = length((uv - vec2(2.0, -12.0)) / vec2(10.0, 6.5)) + 0.30 * (grimeAt(uv, 0.0).a - 0.5);
    vec2 cell = floor(uv / 0.22), at = (cell + 0.2 + 0.6 * vec2(hash21(cell), hash21(cell + 5.0))) * 0.22, q = uv - at;
    float turn = 6.28 * hash21(cell + 3.0);
    q = vec2(cos(turn) * q.x + sin(turn) * q.y, 1.7 * (cos(turn) * q.y - sin(turn) * q.x));
    float drift = smoothstep(0.46, 0.60, grimeAt(uv + 5.0, 0.0).b);   // 바람에 몰린 곳
    float petal = step(0.80 - 0.45 * drift, hash21(cell + 11.0)) * step(length(q), 0.017) * step(spread, 0.02);
    if (shore < 1.0) {
        vec2 w = vec2(noise(uv * 2.6 + 3.0) + 0.5 * noise(uv * 7.0 + 9.0) - 0.75, noise(uv * 2.6 + 41.0) + 0.5 * noise(uv * 7.0 + 23.0) - 0.75);
        float shallow = smoothstep(0.90, 1.0, shore);
        s.albedo = mix(mix(vec3(0.004, 0.010, 0.009), s.albedo * 0.35, shallow), vec3(0.62, 0.34, 0.42), petal);
        s.f0 = 0.025;
        s.rough = petal > 0.5 ? 0.6 : 0.004;
        s.n = normalize(vec3(w.x * 0.014, 1.0, w.y * 0.014));
        return true;
    }
    float bank = smoothstep(1.10, 1.02, shore);
    s.albedo = mix(s.albedo, vec3(0.055, 0.045, 0.032) * (0.6 + noise(uv * 30.0)), bank);
    // 숲 바닥: 이끼 사이로 젖은 흙과 삼나무 잎이 깔려 있습니다.
    float litter = smoothstep(0.42, 0.60, grimeAt(uv * 1.7 + 2.0, spread * 1.7).r), fleck = noise(uv * vec2(34.0, 21.0)) * noise(uv.yx * vec2(47.0, 13.0));
    s.albedo = mix(s.albedo * vec3(0.55, 0.50, 0.42), mix(vec3(0.030, 0.020, 0.012), vec3(0.13, 0.075, 0.035), fleck * 1.6), 0.85 * litter);
    s.albedo = mix(s.albedo, vec3(0.50, 0.29, 0.35), petal);
    return false;
}

// 빛나는 물체의 한 점이 rd 방향에서 보는 눈으로 내보내는 빛
vec3 emissionAt(int row, int mat, vec3 p, vec3 n, vec3 rd) {
    vec3 color = fetchRow(2, row).rgb, center = fetchRow(0, row).xyz, an = abs(n);
    vec4 h = fetchRow(1, row);
    vec3 q = (p - center) / max(h.xyz, vec3(1e-4));
    vec2 face = an.x > 0.5 ? vec2(q.z * -n.x, q.y) : vec2(q.x * n.z, q.y);
    vec2 faceHalf = an.x > 0.5 ? h.zy : h.xy;
    if (mat == MAT_LANTERN) return color * (abs(n.y) > 0.90 ? 0.02 : (0.45 + 0.9 * max(-dot(rd, n), 0.0)) * (0.72 + 0.28 * smoothstep(0.0, 0.22, abs(fract(n.y * 6.0) - 0.5))));
    if (mat == MAT_LAMP) return color * 10.0;
    if (mat == MAT_PANEL) return color * h.w;
    if (an.y > 0.5) return color * 0.02;
    bool front = min(an.x > 0.5 ? h.x : h.z, 0.12) < 0.115 && min(faceHalf.x, faceHalf.y) > 0.14;
    if (mat == MAT_SIGN) return front ? neon(row, face, color) : vec3(0.004);
    if (mat == MAT_BOX_SIGN) return front ? boxSign(row, face, faceHalf, color) : vec3(0.004);
    if (mat == MAT_AD) return color * poster(face * 0.5 + 0.5, faceHalf.x / faceHalf.y, h.w);
    if (mat == MAT_SHOJI) return shoji(face, faceHalf, color);
    vec3 d = an.x > 0.5 ? vec3(rd.z * -n.x, rd.y, abs(rd.x)) : vec3(rd.x * n.z, rd.y, abs(rd.z));
    return shopRoom(face * faceHalf, faceHalf, d, h.w, color);
}

vec3 smallColor(float v) {   // 한 수에 8비트씩 담긴 색
    int k = int(v);
    vec3 c = vec3(float(k & 255), float((k >> 8) & 255), float(k >> 16)) / 255.0;
    return c * c;
}

// spread = 이 표면에서 화면 픽셀 하나가 덮는 크기(미터). 멀수록 작게 줄여 둔 질감을 읽습니다.
Surface surfaceAt(Hit hit, vec3 p, vec3 rd, float spread) {
    Surface s = Surface(vec3(0.5), vec3(0.0), hit.n, 0.6, 0.04, false);
    vec3 color = vec3(0.42), an = abs(hit.g), center = vec3(0.0), h = vec3(1.0);
    float base = 1.0, param = 0.0;
    bool ground = hit.row < 0;
    if (!ground) {
        center = fetchRow(0, hit.row).xyz;
        vec4 b = fetchRow(1, hit.row), c = fetchRow(2, hit.row), e = fetchRow(3, hit.row);
        h = b.xyz;
        param = b.w;
        color = c.rgb;
        base = c.a;
        if (hit.shape >= TRIANGLE) { color = smallColor(e.x); base = e.y; param = e.w; }
        if (hit.mat >= MAT_GLOW) {
            s.albedo = vec3(0.0);
            s.emission = emissionAt(hit.row, hit.mat, p, hit.g, rd);
            return s;
        }
        if (hit.mat == MAT_MIRROR) { s.metal = true; s.rough = 0.0; s.albedo = color; return s; }
        if (hit.mat == MAT_FOLIAGE) {
            vec4 t = cardTexel(hit.uv, param, spread / uPixel);
            s.albedo = color * t.rgb * t.rgb;
            s.rough = 0.8;
            s.f0 = 0.0;
            return s;
        }
    }

    // 표면에 붙인 2차원 좌표(미터)와 그 두 축의 방향
    vec3 U = an.x > max(an.y, an.z) ? vec3(0, 0, 1) : vec3(1, 0, 0), V = an.y > max(an.x, an.z) ? vec3(0, 0, 1) : vec3(0, 1, 0);
    vec2 m = vec2(dot(p, U), dot(p, V));
    vec2 face = vec2(0.0), faceHalf = vec2(1.0);
    float worn = 0.0, iron = 0.0;   // 닳기 쉬운 모서리, 녹이 슬 만한 크기의 쇠붙이인지
    if (hit.shape == CAPSULE && !ground) {
        vec3 axis = normalize(h - center), t, b;
        basis(axis, t, b);
        m = vec2(atan(dot(hit.n, b), dot(hit.n, t)) * max(param, 0.05), dot(p - center, axis));
        U = cross(axis, hit.n);
        V = axis;
        iron = step(0.018, param);
        param = 0.0;
    } else if (hit.shape == BOX && !ground) {
        vec3 q = p - center;
        faceHalf = vec2(dot(h, U), dot(h, V));
        face = vec2(dot(q, U), dot(q, V));
        // 나뭇결과 금속의 결은 긴 쪽을 따라갑니다.
        if ((hit.mat == MAT_WOOD || hit.mat == 5) && faceHalf.x > faceHalf.y) { m = m.yx + center.xy; vec3 k = U; U = V; V = k; }
        else if (hit.mat == MAT_WOOD) m += center.yz * 3.7;
        // 모서리를 살짝 둥글려 빛을 받게 합니다. 칼로 자른 듯한 모서리는 가짜처럼 보입니다.
        float r = min(0.018, 0.22 * min(h.x, min(h.y, h.z)));
        vec3 edge = (1.0 - smoothstep(vec3(0.0), vec3(r), h - abs(q))) * (1.0 - an) * step(vec3(r * 1.5), h) * step(spread, r * 2.0);
        s.n = normalize(s.n + sign(q) * edge * 0.75);
        vec3 near = (1.0 - smoothstep(vec3(0.0), vec3(0.05), h - abs(q))) * (1.0 - an);
        worn = max(near.x, max(near.y, near.z));
        float big = max(h.x, max(h.y, h.z));
        iron = step(0.16, big) * step(0.05, h.x + h.y + h.z - big);   // 병이나 캔 같은 작은 물건은 녹슬지 않습니다.
    }

    if (hit.mat == 19 && hit.shape >= TRIANGLE && an.x > an.z) { m = m.yx; vec3 k = U; U = V; V = k; }   // 기와는 물매를 따라 놓입니다.

    // 접힌 천은 면마다 방향이 달라서, 이음매가 생기지 않게 하나로 이어지는 좌표를 씁니다.
    if (hit.mat == MAT_FABRIC && hit.shape >= TRIANGLE) m = p.xz + p.y * vec2(0.6, 0.8);

    int info = uRow.w + hit.mat;
    vec4 k0 = fetchRow(0, info), k1 = fetchRow(1, info);
    float layer = k0.x, meters = k1.z, slant = clamp(-dot(rd, hit.g), 0.12, 1.0);
    float lod = log2(max(spread / sqrt(slant) * float(textureSize(uTexA, 0).x) / meters, 1e-3));
    vec4 a = textureLod(uTexA, vec3(m / meters, layer), lod), b = textureLod(uTexB, vec3(m / meters, layer), lod);
    if (k1.w > 1.5) {   // 같은 사진이 줄지어 반복되지 않게, 구역마다 다른 부분을 보여 줍니다.
        float other = smoothstep(0.47, 0.53, grimeAt(m * 1.3 + 11.0, spread * 1.3).r);
        if (other > 0.0) {
            vec3 at = vec3(m / meters + vec2(0.43, 0.61), layer);
            a = mix(a, textureLod(uTexA, at, lod), other);
            b = mix(b, textureLod(uTexB, at, lod), other);
        }
    }
    a.rgb *= a.rgb;
    if (hit.mat == MAT_PAINT && param >= 0.0) {   // 깨끗한 칠. param이 음수인 곳에만 녹이 슬어 있습니다.
        a = vec4(vec3(0.47 + 0.06 * a.r), 1.0);
        b = vec4(0.5, 0.5, clamp(b.z, 0.25, 0.42), 1.0);
    }
    s.albedo = a.rgb * mix(vec3(1.0), 2.0 * color, a.a) * b.a;
    s.rough = clamp(b.z * 2.0 * (ground ? 1.0 : base) * k0.w, 0.03, 1.0);
    s.f0 = k0.y;
    s.metal = k1.x > 0.5 && a.a > 0.5;
    vec2 bump = (b.xy * 2.0 - 1.0) * k0.z * (1.0 + 0.45 * uAge);
    s.n = normalize(s.n + U * bump.x + V * bump.y);

    // 넓은 얼룩과 벽을 타고 흐른 자국. 같은 무늬가 반복되는 티를 없앱니다.
    vec4 g = grimeAt(m + center.yx * 0.7, spread);
    float dirt = k1.y, streak = an.y < 0.5 ? grimeAt(vec2(m.x, m.y * 0.6 + 3.0), spread).g : 0.5;
    s.albedo *= mix(1.0, (0.45 + 1.1 * g.r) * (0.55 + 0.9 * streak), dirt);
    if (uAge > 0.0) weather(hit.mat, m, an.y < 0.5, g, streak, worn, iron, spread, uAge * (k1.w > 0.5 ? 0.45 : 1.0), s);
    if (an.y < 0.5 && uFloor != MAT_GRAVEL) {   // 땅에서 튄 흙과 습기
        float low = smoothstep(0.75, 0.0, p.y - 0.5 * (g.b - 0.4));
        s.albedo *= 1.0 - 0.45 * low * dirt;
    }
    if (uWet > 0.0 && !s.metal && hit.mat != MAT_FABRIC) {
        float wet = uWet * (an.y > 0.5 ? 1.0 : smoothstep(0.42, 0.62, streak) * 0.8);
        s.rough = mix(s.rough, min(s.rough, 0.28), wet);
        s.albedo *= 1.0 - 0.35 * wet;
    }

    if (ground) {
        if (hit.mat == MAT_GARDEN) pond(p, spread, s);
        else if (hit.mat != MAT_GRAVEL) puddles(p, spread, 0.0, s);
        return s;
    }
    if (uFloor == MAT_GARDEN && (hit.mat == 13 || hit.mat == 22 || hit.mat == 23 || hit.mat == 19 || hit.mat == 21 || hit.mat == 2)) {
        // 그늘지고 축축한 곳의 이끼. 위를 보는 면과 땅 가까이에 두껍게 앉습니다.
        float patch_ = 0.55 * g.b + 0.45 * grimeAt(m * 2.3 + 5.0, spread * 2.3).r + 0.16 * s.n.y + 0.14 * smoothstep(1.3, 0.0, p.y);
        if (hit.mat == 23) patch_ -= 0.20 * smoothstep(1.2, 0.5, abs(p.x));   // 사람이 밟는 가운데는 깨끗합니다.
        float moss = smoothstep(0.60, 0.76, patch_) * uAge;
        s.albedo = mix(s.albedo, mix(vec3(0.020, 0.034, 0.009), vec3(0.075, 0.105, 0.026), g.r) * (0.6 + 0.8 * noise(m * 55.0)), moss);
        s.rough = mix(s.rough, 0.95, moss);
        if (hit.mat == 23 && hit.g.y > 0.9) puddles(p, spread, -0.015, s);   // 비 온 뒤의 참배길
    }
    if (uFloor == MAT_GRAVEL && hit.mat == 2 && hit.g.y > 0.9) puddles(p, spread, 0.012, s);   // 승강장에 고인 물
    vec2 side = vec2(face.x * (an.x > 0.5 ? -hit.g.x : hit.g.z), face.y);   // 앞에서 봤을 때 오른쪽이 +
    if (hit.mat == MAT_AIRCON) aircon(side, faceHalf, hit.g, s);
    else if (hit.mat == MAT_SHUTTER) { if (k1.w < 0.5) shutter(p, s); }
    else if (hit.mat == MAT_GRATE) { if (fract(m.x / 0.035) < 0.45 || fract(m.y / 0.035) < 0.2) s.albedo *= 0.05; }
    else if (hit.mat == MAT_POSTER && param > 999.0) plate(hit.row, side / faceHalf, faceHalf, m, g, s);
    else if (hit.mat == MAT_POSTER) {
        vec2 q = hit.shape == BOX ? side / faceHalf * 0.5 + 0.5 : hit.uv;
        if (uFloor == MAT_GRAVEL) {   // 습기에 바래고 귀퉁이가 뜯긴 벽보
            float torn = 0.55 * fbm(m * 5.0 + param) + 0.35 * max(abs(q.x - 0.5), abs(q.y - 0.5));
            if (torn > 0.435) { s.albedo = vec3(0.17, 0.16, 0.14) * (0.5 + 0.9 * g.r); s.rough = 0.9; return s; }
            color *= vec3(0.80, 0.74, 0.60);
        }
        s.albedo = poster(q, hit.shape == BOX ? faceHalf.x / faceHalf.y : 0.75, param) * color * (0.6 + 0.8 * g.r) * (1.0 - 0.5 * smoothstep(0.55, 0.7, g.b));
        s.rough = 0.5;
    } else if (hit.mat == MAT_HILL) {
        s.albedo = color * (0.5 + 1.0 * textureLod(uTexA, vec3(m / 60.0, TEX_GRIME), 1.0).b);
        s.rough = 1.0;
    } else if (hit.mat == MAT_PANE || hit.mat == MAT_WINDOWS) {
        vec3 d = an.x > 0.5 ? vec3(rd.z * -hit.g.x, rd.y, abs(rd.x)) : vec3(rd.x * hit.g.z, rd.y, abs(rd.z));
        float seed = param;
        vec3 tint = color;
        vec2 w = side, wh = faceHalf;
        if (hit.mat == MAT_WINDOWS) {   // 먼 건물: 벽 하나에 창을 줄지어 그립니다.
            if (an.y > 0.5) return s;
            vec2 cell = vec2(2.3, 3.0), id = floor(m / cell);
            w = (fract(m / cell) - 0.5) * cell;
            wh = vec2(0.75, 0.85);
            if (abs(w.x) > wh.x || abs(w.y) > wh.y) return s;
            seed = hash21(id + center.xz * 0.37) * 97.0;
            float lit = hash21(id + center.zx * 0.71);
            tint = lit > 0.70 ? mix(vec3(1.0, 0.66, 0.34), vec3(0.75, 0.88, 1.0), step(0.92, lit)) * 0.55 : vec3(0.0);
        }
        vec2 rim = wh - abs(w);
        float frame = min(min(rim.x, rim.y) - 0.045, abs(w.x) - 0.022);   // 미닫이창의 창틀
        if (frame < 0.0 || (wh.y > 0.8 && abs(w.y - wh.y * 0.45) < 0.018)) {
            s.albedo = vec3(0.10, 0.10, 0.105) * (0.7 + 0.6 * g.r);
            s.rough = 0.4;
            s.n = hit.n;
            return s;
        }
        s.albedo = vec3(0.006, 0.007, 0.009);
        s.f0 = 0.06;
        s.rough = 0.01;
        s.n = normalize(hit.n + U * (noise(m * 1.7 + seed) - 0.5) * 0.012 + V * (noise(m * 1.7 + 9.0 + seed) - 0.5) * 0.012);
        if (max(tint.r, max(tint.g, tint.b)) > 0.0) s.emission = livingRoom(w, wh, d, seed, tint) * 0.9;
        else if (hash21(vec2(seed, 4.0)) > 0.4) s.albedo = vec3(0.05, 0.048, 0.044);   // 불 꺼진 방의 커튼
    }
    return s;
}