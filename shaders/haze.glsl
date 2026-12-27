// 습한 공기에 번지는 네온 빛. 광선을 따라 1/거리^2을 적분한 닫힌 식이라 잡음이 없습니다.
uniform float uHaze;

vec3 hazeFrom(int row, vec3 ro, vec3 rd, float t) {
    vec4 c = fetchRow(0, row), e = fetchRow(2, row);
    if (c.w > 3.5) return vec3(0.0);   // 달빛은 제외
    vec3 q = ro - c.xyz;
    float b = dot(rd, q), h = sqrt(max(dot(q, q) - b * b, 0.0) + 0.12);
    return e.rgb / max(max(e.r, e.g), e.b) * e.w * (atan((t + b) / h) - atan(b / h)) / h;
}
// 화면에 바로 보이는 안개: 모든 조명
vec3 haze(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < uCount.z; i++) sum += hazeFrom(uStart.z + i, ro, rd, t);
    return sum * uHaze;
}
// 반사 속의 안개: 가까운 조명만
vec3 hazeNear(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    int cell = lightCell(ro);
    for (int i = 0; i < 16; i++) {
        int light = int(fetchRow(i >> 2, cell)[i & 3]);
        if (light < 0) break;
        sum += hazeFrom(uStart.z + light, ro, rd, t);
    }
    return sum * uHaze;
}
