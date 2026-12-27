#include "scene.h"

#include <algorithm>

#include "scene_builder.h"

namespace {

float axis(const Vec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
Vec3 least(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 most(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

// 종류별 물체의 최소/최대 모서리
Vec3 low(const Box& b) { return b.center - b.half; }
Vec3 high(const Box& b) { return b.center + b.half; }
Vec3 low(const Capsule& c) { return least(c.a, c.b) - Vec3{c.radius, c.radius, c.radius}; }
Vec3 high(const Capsule& c) { return most(c.a, c.b) + Vec3{c.radius, c.radius, c.radius}; }
Vec3 low(const Sphere& s) { return s.center - Vec3{s.radius, s.radius, s.radius}; }
Vec3 high(const Sphere& s) { return s.center + Vec3{s.radius, s.radius, s.radius}; }

float surface(Vec3 lo, Vec3 hi) {
    Vec3 d = hi - lo;
    return d.x * d.y + d.y * d.z + d.z * d.x;
}

// 물체들을 둘로 나눠 가며 큰 묶음 안에 작은 묶음을 만듭니다.
// 광선이 묶음에 부딪힐 확률은 겉넓이에 비례하므로, (겉넓이 x 물체 수)의 합이 가장 작은 곳에서 나눕니다.
template <class T>
void split(Scene& s, std::vector<T>& v, int begin, int end, int kind) {
    if (begin >= end) return;
    const int n = end - begin;
    Vec3 lo = low(v[begin]), hi = high(v[begin]);
    for (int i = begin + 1; i < end; i++) {
        lo = least(lo, low(v[i]));
        hi = most(hi, high(v[i]));
    }
    auto order = [&](int ax) {
        std::sort(v.begin() + begin, v.begin() + end,
                  [ax](const T& p, const T& q) { return axis(low(p) + high(p), ax) < axis(low(q) + high(q), ax); });
    };
    float best = 1e30f;
    int bestAxis = 0, bestLeft = n / 2;
    for (int ax = 0; ax < 3 && n > 1; ax++) {
        order(ax);
        std::vector<float> right(n);
        Vec3 a = low(v[end - 1]), b = high(v[end - 1]);
        for (int i = n - 1; i > 0; i--) {
            a = least(a, low(v[begin + i]));
            b = most(b, high(v[begin + i]));
            right[i] = surface(a, b) * (n - i);
        }
        a = low(v[begin]);
        b = high(v[begin]);
        for (int i = 1; i < n; i++) {
            float cost = surface(a, b) * i + right[i];
            if (cost < best) best = cost, bestAxis = ax, bestLeft = i;
            a = least(a, low(v[begin + i]));
            b = most(b, high(v[begin + i]));
        }
    }
    int self = (int)s.groups.size();
    bool leaf = n == 1 || (n <= 4 && best > surface(lo, hi) * (n - 1));
    s.groups.push_back({lo, hi, begin, leaf ? n : 0, kind, 0});
    if (!leaf) {
        order(bestAxis);
        split(s, v, begin, begin + bestLeft, kind);
        split(s, v, begin + bestLeft, end, kind);
    }
    s.groups[self].skip = (int)s.groups.size();
}

void buildGroups(Scene& s) {
    split(s, s.boxes, 0, (int)s.boxes.size(), 0);
    split(s, s.spheres, 0, (int)s.spheres.size(), 2);
    split(s, s.capsules, 0, (int)s.capsules.size(), 1);
}

void buildLightGrid(Scene& s) {
    LightGrid& g = s.grid;
    float x1 = -1e9f, z1 = -1e9f;
    g.x = g.z = 1e9f;
    for (const Light& l : s.lights) {
        if (l.shape == 4) continue;
        g.x = std::min(g.x, l.center.x - 6);
        g.z = std::min(g.z, l.center.z - 6);
        x1 = std::max(x1, l.center.x + 6);
        z1 = std::max(z1, l.center.z + 6);
    }
    g.nx = std::max(1, (int)std::ceil((x1 - g.x) / LightGrid::CELL));
    g.nz = std::max(1, (int)std::ceil((z1 - g.z) / LightGrid::CELL));
    for (int j = 0; j < g.nz; j++)
        for (int i = 0; i < g.nx; i++) {
            float cx = g.x + (i + .5f) * LightGrid::CELL, cz = g.z + (j + .5f) * LightGrid::CELL;
            std::vector<std::pair<float, int>> rank;
            for (int k = 0; k < (int)s.lights.size(); k++) {
                const Light& l = s.lights[k];
                float dx = std::max(std::fabs(l.center.x - cx) - LightGrid::CELL / 2, 0.0f);
                float dz = std::max(std::fabs(l.center.z - cz) - LightGrid::CELL / 2, 0.0f);
                float dy = std::max(l.center.y - 6.0f, 0.0f);
                float power = lightPower(l) / (dx * dx + dy * dy + dz * dz + 1);
                rank.push_back({l.shape == 4 ? -1e9f : -power, k});  // 달은 어디서나 비춥니다.
            }
            std::sort(rank.begin(), rank.end());
            float sum = 0;
            for (auto& it : rank) sum += it.first > -1e8f ? -it.first : 0;
            // 이 칸에서 거의 티가 나지 않는 조명(전체의 0.5% 미만)은 적지 않습니다.
            for (int k = 0; k < LightGrid::PER_CELL; k++)
                g.lights.push_back(k < (int)rank.size() && -rank[k].first >= sum * 0.005f ? rank[k].second : -1);
        }
}

}  // namespace

float lightPower(const Light& l) {
    float area = l.shape == 0   ? l.half.y * l.half.z * 4
                 : l.shape == 1 ? l.half.x * l.half.z * 4
                 : l.shape == 2 ? l.half.x * l.half.y * 4
                                : l.half.x * l.half.x * 3.14f;
    return area * std::max({l.radiance.x, l.radiance.y, l.radiance.z});
}

Scene Builder::finish() {
    buildGroups(s);
    buildLightGrid(s);
    return std::move(s);
}

const char* mapName(int map) {
    const char* names[MAP_COUNT] = {"네온 골목", "지하철역", "달빛 정원"};
    return names[map];
}
Scene buildMap(int map) { return map == 1 ? buildStation() : map == 2 ? buildGarden() : buildAlley(); }
