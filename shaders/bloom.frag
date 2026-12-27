// 밝은 부분이 주변으로 번지는 효과. 화면을 줄여 가며 흐린 뒤 다시 키우며 더합니다.
layout(location = 0) out vec4 oColor;
uniform sampler2D uColor;
uniform vec2 uSize;       // 그리는 대상의 크기
uniform int uUp, uFirst;

void main() {
    vec2 uv = gl_FragCoord.xy / uSize, t = 1.0 / vec2(textureSize(uColor, 0));
    vec3 s = vec3(0.0);
    if (uUp == 0) {
        for (int i = 0; i < 4; i++) {
            vec2 o = vec2((i & 1) * 2 - 1, (i >> 1) * 2 - 1);
            vec3 c = min(textureLod(uColor, uv + o * t, 0.0).rgb, vec3(12.0));
            // 처음 줄일 때 등과 간판처럼 밝은 곳만 남깁니다. 어두운 곳까지 번지면 화면이 뿌옇게 됩니다.
            if (uFirst == 1) c *= smoothstep(0.4, 1.6, max(c.r, max(c.g, c.b)));
            s += c * 0.25;
        }
    } else {
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                float w = (x == 0 ? 0.5 : 0.25) * (y == 0 ? 0.5 : 0.25);
                s += textureLod(uColor, uv + vec2(x, y) * t, 0.0).rgb * w;
            }
    }
    oColor = vec4(s, 1.0);
}
