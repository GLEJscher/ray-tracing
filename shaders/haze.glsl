// 습한 공기에 번지는 네온 빛. 광선을 따라 1/거리^2을 적분한 닫힌 식이라 잡음이 없습니다.
uniform float uHaze, uFog, uFogStart;
uniform vec3 uFogColor;
uniform int uFogRow, uFogCount;   // 안개를 밝히는 센 조명들: 첫 줄, 개수

// 광선의 t0에서 t1까지 구간에서 조명 하나가 공기를 밝히는 양
vec3 hazeFrom(int row, vec3 ro, vec3 rd, float t0, float t1) {
    vec4 c = fetchRow(0, row), e = fetchRow(2, row);
    if (c.w > 3.5) return vec3(0.0);   // 달빛은 제외
    vec3 q = ro - c.xyz;
    float b = dot(rd, q), h = sqrt(max(dot(q, q) - b * b, 0.0) + 0.12);
    return e.rgb / max(max(e.r, e.g), e.b) * e.w * (atan((t1 + b) / h) - atan((t0 + b) / h)) / h;
}
// 화면에 바로 보이는 안개: 모든 조명
vec3 haze(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    if (uFog > 0.0) return sum;   // 거리 안개가 대신합니다.
    for (int i = 0; i < uRow.z; i++) sum += hazeFrom(uRow.y + i, ro, rd, 0.0, t);
    return sum * uHaze;
}
// 반사 속의 안개: 가까운 조명만
vec3 hazeNear(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    int cell = lightCell(ro);
    for (int i = 0; i < 16; i++) {
        int light = int(fetchRow(i >> 2, cell)[i & 3]);
        if (light < 0) break;
        sum += hazeFrom(uRow.y + light, ro, rd, 0.0, t);
    }
    return sum * uHaze;
}
// 멀수록 짙어지는 안개. 땅에 가까울수록 진하고, 처음 몇 미터는 맑습니다.
// c = 안개가 없을 때의 색. 거리에 따라 옅어지고, 그 자리를 조명을 받아 빛나는 공기가 채웁니다.
vec3 fogged(vec3 c, vec3 ro, vec3 rd, float t) {
    if (uFog <= 0.0 || t <= uFogStart) return c;
    float y0 = ro.y + rd.y * uFogStart, y1 = ro.y + rd.y * t, dy = (y1 - y0) / 9.0;
    float air = exp(-max(y0, 0.0) / 9.0) * (abs(dy) < 1e-3 ? 1.0 : (1.0 - exp(-dy)) / dy);   // 높이에 따른 평균 진하기
    float depth = uFog * air * (t - uFogStart), clear = exp(-depth);
    vec3 glow = vec3(0.0);
    for (int i = 0; i < uFogCount; i++) glow += hazeFrom(uFogRow + i, ro, rd, uFogStart, t);
    // 먼 곳의 빛은 앞쪽 안개에 다시 가려지므로 평균만큼 줄입니다.
    float seen = depth < 1e-3 ? 1.0 : (1.0 - clear) / depth;
    return c * clear + uFogColor * (1.0 - clear) + glow * (uFog * 0.035 * air * seen);
}