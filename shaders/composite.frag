// 다듬은 빛에 또렷한 표면 무늬를 곱하고 안개를 더해 한 장의 그림으로 합칩니다.
layout(location = 0) out vec4 oColor;   // a = 화면을 옮길 때 쓸 거리 (거울 같은 면이면 반사된 상까지)

uniform sampler2D uDiffuse, uSpecular, uGuide, uSurface, uRawDiffuse, uRawSpecular;
uniform vec2 uSize;

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy), hi = ivec2(uSize) - 1;
    vec4 g = texelFetch(uGuide, px, 0), surface = texelFetch(uSurface, px, 0);
    vec3 diffuse = texelFetch(uDiffuse, px, 0).rgb, specular = texelFetch(uSpecular, px, 0).rgb;
    if (g.z > 500.0) diffuse = specular = vec3(0.0);
    vec3 c = (surface.a > 0.5 ? surface.rgb : surface.rgb * diffuse) + specular;
    c += haze(uCamPos, cameraRay(gl_FragCoord.xy + uJitter, uSize), min(g.z, 60.0));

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
