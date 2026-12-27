// 마지막 단계: 번짐을 더하고, 넓은 밝기 범위를 화면이 표현할 수 있는 색으로 바꿉니다.
layout(location = 0) out vec4 oColor;
uniform sampler2D uColor, uBloom;
uniform vec2 uSize;
uniform float uExposure;

vec3 aces(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main() {
    vec2 uv = gl_FragCoord.xy / uSize;
    vec3 c = textureLod(uColor, uv, 0.0).rgb;
    c = mix(c, textureLod(uBloom, uv, 0.0).rgb / 6.0, 0.13);
    vec2 v = uv - 0.5;
    c *= 1.0 - 0.75 * dot(v, v);
    c = aces(c * uExposure);
    c = pow(c, vec3(1.0 / 2.2));
    // 어두운 하늘에 띠가 생기지 않게 아주 약한 잡음을 섞습니다.
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}
