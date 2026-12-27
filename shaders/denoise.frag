// 같은 표면에 속한 주변 픽셀끼리 평균을 내 잡음을 줄입니다. (A-trous 필터)
// 누적 횟수가 늘수록 약해져서, 멈춰 있으면 원본 그대로가 됩니다.
layout(location = 0) out vec4 oColor;

uniform sampler2D uColor, uGuide;
uniform vec2 uSize;
uniform int uStep;

float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy), hi = ivec2(uSize) - 1;
    vec4 c = texelFetch(uColor, px, 0);
    float strength = 1.0 - smoothstep(12.0, 72.0, c.a);
    if (strength <= 0.0) { oColor = c; return; }
    vec4 g = texelFetch(uGuide, px, 0);

    // 주변 8칸을 먼저 읽어 평균 밝기를 구합니다. 혼자 튀는 점을 기준으로 삼지 않기 위해서입니다.
    vec3 near[8];
    ivec2 at[8];
    int k = 0;
    float mean = 0.0, peak = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            if (x == 0 && y == 0) continue;
            at[k] = clamp(px + ivec2(x, y) * uStep, ivec2(0), hi);
            near[k] = texelFetch(uColor, at[k], 0).rgb;
            float l = luminance(near[k]);
            mean += l * 0.125;
            peak = max(peak, l);
            k++;
        }
    float own = luminance(c.rgb);
    vec3 center = c.rgb * mix(1.0, min(1.0, (peak + 1e-4) / (own + 1e-4)), strength);
    float lum = mix(luminance(center), mean, 0.5 * strength);
    float tolerance = (0.03 + lum) * mix(0.6, 5.0, 1.0 / sqrt(c.a)) * strength;

    vec3 sum = center;
    float total = 1.0;
    for (int i = 0; i < 8; i++) {
        vec4 sg = texelFetch(uGuide, at[i], 0);
        float w = (i == 1 || i == 3 || i == 4 || i == 6) ? 0.6 : 0.36;
        w *= exp(-abs(sg.z - g.z) / (0.04 * g.z * float(uStep) + 0.01));
        w *= exp(-distance(sg.xy, g.xy) * 12.0);
        w *= exp(-abs(sg.w - g.w) / (0.35 * g.w + 0.004));
        w *= exp(-abs(luminance(near[i]) - lum) / tolerance);
        sum += near[i] * w;
        total += w;
    }
    oColor = vec4(sum / total, c.a);
}
