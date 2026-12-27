// 같은 표면에 속한 주변 픽셀끼리 빛을 섞어 잡음을 줄입니다. (A-trous 필터)
// 무늬는 들어 있지 않으므로 넓게 섞어도 벽돌이나 글자가 흐려지지 않습니다.
layout(location = 0) out vec4 oDiffuse;
layout(location = 1) out vec4 oSpecular;

uniform sampler2D uDiffuse, uSpecular, uGuide;
uniform vec2 uSize;
uniform int uStep;

// 이웃들의 밝기를 기준으로 얼마나 다른 값까지 섞을지 정합니다. 많이 누적될수록 엄격해집니다.
float tolerance(float mean, float count, float strength) {
    return (0.02 + mean) * mix(0.35, 5.0, 1.0 / sqrt(count)) * strength + 1e-5;
}

// i번째 이웃(0~8, 4는 자기 자신)의 위치와, 같은 표면일수록 큰 무게.
// 거칠기가 다른 곳(웅덩이 경계)의 반사는 섞지 않도록 y에 반사용 무게를 따로 둡니다.
vec2 neighbor(int i, ivec2 px, vec4 g, out ivec2 t) {
    ivec2 o = ivec2(i % 3, i / 3) - 1;
    t = px + o * uStep;
    if (i == 4 || any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(uSize)))) { t = px; return vec2(0.0); }
    vec4 sg = texelFetch(uGuide, t, 0);
    float a = (o.x == 0 || o.y == 0) ? 0.6 : 0.36;
    a *= exp(-abs(sg.z - g.z) / (0.03 * g.z * float(uStep) + 0.01) - distance(sg.xy, g.xy) * 12.0);
    return vec2(a, abs(sg.w - g.w) > 0.12 ? 0.0 : a);
}

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy), t;
    vec4 d = texelFetch(uDiffuse, px, 0), s = texelFetch(uSpecular, px, 0), g = texelFetch(uGuide, px, 0);
    oDiffuse = d;
    oSpecular = s;
    if (g.z > 500.0) return;
    // 오래 누적되면 약해지지만 완전히 끄지는 않습니다. 끄면 남은 잡음이 다시 드러납니다.
    float fadeD = 1.0 - 0.7 * smoothstep(128.0, 512.0, d.a), fadeS = 1.0 - 0.7 * smoothstep(128.0, 512.0, s.a);
    // 매끈한 표면의 반사는 섞으면 상이 흐려지므로 아주 조금만 섞습니다.
    fadeS *= uStep == 1 ? mix(0.3, 1.0, smoothstep(0.02, 0.15, g.w)) : smoothstep(0.02 * float(uStep), 0.08 * float(uStep), g.w);

    // 먼저 이웃의 평균과 최댓값을 구합니다. 혼자 튀는 점을 기준으로 삼지 않기 위해서입니다.
    vec2 mean = vec2(0.0), peak = vec2(0.0), total = vec2(1e-4), alike = vec2(0.0);   // x = 확산광, y = 반사광
    for (int i = 0; i < 9; i++) {
        vec2 w = neighbor(i, px, g, t);
        vec2 l = vec2(luminance(texelFetch(uDiffuse, t, 0).rgb), luminance(texelFetch(uSpecular, t, 0).rgb));
        mean += l * w;
        total += w;
        peak = max(peak, l * step(0.1, w));
        alike = max(alike, step(0.1, w));
    }
    mean /= total;
    // 가는 봉처럼 닮은 이웃이 없는 곳은 비교할 기준이 없으므로 자기 값을 그대로 믿습니다.
    vec2 self = vec2(luminance(d.rgb), luminance(s.rgb));
    peak = mix(self, peak, alike);
    mean = mix(self, mean, alike);
    vec2 fade = vec2(fadeD, fadeS), own = self;
    vec2 cut = mix(vec2(1.0), min(vec2(1.0), (peak + 1e-4) / (own + 1e-4)), fade);
    vec3 sumD = d.rgb * cut.x, sumS = s.rgb * cut.y;
    vec2 ref = mix(own * cut, mean, 0.5);
    vec2 tol = vec2(tolerance(ref.x, d.a, fadeD), tolerance(ref.y, s.a, fadeS));
    total = vec2(1.0);
    for (int i = 0; i < 9; i++) {
        vec2 w = neighbor(i, px, g, t);
        vec3 nd = texelFetch(uDiffuse, t, 0).rgb, ns = texelFetch(uSpecular, t, 0).rgb;
        w *= exp(-abs(vec2(luminance(nd), luminance(ns)) - ref) / tol) * min(fade * 2.0, 1.0);
        sumD += nd * w.x;
        sumS += ns * w.y;
        total += w;
    }
    oDiffuse = vec4(sumD / total.x, d.a);
    oSpecular = vec4(sumS / total.y, s.a);
}
