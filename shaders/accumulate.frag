// 이전 프레임까지 모은 빛을 현재 화면 위치로 옮겨와 이번 프레임과 평균을 냅니다.
// 확산광은 표면을 따라, 반사광은 반사된 상을 따라 옮깁니다.
layout(location = 0) out vec4 oDiffuse;    // rgb = 평균, a = 누적 횟수
layout(location = 1) out vec4 oSpecular;

uniform sampler2D uDiffuse, uSpecular, uGuide, uPrevDiffuse, uPrevSpecular, uPrevGuide;
uniform vec2 uSize;
uniform int uMoving, uReset;

const float MAX_COUNT = 512.0;
vec4 gGuide;
vec3 gPoint, gNormal;

// 이전 화면의 그 자리가 지금 보는 표면과 같은 평면에 있는지
bool sameSurface(ivec2 t) {
    if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(uSize)))) return false;
    vec4 pg = texelFetch(uPrevGuide, t, 0);
    if (distance(pg.xy, gGuide.xy) > 0.25 || pg.z > 500.0) return false;
    vec3 q = uPrevPos + prevCameraRay(vec2(t) + 0.5 + uPrevJitter, uSize) * pg.z;
    return abs(dot(gNormal, q - gPoint)) < 0.01 + 0.004 * gGuide.z && distance(q, gPoint) < 0.05 + 0.2 * gGuide.z;
}

vec4 gather(sampler2D history, vec2 pos) {
    vec2 at = pos - 0.5 - uPrevJitter, base = floor(at), f = at - base;
    vec4 sum = vec4(0.0);
    float weight = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 o = ivec2(i & 1, i >> 1), t = ivec2(base) + o;
        if (!sameSurface(t)) continue;
        vec2 k = mix(1.0 - f, f, vec2(o));
        float w = k.x * k.y + 1e-3;
        sum += texelFetch(history, t, 0) * w;
        weight += w;
    }
    return weight > 0.01 ? sum / weight : vec4(0.0);
}

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy), hi = ivec2(uSize) - 1;
    vec4 d = texelFetch(uDiffuse, px, 0), s = texelFetch(uSpecular, px, 0);
    gGuide = texelFetch(uGuide, px, 0);
    oDiffuse = vec4(d.rgb, 1.0);
    oSpecular = vec4(s.rgb, 1.0);
    if (uReset == 1 || gGuide.z > 500.0) return;

    vec3 rd = cameraRay(gl_FragCoord.xy + uJitter, uSize);
    gPoint = uCamPos + rd * gGuide.z;
    gNormal = unpackNormal(gGuide.xy);

    if (uMoving == 0) {   // 멈춰 있으면 같은 자리를 그대로 이어서 평균 냅니다.
        ivec2 t = px;
        if (!sameSurface(t)) {   // 물체의 가장자리에서는 같은 표면을 본 옆 픽셀을 찾습니다.
            bool found = false;
            for (int i = 0; i < 9 && !found; i++) {
                t = px + ivec2(i % 3, i / 3) - 1;
                found = sameSurface(t);
            }
            if (!found) return;
        }
        vec4 hd = texelFetch(uPrevDiffuse, t, 0), hs = texelFetch(uPrevSpecular, t, 0);
        float nd = min(hd.a + 1.0, MAX_COUNT), ns = min(hs.a + 1.0, MAX_COUNT);
        oDiffuse = vec4(mix(hd.rgb, d.rgb, 1.0 / nd), nd);
        oSpecular = vec4(mix(hs.rgb, s.rgb, 1.0 / ns), ns);
        return;
    }

    vec2 surfacePos = prevPosition(gPoint, uSize);
    vec4 hd = gather(uPrevDiffuse, surfacePos);
    float n = min(hd.a, 48.0) + 1.0;
    oDiffuse = vec4(mix(hd.rgb, d.rgb, 1.0 / n), n);

    // 반사된 물체까지의 거리와 주변 밝기의 범위를 이웃에서 구합니다.
    float reach = 0.0, count = 0.0;
    vec3 m1 = vec3(0.0), m2 = vec3(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec4 c = texelFetch(uSpecular, clamp(px + ivec2(x, y), ivec2(0), hi), 0);
            if (c.a > 0.0) { reach += c.a; count += 1.0; }
            m1 += c.rgb;
            m2 += c.rgb * c.rgb;
        }
    m1 /= 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - m1 * m1, 0.0));
    float smoothness = 1.0 - smoothstep(0.05, 0.35, gGuide.w);
    vec2 pos = surfacePos;
    if (d.a > 0.5 && count > 0.0 && smoothness > 0.0)
        pos = prevPosition(gPoint + rd * (s.a > 0.0 ? s.a : reach / count) * smoothness, uSize);
    vec4 hs = gather(uPrevSpecular, pos);
    if (hs.a == 0.0) hs = gather(uPrevSpecular, surfacePos);
    if (gGuide.w < 0.1) hs.rgb = clamp(hs.rgb, m1 - 2.5 * sigma, m1 + 2.5 * sigma);
    // 휘어진 거울이나 유리는 상의 위치를 알 수 없어 기억을 짧게 합니다.
    float ns = min(hs.a, d.a > 0.5 ? mix(32.0, 16.0, smoothness) : 10.0) + 1.0;
    oSpecular = vec4(mix(hs.rgb, s.rgb, 1.0 / ns), ns);
}
