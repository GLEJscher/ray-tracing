// 표본 위치가 조금씩 다른 여러 프레임을 모아 화면 해상도의 또렷한 그림으로 복원합니다.
// 추적 해상도가 화면보다 낮아도 세부 무늬가 살아나고, 계단 현상도 사라집니다.
layout(location = 0) out vec4 oColor;   // a = 지금까지 모인 표본의 무게

uniform sampler2D uColor, uGuide, uHistory;
uniform vec2 uSize, uRender;   // 화면 크기, 추적 크기
uniform int uMoving, uReset;

// 아주 밝은 점 하나가 평균을 지배하지 않도록 눌러서 섞고 다시 폅니다.
vec3 squash(vec3 c) { return c / (1.0 + max(c.r, max(c.g, c.b))); }
vec3 expand(vec3 c) { return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-3); }
vec3 toYCoCg(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), 0.5 * (c.r - c.b), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 fromYCoCg(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

// 선명함을 지키며 읽는 Catmull-Rom 보간. 단순 보간을 매 프레임 반복하면 그림이 점점 흐려집니다.
vec4 sharpSample(vec2 pos) {
    vec2 c = floor(pos - 0.5) + 0.5, f = pos - c;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    vec2 p0 = (c - 1.0) / uSize, p3 = (c + 2.0) / uSize, p12 = (c + w2 / w12) / uSize;
    vec4 s = textureLod(uHistory, p12, 0.0) * w12.x * w12.y;
    s += textureLod(uHistory, vec2(p12.x, p0.y), 0.0) * w12.x * w0.y;
    s += textureLod(uHistory, vec2(p12.x, p3.y), 0.0) * w12.x * w3.y;
    s += textureLod(uHistory, vec2(p0.x, p12.y), 0.0) * w0.x * w12.y;
    s += textureLod(uHistory, vec2(p3.x, p12.y), 0.0) * w3.x * w12.y;
    s /= w12.x * w12.y + w12.x * (w0.y + w3.y) + w12.y * (w0.x + w3.x);
    return max(s, vec4(0.0));
}

void main() {
    vec2 at = ((gl_FragCoord.xy * 2.0 - uSize) / uSize.y * uRender.y + uRender) * 0.5;
    vec2 s = at - 0.5 - uJitter;
    ivec2 c = ivec2(floor(s + 0.5)), hi = ivec2(uRender) - 1;
    float ratio = uSize.y / uRender.y;

    vec3 sum = vec3(0.0), wide = vec3(0.0), m1 = vec3(0.0), m2 = vec3(0.0);
    float total = 0.0, wideTotal = 0.0, nearest = 1e9;
    ivec2 closest = clamp(c, ivec2(0), hi);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            ivec2 t = clamp(c + ivec2(x, y), ivec2(0), hi);
            vec3 v = toYCoCg(squash(texelFetch(uColor, t, 0).rgb));
            vec2 d = (vec2(c + ivec2(x, y)) - s) * ratio;
            float w = exp(-2.3 * dot(d, d));
            sum += v * w;
            total += w;
            d /= ratio;
            w = exp(-2.0 * dot(d, d));
            wide += v * w;
            wideTotal += w;
            m1 += v;
            m2 += v * v;
            float z = texelFetch(uGuide, t, 0).z;
            if (z < nearest) { nearest = z; closest = t; }
        }
    vec3 now = sum / max(total, 1e-6);
    float gain = clamp(total, 0.02, 1.0);
    wide /= wideTotal;   // 과거 그림이 없을 때 쓰는 매끄러운 값. 가까운 표본 하나만 쓰면 계단이 보입니다.
    if (uReset == 1) { oColor = vec4(expand(fromYCoCg(wide)), gain); return; }

    if (uMoving == 0) {
        vec4 h = texelFetch(uHistory, ivec2(gl_FragCoord.xy), 0);
        float n = min(h.a, 96.0) + gain;
        oColor = vec4(expand(fromYCoCg(mix(toYCoCg(squash(h.rgb)), now, gain / n))), n);
        return;
    }

    // 물체의 가장자리에서는 앞쪽 물체의 움직임을 따릅니다.
    ivec2 own = clamp(c, ivec2(0), hi);
    float dist = nearest < 0.9 * texelFetch(uGuide, own, 0).z ? nearest : texelFetch(uColor, own, 0).a;
    vec2 pos = prevPosition(uCamPos + cameraRay(gl_FragCoord.xy, uSize) * dist, uSize);
    if (any(lessThan(pos, vec2(0.0))) || any(greaterThan(pos, uSize))) {
        oColor = vec4(expand(fromYCoCg(wide)), gain);
        return;
    }
    vec4 h = sharpSample(pos);
    // 이전 그림이 지금 주변에서 볼 수 없는 색이면 잔상이므로 가능한 범위로 당깁니다.
    m1 /= 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - m1 * m1, 0.0)) * 1.25 + 1e-4;
    vec3 off = toYCoCg(squash(h.rgb)) - m1, k = abs(off / sigma);
    float miss = max(1.0, max(k.x, max(k.y, k.z)));
    vec3 old = m1 + off / miss;
    // 과거가 많이 틀렸으면 덜 믿고, 믿을 과거가 없을수록 매끄러운 값을 씁니다.
    // 오래 모을수록 옮겨 그리기가 되풀이되어 흐려지므로 짧게 모읍니다.
    float past = min(h.a, 5.0) / (0.5 + 0.5 * miss);
    now = mix(wide, now, clamp(past * 0.4, 0.0, 1.0));
    float n = past + gain;
    oColor = vec4(expand(fromYCoCg(mix(old, now, gain / n))), n);
}
