// 다듬은 빛에 또렷한 표면 무늬를 곱하고 안개를 더해 한 장의 그림으로 합칩니다.
layout(location = 0) out vec4 oColor;   // a = 화면을 옮길 때 쓸 거리 (거울 같은 면이면 반사된 상까지)

uniform sampler2D uDiffuse, uSpecular, uGuide, uSurface, uRawDiffuse, uRawSpecular;
uniform vec2 uSize;

uniform float uAo;

// 앰비언트 오클루전: 물건이 맞닿은 틈과 구석은 빛이 잘 들지 않습니다. 주변 픽셀의 위치를 보고 막힌 정도를 어림합니다.
float occlusion(ivec2 px, ivec2 hi, vec4 g) {
    vec3 n = unpackNormal(g.xy), p = cameraRay(gl_FragCoord.xy + uJitter, uSize) * g.z;
    const float REACH = 0.55;      // 미터
    float radius = clamp(REACH * uSize.y / (2.0 * uTanFov * g.z), 3.0, 0.09 * uSize.y), sum = 0.0;
    float turn = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uJitter.x * 7.0);
    for (int i = 0; i < 10; i++) {
        float a = turn + float(i) * 2.39996, r = radius * sqrt((float(i) + 0.5) / 10.0);
        ivec2 at = clamp(px + ivec2(vec2(cos(a), sin(a)) * r), ivec2(0), hi);
        vec3 v = cameraRay(vec2(at) + 0.5 + uJitter, uSize) * texelFetch(uGuide, at, 0).z - p;
        float d = length(v);
        sum += max(dot(n, v) / max(d, 1e-3) - 0.12, 0.0) * smoothstep(REACH * 1.6, REACH * 0.3, d);
    }
    return 1.0 - uAo * min(sum * 0.24, 1.0);
}

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy), hi = ivec2(uSize) - 1;
    vec4 g = texelFetch(uGuide, px, 0), surface = texelFetch(uSurface, px, 0);
    vec3 diffuse = texelFetch(uDiffuse, px, 0).rgb, specular = texelFetch(uSpecular, px, 0).rgb;
    if (g.z > 500.0) diffuse = specular = vec3(0.0);
    if (uAo > 0.0 && surface.a < 0.5 && g.z < 40.0) {
        float open = occlusion(px, hi, g);
        diffuse *= open;
        if (g.w > 0.15) specular *= open;
    }
    vec3 c = (surface.a > 0.5 ? surface.rgb : surface.rgb * diffuse) + specular;
    c += haze(uCamPos, cameraRay(gl_FragCoord.xy + uJitter, uSize), min(g.z, 60.0));

    c = fogged(c, uCamPos, cameraRay(gl_FragCoord.xy + uJitter, uSize), min(g.z, 90.0));

    float dist = g.z;
    if (g.w < 0.1 && surface.a < 0.5 && texelFetch(uRawDiffuse, px, 0).a > 0.5) {
        float sum = 0.0, n = 0.0;
        for (int i = 0; i < 9; i++) {
            float r = texelFetch(uRawSpecular, clamp(px + ivec2(i % 3, i / 3) - 1, ivec2(0), hi), 0).a;
            if (r > 0.0) { sum += r; n += 1.0; }
        }
        if (n > 0.0) dist += sum / n;
    }
    oColor = vec4(c, dist);
}
