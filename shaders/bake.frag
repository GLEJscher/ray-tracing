// 질감 굽기: 벽돌, 콘크리트, 나무 같은 표면을 프로그램을 켤 때 한 번 그려 둡니다.
// 사진 없이 수식으로 그리지만, 매 프레임이 아니라 한 번뿐이라 균열과 때까지 넣을 수 있습니다.
// 모든 무늬는 가장자리가 이어지도록 주기를 맞춥니다.
layout(location = 0) out vec4 oA;
layout(location = 1) out vec4 oB;
uniform int uLayer, uPass;     // 0단계: 색과 높이, 1단계: 높이에서 법선과 그늘
uniform float uMeters;
uniform vec2 uSize;
uniform sampler2D uColor, uHeight;

uint mixBits(uint h) { h ^= h >> 16u; h *= 0x7feb352du; h ^= h >> 15u; h *= 0x846ca68bu; return h ^ (h >> 16u); }
float hash(ivec2 p, ivec2 per, int seed) {
    p = ((p % per) + per) % per;
    return float(mixBits(uint(p.x) + 7919u * uint(p.y) + 104729u * uint(seed)) >> 8u) / 16777216.0;
}
vec2 hash2(ivec2 p, ivec2 per, int seed) { return vec2(hash(p, per, seed), hash(p, per, seed + 57)); }
float vn(vec2 p, ivec2 per, int seed) {
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    return mix(mix(hash(i, per, seed), hash(i + ivec2(1, 0), per, seed), f.x),
               mix(hash(i + ivec2(0, 1), per, seed), hash(i + ivec2(1, 1), per, seed), f.x), f.y);
}
float fb(vec2 uv, ivec2 per, int oct, int seed) {
    float s = 0.0, a = 0.5, t = 0.0;
    for (int i = 0; i < oct; i++) {
        s += a * vn(uv * vec2(per), per, seed + i);
        t += a;
        a *= 0.5;
        per *= 2;
    }
    return s / t;
}
float fb(vec2 uv, int per, int oct, int seed) { return fb(uv, ivec2(per), oct, seed); }
// 가장 가까운 점과 두 번째 점까지의 거리, 가까운 점의 번호
vec2 cells(vec2 uv, int per, int seed, out ivec2 id) {
    vec2 p = uv * float(per);
    ivec2 b = ivec2(floor(p));
    vec2 d = vec2(9.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            ivec2 c = b + ivec2(x, y);
            float k = length(vec2(c) + 0.1 + 0.8 * hash2(c, ivec2(per), seed) - p);
            if (k < d.x) { d = vec2(k, d.x); id = c; }
            else if (k < d.y) d.y = k;
        }
    id = ((id % per) + per) % per;
    return d;
}
// 구불구불한 실금. 1 = 금
float crack(vec2 uv, int per, int seed, float width) {
    ivec2 id;
    vec2 w = uv + 0.05 * (vec2(fb(uv, 6, 5, seed + 3), fb(uv, 6, 5, seed + 9)) - 0.5) * 3.0 / float(per);
    vec2 d = cells(w, per, seed, id);
    float broken = smoothstep(0.45, 0.6, fb(uv, per * 2, 3, seed + 20));
    return (1.0 - smoothstep(0.0, width * float(per), d.y - d.x)) * broken;
}
float sat(float x) { return clamp(x, 0.0, 1.0); }

void paint(vec2 uv, out vec3 c, out float mask, out float h, out float rough) {
    ivec2 id;
    c = vec3(0.5); mask = 1.0; h = 0.0; rough = 0.6;
    vec2 m = uv * uMeters;                 // 미터 좌표
    float big = fb(uv, 3, 6, 1), fine = fb(uv, 64, 4, 2), grain = vn(uv * 512.0, ivec2(512), 3);
    if (uLayer == 0) {                     // 아스팔트: 박힌 돌과 금
        vec2 s = cells(uv, 230, 5, id), s2 = cells(uv, 110, 8, id);
        float tone = hash(id, ivec2(110), 4), stone = smoothstep(0.62, 0.30, s2.x);
        h = 0.0035 * stone * (0.4 + tone) + 0.0018 * (1.0 - s.x) + 0.004 * big;
        c = vec3(0.30 + 0.35 * stone * tone * tone + 0.12 * (1.0 - s.x)) * (0.75 + 0.5 * big);
        c *= mix(vec3(1.0), vec3(1.12, 1.0, 0.88), tone);
        float k = crack(uv, 3, 11, 0.0035), patchy = smoothstep(0.55, 0.57, fb(uv, 2, 3, 40));
        c *= mix(1.0, 0.72, patchy);
        h -= 0.008 * k;
        c *= 1.0 - 0.7 * k;
        rough = 0.72 - 0.2 * stone * tone;
    } else if (uLayer == 1) {              // 벽돌
        vec2 b = uv * vec2(8.0, 24.0), size = vec2(0.24, 0.08);
        b.x += 0.5 * mod(floor(b.y), 2.0);
        ivec2 i = ivec2(floor(b));
        vec2 f = fract(b), wob = (vec2(fb(uv, 40, 3, 6), fb(uv, 40, 3, 7)) - 0.5) * 0.006;
        vec2 e = min(f, 1.0 - f) * size + wob;
        float edge = min(e.x, e.y), t = hash(i, ivec2(8, 24), 9), t2 = hash(i, ivec2(8, 24), 12);
        float face = smoothstep(0.004, 0.0075, edge), chip = smoothstep(0.66, 0.72, fb(uv, 30, 4, 13)) * step(0.6, t2);
        face *= 1.0 - chip * smoothstep(0.03, 0.0, edge);
        vec3 brick = mix(vec3(0.42, 0.38, 0.36), vec3(0.62, 0.56, 0.50), t) * (0.75 + 0.5 * fine);
        if (t2 > 0.88) brick *= vec3(0.55, 0.52, 0.56);                       // 그을린 벽돌
        brick = mix(brick, vec3(0.75), 0.5 * smoothstep(0.62, 0.8, fb(uv, 5, 5, 15)));   // 백화
        c = mix(vec3(0.17, 0.16, 0.15) * (0.7 + 0.6 * fine), brick, face);
        mask = face;
        h = 0.007 * face + 0.0015 * fine + 0.002 * (t - 0.5) * face - 0.0015 * smoothstep(0.75, 0.9, grain) * face;
        rough = mix(0.9, 0.72 + 0.1 * t, face);
    } else if (uLayer == 2) {              // 거푸집 콘크리트
        vec2 q = uv * vec2(2.0, 4.0), f = fract(q), e = min(f, 1.0 - f) * vec2(1.8, 0.9);
        float seam = 1.0 - smoothstep(0.002, 0.007, min(e.x, e.y)), t = hash(ivec2(floor(q)), ivec2(2, 4), 3);
        vec2 hole = abs(abs(f - 0.5) * vec2(1.8, 0.9) - vec2(0.6, 0.27));
        float tie = 1.0 - smoothstep(0.012, 0.015, length(hole));
        float pit = 0.0;
        vec2 d = cells(uv, 90, 21, id);
        if (hash(id, ivec2(90), 22) > 0.86) pit = smoothstep(0.20, 0.08, d.x) * hash(id, ivec2(90), 24);
        float drip = fb(uv, ivec2(40, 2), 4, 25), k = crack(uv, 3, 31, 0.0016);
        c = vec3(0.5) * (0.62 + 0.62 * big) * (0.86 + 0.28 * fine) * (0.93 + 0.14 * t) * (0.80 + 0.4 * drip);
        c *= (1.0 - 0.45 * seam) * (1.0 - 0.75 * tie) * (1.0 - 0.5 * pit) * (1.0 - 0.7 * k);
        h = 0.002 * big + 0.0006 * fine - 0.003 * seam - 0.012 * tie - 0.004 * pit - 0.003 * k + 0.0015 * t;
        rough = 0.62 + 0.2 * big;
    } else if (uLayer == 3) {              // 낡은 칠을 한 미장 벽
        float peel = smoothstep(0.615, 0.63, fb(uv, 4, 7, 33)), k = crack(uv, 4, 35, 0.0018);
        c = vec3(0.5) * (0.78 + 0.4 * big) * (0.92 + 0.16 * fine) * (0.85 + 0.3 * fb(uv, ivec2(48, 3), 4, 36));
        c = mix(c, vec3(0.24, 0.23, 0.215) * (0.7 + 0.6 * fine), peel);
        mask = 1.0 - peel;
        c *= 1.0 - 0.75 * k;
        h = 0.0022 * fb(uv, 150, 3, 37) + 0.004 * big - 0.0025 * peel - 0.003 * k;
        rough = 0.75 + 0.15 * peel;
    } else if (uLayer == 4) {              // 유약 타일. 한 장씩 조금 기울어 반사가 자연스럽게 흩어집니다.
        vec2 q = uv * vec2(4.0, 8.0), f = fract(q), e = min(f, 1.0 - f) * vec2(0.30, 0.15);
        ivec2 i = ivec2(floor(q));
        float edge = min(e.x, e.y), face = smoothstep(0.0018, 0.0035, edge), t = hash(i, ivec2(4, 8), 41);
        vec2 tilt = hash2(i, ivec2(4, 8), 42) - 0.5;
        float dirt = smoothstep(0.45, 0.75, big);
        c = mix(vec3(0.20, 0.19, 0.17) * (1.0 - 0.6 * dirt), vec3(0.46 + 0.10 * t) * (0.97 + 0.06 * fine), face);
        c *= 1.0 - 0.35 * dirt * smoothstep(0.03, 0.0, edge);
        float k = t > 0.86 ? crack(uv, 6, 45, 0.0011) : 0.0;
        c *= 1.0 - 0.8 * k;
        mask = face;
        h = face * (0.0022 + dot(tilt, f - 0.5) * 0.0016) - 0.0010 * exp(-edge * 260.0) + 0.0003 * fb(uv, 12, 2, 46);
        rough = mix(0.85, 0.12 + 0.14 * dirt, face);
    } else if (uLayer == 5) {              // 테라조 바닥
        vec2 q = uv * 2.0, f = fract(q), e = min(f, 1.0 - f) * 0.6;
        float seam = 1.0 - smoothstep(0.0012, 0.0026, min(e.x, e.y));
        c = vec3(0.44 + 0.05 * fine);
        vec2 d = cells(uv, 75, 51, id);
        float t = hash(id, ivec2(75), 52);
        c = mix(c, mix(vec3(0.20, 0.19, 0.18), vec3(0.78, 0.72, 0.62), t), smoothstep(0.42, 0.36, d.x) * step(0.35, fract(t * 7.0)));
        d = cells(uv, 200, 55, id);
        t = hash(id, ivec2(200), 56);
        c = mix(c, vec3(0.25 + 0.5 * t), smoothstep(0.40, 0.32, d.x) * 0.7);
        c *= (0.92 + 0.12 * hash(ivec2(floor(q)), ivec2(2), 57)) * (1.0 - 0.6 * seam);
        float scuff = smoothstep(0.5, 0.8, fb(uv, 6, 6, 58));
        h = -0.0012 * seam + 0.0004 * fb(uv, 5, 2, 59);
        rough = 0.15 + 0.30 * scuff + 0.5 * seam;
    } else if (uLayer == 6) {              // 칠한 철판: 긁힘과 녹
        float rust = smoothstep(0.735, 0.765, fb(uv, 6, 8, 61)), edge = smoothstep(0.70, 0.735, fb(uv, 6, 8, 61));
        float scratch = smoothstep(0.80, 0.86, vn(uv * vec2(9.0, 420.0) + big * 3.0, ivec2(9, 420), 63)) * smoothstep(0.45, 0.7, fb(uv, 7, 3, 64));
        c = vec3(0.5) * (0.85 + 0.3 * big) * (0.96 + 0.08 * grain);
        c = mix(c, vec3(0.62), scratch * 0.35);
        c = mix(c, vec3(0.21, 0.10, 0.05) * (0.5 + fine), rust);
        mask = 1.0 - rust;
        h = 0.0004 * fb(uv, 90, 2, 65) + 0.0012 * edge - 0.0010 * rust + 0.0012 * rust * fine - 0.0002 * scratch;
        rough = mix(0.60 + 0.25 * big, 1.6, rust);
    } else if (uLayer == 7) {              // 결이 있는 스테인리스
        float line = 0.6 * vn(uv * vec2(400.0, 5.0), ivec2(400, 5), 71) + 0.4 * vn(uv * vec2(180.0, 2.0), ivec2(180, 2), 72);
        float smudge = smoothstep(0.25, 0.85, fb(uv, 4, 3, 73));
        c = vec3(0.47 + 0.06 * line) * (1.0 - 0.15 * smudge);
        h = 0.00012 * line;
        rough = 0.80 + 0.15 * line + 0.20 * smudge;
    } else if (uLayer == 8) {              // 널빤지
        float n = floor(uv.x * 10.0), f = fract(uv.x * 10.0), t = hash(ivec2(int(n), 0), ivec2(10, 1), 81);
        vec2 w = vec2(uv.x, uv.y + t);
        float bend = fb(w, ivec2(10, 2), 4, 82), rings = 0.5 + 0.5 * sin((f * 3.0 + bend * 9.0 + t * 20.0) * 6.2831);
        float fiber = fb(w, ivec2(160, 4), 3, 83), gap = 1.0 - smoothstep(0.006, 0.02, min(f, 1.0 - f));
        c = vec3(0.5) * mix(0.62, 1.08, 0.45 * rings + 0.55 * fiber) * (0.75 + 0.5 * t) * (0.8 + 0.4 * big);
        c *= mix(vec3(1.0), vec3(0.85, 0.92, 1.0), smoothstep(0.5, 0.75, fb(uv, 5, 5, 85)) * 0.6);   // 바랜 부분
        c *= 1.0 - 0.8 * gap;
        h = 0.0012 * fiber + 0.0007 * rings - 0.004 * gap + 0.001 * t;
        rough = 0.9 - 0.25 * rings + 0.2 * fiber;
    } else if (uLayer == 9) {              // 화강암
        cells(uv, 260, 91, id);
        float t = hash(id, ivec2(260), 92);
        cells(uv, 130, 93, id);
        float t2 = hash(id, ivec2(130), 94);
        c = vec3(0.5) * (0.70 + 0.35 * t + 0.25 * t2) * (0.7 + 0.6 * big);
        if (t > 0.88) c *= 0.4;
        float moss = smoothstep(0.60, 0.72, fb(uv, 5, 6, 95));
        c = mix(c, vec3(0.13, 0.15, 0.06) * (0.6 + 0.8 * fine), moss * 0.7);
        mask = 1.0 - moss * 0.7;
        h = 0.0010 * t + 0.0022 * fine + 0.004 * big;
        rough = 0.9 + 0.2 * moss;
    } else if (uLayer == 10) {             // 이끼 낀 바위
        float rid = 1.0 - abs(2.0 * fb(uv, 4, 7, 101) - 1.0), k = crack(uv, 4, 103, 0.006);
        float moss = smoothstep(0.50, 0.62, fb(uv, 4, 6, 104));
        c = vec3(0.5) * (0.45 + 0.75 * rid * rid) * (0.75 + 0.5 * fine) * (1.0 - 0.6 * k);
        c = mix(c, vec3(0.11, 0.16, 0.045) * (0.5 + fb(uv, 120, 3, 105)), moss);
        mask = 1.0 - moss;
        h = 0.05 * rid + 0.008 * fine - 0.02 * k + 0.012 * moss * fb(uv, 90, 2, 106);
        rough = 1.0;
    } else if (uLayer == 11) {             // 잔디와 흙
        float soil = smoothstep(0.55, 0.70, fb(uv, 5, 6, 111)), blades = 0.0;
        for (int k = 0; k < 4; k++) {      // 여러 방향으로 누운 풀잎
            float a = float(k) * 0.8 + 0.4;
            ivec2 per = k == 0 ? ivec2(260, 34) : (k == 1 ? ivec2(34, 260) : (k == 2 ? ivec2(200, 60) : ivec2(70, 210)));
            blades = max(blades, vn(uv * vec2(per) + 6.0 * fb(uv, 12, 2, 112 + k), per, 115 + k) * (0.7 + 0.3 * sin(a)));
        }
        c = mix(vec3(0.16, 0.24, 0.07), vec3(0.46, 0.52, 0.20), blades * blades) * (0.55 + 0.8 * big);
        c = mix(c, vec3(0.30, 0.42, 0.13), 0.3 * smoothstep(0.5, 0.7, fb(uv, 9, 4, 119)));
        c = mix(c, vec3(0.20, 0.145, 0.095) * (0.5 + fine), soil * 0.75);
        h = 0.02 * blades * (1.0 - soil) + 0.012 * fine;
        rough = 1.0;
    } else if (uLayer == 12) {             // 자갈
        vec2 d = cells(uv, 34, 121, id), d2 = cells(uv, 70, 122, id);
        float t = hash(id, ivec2(70), 123), top = d.x < 0.42 ? 1.0 : 0.0;
        cells(uv, 34, 121, id);
        float t1 = hash(id, ivec2(34), 124);
        float dome = sqrt(sat(1.0 - d.x * d.x * 2.6)), dome2 = sqrt(sat(1.0 - d2.x * d2.x * 2.6));
        c = mix(vec3(0.26, 0.22, 0.19), vec3(0.58, 0.56, 0.54), mix(t, t1, top)) * (0.7 + 0.5 * fine);
        c *= 0.35 + 0.65 * mix(dome2, dome, top);
        h = max(0.020 * dome, 0.010 * dome2) + 0.002 * fine;
        rough = 1.0;
    } else if (uLayer == 13) {             // 천막 천
        vec2 w = sin(uv * 6.2831 * 160.0);
        float fold = fb(uv, 3, 4, 131), stain = smoothstep(0.55, 0.8, fb(uv, 4, 6, 133));
        c = vec3(0.5) * (0.9 + 0.08 * w.x * w.y) * (1.0 - 0.3 * stain) * (0.85 + 0.3 * fold);
        h = 0.012 * fold + 0.00025 * w.x * w.y;
        rough = 1.0;
    } else if (uLayer == 14) {             // 나무껍질
        float a = 1.0 - abs(2.0 * fb(uv, ivec2(9, 2), 5, 141) - 1.0), b = 1.0 - abs(2.0 * fb(uv, ivec2(22, 5), 4, 142) - 1.0);
        float ridge = 0.6 * a + 0.4 * b, ring = smoothstep(0.62, 0.7, fb(uv, ivec2(4, 40), 3, 143));
        c = vec3(0.5) * (0.30 + 1.0 * ridge * ridge) * (0.75 + 0.5 * fine) * (1.0 + 0.5 * ring);
        h = 0.016 * ridge + 0.002 * fine;
        rough = 1.0;
    } else if (uLayer == 16) {             // 기와: 볼록한 골과 겹친 단
        vec2 q = uv * vec2(4.0, 4.0), f = fract(q);
        float x = abs(f.x - 0.5) * 2.0, rib = x < 0.42 ? sqrt(1.0 - x * x / 0.1764) : 0.0, t = hash(ivec2(floor(q)), ivec2(4), 161);
        float lap = 1.0 - f.y;
        c = vec3(0.5) * (0.75 + 0.35 * t) * (0.7 + 0.5 * fine) * (0.8 + 0.4 * big) * (1.0 - 0.6 * smoothstep(0.94, 1.0, f.y));
        h = 0.045 * rib + 0.016 * lap + 0.02 * (x > 0.42 ? (x - 0.42) * (x - 0.42) : 0.0) + 0.001 * fine;
        rough = 0.8 + 0.3 * t;
    } else if (uLayer == 17) {             // 넓은 얼룩
        c = vec3(fb(uv, 4, 8, 171), fb(uv, ivec2(96, 5), 6, 172), fb(uv, 24, 6, 173));
        mask = fb(uv, 12, 5, 174);
    } else if (uLayer == 18) {             // 점자 블록
        vec2 q = fract(uv * 2.0), e = min(q, 1.0 - q) * 0.3, f = (fract(q * 6.0) - 0.5) * 0.05;
        float dome = 1.0 - smoothstep(0.012, 0.017, length(f)), seam = 1.0 - smoothstep(0.001, 0.003, min(e.x, e.y));
        c = vec3(0.5) * (0.75 + 0.35 * big) * (0.9 + 0.2 * fine) * (0.9 + 0.2 * dome) * (1.0 - 0.7 * seam);
        h = 0.005 * dome - 0.003 * seam;
        rough = 0.8 + 0.3 * big;
    } else {                               // 보도블록
        vec2 q = uv * vec2(6.0, 12.0);
        q.x += 0.5 * mod(floor(q.y), 2.0);
        ivec2 i = ivec2(floor(q));
        vec2 f = fract(q), e = min(f, 1.0 - f) * vec2(0.2, 0.1);
        float t = hash(i, ivec2(6, 12), 191), face = smoothstep(0.0015, 0.006, min(e.x, e.y) + 0.002 * (fine - 0.5));
        c = mix(vec3(0.12), mix(vec3(0.40, 0.36, 0.34), vec3(0.62, 0.58, 0.54), t) * (0.7 + 0.6 * fine), face) * (0.8 + 0.4 * big);
        h = 0.006 * face + 0.003 * t * face + 0.0015 * fine;
        rough = 0.85;
    }
}

// 잎 하나를 그림에 얹습니다. 나중에 얹은 잎이 위에 놓입니다.
void leaf(vec2 p, vec2 at, float a, vec2 size, vec3 tone, inout vec4 o) {
    vec2 d = p - at, q = vec2(cos(a) * d.x + sin(a) * d.y, -sin(a) * d.x + cos(a) * d.y) / size;
    if (abs(q.x) > 1.0) return;
    float w = (1.0 - q.x * q.x) * (0.9 - 0.25 * q.x), e = w - abs(q.y);
    if (e > 0.0) o = vec4(tone * (0.75 + 0.35 * abs(q.y)) * (abs(q.y) < 0.06 ? 0.8 : 1.0), 1.0);
}
void cards(vec2 uv, out vec4 o) {
    ivec2 k = ivec2(uv * 2.0);
    vec2 p = fract(uv * 2.0) - 0.5;
    int id = k.x + 2 * k.y;
    o = vec4(id == 0 ? vec3(0.45, 0.32, 0.36) : vec3(0.25, 0.4, 0.15), 0.0);
    const ivec2 per = ivec2(4096);
    if (id < 2) {
        for (int i = 0; i < 5; i++) {      // 잔가지
            float a = float(i) * 1.2566 + 0.4, l = clamp(dot(p, vec2(cos(a), sin(a))), 0.0, 0.40);
            if (length(p - vec2(cos(a), sin(a)) * l) < 0.006 * (1.2 - l)) o = vec4(0.16, 0.11, 0.09, 1.0);
        }
        int n = id == 0 ? 46 : 70;
        for (int i = 0; i < n; i++) {
            vec2 r = hash2(ivec2(i, id), per, 201);
            float a = 6.2831 * r.x, d = 0.41 * sqrt(r.y), t = hash(ivec2(i, id), per, 203), turn = 6.2831 * hash(ivec2(i, id), per, 204);
            vec2 at = vec2(cos(a), sin(a)) * d;
            float light = 0.55 + 0.45 * float(i) / float(n);
            if (id == 1) { leaf(p, at, turn, vec2(0.058, 0.024) * (0.8 + 0.5 * t), mix(vec3(0.30, 0.42, 0.14), vec3(0.55, 0.62, 0.26), t) * light * 1.2, o); continue; }
            vec2 q = p - at;               // 다섯 장짜리 꽃
            float rad = length(q), ang = atan(q.y, q.x) + turn, s = 0.5 + 0.5 * cos(ang * 5.0);
            float edge = (0.040 + 0.014 * t) * (0.58 + 0.42 * sqrt(s)) - rad;
            if (edge > 0.0) o = vec4(mix(vec3(0.80, 0.34, 0.46), vec3(0.95, 0.80, 0.84), sat(rad / 0.03)) * light * (0.85 + 0.15 * s), 1.0);
            if (rad < 0.006) o.rgb = vec3(0.85, 0.65, 0.25);
        }
    } else {                               // 아래에서 휘어 자라는 풀
        int n = id == 2 ? 34 : 20;
        for (int i = 0; i < n; i++) {
            vec2 r = hash2(ivec2(i, id), per, 211);
            float t = hash(ivec2(i, id), per, 213), tall = (id == 2 ? 0.50 : 0.75) + 0.40 * r.y * (id == 2 ? 1.0 : 0.5);
            float y = p.y + 0.49, k2 = y / tall;
            if (k2 > 1.0) continue;
            float x = (r.x - 0.5) * 0.55 + (t - 0.5) * 0.75 * k2 * k2, w = (id == 2 ? 0.013 : 0.020) * (1.0 - k2 * k2);
            if (abs(p.x - x) < w) o = vec4(mix(vec3(0.10, 0.17, 0.05), mix(vec3(0.42, 0.55, 0.20), vec3(0.62, 0.62, 0.30), t), k2) * (p.x > x ? 1.0 : 0.8), 1.0);
        }
    }
}

float height(ivec2 p) { int n = int(uSize.x); return texelFetch(uHeight, (p + n * 2) % n, 0).r; }

void main() {
    if (uPass == 0) {
        vec3 c;
        float mask, h = 0.0, rough = 1.0;
        if (uLayer == 15) { vec4 o; cards(gl_FragCoord.xy / uSize, o); c = o.rgb; mask = o.a; }
        else paint(gl_FragCoord.xy / uSize, c, mask, h, rough);
        oA = vec4(c, mask);
        oB = vec4(h, rough, 0.0, 1.0);
        return;
    }
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 c = texelFetch(uColor, p, 0);
    float cell = uMeters / uSize.x, around = 0.0, h = height(p);
    vec2 slope = vec2(height(p + ivec2(1, 0)) - height(p - ivec2(1, 0)), height(p + ivec2(0, 1)) - height(p - ivec2(0, 1))) / (2.0 * cell);
    for (int i = 0; i < 16; i++) {
        float a = float(i) * 0.785, r = i < 8 ? 3.0 : 8.0;
        around += max(height(p + ivec2(vec2(cos(a), sin(a)) * r)) - h, 0.0) / (r * cell);
    }
    vec3 n = normalize(vec3(-slope, 1.0));
    oA = vec4(uLayer == 17 ? c.rgb : sqrt(clamp(c.rgb, 0.0, 1.0)), c.a);
    oB = vec4(n.xy * 0.5 + 0.5, clamp(texelFetch(uHeight, p, 0).g * 0.5, 0.0, 1.0), exp(-around / 16.0 * 1.6));
}