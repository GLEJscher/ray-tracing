// 마지막 단계: 번짐을 더하고, 넓은 밝기 범위를 화면이 표현할 수 있는 색으로 바꾸고, 윤곽을 또렷하게 합니다.
layout(location = 0) out vec4 oColor;
uniform sampler2D uColor, uBloom;
uniform vec2 uSize;
uniform float uExposure, uSharp, uGrade;

vec3 aces(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

// 화면에 보일 색. 대비를 조금 높여 검은 곳은 검게, 색은 진하게 합니다.
vec3 develop(vec3 c) {
    c *= uExposure;
    float l = max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-5);
    c = max(mix(vec3(l), c, 1.06), 0.0) * pow(l / 0.12, 0.08);
    c = pow(aces(c), vec3(1.0 / 2.2));
    if (uGrade <= 0.0) return c;
    // 영화처럼 색 보정: 밝은 곳은 금빛, 어두운 곳은 붉은 갈색으로 기울이고 색을 조금 진하게 합니다.
    float y = dot(c, vec3(0.3, 0.59, 0.11));
    vec3 g = c * mix(vec3(1.10, 0.95, 0.84), vec3(1.05, 1.0, 0.88), y);
    g = mix(vec3(dot(g, vec3(0.3, 0.59, 0.11))), g, 1.12);
    g = clamp(mix(g, g * g * (3.0 - 2.0 * g), 0.22), 0.0, 1.0);
    return mix(c, g, uGrade);
}
vec3 texel(ivec2 p) { return develop(texelFetch(uColor, clamp(p, ivec2(0), ivec2(uSize) - 1), 0).rgb); }

void main() {
    vec2 uv = gl_FragCoord.xy / uSize;
    ivec2 px = ivec2(gl_FragCoord.xy);
    vec3 raw = texelFetch(uColor, px, 0).rgb;
    vec3 c = develop(raw);
    // 윤곽 살리기. 이웃과 이미 차이가 큰 곳은 약하게 해서 테두리에 흰 띠가 생기지 않습니다.
    vec3 a = texel(px + ivec2(1, 0)), b = texel(px - ivec2(1, 0)), d = texel(px + ivec2(0, 1)), e = texel(px - ivec2(0, 1));
    vec3 lo = min(c, min(min(a, b), min(d, e))), hi = max(c, max(max(a, b), max(d, e)));
    vec3 w = -uSharp * sqrt(clamp(min(lo, 1.0 - hi) / max(hi, 1e-3), 0.0, 1.0));
    // 이웃과의 차이가 아주 작으면 무늬가 아니라 계산 격자나 잡음이므로 키우지 않습니다.
    w *= smoothstep(0.015, 0.06, max(max(hi.r - lo.r, hi.g - lo.g), hi.b - lo.b));
    vec3 crisp = clamp((c + (a + b + d + e) * w) / (1.0 + 4.0 * w), 0.0, 1.0);

    vec3 glow = textureLod(uBloom, uv, 0.0).rgb / 6.0;
    c = clamp(develop(raw + glow * 0.16) + crisp - c, 0.0, 1.0);
    vec2 v = uv - 0.5;
    c *= 1.0 - 0.35 * dot(v, v);
    // 어두운 하늘에 띠가 생기지 않게 아주 약한 잡음을 섞습니다.
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}