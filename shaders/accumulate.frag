// 이전 프레임의 결과를 현재 화면 위치로 옮겨와 섞습니다.
// 멈춰 있으면 계속 평균을 내서 잡음이 사라지고, 움직이면 최근 프레임만 씁니다.
layout(location = 0) out vec4 oColor;   // rgb = 누적 평균, a = 누적 횟수

uniform sampler2D uColor, uGuide, uHistory, uPrevGuide;
uniform vec2 uSize;
uniform vec3 uCamPos, uCamRight, uCamUp, uCamForward;
uniform vec3 uPrevPos, uPrevRight, uPrevUp, uPrevForward;
uniform float uTanFov;
uniform int uMoving, uReset;

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy);
    vec4 now = texelFetch(uColor, px, 0);
    if (uReset == 1) { oColor = vec4(now.rgb, 1.0); return; }
    if (uMoving == 0) {
        vec4 h = texelFetch(uHistory, px, 0);
        oColor = vec4(mix(h.rgb, now.rgb, 1.0 / (h.a + 1.0)), h.a + 1.0);
        return;
    }

    vec4 g = texelFetch(uGuide, px, 0);
    vec2 uv = (gl_FragCoord.xy * 2.0 - uSize) / uSize.y * uTanFov;
    vec3 rd = normalize(uCamForward + uCamRight * uv.x + uCamUp * uv.y);
    vec3 d = uCamPos + rd * g.z - uPrevPos;
    float depth = dot(d, uPrevForward);
    vec4 sum = vec4(0.0);
    float weight = 0.0;
    if (depth > 0.0) {
        vec2 q = vec2(dot(d, uPrevRight), dot(d, uPrevUp)) / depth / uTanFov;
        vec2 prev = (q * uSize.y + uSize) * 0.5 - 0.5;
        vec2 base = floor(prev), f = prev - base;
        float dist = length(d);
        for (int i = 0; i < 4; i++) {
            ivec2 o = ivec2(i & 1, i >> 1), t = ivec2(base) + o;
            if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(uSize)))) continue;
            vec4 pg = texelFetch(uPrevGuide, t, 0);
            // 다른 물체였던 자리는 버립니다.
            if (abs(pg.z - dist) > 0.06 * dist + 0.02 || distance(pg.xy, g.xy) > 0.3) continue;
            vec2 k = mix(1.0 - f, f, vec2(o));
            float w = k.x * k.y;
            sum += texelFetch(uHistory, t, 0) * w;
            weight += w;
        }
    }
    if (weight < 0.05) { oColor = vec4(now.rgb, 1.0); return; }
    sum /= weight;
    // 반사상은 표면과 다르게 움직이므로 기억을 짧게 합니다.
    float n = min(sum.a, mix(28.0, 7.0, now.a)) + 1.0;
    oColor = vec4(mix(sum.rgb, now.rgb, 1.0 / n), n);
}
