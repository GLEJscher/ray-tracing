// 경로 추적: 픽셀마다 광선을 쏘고, 표면에서 튕기며 모은 빛을 계산합니다.
// 무늬(표면 색)와 빛을 따로 내보내므로, 뒤 단계에서 빛만 부드럽게 하고 무늬는 또렷하게 남길 수 있습니다.
layout(location = 0) out vec4 oDiffuse;    // 표면 색을 곱하기 전의 확산광, a = 평평한 표면이면 1
layout(location = 1) out vec4 oSpecular;   // 반사광, a = 반사된 물체까지의 거리 (이번에 안 쟀으면 0)
layout(location = 2) out vec4 oGuide;      // 법선(xy 압축), 거리, 거칠기
layout(location = 3) out vec4 oSurface;    // 표면 색(a = 0) 또는 스스로 내는 빛(a = 1)

uniform vec2 uSize;
uniform int uFrame, uBounces;
uniform vec3 uSkyLow, uSkyHigh;
uniform vec4 uMoon;      // 달의 방향과 겉보기 반지름. 달이 없으면 반지름 0
uniform float uStars;
uniform vec3 uAmbient;   // 끝까지 따라가지 않은 퍼진 빛의 어림값. 0이면 어림하지 않습니다.

uint gSeed;
float rnd() {   // PCG 난수
    gSeed = gSeed * 747796405u + 2891336453u;
    uint w = ((gSeed >> ((gSeed >> 28u) + 4u)) ^ gSeed) * 277803737u;
    return float((w >> 22u) ^ w) * (1.0 / 4294967296.0);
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
// 위 함수로 v를 반사시켰을 때 방향 l이 나올 확률 밀도
float glossyPdf(vec3 n, vec3 v, vec3 l, float rough) {
    vec3 h = normalize(v + l);
    float a2 = rough * rough * rough * rough, c = max(dot(n, h), 0.0), k = c * c * (a2 - 1.0) + 1.0;
    return a2 * c / (PI * k * k * 4.0 * max(dot(v, h), 1e-3));
}

// 달은 카메라나 거울로 직접 볼 때만 그립니다. 표면을 비추는 달빛은 sampleLight에서 계산합니다.
vec3 sky(vec3 rd, bool direct) {
    float up = clamp(rd.y, 0.0, 1.0);
    vec3 c = mix(uSkyLow, uSkyHigh, sqrt(up));
    if (!direct || uMoon.w <= 0.0) return c;
    if (uStars > 0.0 && up > 0.02) {
        vec2 q = rd.xz / (1.0 + rd.y) * 70.0, id = floor(q);
        float h = hash21(id), size = 0.025 + 0.045 * hash21(id + 31.0);
        vec2 at = 0.25 + 0.5 * vec2(hash21(id + 7.0), hash21(id + 13.0));
        if (h > 0.93) c += uStars * vec3(0.75, 0.85, 1.0) * (h - 0.89) * 10.0 * (1.0 - smoothstep(0.0, size, distance(fract(q), at))) * smoothstep(0.02, 0.25, up);
    }
    float a = acos(clamp(dot(rd, uMoon.xyz), -1.0, 1.0)) / uMoon.w;
    vec3 t, b;
    basis(uMoon.xyz, t, b);
    vec2 face = vec2(dot(rd, t), dot(rd, b)) / uMoon.w;
    float seas = 1.0 - 0.45 * smoothstep(0.42, 0.62, fbm(face * 1.6 + 5.0));
    c += vec3(0.95, 0.97, 1.0) * (2.2 * seas * (1.0 - smoothstep(0.96, 1.0, a)) + 0.10 * exp(-a * 0.55));
    return c;
}

// 조명까지의 기여도 추정치. 가깝고, 밝고, 마주 보는 조명을 더 자주 고릅니다.
float lightWeight(int row, vec3 p, vec3 n) {
    vec4 c = fetchRow(0, row);
    int shape = int(c.w);
    if (shape == 4) {   // 달
        float up = dot(n, c.xyz);
        return up <= 0.0 ? 0.0 : fetchRow(2, row).w * (0.1 + up);
    }
    vec3 h = fetchRow(1, row).xyz, d = c.xyz - p;
    float facing = dot(n, d) + (shape == 3 ? h.x : dot(abs(n), h));
    if (facing <= 0.0) return 0.0;    // 완전히 등 뒤에 있는 조명
    float d2 = dot(d, d), len = sqrt(d2) + 0.05;
    float side = shape == 3 ? 1.0 : abs(shape == 0 ? d.x : (shape == 1 ? d.y : d.z)) / len;
    return fetchRow(2, row).w / (d2 + 0.3) * (0.1 + side) * (0.1 + min(facing / len, 1.0));
}

struct LightSample {
    vec3 dir, radiance;   // 방향, 조명 전체의 평균 밝기
    vec3 point, normal;   // 조명 위의 점과 그 법선
    int row;              // 빛나는 물체의 줄 번호
    float pdf;            // 입체각 기준 확률 밀도. 0이면 닿지 않음
};

// 조명 하나를 골라 그 위의 한 점을 뽑습니다. total에는 가중치의 합, main에는 빛이 주로 오는 방향을 돌려줍니다.
LightSample sampleLight(vec3 p, vec3 n, out float total, out vec3 main) {
    LightSample s = LightSample(vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), 0, 0.0);
    total = 0.0;
    main = vec3(0.0);
    int chosen = -1;
    float chosenW = 0.0, u = rnd();
    int cell = lightCell(p);
    for (int i = 0; i < 16; i++) {   // 가중치에 비례해서 하나 뽑기. 난수 하나를 늘여 가며 다시 씁니다.
        int light = int(fetchRow(i >> 2, cell)[i & 3]);
        if (light < 0) break;
        float w = lightWeight(uRow.y + light, p, n);
        if (w <= 0.0) continue;
        total += w;
        vec4 at = fetchRow(0, uRow.y + light);
        main += w * (at.w > 3.5 ? at.xyz : normalize(at.xyz - p));
        float k = w / total;
        if (u < k) { chosen = uRow.y + light; chosenW = w; u /= k; }
        else u = (u - k) / (1.0 - k);
    }
    if (chosen < 0) return s;
    vec4 c = fetchRow(0, chosen), h = fetchRow(1, chosen);
    vec2 r = vec2(rnd(), rnd()) * 2.0 - 1.0;
    int shape = int(c.w);
    vec3 q = c.xyz, ln;
    float area;
    if (shape == 4) {
        vec3 t, b;
        basis(q, t, b);
        float k = h.x * sqrt(r.x * 0.5 + 0.5), a = PI * r.y;
        s.dir = normalize(q + t * (k * cos(a)) + b * (k * sin(a)));
        if (dot(n, s.dir) <= 0.0 || occluded(p, s.dir, 400.0)) return s;
        s.radiance = fetchRow(2, chosen).rgb;
        s.row = -1;
        s.pdf = chosenW / total / (PI * h.x * h.x);
        return s;
    }
    if (shape == 0) { q.yz += h.yz * r; ln = vec3(1, 0, 0); area = 4.0 * h.y * h.z; }
    else if (shape == 1) { q.xz += h.xz * r; ln = vec3(0, 1, 0); area = 4.0 * h.x * h.z; }
    else if (shape == 2) { q.xy += h.xy * r; ln = vec3(0, 0, 1); area = 4.0 * h.x * h.y; }
    else {      // 구는 받는 쪽을 향한 원판으로 근사
        ln = normalize(p - q);
        vec3 t, b;
        basis(ln, t, b);
        float k = h.x * sqrt(r.x * 0.5 + 0.5), a = PI * r.y;
        q += t * (k * cos(a)) + b * (k * sin(a));
        area = PI * h.x * h.x;
    }
    vec3 d = q - p;
    float dist2 = dot(d, d), dist = sqrt(dist2);
    d /= dist;
    float cosL = abs(dot(ln, d));
    if (dot(n, d) <= 0.0 || cosL < 1e-4) return s;
    if (occluded(p, d, dist - 0.06)) return s;
    s.dir = d;
    s.radiance = fetchRow(2, chosen).rgb;
    s.point = q;
    s.normal = shape == 3 ? normalize(q - c.xyz + ln * sqrt(max(h.x * h.x - dot(q - c.xyz, q - c.xyz), 0.0)))
                          : (dot(ln, d) < 0.0 ? ln : -ln);
    s.row = int(h.w);
    s.pdf = chosenW / total * max(dist2, 0.02) / (area * cosL);
    return s;
}

// 반사 광선이 조명에 우연히 맞았을 때, sampleLight가 같은 점을 뽑았을 확률 밀도
float lightPdf(vec3 p, vec3 n, float total, Hit hit, vec3 rd) {
    int light = int(fetchRow(3, hit.row).x);
    if (light < 0 || total <= 0.0) return 0.0;
    bool listed = false;      // 이 칸의 표에 없는 조명은 sampleLight가 뽑을 수 없습니다.
    int cell = lightCell(p);
    for (int i = 0; i < 16 && !listed; i++) listed = int(fetchRow(i >> 2, cell)[i & 3]) == light;
    if (!listed) return 0.0;
    int row = uRow.y + light, shape = int(fetchRow(0, row).w);
    vec3 h = fetchRow(1, row).xyz, an = abs(hit.n);
    float area = PI * h.x * h.x, cosL = 1.0;
    if (shape < 3) {
        if ((shape == 0 ? an.x : (shape == 1 ? an.y : an.z)) < 0.5) return 0.0;   // 얇은 옆면
        area = shape == 0 ? 4.0 * h.y * h.z : (shape == 1 ? 4.0 * h.x * h.z : 4.0 * h.x * h.y);
        cosL = abs(dot(rd, hit.n));
    }
    return lightWeight(row, p, n) / total * hit.t * hit.t / (area * max(cosL, 1e-4));
}

void main() {
    uvec2 px = uvec2(gl_FragCoord.xy);
    // 이웃 픽셀, 이웃 프레임끼리 난수가 닮지 않도록 좌표를 차례로 섞습니다.
    gSeed = px.x;
    rnd();
    gSeed ^= px.y * 2654435769u;
    rnd();
    gSeed ^= uint(uFrame) * 3266489917u;
    rnd();

    vec3 ro = uCamPos, rd = cameraRay(gl_FragCoord.xy + uJitter, uSize);
    vec3 diffuse = vec3(0.0), specular = vec3(0.0), through = vec3(1.0);
    float cap = 6.0;   // 두 번째부터의 표면이 한 번에 보탤 수 있는 빛. 어두운 유리에 비친 곳은 더 낮춰 흰 점을 막습니다.
    vec3 base = vec3(1.0);        // 첫 표면의 색. 빛과 따로 내보내고, 여기서는 중요도 판단에만 씁니다.
    bool viaSpecular = true;      // 첫 표면에서 반사 쪽으로 간 경로인지
    float reflected = 0.0, flatness = 1.0;
    // 직전에 튕긴 방식. 음수: 거울처럼 또렷한 반사, 0: 확산, 양수: 거친 반사의 확률 밀도
    float lobe = -1.0, total = 0.0;
    vec3 lastP = ro, lastN = rd;
    float travel = 0.0;           // 지금까지 온 거리
    oGuide = vec4(0.0, 0.0, FAR, 1.0);
    oSurface = vec4(0.0, 0.0, 0.0, 1.0);

    for (int bounce = 0; bounce < uBounces; bounce++) {
        Hit hit = intersect(ro, rd);
        bool first = bounce == 0;
        vec3 add = vec3(0.0);
        // 카메라에서 첫 표면까지의 안개는 composite.frag에서 더합니다.
        if (!first && lobe != 0.0) add += hazeNear(ro, rd, min(hit.t, 60.0));
        if (bounce == 1 && viaSpecular) reflected = min(hit.t, 60.0);
        if (hit.mat < 0) {
            add += sky(rd, lobe < 0.0);
            if (first) oSurface = vec4(add, 1.0);
            else if (viaSpecular) specular += through * add;
            else diffuse += through * add;
            break;
        }
        vec3 p = ro + rd * hit.t;
        travel += hit.t;

        if (hit.mat == MAT_GLASS) {
            if (first) { oGuide = vec4(packNormal(hit.n), hit.t, 0.0); flatness = 0.0; }
            else if (viaSpecular) specular += through * add;
            else diffuse += through * add;
            bool entering = dot(rd, hit.n) < 0.0;
            vec3 n = entering ? hit.n : -hit.n;
            float eta = entering ? 1.0 / 1.5 : 1.5;
            float fresnel = 0.04 + 0.96 * pow(1.0 - clamp(-dot(rd, n), 0.0, 1.0), 5.0);
            vec3 refr = refract(rd, n, eta);
            bool bend = dot(refr, refr) > 0.0 && rnd() > fresnel;
            rd = bend ? refr : reflect(rd, n);
            ro = p + n * (bend ? -2e-3 : 2e-3);
            if (lobe > 0.0) lobe = -1.0;
            continue;
        }

        Surface s = surfaceAt(hit, p, rd, travel * uPixel * (first ? 0.65 : (lobe < 0.0 ? 2.0 : 8.0)));
        if (first) {
            oGuide = vec4(packNormal(hit.n), hit.t, s.rough);
            bool glows = max(s.emission.r, max(s.emission.g, s.emission.b)) > 0.0 || hit.mat >= MAT_GLOW;
            if (!s.metal && !glows) base = s.albedo;
            oSurface = glows ? vec4(s.emission, 1.0) : vec4(s.metal ? vec3(0.0) : s.albedo, 0.0);
            flatness = hit.mat == MAT_MIRROR || hit.shape == SPHERE ? 0.0 : 1.0;
        } else {
            if (hit.mat < MAT_GLOW || lobe < 0.0) add += s.emission;
            else if (lobe > 0.0) {   // 조명을 직접 겨냥한 표본과 겹치지 않게 비율을 나눕니다.
                float other = lightPdf(lastP, lastN, total, hit, rd);
                add += s.emission * (lobe / (lobe + other));
            }
            vec3 gain = min(through * add, vec3(6.0));   // 튀는 밝은 점 억제
            if (viaSpecular) specular += gain;
            else diffuse += gain;
        }
        if (hit.mat >= MAT_GLOW) break;

        ro = p + hit.g * 1e-3;
        gLeafSkip = hit.mat == MAT_FOLIAGE ? 1.6 : 0.0;
        // 숲에서는 잎이 받는 빛과 먼 곳의 그림자를 가벼운 나무로 계산합니다. 경계가 보이지 않게 거리를 조금씩 흩뜨립니다.
        if (uFloor == MAT_GARDEN && (hit.mat == MAT_FOLIAGE || hit.t > 9.0 + 8.0 * rnd())) gRoot = uCoarse;
        float cosV = clamp(-dot(rd, s.n), 0.0, 1.0);
        float fresnel = s.f0 + (1.0 - s.f0) * pow(1.0 - cosV, 5.0) * (1.0 - 0.7 * s.rough);
        vec3 reflectance = s.metal ? s.albedo : vec3(fresnel);
        // 확산광에서 표면 색은 첫 표면이면 나중에, 아니면 바로 곱합니다.
        vec3 scatter = s.metal ? vec3(0.0) : (first ? vec3(1.0) : s.albedo) * (1.0 - fresnel);
        float tint = first ? luminance(base) : 1.0;
        float pick = s.metal ? 1.0 : clamp(fresnel / (fresnel + luminance(scatter) * tint + 1e-4), 0.25, 0.8);
        bool rough = s.rough >= 0.06;
        // 웅덩이나 유리창처럼 어둡고 매끈한 첫 표면은 늘 반사를 따라갑니다. 고르기를 없애면 잡음도 사라집니다.
        if (first && !rough && s.f0 > 0.0) pick = 1.0;
        // 반사가 거의 없는 풀, 꽃, 자갈은 확산만 계산합니다.
        if (s.f0 <= 0.0) { reflectance = vec3(0.0); fresnel = 0.0; scatter = first ? vec3(1.0) : s.albedo; pick = 0.0; }
        // 이미 한 번 흩어진 빛에서는 흐릿한 반사를 확산과 구별할 수 없으므로 합쳐서 계산을 줄입니다.
        if (rough && !s.metal && lobe >= 0.0) { scatter += reflectance; reflectance = vec3(0.0); pick = 0.0; }

        // 조명을 직접 겨냥하기. 그림자 광선 하나를 확산광과 거친 반사가 함께 씁니다.
        total = 0.0;
        if (!s.metal || rough) {
            vec3 main;
            LightSample l = sampleLight(ro, hit.n, total, main);
            float cosS = max(dot(hit.n, l.dir), 0.0);
            if (first && !s.metal && dot(main, main) > 0.0 && hit.mat != MAT_FOLIAGE) {
                // 요철의 명암. 빛은 뒤에서 부드럽게 섞으므로, 잔무늬의 명암은 잡음 없는 방법으로 표면 색에 넣습니다.
                main = normalize(main);
                float relief = clamp((max(dot(s.n, main), 0.0) + 0.22) / (max(dot(hit.n, main), 0.0) + 0.22), 0.25, 1.9);
                oSurface.rgb *= oSurface.a < 0.5 ? relief : 1.0;
            }
            if (l.pdf > 0.0 && cosS > 0.0) {
                vec3 d = min(through * scatter * l.radiance * (cosS / PI / l.pdf), vec3(first ? 60.0 : cap));
                vec3 g = vec3(0.0);
                if (rough && pick > 0.0) {
                    float lobePdf = glossyPdf(s.n, -rd, l.dir, s.rough);
                    bool moon = l.row < 0;
                    vec3 e = moon ? l.radiance : emissionAt(l.row, int(fetchRow(0, l.row).w), l.point, l.normal, l.dir);
                    g = min(through * reflectance * e * (lobePdf / (l.pdf + (moon ? 0.0 : pick * lobePdf))), vec3(6.0));
                }
                if (first) { diffuse += d; specular += g; }
                else if (viaSpecular) specular += d + g;
                else diffuse += d + g;
            }
        }
        // 퍼진 빛은 거울에 비친 빛보다 한 번 덜 따라갑니다. 네 번째 확산광은 눈에 띄지 않습니다.
        bool guess = uAmbient.r > 0.0;
        if (bounce + 1 >= (lobe < 0.0 ? uBounces : min(uBounces, guess ? 2 : 3))) {
            if (guess && !first) {
                vec3 rest = min(through * scatter * uAmbient, vec3(cap));
                if (viaSpecular) specular += rest;
                else diffuse += rest;
            }
            break;
        }

        lastP = ro;
        lastN = hit.n;
        bool mirror = rnd() < pick;
        if (first) viaSpecular = mirror;
        if (mirror) {
            vec3 v = -rd;
            through *= reflectance / pick;
            if (first) cap = 4.0 * max(through.r, max(through.g, through.b));
            rd = reflect(rd, glossyNormal(s.n, s.rough));
            lobe = rough ? pick * glossyPdf(s.n, v, rd, s.rough) : -1.0;
        } else {
            through *= scatter / (1.0 - pick);
            rd = cosineDirection(hit.n);
            lobe = 0.0;
        }
        if (dot(rd, hit.g) <= 0.0) break;
        // 빛이 한 번 퍼지고 나면 작은 물체는 티가 나지 않으므로 가벼운 나무로 갈아탑니다.
        if (!mirror || s.rough > 0.2) gRoot = uCoarse;
        // 화면에 거의 보태지 못할 경로는 확률적으로 일찍 끝냅니다. 남은 경로를 그만큼 키워 평균은 같습니다.
        // 눈에 바로 보이는 반사는 끊으면 점으로 드러나므로 그대로 둡니다.
        if (first && mirror) continue;
        vec3 value = through * (viaSpecular ? vec3(1.0) : base);
        float keep = min(1.0, max(value.r, max(value.g, value.b)) * 1.6);
        if (rnd() >= keep) break;
        through /= keep;
    }
    // 숫자가 아닌 값(NaN)이 하나라도 누적되면 화면에 계속 남으므로 버립니다.
    diffuse = finite(diffuse);
    specular = finite(specular);
    oDiffuse = vec4(diffuse, flatness);
    oSpecular = vec4(specular, reflected);
}
