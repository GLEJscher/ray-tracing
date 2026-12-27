// 습한 공기에 번지는 네온 빛. 광선을 따라 1/거리^2을 적분한 닫힌 식이라 잡음이 없습니다.
vec3 haze(vec3 ro, vec3 rd, float t) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < uCount.z; i++) {
        vec4 c = fetchRow(0, uStart.z + i), e = fetchRow(2, uStart.z + i);
        vec3 q = ro - c.xyz;
        float b = dot(rd, q), h = sqrt(max(dot(q, q) - b * b, 0.0) + 0.12);
        sum += e.rgb / max(max(e.r, e.g), e.b) * e.w * (atan((t + b) / h) - atan(b / h)) / h;
    }
    return sum * 0.0011;
}
