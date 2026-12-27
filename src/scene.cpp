#include "scene.h"

#include <algorithm>

#include "scene_builder.h"

namespace {

float axis(const Vec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
Vec3 least(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 most(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

struct Bounds {
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    void add(const Bounds& b) {
        lo = least(lo, b.lo);
        hi = most(hi, b.hi);
    }
    void add(Vec3 p) { add({p, p}); }
    float area() const {
        Vec3 d = hi - lo;
        return d.x < 0 ? 0 : d.x * d.y + d.y * d.z + d.z * d.x;
    }
};
struct Entry {
    Bounds box;
    Vec3 mid;
    Item item;
};

// 물체들을 둘로 나눠 가며 나무를 만듭니다. 광선이 묶음에 부딪힐 확률은 겉넓이에 비례하므로,
// 가운데 위치를 24칸으로 나눈 경계 중에서 (겉넓이 x 물체 수)의 합이 가장 작은 곳을 고릅니다.
struct TreeBuilder {
    std::vector<Entry>& e;
    std::vector<Node>& nodes;
    int firstItem = 0;  // 이 나무의 물체가 시작하는 줄

    int leaf(int begin, int end) { return -((firstItem + begin) * 8 + end - begin); }
    int build(int begin, int end, int depth, Bounds& total) {
        constexpr int BINS = 24;
        Bounds mids;
        total = Bounds();
        for (int i = begin; i < end; i++) total.add(e[i].box), mids.add(e[i].mid);
        const int n = end - begin;
        if (n == 1) return leaf(begin, end);
        float best = 1e30f, bestAt = 0;
        int bestAxis = -1;
        for (int ax = 0; ax < 3; ax++) {
            float from = axis(mids.lo, ax), size = axis(mids.hi, ax) - from;
            if (size < 1e-5f) continue;
            Bounds bin[BINS];
            int count[BINS] = {};
            for (int i = begin; i < end; i++) {
                int k = std::min(BINS - 1, (int)((axis(e[i].mid, ax) - from) / size * BINS));
                bin[k].add(e[i].box);
                count[k]++;
            }
            float right[BINS] = {};
            Bounds b;
            for (int k = BINS - 1, c = 0; k > 0; k--) {
                b.add(bin[k]);
                right[k] = b.area() * (c += count[k]);
            }
            b = Bounds();
            for (int k = 0, c = 0; k < BINS - 1; k++) {
                b.add(bin[k]);
                c += count[k];
                float cost = b.area() * c + right[k + 1];
                if (c > 0 && c < n && cost < best) best = cost, bestAxis = ax, bestAt = from + size * (k + 1) / BINS;
            }
        }
        if (n <= 4 && best > total.area() * (n - 1.0f)) return leaf(begin, end);
        int mid = begin + n / 2;
        if (bestAxis >= 0 && depth < 20)
            mid = (int)(std::partition(e.begin() + begin, e.begin() + end,
                                       [&](const Entry& x) { return axis(x.mid, bestAxis) < bestAt; }) - e.begin());
        if (mid == begin || mid == end) mid = begin + n / 2;
        int self = (int)nodes.size();
        nodes.push_back({});
        Bounds b[2];
        int child[2] = {build(begin, mid, depth + 1, b[0]), build(mid, end, depth + 1, b[1])};
        for (int k = 0; k < 2; k++) nodes[self].lo[k] = b[k].lo, nodes[self].hi[k] = b[k].hi, nodes[self].child[k] = child[k];
        return self;
    }
};

void buildTree(Scene& s) {
    std::vector<Entry> e;
    auto add = [&](int shape, size_t index, Bounds b) {
        const Vec3 pad{5e-4f, 5e-4f, 5e-4f};  // 두께가 0인 면도 놓치지 않게
        b.lo = b.lo - pad;
        b.hi = b.hi + pad;
        e.push_back({b, (b.lo + b.hi) * 0.5f, {shape, (int)index}});
    };
    for (size_t i = 0; i < s.boxes.size(); i++) add(SHAPE_BOX, i, {s.boxes[i].center - s.boxes[i].half, s.boxes[i].center + s.boxes[i].half});
    for (size_t i = 0; i < s.capsules.size(); i++) {
        const Capsule& c = s.capsules[i];
        Vec3 r{c.radius, c.radius, c.radius};
        add(SHAPE_CAPSULE, i, {least(c.a, c.b) - r, most(c.a, c.b) + r});
    }
    for (size_t i = 0; i < s.spheres.size(); i++) {
        Vec3 r{s.spheres[i].radius, s.spheres[i].radius, s.spheres[i].radius};
        add(SHAPE_SPHERE, i, {s.spheres[i].center - r, s.spheres[i].center + r});
    }
    for (size_t i = 0; i < s.faces.size(); i++) {
        const Face& f = s.faces[i];
        Bounds b;
        b.add(f.a);
        b.add(f.a + f.u);
        b.add(f.a + f.v);
        if (f.quad) b.add(f.a + f.u + f.v);
        add(f.quad ? SHAPE_QUAD : SHAPE_TRIANGLE, i, b);
    }
    Bounds all;
    TreeBuilder{e, s.nodes}.build(0, (int)e.size(), 0, all);
    for (const Entry& x : e) s.items.push_back(x.item);

    // 가벼운 나무: 작은 물체와 가는 선을 빼고, 잎은 셋 중 하나만 크게 넣습니다.
    std::vector<Entry> big;
    int leaves = 0;
    for (const Entry& x : e) {
        Vec3 d = x.box.hi - x.box.lo;
        const float size = x.box.area();
        if (x.item.shape == SHAPE_BOX) {
            const Box& b = s.boxes[x.item.index];
            if (b.light < 0 && (size < 0.12f || std::min(d.x, d.y) + std::min(std::max(d.x, d.y), d.z) < 0.09f)) continue;
        } else if (x.item.shape == SHAPE_CAPSULE) {
            if (s.capsules[x.item.index].radius < 0.045f || size < 0.12f) continue;
        } else if (x.item.shape == SHAPE_SPHERE) {
            if (s.spheres[x.item.index].light < 0 && size < 0.12f) continue;
        } else if (s.faces[x.item.index].small) {
            continue;
        } else if (s.faces[x.item.index].material == MAT_FOLIAGE) {
            Face f = s.faces[x.item.index];
            if (f.param > 1.5f || leaves++ % 3) continue;   // 풀은 통째로 뺍니다.
            f.a = f.a - (f.u + f.v) * 0.35f;
            f.u = f.u * 1.7f;
            f.v = f.v * 1.7f;
            Bounds b;
            for (Vec3 p : {f.a, f.a + f.u, f.a + f.v, f.a + f.u + f.v}) b.add(p);
            big.push_back({b, (b.lo + b.hi) * 0.5f, {SHAPE_QUAD, (int)s.faces.size()}});
            s.faces.push_back(f);
            continue;
        }
        big.push_back(x);
    }
    s.coarseRoot = (int)s.nodes.size();
    const int first = (int)s.items.size();
    TreeBuilder{big, s.nodes, first}.build(0, (int)big.size(), 0, all);
    for (const Entry& x : big) s.items.push_back(x.item);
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
    for (const Box& b : s.boxes)
        if (b.solid) s.solids.push_back(b);
    buildTree(s);
    buildLightGrid(s);
    return std::move(s);
}

const char* mapName(int map) {
    const char* names[MAP_COUNT] = {"네온 골목", "지하철역", "달빛 정원"};
    return names[map];
}
Scene buildMap(int map) { return map == 1 ? buildStation() : map == 2 ? buildGarden() : buildAlley(); }
