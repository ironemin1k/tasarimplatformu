// vk_sway.cpp - pieces that hang loose swing: each about its own pivot, driven by gravity, by the car speeding up, slowing down and turning, and
// stopped where it would hit the car.
#include "vk_crash_move.h"

namespace vg {
using namespace wreck;
void Sway::start(const CrashMesh& m, float kick) {
    all.clear(); pose.clear(); for (auto& h : m.hanging) { One o{}; o.s = h.swing; Dice dice{mixed(h.seed + 9u)}; for (int a = 0; a < 2; ++a) { const float room = std::min(1.f, o.s.high[a] - o.s.low[a]); const float much = dice(.5f, 1.f), way = dice() < .5f ? -1.f : 1.f; o.v[a] = kick * o.s.rate * .45f * room * much * way; } all.push_back(o); } pose.resize(all.size()); write();
}
bool Sway::step(float seconds, const float push[3], const float spin[3]) {
    bool busy = false; const int n = std::clamp(int(seconds * 240) + 1, 1, 24); const float dt = seconds / float(n); const F3 g = v3(push), w = v3(spin);
    for (auto& o : all) {
        // what the car does to it: its mass stays behind when the car moves off, and is thrown outwards in a bend
        const F3 at = v3(o.s.pivot), pull = (g + cross(w, cross(w, at))) * -1.f; const float soft = o.s.rate * o.s.rate; const F3 up{0, 1, 0};
        for (int a = 0; a < 2; ++a) {
            if (o.s.high[a] - o.s.low[a] < 1e-5f) continue; const F3 way = cross(v3(o.s.axis[a]), up * -1.f); const float drive = soft / 9.81f * dot(pull, len(way) > .3f ? unit(way) : cross(v3(o.s.axis[a]), F3{1, 0, 0})) * std::min(1.f, 2 * std::max(o.s.high[a], -o.s.low[a]));
            for (int i = 0; i < n; ++i) { o.v[a] += dt * (drive - soft * o.a[a] - 2 * o.s.damp * o.v[a]); o.a[a] += dt * o.v[a]; if (o.a[a] < o.s.low[a]) { o.a[a] = o.s.low[a]; o.v[a] = std::max(0.f, -.35f * o.v[a]); } if (o.a[a] > o.s.high[a]) { o.a[a] = o.s.high[a]; o.v[a] = std::min(0.f, -.35f * o.v[a]); } }
            busy = busy || std::fabs(o.v[a]) > .012f || std::fabs(o.a[a]) > .004f + std::fabs(drive) / soft;
        }
    }
    write(); return busy;
}
void Sway::write() { for (size_t i = 0; i < all.size(); ++i) { const One& o = all[i]; const F3 c = v3(o.s.pivot); const Rigid r = after(about(c, v3(o.s.axis[1]), o.a[1]), about(c, v3(o.s.axis[0]), o.a[0])); std::memcpy(pose[i].data(), r.R, 36); put(pose[i].data() + 9, r.t); } }
}  // namespace vg
