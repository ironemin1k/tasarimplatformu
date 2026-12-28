// vk_crash.cpp - what an impact does to a whole car: joints, glass, lamps, wheels, driving; and the meshes of the wreck.
#include "vk_crash_move.h"

namespace vg {
using namespace wreck;

// ---------------------------------------------------------------- once per recipe
int CrashModel::pieceNamed(const std::string& n) const { for (size_t i = 0; i < pieces.size(); ++i) if (pieces[i].name == n) return int(i); return -1; }
std::shared_ptr<const CrashModel> CrashModel::build(const VehicleMesh& m, const CrushOptions& o) {
    auto out = std::make_shared<CrashModel>(); out->crush = CrushModel::build(m, o); DamageOptions d; d.curbMassKg = o.massKg; out->pieces = buildDamage(m, d); std::vector<int> owner(m.parts.size(), 0);
    for (size_t k = 0; k < out->pieces.size(); ++k) {
        size_t n = 0; for (int i : out->pieces[k].parts) { owner[size_t(i)] = int(k); n += m.parts[size_t(i)].verts.size(); } out->feel.emplace_back(); if (!k) continue; const size_t step = std::max<size_t>(1, n / 90); size_t c = 0;
        for (int i : out->pieces[k].parts) for (auto& v : m.parts[size_t(i)].verts) if (c++ % step == 0) for (float q : v.pos) out->feel.back().push_back(q);
    }
    for (auto& g : findPanes(m)) {
        CrashModel::Pane p; p.part = m.parts[size_t(g.part)].name; p.piece = owner[size_t(g.part)]; p.area = g.area; std::memcpy(p.center, g.center, 12); p.laminated = p.part == "Body" && std::fabs(g.center[0]) < .12f && g.center[2] > .5f * (out->crush->frame.roofFront + out->crush->frame.roofRear) && g.center[1] < out->crush->frame.roofY - .06f;
        const Part& q = m.parts[size_t(g.part)]; const size_t step = std::max<size_t>(1, g.tris.size() / 60); for (size_t i = 0; i < g.tris.size(); i += step) for (float c : q.verts[q.indices[g.tris[i]]].pos) p.rim.push_back(c); out->panes.push_back(std::move(p));
    }
    return out;
}

CrashCar::CrashCar(std::shared_ptr<const CrashModel> m) : crush(m ? m->crush : nullptr), model(std::move(m)) { reset(); }
void CrashCar::reset() {
    pieces.clear(); panes.clear(); drive = DriveDamage(); crush.reset(); openFront = openRear = false; last = Crushed(); if (!model) return;
    for (auto& p : model->pieces) { pieces.emplace_back(); pieces.back().broken.assign(p.attach.size(), 0); } panes.resize(model->panes.size());
}
std::vector<CrashEvent> CrashCar::hit(const Impact& i) { last = vg::crush(crush, i); return settle(last, i.velocity); }

// ---------------------------------------------------------------- the consequences
std::vector<CrashEvent> CrashCar::settle(const Crushed& c, const float before[3]) {
    std::vector<CrashEvent> ev; if (!model) return ev; const auto& D = model->pieces; const CrushField F(crush); Dice dice{mixed(seed * 7919u + uint32_t(crush.hits) * 104729u)}; const F3 lost = v3(before) - v3(c.velocity);      // what still flies on once the car has stopped
    auto tell = [&](CrashEventKind k, int piece, int joint, int pane, F3 at) -> CrashEvent& { CrashEvent e; e.kind = k; e.piece = piece; e.joint = joint; e.pane = pane; put(e.pos, at); ev.push_back(e); return ev.back(); };
    auto now = [&](const float* x) { return v3(F.at(x, 0).pos); };
    auto leaves = [&](CrashEvent& e, F3 at) { const F3 out = unit(F3{at.x, .25f, .6f * at.z}); const float s = .8f + .06f * len(lost); put(e.velocity, lost * dice(.18f, .5f) + out * dice(.5f, 1.3f) * s + F3{0, dice(.4f, 1.6f) * s, 0}); put(e.spin, F3{dice(-1, 1), dice(-1, 1), dice(-1, 1)} * (1.5f + .30f * len(lost))); };
    const float reach = std::max(0.f, c.peakG) * 9.81f;
    for (size_t k = 1; k < D.size(); ++k) {
        const DamagePiece& q = D[k]; Piece& me = pieces[k]; if (me.state == PieceState::Off) continue; if (q.parent > 0 && pieces[size_t(q.parent)].state == PieceState::Off) { continue; }
        if (q.wheel >= 0) {
            float R[9], t[3]; const float r = model->crush->frame.tyreR[q.wheel]; F.rigid(model->crush->frame.hub[q.wheel], r, R, t); const float far = len(v3(t));
            for (int a = 0; a < 3; ++a) drive.shift[q.wheel][a] = t[a]; drive.toe[q.wheel] = std::clamp(std::atan2(R[2], R[8]), -.6f, .6f); drive.camber[q.wheel] = std::clamp(std::atan2(R[3], R[0]), -.5f, .5f);
            const CrushPoint at = F.at(model->crush->frame.hub[q.wheel], 0); if (!drive.burst[q.wheel] && (far > dice(.17f, .32f) || (at.scrape > .35f && far > .03f))) { drive.burst[q.wheel] = true; tell(CrashEventKind::TyreBurst, int(k), 0, -1, v3(at.pos)); }
            if (far > dice(.30f, .40f)) { me.state = PieceState::Off; me.broken[0] = 1; drive.lost[q.wheel] = true; me.frozen = std::make_shared<std::vector<float>>(crush.pos); auto& e = tell(CrashEventKind::PieceOff, int(k), 0, -1, v3(at.pos)); leaves(e, v3(at.pos)); }
            continue;
        }
        std::vector<F3> p, r; const auto& feel = model->feel[k]; for (size_t i = 0; i + 2 < feel.size(); i += 3) { p.push_back(v3(&feel[i])); r.push_back(now(&feel[i])); } const Rigid own = fit(p, r); float worst = 0; for (size_t i = 0; i < p.size(); ++i) worst = std::max(worst, len(own(p[i]) - r[i])); me.strain = std::max(me.strain, worst);
        int left = 0; for (uint8_t b : me.broken) left += !b; const int had = left; if (!left) continue;
        const bool lid = isLid(q.name), bumper = starts(q.name, "Bumper"), lamp = starts(q.name, "Headlamp") || starts(q.name, "Taillamp") || starts(q.name, "Trunk_Tail");
        for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) {
            const Attachment& a = q.attach[j]; const CrushPoint at = F.at(a.pos, 0); const float limit = a.kind == AK_HINGE ? (lid ? .16f : .26f) : a.kind == AK_LATCH ? (lid ? .11f : .075f) : bumper ? .050f : starts(q.name, "Fender_") ? .15f : lamp ? .035f : starts(q.name, "Mirror") ? .030f : .045f, squeeze = a.kind == AK_HINGE ? (lid ? 1.1f : .95f) : a.kind == AK_LATCH ? (lid ? 1.7f : .40f) : starts(q.name, "Fender_") ? .60f : .26f;
            // a lid folds between its hinges and its lock instead of tearing at them: only what pulls it sideways counts in full
            const F3 miss = own(v3(a.pos)) - v3(at.pos); const float d = lid ? std::fabs(miss.x) + .15f * len(miss) : len(miss);
            const float load = d / limit + at.squeeze / squeeze + .55f * q.mass * reach / std::max(1.f, float(left) * a.breakForce); if (load < dice(.8f, 1.25f)) continue;
            me.broken[j] = 1; --left; tell(CrashEventKind::JointBroken, int(k), int(j), -1, v3(at.pos));
        }
        const bool small = q.mass < 1.2f && !lamp; if (left && left < had && small && dice() < .6f) { left = 0; std::fill(me.broken.begin(), me.broken.end(), uint8_t(1)); }
        F3 mid = own(v3(q.center));
        if (!left) { me.state = PieceState::Off; me.frozen = std::make_shared<std::vector<float>>(crush.pos); me.frozenScrape = std::make_shared<std::vector<float>>(crush.scrape); auto& e = tell(CrashEventKind::PieceOff, int(k), -1, -1, mid); leaves(e, mid); continue; }
        if (left == int(q.attach.size())) continue;
        if (me.state == PieceState::Fixed) { me.state = PieceState::Loose; tell(CrashEventKind::PieceLoose, int(k), -1, -1, mid); }
        // ---- how it hangs on what is left
        Rigid pose; std::vector<F3> held; int hinges = 0, latches = 0; F3 hinge{0, 0, 0}, axis{0, 1, 0}; for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) { const F3 w = now(q.attach[j].pos); held.push_back(w); if (q.attach[j].kind == AK_HINGE) { ++hinges; hinge = hinge + w; axis = v3(q.attach[j].axis); } if (q.attach[j].kind == AK_LATCH) ++latches; }
        std::vector<F3> bent = r; const float jam = 1 - smooth(.05f, .16f, worst);
        if (hinges && !latches) {      // it swings on its hinges: a door stands ajar, a lid springs up
            hinge = hinge * (1.f / float(hinges)); F3 h{0, 0, 0}, l{0, 0, 0}; for (auto& a : q.attach) (a.kind == AK_HINGE ? h : l) = v3(a.pos); const F3 ax = own.turn(axis); const float turn = starts(q.name, "Door_") ? dice(.05f, .34f) * (.25f + .75f * jam) : q.name == "Hood" ? dice(.05f, .16f) : dice(.10f, .42f);
            // the sign that takes the free end away from the car
            const F3 free = own(l), out = starts(q.name, "Door_") ? F3{free.x > 0 ? 1.f : -1.f, 0, 0} : F3{0, 1, 0}; const float s = dot(cross(ax, free - hinge), out) > 0 ? 1.f : -1.f; pose = about(hinge, ax, s * turn); if (hinges == 1 && q.attach.size() > 2) pose = after(about(hinge, cross(F3{0, 1, 0}, own(v3(q.center)) - hinge), .05f), pose);
        } else if (hinges || latches) {
            const F3 c0 = own(v3(q.center)); F3 piv{0, 0, 0}; for (auto& w : held) piv = piv + w; piv = piv * (1.f / float(held.size())); pose = about(piv, cross(F3{0, 1, 0}, c0 - piv), .035f, unit(F3{c0.x, 0, starts(q.name, "Door_") ? 0 : .5f * c0.z}) * .018f);
        } else if (starts(q.name, "Roof_") || starts(q.name, "Bed_Rail") || starts(q.name, "Wiper") || starts(q.name, "Trunk_S")) {
            put(me.pose + 9, F3{0, .006f, 0}); continue;      // what lies on top of the sheet stays there
        } else {      // bolted things sag until they touch the road or hang straight down
            F3 piv{0, 0, 0}; for (auto& w : held) piv = piv + w; piv = piv * (1.f / float(held.size())); F3 line{0, 0, 0}; float span = 0; for (auto& a : held) for (auto& b : held) if (len(a - b) > span) { span = len(a - b); line = a - b; }
            const F3 c0 = own(v3(q.center)); F3 ax = span > .25f ? line : cross(F3{0, 1, 0}, c0 - piv); if (len(ax) < .01f) ax = {0, 0, 1}; const float lever = std::max(.05f, len(c0 - piv)), most = lamp ? .7f : bumper ? 1.1f : .8f; float best = 0, low = c0.y; const F3 off = unit(F3{c0.x * .4f, 0, c0.z}) * (lamp ? .03f : .035f);
            for (int s = -1; s <= 1; s += 2) for (float a = .03f; a < most; a += .03f) { const Rigid t = about(piv, ax, float(s) * a, off); float bottom = 9; for (auto& w : bent) bottom = std::min(bottom, t(w).y); if (bottom < .025f) break; const float y = t(c0).y; if (y < low - .002f) { low = y; best = float(s) * a; } }
            best *= std::clamp(float(int(q.attach.size()) - left) / float(q.attach.size()) + dice(-.25f, .25f), .25f, 1.f) * std::min(1.f, .30f + lever); pose = about(piv, ax, best, off);
        }
        std::memcpy(me.pose, pose.R, 36); put(me.pose + 9, pose.t);
    }
    // ---- glass does not bend
    for (size_t i = 0; i < panes.size(); ++i) {
        const auto& g = model->panes[i]; Pane& me = panes[i]; if (me.state == PaneState::Gone) continue; const bool away = g.piece > 0 && pieces[size_t(rootOf(D, g.piece))].state == PieceState::Off; std::vector<F3> p, r; F3 at = v3(g.center); float most = 0, bend = 0; for (size_t k = 0; k + 2 < g.rim.size(); k += 3) { const CrushPoint q = F.at(&g.rim[k], 0); p.push_back(v3(&g.rim[k])); r.push_back(v3(q.pos)); if (q.squeeze + 2 * q.scrape > most) { most = q.squeeze + 2 * q.scrape; at = p.back(); } }
        const Rigid own = fit(p, r); for (size_t k = 0; k < p.size(); ++k) { const float e = len(own(p[k]) - r[k]); if (e > bend) { bend = e; if (most < .05f) at = p[k]; } }
        PaneState to = me.state; if (g.laminated) { if (bend > .010f || most > .10f) to = PaneState::Cracked; if (bend > .30f) to = PaneState::Gone; } else if (away || bend > .013f || most > .16f) to = PaneState::Gone;
        if (to == me.state) continue; if (me.state == PaneState::Whole) put(me.at, at * .75f + v3(g.center) * .25f); me.state = to; auto& e = tell(to == PaneState::Gone ? CrashEventKind::GlassBroken : CrashEventKind::GlassCracked, g.piece, -1, int(i), now(me.at)); if (to == PaneState::Gone) leaves(e, now(me.at));
    }
    // ---- lamps, engine, cooling, steering
    for (size_t k = 1; k < D.size(); ++k) { const bool front = starts(D[k].name, "Headlamp"), rear = starts(D[k].name, "Taillamp"); if (!front && !rear) continue; const CrushPoint at = F.at(D[k].center, 0); if (pieces[k].state == PieceState::Fixed && pieces[k].strain < .030f && at.squeeze < .12f) continue; for (int s = 0; s < 2; ++s) { const bool left = D[k].center[0] > .1f, right = D[k].center[0] < -.1f; if (s ? left : right) continue; bool& on = drive.lamp[(rear ? 2 : 0) + s]; if (on) { on = false; tell(CrashEventKind::LampOut, int(k), -1, -1, v3(at.pos)); } } }
    const CarFrame& f = model->crush->frame; const float e[3] = {0, .5f * (f.engineLo[1] + f.engineHi[1]), .5f * (f.engineLo[2] + f.engineHi[2])}, rad[3] = {0, f.beamF - .05f, f.front - .32f}; const CrushPoint en = F.at(e, 0), ra = F.at(rad, 0); const float moved = len(v3(en.pos) - v3(e)), power = moved > .30f ? 0 : 1 - .75f * smooth(.04f, .30f, moved), cool = 1 - smooth(.05f, .16f, len(v3(ra.pos) - v3(rad)));
    if (power < drive.power) { if (power == 0 && drive.power > 0) tell(CrashEventKind::EngineDead, 0, -1, -1, v3(en.pos)); drive.power = power; } if (cool < drive.cooling) { if (cool < .3f && drive.cooling >= .3f) tell(CrashEventKind::RadiatorHoled, 0, -1, -1, v3(ra.pos)); drive.cooling = cool; }
    drive.pull = .5f * (drive.toe[0] + drive.toe[1]) - .5f * (drive.toe[2] + drive.toe[3]) + .12f * (drive.shift[0][2] - drive.shift[1][2]); drive.drag = 0; for (int k = 0; k < 4; ++k) drive.drag += .25f * (drive.lost[k] ? .5f : (drive.burst[k] ? .06f : 0.f) + .4f * std::fabs(std::sin(drive.toe[k])));
    for (size_t k = 1; k < D.size(); ++k) if (pieces[k].state != PieceState::Fixed) { const std::string& n = D[k].name; if (n == "Bumper_F" || n == "Grille" || starts(n, "Headlamp") || (n == "Hood" && !f.rearEngine) || starts(n, "Fender_")) openFront = true; if (n == "Bumper_R" || starts(n, "Taillamp") || n == "Tail_Vent" || n == "Tail_Panel" || n == "Tail_Mesh" || n == "Trunk_Lid" || n == "Tailgate") openRear = true; }
    return ev;
}
void CrashCar::detach(int k) {
    if (k <= 0 || size_t(k) >= pieces.size() || pieces[size_t(k)].state == PieceState::Off) return; Piece& me = pieces[size_t(k)]; me.state = PieceState::Off; std::fill(me.broken.begin(), me.broken.end(), uint8_t(1)); me.frozen = std::make_shared<std::vector<float>>(crush.pos); me.frozenScrape = std::make_shared<std::vector<float>>(crush.scrape);
    const auto& q = model->pieces[size_t(k)]; if (q.wheel >= 0) drive.lost[q.wheel] = true; (q.center[2] > 0 ? openFront : openRear) = true; for (size_t i = 0; i < panes.size(); ++i) if (model->panes[i].piece == k) panes[i].state = PaneState::Gone;
}
// ---------------------------------------------------------------- car against car
namespace {
// the other car as one thing made of blocks, in the space of `me`; only the blocks near enough to be reached
void asObstacle(const CrashCar& me, const float bodyMe[12], const CrashCar& it, const float bodyIt[12], F3 velocity, Impact& out) {
    const CrashModel& M = *it.model; const CrushField field(it.crush); const CarFrame& f = me.model->crush->frame; const float lo[3] = {-f.wide, 0, f.rear}, hi[3] = {f.wide, f.roofY + .05f, f.front};
    float R[9], t[3]; for (int r = 0; r < 3; ++r) { t[r] = 0; for (int k = 0; k < 3; ++k) { t[r] += bodyMe[3 * k + r] * (bodyIt[9 + k] - bodyMe[9 + k]); R[3 * r + k] = 0; for (int e = 0; e < 3; ++e) R[3 * r + k] += bodyMe[3 * e + r] * bodyIt[3 * e + k]; } }
    for (size_t k = 0; k < M.pieces.size(); ++k) if (it.pieces[k].state == PieceState::Fixed && (k == 0 || M.pieces[k].mass > 1.5f)) for (auto& h : M.pieces[k].hulls) {
        std::vector<float> p(h.points.size()); float a[3] = {1e9f, 1e9f, 1e9f}, b[3] = {-1e9f, -1e9f, -1e9f}; for (size_t i = 0; i + 2 < p.size(); i += 3) { const CrushPoint q = field.at(&h.points[i], 0); for (size_t r = 0; r < 3; ++r) { p[i + r] = R[3 * r] * q.pos[0] + R[3 * r + 1] * q.pos[1] + R[3 * r + 2] * q.pos[2] + t[r]; a[r] = std::min(a[r], p[i + r]); b[r] = std::max(b[r], p[i + r]); } }
        float gap = 0; for (int r = 0; r < 3; ++r) gap = std::max({gap, a[r] - hi[r], lo[r] - b[r]}); if (gap > .9f) continue; Hull small; if (!convexHull(p, 20, .01f, small)) continue;
        Obstacle o; setHull(o, small.points, small.indices); o.mass = M.crush->mass; o.body = 0; o.velocity[0] = velocity.x; o.velocity[1] = velocity.y; o.velocity[2] = velocity.z; out.obstacles.push_back(o);
    }
}
}  // namespace
void carsMeet(const CrashCar& a, const float A[12], const float va[3], const float wa[3], const CrashCar& b, const float B[12], const float vb[3], const float wb[3], Impact& forA, Impact& forB) {
    forA = Impact(); forB = Impact(); if (!a.model || !b.model) return; const float ma = a.model->crush->mass, mb = b.model->crush->mass, half = std::sqrt(.5f); const F3 m = (v3(va) * ma + v3(vb) * mb) * (1 / (ma + mb)), ua = (v3(va) - m) * half, ub = (v3(vb) - m) * half;
    auto into = [](const float* R, F3 v) { return F3{R[0] * v.x + R[3] * v.y + R[6] * v.z, R[1] * v.x + R[4] * v.y + R[7] * v.z, R[2] * v.x + R[5] * v.y + R[8] * v.z}; }; auto put = [](float* o, F3 v) { o[0] = v.x; o[1] = v.y; o[2] = v.z; };
    put(forA.velocity, into(A, ua)); put(forB.velocity, into(B, ub)); put(forA.spin, into(A, v3(wa) * half)); put(forB.spin, into(B, v3(wb) * half)); forA.ground = A[4] > .8f; forB.ground = B[4] > .8f;
    asObstacle(a, A, b, B, into(A, ub), forA); asObstacle(b, B, a, A, into(B, ua), forB);
}
}  // namespace vg
