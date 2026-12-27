// 표면의 색, 거칠기, 빛 세기를 수식으로 만듭니다. (이미지 텍스처 없음)
struct Surface {
    vec3 albedo;
    vec3 emission;
    vec3 n;
    float rough;
    float f0;       // 정면에서 볼 때의 반사율
    bool metal;
};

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

// 젖은 아스팔트. 낮은 곳에 물이 고여 거울 같은 웅덩이가 됩니다.
void asphalt(vec3 p, inout Surface s) {
    float height = fbm(p.xz * 0.75 + 4.0);
    float puddle = smoothstep(0.50, 0.44, height + 0.05 * abs(p.x) - 0.05);
    // 멀어서 한 픽셀보다 작아진 요철은 반짝이는 점으로만 보이므로 서서히 없앱니다.
    float detail = exp(-distance(p, uCamPos) * 0.45);
    float grain = mix(0.5, noise(p.xz * 90.0), detail);
    s.albedo = vec3(0.045, 0.046, 0.052) * (0.6 + 0.7 * grain) * mix(1.0, 0.35, puddle);
    s.f0 = 0.04;
    s.rough = mix(0.16 + 0.16 * noise(p.xz * 5.0), 0.004, puddle);
    vec2 bump = vec2(noise(p.xz * 45.0) - 0.5, noise(p.xz * 45.0 + 19.0) - 0.5) * detail;
    vec2 ripple = vec2(noise(p.xz * 3.0 + 40.0) - 0.5, noise(p.xz * 3.0 + 71.0) - 0.5);
    s.n = normalize(vec3(0, 1, 0) + vec3(1, 0, 0) * mix(bump.x * 0.10, ripple.x * 0.012, puddle)
                                  + vec3(0, 0, 1) * mix(bump.y * 0.10, ripple.y * 0.012, puddle));
}

void brick(vec2 uv, vec3 color, inout Surface s) {
    vec2 b = uv / vec2(0.24, 0.085);
    b.x += 0.5 * mod(floor(b.y), 2.0);
    vec2 id = floor(b), f = fract(b);
    vec2 edge = min(f, 1.0 - f) * vec2(0.24, 0.085);
    float face = smoothstep(0.003, 0.008, min(edge.x, edge.y));
    float grime = 0.55 + 0.75 * fbm(uv * 0.8);
    s.albedo = mix(vec3(0.09, 0.085, 0.085), color * (0.6 + 0.8 * hash21(id)), face) * grime;
    s.rough = 0.35;
    s.f0 = 0.03;
}

void concrete(vec2 uv, vec3 color, inout Surface s) {
    vec2 q = fract(uv / vec2(2.4, 1.5));
    vec2 e = min(q, 1.0 - q) * vec2(2.4, 1.5);
    float seam = smoothstep(0.004, 0.012, min(e.x, e.y));
    float streak = noise(vec2(uv.x * 6.0, uv.y * 0.35));
    s.albedo = color * (0.45 + 0.6 * fbm(uv * 1.7)) * (0.75 + 0.4 * streak) * mix(0.35, 1.0, seam);
    s.rough = 0.4;
    s.f0 = 0.03;
}

// 위층은 창문이 늘어선 벽. 일부 방만 불이 켜져 있습니다.
void windows(vec2 uv, vec3 color, inout Surface s) {
    concrete(uv, color, s);
    if (uv.y < 3.4) return;
    vec2 cell = vec2(1.7, 2.6), q = vec2(uv.x, uv.y - 3.4) / cell;
    vec2 id = floor(q), f = (fract(q) - 0.5) * cell;
    vec2 d = abs(f) - vec2(0.52, 0.72);
    float inside = max(d.x, d.y);
    if (inside > 0.0) {
        if (inside < 0.06) s.albedo = vec3(0.05);
        return;
    }
    if (min(abs(f.x), abs(f.y - 0.2)) < 0.02) { s.albedo = vec3(0.04); return; }
    s.albedo = vec3(0.012, 0.014, 0.02);
    s.rough = 0.01;
    s.f0 = 0.08;
    float r = hash21(id + floor(color.xy * 900.0));
    if (r > 0.68) {
        vec3 tint = r > 0.9 ? vec3(0.35, 0.6, 1.0) : (r > 0.86 ? vec3(1.0, 0.25, 0.6) : vec3(1.0, 0.6, 0.25));
        float blind = 0.75 + 0.25 * step(0.35, fract(f.y * 14.0));
        s.emission = tint * 0.6 * blind * (0.5 + 0.5 * smoothstep(-0.8, 0.7, f.y));
    }
}

vec3 neon(int row, vec2 uv, vec3 color) {
    int id = int(fetchRow(1, row).w);
    // 이웃 칸이 섞이지 않게 가장자리를 살짝 줄입니다.
    vec2 cell = (vec2(id % 4, id / 4) + clamp(uv * 0.5 + 0.5, 0.004, 0.996)) / vec2(4.0, 4.0);
    float d = textureLod(uSigns, cell, 0.0).r * 0.25;
    float core = smoothstep(0.024, 0.010, d);
    float glow = exp(-d * 26.0);
    return color * (0.05 + 2.6 * glow) + mix(color, vec3(1.0), 0.45) * 9.0 * core;
}

// 쇼윈도: 창틀과 안쪽 선반의 실루엣
vec3 shopWindow(vec2 uv, vec2 half_, vec3 color, float kind) {
    vec2 p = uv * half_;
    float pane = abs(fract(p.x / 0.8 + 0.5) - 0.5) * 0.8;
    float frame = step(0.03, pane) * step(0.03, half_.y - abs(p.y)) * step(0.03, half_.x - abs(p.x));
    float shelf = 1.0;
    float level = floor((p.y + half_.y) / 0.42);
    float y = fract((p.y + half_.y) / 0.42) * 0.42;
    if (level < 3.0) {
        float slot = floor(p.x / 0.13);
        float h = 0.10 + 0.2 * hash21(vec2(slot, level + kind * 17.0));
        float w = abs(fract(p.x / 0.13) - 0.5) * 0.13;
        if (y < h && w < 0.048) shelf = 0.18 + 0.3 * hash21(vec2(slot + 9.0, level));
        if (y < 0.025) shelf = 0.12;
    }
    float light = 0.55 + 0.9 * smoothstep(-1.0, 1.0, uv.y);
    return color * light * shelf * mix(0.02, 1.0, frame) * 0.62;
}

// 자판기: 음료 캔이 줄지어 보입니다.
vec3 vending(vec2 uv, vec3 color, float kind) {
    vec2 p = uv * vec2(0.42, 0.72);
    if (p.y < -0.38) return color * (abs(p.y + 0.54) < 0.07 && abs(p.x) < 0.28 ? 0.02 : 0.25);
    vec2 g = vec2(p.x / 0.105, (p.y + 0.38) / 0.275);
    vec2 id = floor(g), f = fract(g);
    if (f.y < 0.1) return color * (abs(f.x - 0.5) < 0.22 ? 2.5 : 0.4);
    if (abs(f.x - 0.5) < 0.33 && f.y > 0.16 && f.y < 0.8) {
        float h = hash21(id + kind * 31.0);
        vec3 can = 0.5 + 0.5 * cos(6.2831 * (h + vec3(0.0, 0.33, 0.67)));
        float band = step(0.35, f.y) * step(f.y, 0.55);
        return mix(can, vec3(1.0), band * 0.7) * (0.25 + 0.5 * f.x);
    }
    return color * 0.75;
}

// 창호지 문: 나무 창살과 은은하게 비치는 종이
vec3 shoji(vec2 uv, vec2 half_, vec3 color) {
    vec2 p = uv * half_, g = abs(fract(p / vec2(0.42, 0.36)) - 0.5) * vec2(0.42, 0.36);
    float bar = smoothstep(0.012, 0.018, 0.21 - g.x) * smoothstep(0.012, 0.018, 0.18 - g.y);
    vec2 rim = half_ - abs(p);
    bar *= step(0.05, min(rim.x, rim.y));
    return color * (0.75 + 0.35 * noise(p * 3.0)) * mix(0.03, 1.15, bar);
}

// 광택 나는 바닥 타일
void terrazzo(vec2 uv, vec3 color, inout Surface s) {
    vec2 q = fract(uv / 0.6), e = min(q, 1.0 - q) * 0.6;
    float seam = smoothstep(0.002, 0.006, min(e.x, e.y)), near = exp(-distance(uv, uCamPos.xz) * 0.35);
    float chip = mix(0.5, noise(uv * 55.0), near);
    s.albedo = color * (0.75 + 0.35 * chip) * (0.92 + 0.16 * hash21(floor(uv / 0.6))) * mix(0.45, 1.0, seam);
    s.f0 = 0.05;
}

// 유약 바른 벽 타일
void tiles(vec2 uv, vec3 color, inout Surface s) {
    vec2 b = uv / vec2(0.30, 0.15);
    b.x += 0.5 * mod(floor(b.y), 2.0);
    vec2 f = fract(b), e = min(f, 1.0 - f) * vec2(0.30, 0.15);
    float face = smoothstep(0.002, 0.006, min(e.x, e.y));
    s.albedo = mix(vec3(0.16), color * (0.86 + 0.22 * hash21(floor(b))), face);
    if (face < 0.5) s.rough = 0.5;
}

void wood(vec2 uv, vec3 color, inout Surface s) {
    s.albedo = color * (0.6 + 0.5 * noise(uv * vec2(22.0, 1.6)) + 0.3 * noise(uv * vec2(3.0, 0.6)));
    s.f0 = 0.03;
}

void stone(vec3 p, vec2 uv, vec3 color, inout Surface s) {
    float moss = smoothstep(0.50, 0.68, fbm(p.xz * 1.3 + p.y * 0.9)) * (uFloor == MAT_GARDEN ? 1.0 : 0.0);
    s.albedo = mix(color * (0.55 + 0.85 * fbm(uv * 3.1)), vec3(0.05, 0.09, 0.03), moss * 0.8);
    s.f0 = 0.02;
}

// 나뭇잎과 꽃: 송이마다 색과 방향을 조금씩 다르게 합니다.
void foliage(vec3 p, vec3 color, inout Surface s) {
    vec3 id = floor(p * 9.0);
    float near = 1.0 - smoothstep(15.0, 50.0, distance(p, uCamPos));
    vec3 h = vec3(hash21(id.xy + id.z * 17.0), hash21(id.yz + id.x * 31.0), hash21(id.zx + id.y * 23.0));
    s.n = normalize(s.n + (h - 0.5) * 1.1 * near + vec3(0.0, 0.5, 0.0));
    s.albedo = color * mix(1.0, 0.70 + 0.60 * h.x, near);
    s.f0 = 0.0;
    s.rough = 0.9;
}

void gravel(vec2 uv, inout Surface s) {
    float near = exp(-distance(uv, uCamPos.xz) * 0.2);
    s.albedo = vec3(0.075, 0.072, 0.070) * (0.4 + 1.2 * mix(0.5, noise(uv * 26.0), near)) * (0.7 + 0.6 * noise(uv * 1.3));
    s.f0 = 0.0;
    s.rough = 0.9;
}

// 정원 바닥: 풀밭 위의 돌길, 물결이 이는 연못, 흩어진 꽃잎
void garden(vec3 p, inout Surface s) {
    vec2 uv = p.xz;
    float near = exp(-distance(p, uCamPos) * 0.12);
    float shore = length((uv - vec2(2.0, -12.0)) / vec2(10.0, 6.5)) + 0.16 * (fbm(uv * 0.55) - 0.5);
    vec2 cell = floor(uv / 0.32), at = (cell + 0.2 + 0.6 * vec2(hash21(cell), hash21(cell + 5.0))) * 0.32;
    float petal = step(0.55, hash21(cell + 11.0)) * (1.0 - smoothstep(0.020, 0.030, distance(uv, at))) * smoothstep(0.05, 0.4, near);
    if (shore < 1.0) {   // 물
        vec2 w = vec2(noise(uv * 2.2 + 3.0) - 0.5, noise(uv * 2.2 + 41.0) - 0.5);
        s.albedo = mix(vec3(0.006, 0.014, 0.014), vec3(0.55, 0.26, 0.33), petal);
        s.f0 = 0.03;
        s.rough = petal > 0.5 ? 0.6 : 0.004;
        s.n = normalize(vec3(w.x * 0.018, 1.0, w.y * 0.018));
        return;
    }
    s.f0 = 0.0;
    s.rough = 0.9;
    float blade = mix(0.5, noise(uv * vec2(60.0, 45.0)), near);
    s.albedo = mix(vec3(0.030, 0.060, 0.018), vec3(0.075, 0.115, 0.035), blade) * (0.55 + 0.9 * fbm(uv * 0.9));
    if (shore < 1.09) s.albedo = vec3(0.10, 0.095, 0.085) * (0.4 + noise(uv * 9.0));   // 물가의 자갈
    // 돌길: 줄마다 어긋나게 놓은 판석
    vec2 q = uv / vec2(1.05, 0.72);
    q.x += 0.5 + 0.3 * sin(floor(q.y) * 2.4);
    vec2 f = fract(q), e = min(f, 1.0 - f) * vec2(1.05, 0.72);
    float slab = smoothstep(0.02, 0.05, min(e.x, e.y)) * step(abs(floor(q.x)), 1.0) * step(abs(uv.x), 1.75) * step(abs(uv.y + 4.5), 25.0);
    if (slab > 0.0) {
        s.albedo = mix(s.albedo, vec3(0.20, 0.20, 0.205) * (0.5 + 0.8 * fbm(uv * 3.0)) * (0.8 + 0.4 * hash21(floor(q))), slab);
        if (slab > 0.5) { s.f0 = 0.03; s.rough = 0.45; }
    }
    s.albedo = mix(s.albedo, vec3(0.62, 0.30, 0.38), petal);
}

// 실외기: 둥근 팬 그릴. 넓은 옆면에만 그립니다.
void aircon(vec2 p, vec2 half_, vec3 n, inout Surface s) {
    if (abs(n.x) < 0.5) return;
    float r = length(p - vec2(-0.08, 0.0));
    if (r < 0.25) {
        float ring = step(0.3, fract(r / 0.035));
        s.albedo *= r < 0.05 ? 0.6 : mix(0.7, 0.05, ring);
    } else if (p.x > 0.24 && fract(p.y / 0.05) < 0.4) s.albedo *= 0.25;
    if (max(abs(p.x) - half_.x, abs(p.y) - half_.y) > -0.012) s.albedo *= 0.4;
}

// 셔터: 물결 모양으로 골이 진 금속판
void shutter(vec3 p, inout Surface s) {
    s.metal = true;
    float a = p.y / 0.09 * 2.0 * PI;
    s.n = normalize(s.n + vec3(0.0, 0.28 * cos(a), 0.0));
    s.albedo *= 0.65 + 0.35 * smoothstep(-1.0, -0.6, sin(a));
}

// 빛나는 물체의 한 점이 내는 빛
vec3 emissionAt(int row, int mat, vec3 p, vec3 n) {
    vec3 color = fetchRow(2, row).rgb, center = fetchRow(0, row).xyz, an = abs(n);
    vec4 h = fetchRow(1, row);
    vec3 q = (p - center) / max(h.xyz, vec3(1e-4));
    vec2 face = an.x > 0.5 ? vec2(q.z * -n.x, q.y) : vec2(q.x * n.z, q.y);
    vec2 faceHalf = an.x > 0.5 ? h.zy : h.xy;
    if (mat == MAT_LANTERN) return color * (abs(n.y) > 0.88 ? 0.1 : 1.0 + 1.1 * smoothstep(0.1, 0.5, abs(fract(n.y * 5.0) - 0.5)));
    if (mat == MAT_LAMP) return color * 10.0;
    if (mat == MAT_PANEL) return color * h.w;
    if (an.y > 0.5) return color * 0.05;
    if (mat == MAT_SIGN) return min(an.x > 0.5 ? h.x : h.z, 0.06) < 0.055 && min(faceHalf.x, faceHalf.y) > 0.1
                                    ? neon(row, face, color) : color * 0.05;
    if (mat == MAT_SHOP) return shopWindow(face, faceHalf, color, h.w);
    if (mat == MAT_SHOJI) return shoji(face, faceHalf, color);
    return vending(face, color, h.w);
}

Surface surfaceAt(Hit hit, vec3 p) {
    Surface s = Surface(vec3(0.5), vec3(0.0), hit.n, 0.6, 0.04, false);
    if (hit.row < 0) {
        if (hit.mat == MAT_GARDEN) garden(p, s);
        else if (hit.mat == MAT_GRAVEL) gravel(p.xz, s);
        else asphalt(p, s);
        return s;
    }

    vec4 c = fetchRow(2, hit.row);
    vec3 center = fetchRow(0, hit.row).xyz, h = fetchRow(1, hit.row).xyz;
    vec3 an = abs(hit.n);
    // 벽면에 붙인 2차원 좌표: 가로는 벽을 따라, 세로는 높이
    vec2 wall = an.x > 0.5 ? p.zy : (an.z > 0.5 ? p.xy : p.xz);
    vec3 q = (p - center) / max(h, vec3(1e-4));
    vec2 face = an.x > 0.5 ? vec2(q.z * -hit.n.x, q.y) : vec2(q.x * hit.n.z, q.y);
    vec2 faceHalf = an.x > 0.5 ? h.zy : h.xy;

    s.albedo = c.rgb;
    s.rough = c.a;
    bool roof = an.y > 0.5 && (hit.mat == MAT_BRICK || hit.mat == MAT_WINDOWS);
    if (roof) concrete(wall, c.rgb * 0.7, s);   // 벽돌이나 창문 무늬가 지붕에 그려지지 않게
    else if (hit.mat == MAT_BRICK) brick(wall, c.rgb, s);
    else if (hit.mat == MAT_CONCRETE) concrete(wall, c.rgb, s);
    else if (hit.mat == MAT_WINDOWS) windows(wall, c.rgb, s);
    else if (hit.mat == MAT_PAINT) s.albedo *= 0.7 + 0.5 * fbm(wall * 3.0);
    else if (hit.mat == MAT_AIRCON) aircon(face * faceHalf, faceHalf, hit.n, s);
    else if (hit.mat == MAT_SHUTTER) shutter(p, s);
    else if (hit.mat == MAT_METAL) { s.metal = true; s.rough *= 0.7 + 0.5 * noise(wall * 7.0); }
    else if (hit.mat == MAT_MIRROR) { s.metal = true; s.rough = 0.0; }
    else if (hit.mat == MAT_TERRAZZO) terrazzo(wall, c.rgb, s);
    else if (hit.mat == MAT_TILE) tiles(wall, c.rgb, s);
    else if (hit.mat == MAT_WOOD) wood(wall, c.rgb, s);
    else if (hit.mat == MAT_STONE) stone(p, wall, c.rgb, s);
    else if (hit.mat == MAT_FOLIAGE) foliage(p, c.rgb, s);
    else if (hit.mat >= MAT_GLOW) {
        s.albedo = vec3(0.0);
        s.emission = emissionAt(hit.row, hit.mat, p, hit.n);
    }
    return s;
}
