// 장면 데이터를 읽고, 광선과 도형이 만나는 지점을 찾습니다.
uniform sampler2D uScene;    // 한 줄에 물체 하나 (renderer.cpp의 uploadScene 참고)
uniform sampler2D uSigns;    // 네온 글자의 거리장
uniform ivec4 uStart;        // 줄 시작 번호: 캡슐, 구, 조명, 묶음
uniform ivec4 uCount;        // 개수: 캡슐, 구, 조명, 묶음
uniform int uFloor;          // 바닥의 재질 번호
uniform vec2 uGridOrigin;    // 칸별 조명 표: 시작 위치,
uniform ivec3 uGridSize;     // 칸 수(x, z), 첫 줄 번호

const float PI = 3.14159265;
const float FAR = 1000.0;

const int MAT_ASPHALT = 0;
const int MAT_BRICK = 1;
const int MAT_CONCRETE = 2;
const int MAT_WINDOWS = 3;
const int MAT_PAINT = 4;
const int MAT_METAL = 5;
const int MAT_MIRROR = 6;
const int MAT_GLASS = 7;
const int MAT_AIRCON = 8;
const int MAT_SHUTTER = 9;
const int MAT_TERRAZZO = 10;
const int MAT_TILE = 11;
const int MAT_WOOD = 12;
const int MAT_STONE = 13;
const int MAT_FOLIAGE = 14;
const int MAT_GARDEN = 15;
const int MAT_GRAVEL = 16;
const int MAT_GLOW = 20;      // 이 번호부터는 스스로 빛나는 재질
const int MAT_SIGN = 20;
const int MAT_SHOP = 21;
const int MAT_LANTERN = 22;
const int MAT_VENDING = 23;
const int MAT_LAMP = 24;
const int MAT_SHOJI = 25;
const int MAT_PANEL = 26;

struct Hit {
    float t;
    vec3 n;
    int row;     // uScene의 줄 번호, 바닥은 -1
    int mat;
};

vec4 fetchRow(int col, int row) { return texelFetch(uScene, ivec2(col, row), 0); }

// 그 위치에서 영향이 큰 조명들이 적힌 줄. 한 줄에 최대 16개이고 빈자리는 -1입니다.
int lightCell(vec3 p) {
    ivec2 c = clamp(ivec2(floor((p.xz - uGridOrigin) / 4.0)), ivec2(0), uGridSize.xy - 1);
    return uGridSize.z + c.y * uGridSize.x + c.x;
}

// 경계 상자에 닿는지만 검사
bool hitBounds(vec3 ro, vec3 inv, vec3 lo, vec3 hi, float tmax) {
    vec3 a = (lo - ro) * inv, b = (hi - ro) * inv;
    vec3 n = min(a, b), f = max(a, b);
    float t0 = max(max(n.x, n.y), n.z), t1 = min(min(f.x, f.y), f.z);
    return t1 >= max(t0, 0.0) && t0 < tmax;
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

// 나뭇잎 덩어리: 꽃송이가 있는 자리만 남기고 나머지는 광선을 통과시킵니다.
vec3 cellHash(vec3 id) {
    return fract(sin(vec3(dot(id, vec3(127.1, 311.7, 74.7)), dot(id, vec3(269.5, 183.3, 246.1)), dot(id, vec3(113.5, 271.9, 124.6)))) * 437.58);
}
bool blossom(vec3 p, float size) {
    vec3 q = p * 9.0, id = floor(q), h = cellHash(id), d = q - id - 0.30 - 0.40 * h;
    return h.y < 0.75 && dot(d, d) < size + 0.08 * h.x;
}
// 겉은 성기고 안은 빽빽한 껍질 세 겹과 속심. 겹 사이로 깊이가 보여 꽃나무처럼 보입니다.
float hitFoliage(vec3 ro, vec3 rd, vec3 c, float r) {
    if (r > 4.0) return hitSphere(ro, rd, c, r);   // 먼 산
    vec3 o = ro - c;
    float b = dot(o, rd);
    vec3 q = o - b * rd;
    float d2 = dot(q, q);
    if (d2 > r * r) return FAR;
    float fill = clamp((distance(c, uCamPos) - 12.0) / 30.0, 0.0, 1.0);   // 멀면 구멍이 점으로 보이므로 메웁니다.
    for (int k = 0; k < 4; k++) {
        float shell = r * (1.0 - 0.13 * float(k)), h = shell * shell - d2;
        if (h < 0.0) return FAR;
        float t = -b - sqrt(h);
        if (t > 1e-3 && (k == 3 || blossom(ro + rd * t, 0.13 + 0.05 * float(k) + 0.25 * fill))) return t;
    }
    return FAR;
}

vec3 safeInverse(vec3 rd) {
    return 1.0 / mix(rd, vec3(1e-7), lessThan(abs(rd), vec3(1e-7)));
}

// 묶음은 앞에서부터 차례로 훑습니다. 경계 상자를 빗나가면 그 안쪽을 통째로 건너뜁니다.
// 묶음 한 줄: (lo, w), (hi, 물체 수 * 4 + 종류). 종류는 0=상자 1=캡슐 2=구
// w는 물체가 든 묶음이면 첫 물체의 줄, 안에 다른 묶음이 든 묶음이면 건너뛸 위치입니다.

// 꽃에서 튕겨 나온 광선은 이 거리 안의 다른 꽃을 지나칩니다. 꽃잎은 얇아서 빛이 배어 나오기 때문입니다.
float gLeafSkip = 0.0;

// 가장 가까운 교차점
Hit intersect(vec3 ro, vec3 rd) {
    vec3 inv = safeInverse(rd), e;
    float best = FAR;
    int row = -2, kind = -1;
    if (rd.y < 0.0 && ro.y > 0.0) { best = -ro.y / rd.y; row = -1; }

    for (int g = 0; g < uCount.w;) {
        vec4 lo = fetchRow(0, uStart.w + g), hi = fetchRow(1, uStart.w + g);
        int code = int(hi.w), count = code >> 2, type = code & 3;
        if (!hitBounds(ro, inv, lo.xyz, hi.xyz, best)) { g = count == 0 ? int(lo.w) : g + 1; continue; }
        g++;
        int first = int(lo.w), last = first + count;
        for (int i = first; i < last; i++) {
            vec4 a = fetchRow(0, i), b = fetchRow(1, i);
            float t = type == 0 ? hitBox(ro, inv, a.xyz, b.xyz, e)
                    : (type == 1 ? hitCapsule(ro, rd, a.xyz, b.xyz, b.w) : (int(a.w) == MAT_FOLIAGE ? hitFoliage(ro, rd, a.xyz, b.x) : hitSphere(ro, rd, a.xyz, b.x)));
            if (type == 2 && t < gLeafSkip && int(a.w) == MAT_FOLIAGE) continue;
            if (t < best) { best = t; row = i; kind = type; }
        }
    }
    if (row == -2) return Hit(FAR, vec3(0.0), -2, -1);
    if (row == -1) return Hit(best, vec3(0.0, 1.0, 0.0), -1, uFloor);
    // 법선은 마지막에 찾은 물체 하나만 계산합니다.
    vec4 a = fetchRow(0, row), b = fetchRow(1, row);
    vec3 p = ro + rd * best - a.xyz, n;
    if (kind == 0) {
        hitBox(ro, inv, a.xyz, b.xyz, e);
        n = normalize(-sign(rd) * step(e.yzx, e.xyz) * step(e.zxy, e.xyz));
    } else if (kind == 1) {
        vec3 ba = b.xyz - a.xyz;
        n = normalize(p - ba * clamp(dot(p, ba) / dot(ba, ba), 0.0, 1.0));
    } else {
        n = normalize(p);
    }
    return Hit(best, n, row, int(a.w));
}

// 그림자 검사: 조명까지 막는 물체가 하나라도 있는지. 빛나는 물체와 유리는 통과시킵니다.
bool occluded(vec3 ro, vec3 rd, float tmax) {
    vec3 inv = safeInverse(rd), e;
    for (int g = 0; g < uCount.w;) {
        vec4 lo = fetchRow(0, uStart.w + g), hi = fetchRow(1, uStart.w + g);
        int code = int(hi.w), count = code >> 2, type = code & 3;
        if (!hitBounds(ro, inv, lo.xyz, hi.xyz, tmax)) { g = count == 0 ? int(lo.w) : g + 1; continue; }
        g++;
        int first = int(lo.w), last = first + count;
        for (int i = first; i < last; i++) {
            vec4 a = fetchRow(0, i), b = fetchRow(1, i);
            if (a.w >= float(MAT_GLOW) || int(a.w) == MAT_GLASS) continue;
            float t = type == 0 ? hitBox(ro, inv, a.xyz, b.xyz, e)
                    : (type == 1 ? hitCapsule(ro, rd, a.xyz, b.xyz, b.w) : (int(a.w) == MAT_FOLIAGE ? hitFoliage(ro, rd, a.xyz, b.x) : hitSphere(ro, rd, a.xyz, b.x)));
            if (type == 2 && t < gLeafSkip && int(a.w) == MAT_FOLIAGE) continue;
            if (t < tmax) return true;
        }
    }
    return false;
}
