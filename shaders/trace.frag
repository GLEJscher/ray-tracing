// 경로 추적: 픽셀마다 광선을 쏘고, 표면에서 튕기며 모은 빛을 색으로 만듭니다.
layout(location = 0) out vec4 oColor;   // rgb = 이번 프레임의 빛, a = 반사가 강한 표면인지
layout(location = 1) out vec4 oGuide;   // 법선(xy 압축), 거리, 표면 밝기 (잡음 제거용)

uniform vec2 uSize;
uniform vec3 uCamPos, uCamRight, uCamUp, uCamForward;
uniform float uTanFov;
uniform int uFrame, uBounces;

uint gSeed;
float rnd() {   // PCG 난수
    gSeed = gSeed * 747796405u + 2891336453u;
    uint w = ((gSeed >> ((gSeed >> 28u) + 4u)) ^ gSeed) * 277803737u;
    return float((w >> 22u) ^ w) * (1.0 / 4294967296.0);
}

void basis(vec3 n, out vec3 t, out vec3 b) {
    float s = n.z >= 0.0 ? 1.0 : -1.0, a = -1.0 / (s + n.z), c = n.x * n.y * a;
    t = vec3(1.0 + s * n.x * n.x * a, s * c, -s * n.x);
    b = vec3(c, s + n.y * n.y * a, -n.y);
}
vec3 cosineDirection(vec3 n) {
    vec3 t, b;
    basis(n, t, b);
    float r = sqrt(rnd()), a = 2.0 * PI * rnd();
    return normalize(t * (r * cos(a)) + b * (r * sin(a)) + n * sqrt(max(0.0, 1.0 - r * r)));
}
// 거친 표면은 법선을 조금씩 흔들어 흐릿하게 반사합니다. (GGX 분포)
vec3 glossyNormal(vec3 n, float rough) {
    if (rough < 0.002) return n;
    float a = rough * rough, u = min(rnd(), 0.985);
    float c = sqrt((1.0 - u) / (1.0 + (a * a - 1.0) * u)), s = sqrt(max(0.0, 1.0 - c * c)), phi = 2.0 * PI * rnd();
    vec3 t, b;
    basis(n, t, b);
    return normalize(t * (s * cos(phi)) + b * (s * sin(phi)) + n * c);
}

vec3 sky(vec3 rd) {
    float up = clamp(rd.y, 0.0, 1.0);
    return mix(vec3(0.075, 0.032, 0.095), vec3(0.012, 0.014, 0.035), sqrt(up));
}

// 조명까지의 기여도 추정치. 가깝고 밝은 조명을 더 자주 고르기 위해 씁니다.
float lightWeight(vec4 c, vec4 h, vec4 e, vec3 p) {
    vec3 d = c.xyz - p;
    return e.w / (dot(d, d) + 0.3);
}

// 조명 하나를 골라 직접 닿는 빛을 계산합니다.
vec3 directLight(vec3 p, vec3 n) {
    float total = 0.0;
    int chosen = 0;
    float chosenW = 0.0;
    for (int i = 0; i < uCount.z; i++) {   // 가중치에 비례해서 하나 뽑기 (저수지 표본추출)
        int row = uStart.z + i;
        float w = lightWeight(fetchRow(0, row), fetchRow(1, row), fetchRow(2, row), p);
        total += w;
        if (rnd() * total < w) { chosen = row; chosenW = w; }
    }
    vec4 c = fetchRow(0, chosen), h = fetchRow(1, chosen);
    vec3 radiance = fetchRow(2, chosen).rgb;
    vec2 u = vec2(rnd(), rnd()) * 2.0 - 1.0;
    int shape = int(c.w);
    vec3 q = c.xyz, ln;
    float area;
    if (shape == 0) { q.yz += h.yz * u; ln = vec3(1, 0, 0); area = 4.0 * h.y * h.z; }
    else if (shape == 1) { q.xz += h.xz * u; ln = vec3(0, 1, 0); area = 4.0 * h.x * h.z; }
    else if (shape == 2) { q.xy += h.xy * u; ln = vec3(0, 0, 1); area = 4.0 * h.x * h.y; }
    else {      // 구는 받는 쪽을 향한 원판으로 근사
        ln = normalize(p - q);
        vec3 t, b;
        basis(ln, t, b);
        float r = h.x * sqrt(u.x * 0.5 + 0.5), a = PI * u.y;
        q += t * (r * cos(a)) + b * (r * sin(a));
        area = PI * h.x * h.x;
    }
    vec3 d = q - p;
    float dist2 = dot(d, d), dist = sqrt(dist2);
    d /= dist;
    float cosS = dot(n, d);
    if (cosS <= 0.0) return vec3(0.0);
    float g = cosS * abs(dot(ln, d)) * area / max(dist2, 0.02);
    if (occluded(p, d, dist - 0.06)) return vec3(0.0);
    return radiance * g / PI * total / chosenW;
}

// 습한 공기에 번지는 네온 빛. 광선을 따라 1/거리^2을 적분한 닫힌 식입니다.
vec3 haze(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < uCount.z; i++) {
        vec4 c = fetchRow(0, uStart.z + i), e = fetchRow(2, uStart.z + i);
        vec3 q = ro - c.xyz;
        float b = dot(rd, q), h = sqrt(max(dot(q, q) - b * b, 0.0) + 0.12);
        sum += e.rgb / max(max(e.r, e.g), e.b) * e.w * (atan((t + b) / h) - atan(b / h)) / h;
    }
    return sum * 0.0011;
}

vec2 packNormal(vec3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    vec2 s = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * s;
}

float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main() {
    uvec2 px = uvec2(gl_FragCoord.xy);
    // 이웃 픽셀, 이웃 프레임끼리 난수가 닮지 않도록 좌표를 차례로 섞습니다.
    gSeed = px.x;
    rnd();
    gSeed ^= px.y * 2654435769u;
    rnd();
    gSeed ^= uint(uFrame) * 3266489917u;
    rnd();

    vec2 uv = ((gl_FragCoord.xy + vec2(rnd(), rnd()) - 0.5) * 2.0 - uSize) / uSize.y * uTanFov;
    vec3 ro = uCamPos, rd = normalize(uCamForward + uCamRight * uv.x + uCamUp * uv.y);

    vec3 color = vec3(0.0), through = vec3(1.0);
    bool sawLight = true;    // 거울 반사처럼 조명을 '직접' 보는 경로인지
    float glossy = 0.0;
    oGuide = vec4(0.0, 0.0, FAR, 1.0);

    for (int bounce = 0; bounce < uBounces; bounce++) {
        Hit hit = intersect(ro, rd);
        vec3 add = vec3(0.0);
        if (sawLight) add += haze(ro, rd, min(hit.t, 60.0));
        if (hit.mat < 0) {
            color += through * (add + sky(rd));
            break;
        }
        vec3 p = ro + rd * hit.t;
        bool entering = dot(rd, hit.n) < 0.0;

        if (hit.mat == MAT_GLASS) {
            if (bounce == 0) { oGuide = vec4(packNormal(hit.n), hit.t, 0.5); glossy = 1.0; }
            color += through * add;
            vec3 n = entering ? hit.n : -hit.n;
            float eta = entering ? 1.0 / 1.5 : 1.5;
            float fresnel = 0.04 + 0.96 * pow(1.0 - clamp(-dot(rd, n), 0.0, 1.0), 5.0);
            vec3 refr = refract(rd, n, eta);
            bool bend = dot(refr, refr) > 0.0 && rnd() > fresnel;
            rd = bend ? refr : reflect(rd, n);
            ro = p + n * (bend ? -2e-3 : 2e-3);
            continue;
        }

        Surface s = surfaceAt(hit, p);
        if (bounce == 0) {
            oGuide = vec4(packNormal(hit.n), hit.t, luminance(s.albedo + min(s.emission, vec3(1.0))));
            glossy = (s.metal || s.rough < 0.1) ? 1.0 : (hit.mat == MAT_ASPHALT ? 0.6 : 0.0);
        }
        // 조명 판은 directLight에서 이미 셌으므로, 확산 반사 뒤에는 더하지 않습니다.
        if (sawLight || hit.mat < 10) add += s.emission;
        vec3 gain = through * add;
        color += bounce == 0 ? gain : min(gain, vec3(6.0));   // 튀는 밝은 점 억제
        if (hit.mat >= 10) break;

        ro = p + hit.n * 1e-3;
        float cosV = clamp(-dot(rd, s.n), 0.0, 1.0);
        float fresnel = s.f0 + (1.0 - s.f0) * pow(1.0 - cosV, 5.0) * (1.0 - 0.7 * s.rough);
        float pick = s.metal ? 1.0 : clamp(fresnel, 0.2, 0.8);   // 반사 쪽을 고를 확률
        if (rnd() < pick) {
            through *= s.metal ? s.albedo : vec3(fresnel / pick);
            rd = reflect(rd, glossyNormal(s.n, s.rough));
            if (dot(rd, hit.n) <= 0.0) break;
            sawLight = true;
        } else {
            through *= s.albedo * (1.0 - fresnel) / (1.0 - pick);
            color += min(through * directLight(ro, s.n), vec3(8.0));
            rd = cosineDirection(s.n);
            if (dot(rd, hit.n) <= 0.0) break;
            sawLight = false;
        }
        if (max(through.r, max(through.g, through.b)) < 0.004) break;
    }
    // 숫자가 아닌 값(NaN)이 하나라도 누적되면 화면에 계속 남으므로 버립니다.
    if (!(luminance(color) < 1e4)) color = vec3(0.0);
    oColor = vec4(color, glossy);
}
