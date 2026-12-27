// 장면 데이터를 읽고, 광선과 도형이 만나는 지점을 찾습니다.
uniform sampler2D uScene;    // 한 줄에 물체 하나 (renderer.cpp의 uploadScene 참고)
uniform sampler2D uSigns;    // 네온 글자의 거리장
uniform ivec4 uStart;        // 줄 시작 번호: 캡슐, 구, 조명, 묶음
uniform ivec4 uCount;        // 개수: 캡슐, 구, 조명, 묶음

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
const int MAT_SIGN = 10;
const int MAT_SHOP = 11;
const int MAT_LANTERN = 12;
const int MAT_VENDING = 13;
const int MAT_LAMP = 14;

struct Hit {
    float t;
    vec3 n;
    int row;     // uScene의 줄 번호, 바닥은 -1
    int mat;
};

vec4 fetchRow(int col, int row) { return texelFetch(uScene, ivec2(col, row), 0); }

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

vec3 safeInverse(vec3 rd) {
    return 1.0 / mix(rd, vec3(1e-7), lessThan(abs(rd), vec3(1e-7)));
}

// 가장 가까운 교차점
Hit intersect(vec3 ro, vec3 rd) {
    Hit hit = Hit(FAR, vec3(0.0), -2, -1);
    vec3 inv = safeInverse(rd);

    if (rd.y < 0.0 && ro.y > 0.0) {
        hit = Hit(-ro.y / rd.y, vec3(0.0, 1.0, 0.0), -1, MAT_ASPHALT);
    }
    for (int g = 0; g < uCount.w; g++) {
        vec4 lo = fetchRow(0, uStart.w + g), hi = fetchRow(1, uStart.w + g);
        if (!hitBounds(ro, inv, lo.xyz, hi.xyz, hit.t)) continue;
        int first = int(lo.w), last = first + int(hi.w);
        for (int i = first; i < last; i++) {
            vec4 c = fetchRow(0, i), h = fetchRow(1, i);
            vec3 e;
            float t = hitBox(ro, inv, c.xyz, h.xyz, e);
            if (t < hit.t) {
                vec3 n = -sign(rd) * step(e.yzx, e.xyz) * step(e.zxy, e.xyz);
                hit = Hit(t, normalize(n), i, int(c.w));
            }
        }
    }
    for (int i = uStart.x; i < uStart.x + uCount.x; i++) {
        vec4 a = fetchRow(0, i), b = fetchRow(1, i);
        float t = hitCapsule(ro, rd, a.xyz, b.xyz, b.w);
        if (t < hit.t) {
            vec3 p = ro + rd * t - a.xyz, ba = b.xyz - a.xyz;
            float k = clamp(dot(p, ba) / dot(ba, ba), 0.0, 1.0);
            hit = Hit(t, normalize(p - ba * k), i, int(a.w));
        }
    }
    for (int i = uStart.y; i < uStart.y + uCount.y; i++) {
        vec4 c = fetchRow(0, i);
        float r = fetchRow(1, i).x;
        float t = hitSphere(ro, rd, c.xyz, r);
        if (t < hit.t) hit = Hit(t, (ro + rd * t - c.xyz) / r, i, int(c.w));
    }
    return hit;
}

// 그림자 검사: 조명까지 막는 물체가 하나라도 있는지. 빛나는 물체와 유리는 통과시킵니다.
bool occluded(vec3 ro, vec3 rd, float tmax) {
    vec3 inv = safeInverse(rd);
    for (int g = 0; g < uCount.w; g++) {
        vec4 lo = fetchRow(0, uStart.w + g), hi = fetchRow(1, uStart.w + g);
        if (!hitBounds(ro, inv, lo.xyz, hi.xyz, tmax)) continue;
        int first = int(lo.w), last = first + int(hi.w);
        for (int i = first; i < last; i++) {
            vec4 c = fetchRow(0, i);
            if (c.w >= 10.0) continue;
            vec3 e;
            if (hitBox(ro, inv, c.xyz, fetchRow(1, i).xyz, e) < tmax) return true;
        }
    }
    for (int i = uStart.x; i < uStart.x + uCount.x; i++) {
        vec4 a = fetchRow(0, i), b = fetchRow(1, i);
        if (hitCapsule(ro, rd, a.xyz, b.xyz, b.w) < tmax) return true;
    }
    for (int i = uStart.y; i < uStart.y + uCount.y; i++) {
        vec4 c = fetchRow(0, i);
        if (int(c.w) != MAT_MIRROR) continue;
        if (hitSphere(ro, rd, c.xyz, fetchRow(1, i).x) < tmax) return true;
    }
    return false;
}
