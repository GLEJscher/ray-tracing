// 여러 단계가 함께 쓰는 함수: 법선 압축, 밝기, 카메라와 화면 좌표 사이의 변환
uniform vec3 uCamPos, uCamRight, uCamUp, uCamForward;
uniform vec3 uPrevPos, uPrevRight, uPrevUp, uPrevForward;
uniform float uTanFov;
uniform vec2 uJitter, uPrevJitter;   // 프레임마다 픽셀 안에서 표본 위치를 조금씩 옮기는 양

float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

// 숫자가 아닌 값(NaN)이나 무한대를 0으로 바꿉니다. 하나라도 남으면 잡음 제거를 거치며 검은 네모로 번집니다.
vec3 finite(vec3 c) {
    bool bad = any(isnan(c)) || any(isinf(c));
    return bad ? vec3(0.0) : clamp(c, 0.0, 1e4);
}

vec2 packNormal(vec3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    vec2 s = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * s;
}
vec3 unpackNormal(vec2 e) {
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    vec2 s = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * s;
    return normalize(n);
}

// 화면 위치(픽셀)를 지나는 광선
vec3 cameraRay(vec2 pos, vec2 size) {
    vec2 uv = (pos * 2.0 - size) / size.y * uTanFov;
    return normalize(uCamForward + uCamRight * uv.x + uCamUp * uv.y);
}
vec3 prevCameraRay(vec2 pos, vec2 size) {
    vec2 uv = (pos * 2.0 - size) / size.y * uTanFov;
    return normalize(uPrevForward + uPrevRight * uv.x + uPrevUp * uv.y);
}
// 공간의 한 점이 이전 프레임에서 보이던 화면 위치. 카메라 뒤쪽이면 화면 밖을 돌려줍니다.
vec2 prevPosition(vec3 p, vec2 size) {
    vec3 d = p - uPrevPos;
    float depth = dot(d, uPrevForward);
    if (depth <= 1e-3) return vec2(-10.0);
    vec2 uv = vec2(dot(d, uPrevRight), dot(d, uPrevUp)) / depth / uTanFov;
    return (uv * size.y + size) * 0.5;
}
