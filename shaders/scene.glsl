// 장면 데이터를 읽고, 광선과 도형이 만나는 지점을 찾습니다.
uniform sampler2D uScene;    // 한 줄에 물체 하나 (renderer.cpp의 uploadScene 참고)
uniform sampler2D uSigns;    // 네온 글자의 거리장
uniform highp usampler2D uNodes;   // 나무(BVH)의 마디. 자식 하나가 픽셀 하나: 16비트 눈금으로 적은 경계 여섯 개와 자식 번호
uniform vec3 uTreeLo, uTreeStep;   // 눈금의 시작점과 한 칸의 크기
uniform ivec4 uRow;          // 재질과 조명 표의 위치: (예비), 조명의 첫 줄, 조명 개수, 재질 표의 첫 줄
uniform int uFloor;          // 바닥의 재질 번호
uniform vec2 uGridOrigin;    // 칸별 조명 표: 시작 위치,
uniform ivec3 uGridSize;     // 칸 수(x, z), 첫 줄 번호

const float PI = 3.14159265;
const float FAR = 1000.0;

// src/scene.h의 Material과 값이 같아야 합니다.
const int MAT_WINDOWS = 3, MAT_PAINT = 4, MAT_MIRROR = 6, MAT_GLASS = 7, MAT_AIRCON = 8, MAT_SHUTTER = 9, MAT_WOOD = 12, MAT_FOLIAGE = 14;
const int MAT_GARDEN = 15, MAT_GRAVEL = 16, MAT_PANE = 18, MAT_FABRIC = 20, MAT_POSTER = 25, MAT_HILL = 26, MAT_GRATE = 27;
const int MAT_GLOW = 40;      // 이 번호부터는 스스로 빛나는 재질
const int MAT_SIGN = 40, MAT_SHOP = 41, MAT_LANTERN = 42, MAT_BOX_SIGN = 43, MAT_LAMP = 44, MAT_SHOJI = 45, MAT_PANEL = 46, MAT_AD = 47;
const int BOX = 0, CAPSULE = 1, SPHERE = 2, TRIANGLE = 3, QUAD = 4;

struct Hit {
    float t;
    vec3 n;      // 부드러운 법선 (곡면을 이루는 삼각형에서는 꼭짓점 법선을 섞은 것)
    vec3 g;      // 실제 면의 법선. 늘 광선 쪽을 향합니다.
    int row;     // uScene의 줄 번호, 바닥은 -1
    int mat, shape;
    vec2 uv;     // 삼각형과 카드 안에서의 위치
};

// 한 줄은 픽셀 네 개이고, 텍스처 가로 한 줄에 256줄씩 담겨 있습니다.
vec4 fetchRow(int col, int row) { return texelFetch(uScene, ivec2((row & 255) * 4 + col, row >> 8), 0); }

// 그 위치에서 영향이 큰 조명들이 적힌 줄. 한 줄에 최대 16개이고 빈자리는 -1입니다.
int lightCell(vec3 p) {
    ivec2 c = clamp(ivec2(floor((p.xz - uGridOrigin) / 4.0)), ivec2(0), uGridSize.xy - 1);
    return uGridSize.z + c.y * uGridSize.x + c.x;
}

// 경계 상자에 들어가는 거리. 빗나가면 FAR
float enterBounds(vec3 ro, vec3 inv, vec3 lo, vec3 hi, float tmax) {
    vec3 a = (lo - ro) * inv, b = (hi - ro) * inv;
    vec3 n = min(a, b), f = max(a, b);
    float t0 = max(max(n.x, n.y), max(n.z, 0.0)), t1 = min(min(f.x, f.y), min(f.z, tmax));
    return t1 >= t0 ? t0 : FAR;
}

// ro와 inv는 눈금 좌표로 바꿔 둔 광선입니다.
float enterNode(vec3 ro, vec3 inv, uvec4 q, float tmax) {
    return enterBounds(ro, inv, vec3(float(q.x & 65535u), float(q.x >> 16), float(q.y & 65535u)), vec3(float(q.y >> 16), float(q.z & 65535u), float(q.z >> 16)), tmax);
}

float hitBox(vec3 ro, vec3 inv, vec3 c, vec3 h, out vec3 enter) {
    vec3 m = (c - ro) * inv, k = abs(inv) * h;
    enter = m - k;
    vec3 leave = m + k;
    float t0 = max(max(enter.x, enter.y), enter.z), t1 = min(min(leave.x, leave.y), leave.z);
    return (t0 > t1 || t0 < 1e-4) ? FAR : t0;
}

float hitSphere(vec3 ro, vec3 rd, vec3 c, float r) {
    vec3 o = ro - c;
    float b = dot(o, rd);
    vec3 q = o - b * rd;
    float h = r * r - dot(q, q);
    if (h < 0.0) return FAR;
    h = sqrt(h);
    if (-b - h > 1e-3) return -b - h;
    if (-b + h > 1e-3) return -b + h;   // 구 안에서 나가는 경우(유리)
    return FAR;
}

float hitCapsule(vec3 ro, vec3 rd, vec3 pa, vec3 pb, float r) {
    vec3 ba = pb - pa, oa = ro - pa;
    float baba = dot(ba, ba), bard = dot(ba, rd), baoa = dot(ba, oa);
    float rdoa = dot(rd, oa), oaoa = dot(oa, oa);
    float a = baba - bard * bard;
    float b = baba * rdoa - baoa * bard;
    float c = baba * oaoa - baoa * baoa - r * r * baba;
    float h = b * b - a * c;
    if (h < 0.0) return FAR;
    float t = (-b - sqrt(h)) / max(a, 1e-7);
    float y = baoa + t * bard;
    if (y > 0.0 && y < baba) return t > 1e-3 ? t : FAR;
    t = hitSphere(ro, rd, y <= 0.0 ? pa : pb, r);
    return t;
}

// 법선 n에 수직인 두 방향
void basis(vec3 n, out vec3 t, out vec3 b) {
    float s = n.z >= 0.0 ? 1.0 : -1.0, a = -1.0 / (s + n.z), c = n.x * n.y * a;
    t = vec3(1.0 + s * n.x * n.x * a, s * c, -s * n.x);
    b = vec3(c, s + n.y * n.y * a, -n.y);
}

float hitFace(vec3 ro, vec3 rd, vec3 v0, vec3 e1, vec3 e2, bool quad, out vec2 uv) {
    vec3 h = cross(rd, e2), s = ro - v0, q = cross(s, e1);
    float d = dot(e1, h), k = 1.0 / (abs(d) < 1e-12 ? 1e-12 : d);
    uv = vec2(dot(s, h), dot(rd, q)) * k;
    float t = dot(e2, q) * k;
    if (uv.x < 0.0 || uv.y < 0.0 || (quad ? max(uv.x, uv.y) : uv.x + uv.y) > 1.0) return FAR;
    return t > 2e-4 ? t : FAR;
}

uniform mediump sampler2DArray uTexA;   // 질감: 색(제곱근), 칠이 덮인 정도(카드는 투명도)
uniform mediump sampler2DArray uTexB;   // 질감: 법선 xy, 거칠기, 움푹한 곳의 그늘
uniform float uPixel;                   // 1m 앞에서 화면 픽셀 하나의 크기
const float TEX_CARDS = 15.0;

// 카드 그림은 한 장에 2x2로 들어 있습니다.
vec4 cardTexel(vec2 uv, float id, float t) {
    vec2 at = (clamp(uv, 0.01, 0.99) + vec2(mod(id, 2.0), floor(id * 0.5))) * 0.5;
    return textureLod(uTexA, vec3(at, TEX_CARDS), clamp(log2(t * uPixel * 900.0), 0.0, 5.0));
}

vec3 safeInverse(vec3 rd) {
    return 1.0 / mix(rd, vec3(1e-7), lessThan(abs(rd), vec3(1e-7)));
}

// 꽃에서 튕겨 나온 광선은 이 거리 안의 다른 꽃을 지나칩니다. 꽃잎은 얇아서 빛이 배어 나오기 때문입니다.
float gLeafSkip = 0.0;
uniform int uCoarse;
int gRoot = 0;   // 탐색을 시작할 마디. 0 = 전체 나무, uCoarse = 큰 물체만 담은 나무

// 물체 하나와의 교차. code = 재질 + 모양 * 64
float hitItem(int row, vec3 ro, vec3 rd, vec3 inv, vec4 a, vec4 b, float tmax, out vec2 uv) {
    int code = int(a.w), shape = code >> 6;
    vec3 e;
    uv = vec2(0.0);
    if (shape == BOX) return hitBox(ro, inv, a.xyz, b.xyz, e);
    if (shape >= TRIANGLE) {
        float t = hitFace(ro, rd, a.xyz, b.xyz, fetchRow(2, row).xyz, shape == QUAD, uv);
        if (t < tmax && (code & 63) == MAT_FOLIAGE) {   // 그림의 빈 곳은 지나갑니다.
            if (t < gLeafSkip || cardTexel(uv, fetchRow(3, row).w, t + distance(ro, uCamPos)).a < 0.45) return FAR;
        }
        return t;
    }
    return shape == CAPSULE ? hitCapsule(ro, rd, a.xyz, b.xyz, b.w) : hitSphere(ro, rd, a.xyz, b.x);
}

vec3 smallNormal(float v) {   // 한 수에 12비트씩 담긴 법선
    int k = int(v);
    return unpackNormal(vec2(float(k & 4095), float(k >> 12)) / 2047.5 - 1.0);
}

const int STACK = 28;

// 가장 가까운 교차점. 나무를 가까운 자식부터 내려가고, 먼 자식은 쌓아 두었다가 나중에 봅니다.
Hit intersect(vec3 ro, vec3 rd) {
    vec3 inv = safeInverse(rd), e, gro = (ro - uTreeLo) / uTreeStep, ginv = inv * uTreeStep;
    vec2 uv, at = vec2(0.0);
    float best = FAR;
    int row = -2, stack[STACK], sp = 0, node = gRoot;
    if (rd.y < 0.0 && ro.y > 0.0) { best = -ro.y / rd.y; row = -1; }

    for (int guard = 0; guard < 2000; guard++) {
        if (node >= 0) {
            ivec2 at0 = ivec2((node & 511) * 2, node >> 9);
            uvec4 a = texelFetch(uNodes, at0, 0), b = texelFetch(uNodes, at0 + ivec2(1, 0), 0);
            float ta = enterNode(gro, ginv, a, best), tb = enterNode(gro, ginv, b, best);
            int near = int(a.w), far = int(b.w);
            if (tb < ta) { int k = near; near = far; far = k; }
            if (min(ta, tb) < FAR) {
                if (max(ta, tb) < FAR) stack[sp++] = far;
                node = near;
                continue;
            }
        } else {
            int first = (-node) >> 3, last = first + ((-node) & 7);
            for (int i = first; i < last; i++) {
                float t = hitItem(i, ro, rd, inv, fetchRow(0, i), fetchRow(1, i), best, uv);
                if (t < best) { best = t; row = i; at = uv; }
            }
        }
        if (sp == 0) break;
        node = stack[--sp];
    }
    if (row == -2) return Hit(FAR, vec3(0.0), vec3(0.0), -2, -1, 0, at);
    if (row == -1) return Hit(best, vec3(0.0, 1.0, 0.0), vec3(0.0, 1.0, 0.0), -1, uFloor, 0, at);
    // 법선은 마지막에 찾은 물체 하나만 계산합니다.
    vec4 a = fetchRow(0, row), b = fetchRow(1, row);
    int code = int(a.w), shape = code >> 6;
    vec3 p = ro + rd * best - a.xyz, n, g;
    if (shape == BOX) {
        hitBox(ro, inv, a.xyz, b.xyz, e);
        n = g = normalize(-sign(rd) * step(e.yzx, e.xyz) * step(e.zxy, e.xyz));
    } else if (shape == CAPSULE) {
        vec3 ba = b.xyz - a.xyz;
        n = g = normalize(p - ba * clamp(dot(p, ba) / dot(ba, ba), 0.0, 1.0));
    } else if (shape == SPHERE) {
        n = g = normalize(p);
    } else {
        vec4 c = fetchRow(2, row);
        g = normalize(cross(b.xyz, c.xyz));
        g = dot(g, rd) > 0.0 ? -g : g;
        n = smallNormal(b.w);
        if (shape == TRIANGLE) n = normalize(n * (1.0 - at.x - at.y) + smallNormal(c.w) * at.x + smallNormal(fetchRow(3, row).z) * at.y);
        // 뒷면을 보면 법선을 뒤집습니다. 잎은 어느 쪽에서 봐도 나무 바깥을 향한 것으로 칩니다.
        if ((code & 63) != MAT_FOLIAGE && dot(n, g) < 0.0) n = -n;
    }
    return Hit(best, n, g, row, code & 63, shape, at);
}

// 그림자 검사: 조명까지 막는 물체가 하나라도 있는지. 빛나는 물체와 유리는 통과시킵니다.
bool occluded(vec3 ro, vec3 rd, float tmax) {
    vec3 inv = safeInverse(rd), gro = (ro - uTreeLo) / uTreeStep, ginv = inv * uTreeStep;
    vec2 uv;
    int stack[STACK], sp = 0, node = gRoot;
    for (int guard = 0; guard < 2000; guard++) {
        if (node >= 0) {
            ivec2 at0 = ivec2((node & 511) * 2, node >> 9);
            uvec4 a = texelFetch(uNodes, at0, 0), b = texelFetch(uNodes, at0 + ivec2(1, 0), 0);
            float ta = enterNode(gro, ginv, a, tmax), tb = enterNode(gro, ginv, b, tmax);
            int near = int(a.w), far = int(b.w);
            if (tb < ta) { int k = near; near = far; far = k; }
            if (min(ta, tb) < FAR) {
                if (max(ta, tb) < FAR) stack[sp++] = far;
                node = near;
                continue;
            }
        } else {
            int first = (-node) >> 3, last = first + ((-node) & 7);
            for (int i = first; i < last; i++) {
                vec4 a = fetchRow(0, i);
                int mat = int(a.w) & 63;
                if (mat >= MAT_GLOW || mat == MAT_GLASS) continue;
                if (hitItem(i, ro, rd, inv, a, fetchRow(1, i), tmax, uv) < tmax) return true;
            }
        }
        if (sp == 0) break;
        node = stack[--sp];
    }
    return false;
}
