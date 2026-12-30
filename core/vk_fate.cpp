// vk_fate.cpp - what becomes of each piece in an impact. Every kind of piece fails in its own ways: a lamp cracks, is shoved into its pocket or
// falls out and hangs on its wires; a bumper cover lets go at one corner, comes down on the road or breaks; a lid springs open or flies up.
// How hard a piece was hit says how far it goes, where it was hit says which end lets go, and among what is left the piece's own luck decides.
#include "vk_crash_move.h"

namespace vg {
using namespace wreck;

uint32_t impactLuck(const Impact& i) {
    uint32_t h = 2166136261u; auto take = [&](float x) { uint32_t b; std::memcpy(&b, &x, 4); h = mixed(h ^ b) + 0x9e3779b9u; };
    for (float x : i.velocity) take(x); for (float x : i.spin) take(x);
    for (auto& o : i.obstacles) { take(float(o.kind)); for (float x : o.pos) take(x); for (float x : o.axis[2]) take(x); for (float x : o.half) take(x); for (float x : o.velocity) take(x); take(o.mass); }
    return h | 1u;
}

namespace {
enum Kind { WHEEL, DOOR, LID, BUMPER, WING, LAMP, MIRROR, PLATE, GRILLE, STRIP, ONTOP, SMALL };
Kind kindOf(const DamagePiece& q) {
    const std::string& n = q.name; if (q.wheel >= 0) return WHEEL; if (starts(n, "Door_")) return DOOR; if (isLid(n)) return LID; if (n == "Bumper_F" || n == "Bumper_R") return BUMPER;
    if (n == "Fender_L" || n == "Fender_R") return WING; if (isLamp(n)) return LAMP; if (starts(n, "Mirror")) return MIRROR; if (starts(n, "Plate")) return PLATE; if (n == "Grille") return GRILLE;
    if (starts(n, "Roof_") || starts(n, "Bed_Rail") || starts(n, "Wiper") || starts(n, "Trunk_S")) return ONTOP; if (starts(n, "Badge")) return SMALL; return STRIP;
}
F3 axisF(int a, float s = 1) { F3 r{0, 0, 0}; (&r.x)[a] = s; return r; }
// rotation matrix -> axis and angle
void turnOf(const Rigid& r, F3* axis, float* angle) {
    const float c = std::clamp(.5f * (r.R[0] + r.R[4] + r.R[8] - 1), -1.f, 1.f); *angle = std::acos(c); F3 a{r.R[7] - r.R[5], r.R[2] - r.R[6], r.R[3] - r.R[1]};
    if (len(a) < 1e-4f) { a = {0, 1, 0}; if (c < 0) { const float x = std::sqrt(std::max(0.f, .5f * (r.R[0] + 1))), y = std::sqrt(std::max(0.f, .5f * (r.R[4] + 1))), z = std::sqrt(std::max(0.f, .5f * (r.R[8] + 1))); a = {x, r.R[1] + r.R[3] < 0 ? -y : y, r.R[2] + r.R[6] < 0 ? -z : z}; } } *axis = unit(a);
}
PieceBend bendOf(F3 pivot, F3 axis, float angle, F3 shift = {0, 0, 0}, F3 dir = {0, 0, 0}, float from = 0, float to = 0) { PieceBend b{}; put(b.pivot, pivot); put(b.axis, unit(axis)); b.angle = angle; put(b.shift, shift); put(b.dir, dir); b.from = from; b.to = to; return b; }

struct Look {      // how a piece came through: its points before and now
    std::vector<F3> rest, now; Rigid own; float mean = 0, most = 0, strain = 0, scrape = 0, shift = 0; F3 worst{0, 0, 0}, lo{9, 9, 9}, hi{-9, -9, -9};
    std::vector<float> squeeze;
};

struct Fates {
    CrashCar& car; const std::vector<DamagePiece>& D; const Crushed& c; const CrushField F; const CarFrame& f; F3 lost; float dv, G; std::vector<CrashEvent> ev; std::vector<Look> looks; uint32_t luck;
    Fates(CrashCar& w, const Crushed& r, const float before[3]) : car(w), D(w.model->pieces), c(r), F(w.crush), f(w.model->crush->frame), lost(v3(before) - v3(r.velocity)), dv(len(lost)), G(std::max(0.f, r.peakG)), looks(D.size()), luck(mixed(w.seed * 7919u + uint32_t(w.crush.hits) * 104729u) ^ w.stir) {}

    CrashEvent& tell(CrashEventKind k, int piece, int joint, int pane, F3 at) { CrashEvent e; e.kind = k; e.piece = piece; e.joint = joint; e.pane = pane; put(e.pos, at); ev.push_back(e); return ev.back(); }
    F3 now(F3 x) const { const float p[3] = {x.x, x.y, x.z}; return v3(F.at(p, 0).pos); }
    void leaves(CrashEvent& e, F3 at, Dice& dice) const { const F3 out = unit(F3{at.x, .25f, .6f * at.z}); const float s = .8f + .06f * dv; const float with = dice(.18f, .5f), away = dice(.5f, 1.3f) * s, up = dice(.4f, 1.6f) * s; put(e.velocity, lost * with + out * away + F3{0, up, 0});      // one throw at a time: the order must not depend on the compiler
         put(e.spin, F3{dice(-1, 1), dice(-1, 1), dice(-1, 1)} * (1.5f + .30f * dv)); }
    void breakJoint(size_t k, size_t j) { auto& me = car.pieces[k]; if (me.broken[j]) return; me.broken[j] = 1; tell(CrashEventKind::JointBroken, int(k), int(j), -1, now(v3(D[k].attach[j].pos))); }
    void loose(size_t k, Harm h) { auto& me = car.pieces[k]; me.harm = h; if (me.state == PieceState::Fixed) { me.state = PieceState::Loose; tell(CrashEventKind::PieceLoose, int(k), -1, -1, looks[k].own(v3(D[k].center))); } }
    void off(size_t k, Dice& dice) {
        auto& me = car.pieces[k]; for (size_t j = 0; j < me.broken.size(); ++j) breakJoint(k, j); me.state = PieceState::Off; me.harm = Harm::Gone; me.bends.clear(); me.swing.on = false; me.frozen = std::make_shared<std::vector<float>>(car.crush.pos); me.frozenScrape = std::make_shared<std::vector<float>>(car.crush.scrape);
        const F3 mid = looks[k].own(v3(D[k].center)); auto& e = tell(CrashEventKind::PieceOff, int(k), -1, -1, mid); leaves(e, mid, dice);
    }
    int held(size_t k) const { int n = 0; for (uint8_t b : car.pieces[k].broken) n += !b; return n; }
    static int pick(Dice& d, std::initializer_list<float> odds) { float s = 0; for (float o : odds) s += std::max(0.f, o); float r = d() * s; int i = 0, last = 0; for (float o : odds) { if (o > 0) { last = i; if (r < o) return i; r -= o; } ++i; } return last; }

    void look(size_t k) {
        Look& L = looks[k]; const auto& feel = car.model->feel[k]; float sum = 0; for (size_t i = 0; i + 2 < feel.size(); i += 3) { const CrushPoint q = F.at(&feel[i], 0); const F3 x = v3(&feel[i]), y = v3(q.pos); L.rest.push_back(x); L.now.push_back(y); L.squeeze.push_back(q.squeeze); sum += q.squeeze; if (q.squeeze + .5f * q.scrape > L.most) { L.most = q.squeeze + .5f * q.scrape; L.worst = x; } L.scrape = std::max(L.scrape, q.scrape); for (int a = 0; a < 3; ++a) { (&L.lo.x)[a] = std::min((&L.lo.x)[a], (&x.x)[a]); (&L.hi.x)[a] = std::max((&L.hi.x)[a], (&x.x)[a]); } }
        const float n = float(std::max<size_t>(1, L.rest.size())); L.mean = sum / n; L.own = fit(L.rest, L.now); for (size_t i = 0; i < L.rest.size(); ++i) { L.strain = std::max(L.strain, len(L.own(L.rest[i]) - L.now[i])); L.shift += len(L.now[i] - L.rest[i]) / n; }
    }

    // ---------------------------------------------------------------- who lets go
    void decide(size_t k) {
        auto& me = car.pieces[k]; const DamagePiece& q = D[k]; Look& L = looks[k]; me.strain = std::max(me.strain, L.strain); const Kind kind = kindOf(q);
        if (!me.seed) me.seed = mixed(luck ^ (uint32_t(k) * 2654435761u)) | 1u; Dice dice{mixed(me.seed + uint32_t(car.crush.hits) * 7717u)}; const float was = me.hurt;
        switch (kind) {
        case LAMP: { const float h = (L.mean / .25f + .5f * L.most / .9f + .5f * L.strain / .06f + .3f * std::min(1.5f, L.scrape) + .004f * G); if (h < 1.05f * was + .02f) return; me.hurt = h; lamp(k, h * dice(.72f, 1.32f), dice); return; }
        case BUMPER: bumper(k, dice); return;
        case MIRROR: { const float h = L.mean / .10f + 1.2f * L.scrape + L.strain / .03f + G / 48 * dice(.2f, 1.9f) * smooth(7, 15, dv); if (h < 1.1f * was + .05f) return; me.hurt = h; mirror(k, h * dice(.75f, 1.3f), dice); return; }
        case PLATE: { const float h = L.mean / .40f + L.scrape * .5f + L.strain / .05f; if (h < 1.1f * was + .05f) return; me.hurt = h; const float u = h * dice(.4f, 1.5f); if (u < 1.0f) return; if (u > 2.6f || dice() < .42f) off(k, dice); else { for (size_t j = 0; j + 1 < me.broken.size(); ++j) breakJoint(k, j); loose(k, Harm::Dangling); } return; }
        case GRILLE: {
            const float h = L.mean / .30f + .4f * L.scrape + L.strain / .20f; if (h < 1.05f * was + .02f) return; me.hurt = h; const float u = h * dice(.6f, 1.4f); me.chips = std::max(me.chips, std::clamp(.22f * (u - .8f), 0.f, .55f)); put(me.star, L.worst); if (u < 1.3f) { if (me.chips > .02f) me.harm = Harm::Cracked; return; }
            const int w = pick(dice, {u < 3 ? 1.f : .4f, u < 2.2f ? .5f : .3f, .7f, u > 2 ? .35f * (u - 1.6f) : 0.f}); if (w == 0) { me.harm = me.chips > .3f ? Harm::Smashed : Harm::Cracked; return; }
            if (w == 3) { off(k, dice); return; } for (size_t j = 0; 2 * j < me.broken.size(); ++j) breakJoint(k, j); loose(k, w == 1 ? Harm::PushedIn : Harm::Dangling); return;
        }
        default: break;
        }
        if (kind == SMALL && q.parent > 0 && D[size_t(q.parent)].name == "Grille" && car.pieces[size_t(q.parent)].chips > .10f) { off(k, dice); return; }
        // ---- held by hinges, locks or bolts: each joint for itself
        int left = held(k); const int had = left; if (!left) return; const bool lid = kind == LID; const float reach = G * 9.81f;
        for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) {
            const Attachment& a = q.attach[j]; const CrushPoint at = F.at(a.pos, 0); const float limit = a.kind == AK_HINGE ? (lid ? .16f : .26f) : a.kind == AK_LATCH ? (lid ? .13f : .085f) : kind == WING ? .17f : .060f, squeeze = a.kind == AK_HINGE ? (lid ? 1.1f : .95f) : a.kind == AK_LATCH ? (lid ? 1.6f : .42f) : kind == WING ? .75f : kind == SMALL ? 1.0f : .55f;
            // a lid folds between its hinges and its lock instead of tearing at them: only what pulls it sideways counts in full
            const F3 miss = L.own(v3(a.pos)) - v3(at.pos); const float d = lid ? std::fabs(miss.x) + .15f * len(miss) : len(miss), load = d / limit + at.squeeze / squeeze + .55f * q.mass * reach / std::max(1.f, float(left) * a.breakForce); me.hurt = std::max(me.hurt, load); if (load < dice(.75f, 1.35f)) continue; breakJoint(k, j); --left;
        }
        if (left == had) return; const bool small = q.mass < 1.2f; if (left && small && dice() < (kind == STRIP ? .38f : .60f)) left = 0;
        if (!left) { off(k, dice); return; }
        if (kind == DOOR || kind == LID) { int hinges = 0, latches = 0; for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) { hinges += q.attach[j].kind == AK_HINGE; latches += q.attach[j].kind == AK_LATCH; }
            const float jam = smooth(.05f, .18f, L.strain); if (kind == DOOR && !latches && hinges == 2 && dice() < .10f + .16f * jam) for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j] && q.attach[j].kind == AK_HINGE) { breakJoint(k, j); --hinges; break; }
            if (latches) loose(k, Harm::HingeTorn); else if (hinges == 1 && dice() < .75f) loose(k, Harm::HingeTorn); else loose(k, dice() < (kind == LID ? .10f + .45f * smooth(7, 16, dv) : .10f + .26f * (1 - jam)) ? Harm::FlungOpen : Harm::Ajar); }
        else loose(k, kind == WING ? Harm::Peeled : Harm::Dangling);
    }

    // u about 1: the first real break
    void lamp(size_t k, float u, Dice& dice) {
        auto& me = car.pieces[k]; Look& L = looks[k]; if (u < .50f) return; const F3 c0 = v3(D[k].center); if (me.chips == 0) put(me.star, c0 + (L.worst - c0) * dice(.2f, .9f));
        const bool fresh = me.chips == 0; auto crack = [&](float share) { me.chips = std::max(me.chips, std::max(.004f, share)); if (fresh) tell(CrashEventKind::LensCracked, int(k), -1, -1, now(v3(me.star))); }; auto half = [&] { for (size_t j = 0; 2 * j < me.broken.size(); ++j) breakJoint(k, j); };
        const bool out = me.harm == Harm::OnWires; int w = u < 1.05f ? 0 : u < 2.5f ? pick(dice, {.12f, .24f, .22f, .20f, .22f, 0}) : u < 4.4f ? pick(dice, {0, .24f, .14f, .10f, .34f, .18f}) : pick(dice, {0, .20f, .05f, 0, .25f, .50f}); if (out) w = dice() < .7f ? 5 : 4;
        switch (w) {
        case 0: crack(u < .75f || dice() < .4f ? .004f : dice(.02f, .20f)); if (me.harm == Harm::None) me.harm = Harm::Cracked; break;
        case 1: crack(dice(.55f, .95f)); me.harm = Harm::Smashed; break;
        case 2: half(); if (dice() < .7f) crack(dice(0, .35f)); loose(k, Harm::PushedIn); break;
        case 3: half(); if (dice() < .6f) crack(dice(0, .25f)); loose(k, Harm::Crooked); break;
        case 4: for (size_t j = 0; j < me.broken.size(); ++j) breakJoint(k, j); if (dice() < .75f) crack(dice(0, .30f + .12f * std::min(3.f, u))); loose(k, Harm::OnWires); me.wires.state = 1; break;
        default: crack(dice(.15f, .85f)); off(k, dice); me.wires.state = dice() < .85f ? 2 : 0; break;
        }
    }
    void mirror(size_t k, float u, Dice& dice) {
        auto& me = car.pieces[k]; if (u < .55f) return; const F3 c0 = v3(D[k].center); put(me.star, c0 + F3{dice(-.05f, .05f), dice(-.03f, .03f), 0}); auto cap = [&] { for (auto& l : me.lost) if (l.paint) return; CrashCar::Fragment g; g.paint = true; g.mass = .3f * D[k].mass; put(g.center, c0); fragment(k, g, dice); };
        const bool out = me.harm == Harm::OnWires; int w = u < 1.4f ? pick(dice, {.30f, .20f, .38f, .12f, 0, 0}) : u < 2.6f ? pick(dice, {.05f, .10f, .28f, .12f, .28f, .17f}) : pick(dice, {0, 0, .12f, 0, .33f, .55f}); if (out) w = 5;
        switch (w) {
        case 0: me.chips = std::max(me.chips, dice() < .6f ? .004f : dice(.05f, .3f)); if (me.harm == Harm::None) me.harm = Harm::Cracked; tell(CrashEventKind::LensCracked, int(k), -1, -1, now(c0)); break;
        case 1: me.chips = std::max(me.chips, dice(.75f, 1.f)); me.harm = Harm::Smashed; tell(CrashEventKind::LensCracked, int(k), -1, -1, now(c0)); break;
        case 2: breakJoint(k, 0); if (dice() < .45f) me.chips = std::max(me.chips, dice() < .5f ? .004f : dice(.1f, .9f)); if (dice() < .25f) cap(); loose(k, Harm::FoldedBack); break;
        case 3: cap(); if (me.harm == Harm::None) me.harm = Harm::Split; break;
        case 4: for (size_t j = 0; j < me.broken.size(); ++j) breakJoint(k, j); if (dice() < .6f) me.chips = std::max(me.chips, dice(.05f, .9f)); if (dice() < .35f) cap(); loose(k, Harm::OnWires); me.wires.state = 1; break;
        default: me.chips = std::max(me.chips, dice(.1f, .9f)); off(k, dice); me.wires.state = 2; break;
        }
    }
    void fragment(size_t k, CrashCar::Fragment& g, Dice& dice) {
        auto& me = car.pieces[k]; g.frozen = std::make_shared<std::vector<float>>(car.crush.pos); g.frozenScrape = std::make_shared<std::vector<float>>(car.crush.scrape); me.lost.push_back(g); const F3 at = now(v3(g.center)); auto& e = tell(CrashEventKind::PieceSplit, int(k), -1, -1, at); e.fragment = int(me.lost.size()) - 1; leaves(e, at, dice);
    }
    // breaks the cover at x0 (of the intact car); what lies further towards `side` is gone
    void split(size_t k, float x0, float side, Dice& dice) {
        const Look& L = looks[k]; CrashCar::Fragment g; Rip& r = g.cut; const F3 n = unit(F3{side, dice(-.35f, .35f), 0}); put(r.point, F3{x0, .5f * (L.lo.y + L.hi.y), 0}); put(r.normal, n); r.along[1] = 1; r.reach = 0; r.open = dice(.7f, 1.3f); r.seed = uint32_t(dice() * 65535);
        F3 mid{0, 0, 0}; int n1 = 0; for (auto& x : L.rest) if (dot(x - v3(r.point), n) > 0) { mid = mid + x; ++n1; } if (n1 < 2) return; put(g.center, mid * (1.f / float(n1))); g.mass = D[k].mass * float(n1) / float(L.rest.size()); fragment(k, g, dice);
    }
    void gash(size_t k, F3 at, Dice& dice, float hard) {
        auto& me = car.pieces[k]; if (me.gashes.size() > 2) return; Rip r{}; const float lean = dice(-.6f, .6f); put(r.point, at); put(r.normal, unit(F3{1, lean, 0})); put(r.along, unit(F3{-lean, 1, 0})); r.reach = dice(.05f, .11f) * std::min(1.8f, .7f + .5f * hard); r.open = dice(.004f, .011f) * std::min(2.f, .6f + .6f * hard); r.seed = uint32_t(dice() * 65535); me.gashes.push_back(r);
    }
    // sheet steel gives way where it is drawn out too far: a pole in the door, the corner of another car in the wing. It opens across the pull.
    void tearSheet(size_t k, Dice& dice) {
        auto& me = car.pieces[k]; if (me.state == PieceState::Off) return; const auto& feel = car.model->feel[k]; const float limit = .20f * dice(.85f, 1.35f); float best = 0; F3 at{0, 0, 0}, pull{0, 1, 0}, along{0, 0, 1};
        for (size_t i = 0; i + 2 < feel.size(); i += 3) {
            const F3 x = v3(&feel[i]); if (kindOf(D[k]) == DOOR && x.y > f.beltY - .05f) continue; const CrushPoint q = F.at(&feel[i], 0); if (q.squeeze + q.scrape < .02f) continue; bool near = false; for (auto& g : me.gashes) near = near || len(v3(g.point) - x) < g.reach + .18f; if (near) continue;
            const F3 o = unit(v3(q.out)), t1 = unit(std::fabs(o.y) < .8f ? cross(o, F3{0, 1, 0}) : cross(o, F3{1, 0, 0})), t2 = cross(o, t1); constexpr float h = .05f; const F3 A = (now(x + t1 * h) - now(x - t1 * h)) * (.5f / h), B = (now(x + t2 * h) - now(x - t2 * h)) * (.5f / h);
            const float a = dot(A, A), b = dot(A, B), d = dot(B, B), l2 = .5f * (a + d) + std::sqrt(.25f * (a - d) * (a - d) + b * b), e = std::sqrt(l2) - 1 + .10f * smooth(.5f, 1.6f, q.scrape); if (e <= best) continue; const F3 p = std::fabs(b) > 1e-6f ? unit(t1 * b + t2 * (l2 - a)) : (a >= d ? t1 : t2), w = cross(o, p);
            // it opens within the sheet, not along its edge, where the panel is free to give: there has to be sheet on all sides
            int round = 0; for (size_t j = 0; j + 2 < feel.size() && round != 15; j += 3) { const F3 r = v3(&feel[j]) - x; if (dot(r, r) > .20f * .20f || std::fabs(dot(r, o)) > .06f) continue; const float u = dot(r, p), v = dot(r, w); if (std::fabs(v) < .09f) round |= u > .055f ? 1 : u < -.055f ? 2 : 0; if (std::fabs(u) < .09f) round |= v > .055f ? 4 : v < -.055f ? 8 : 0; } if (round != 15) continue;
            best = e; at = x; pull = p; along = w;
        }
        if (best < limit || me.gashes.size() > 1) return; const float hard = std::min(2.f, best / limit - 1); Rip r{}; const float lean = dice(-.35f, .35f); put(r.point, at); put(r.normal, unit(pull + along * lean)); put(r.along, unit(along - pull * lean)); r.metal = true; r.reach = dice(.045f, .085f) * (1 + 1.1f * hard); r.open = std::min(.030f, r.reach * (.10f + .16f * hard) * dice(.7f, 1.3f)); r.seed = uint32_t(dice() * 65535); me.gashes.push_back(r); if (me.harm == Harm::None) me.harm = Harm::Cracked; tell(CrashEventKind::SheetTorn, int(k), -1, -1, now(at));
    }
    void bumper(size_t k, Dice& dice) {
        auto& me = car.pieces[k]; const Look& L = looks[k]; const float W = std::max(.3f, std::max(L.hi.x, -L.lo.x)); float s[3] = {}, m[3] = {}, z[3] = {}, n[3] = {}; for (size_t i = 0; i < L.rest.size(); ++i) { const int e = L.rest[i].x > .42f * W ? 0 : L.rest[i].x < -.42f * W ? 2 : 1; s[e] += L.squeeze[i]; m[e] += len(L.now[i] - L.rest[i]); z[e] = std::max(z[e], L.squeeze[i]); n[e] += 1; }
        float h[3]; for (int e = 0; e < 3; ++e) h[e] = n[e] > 0 ? s[e] / n[e] / .40f + m[e] / n[e] / .35f : 0; const float a = h[0], b = h[1], d = h[2]; h[0] += .25f * std::max(b, d) + .15f * L.scrape * (a > d); h[1] += .20f * std::max(a, d); h[2] += .25f * std::max(b, a) + .15f * L.scrape * (d > a); const float worst = std::max({h[0], h[1], h[2]}), jerk = .55f * D[k].mass * G * 9.81f / 7200; if (worst < 1.04f * me.hurt + .02f) return; me.hurt = worst;
        const uint8_t was = me.free; const float need[3] = {1.55f, 2.35f, 1.55f}; for (int e = 0; e < 3; ++e) if ((h[e] + jerk) * dice(.5f, 1.5f) > need[e]) me.free |= uint8_t(1 << e); const int fr = me.free; 
        for (size_t j = 0; j < me.broken.size(); ++j) { const float x = D[k].attach[j].pos[0]; const int e = x > .42f * W ? 0 : x < -.42f * W ? 2 : 1; if (fr & (1 << e)) breakJoint(k, j); }
        const float hard = std::max(0.f, worst - .8f); const int cracks = int(std::min(2.f, hard * dice(.2f, 1.3f))); for (int i = 0; i < cracks; ++i) { const F3 at = i == 0 ? L.worst : L.rest[size_t(dice() * float(L.rest.size() - 1))]; if (i == 0 || F.at(&at.x, 0).squeeze > .08f) gash(k, at + F3{dice(-.12f, .12f), dice(-.04f, .04f), 0}, dice, hard); }
        if (fr == was) { if (!me.gashes.empty() && me.harm == Harm::None) me.harm = Harm::Cracked; return; }
        const int one = fr == 1 || fr == 3 ? 1 : fr == 4 || fr == 6 ? -1 : 0;      // the side that has let go alone
        auto gone = [&](float s) { for (auto& l : me.lost) if (l.cut.normal[0] * s > 0) return true; return false; };
        if (fr == 1 || fr == 4) { if (!gone(float(one)) && dice() < .30f * smooth(1.6f, 3.2f, h[one > 0 ? 0 : 2])) { split(k, float(one) * W * dice(.48f, .72f), float(one), dice); me.harm = Harm::Split; if (dice() < .6f) { loose(k, Harm::CornerOut); me.harm = Harm::Split; } } else loose(k, Harm::CornerOut); }
        else if (fr == 2) loose(k, Harm::Leaning);
        else if (fr == 5) loose(k, Harm::CornerOut);
        else if (one) { if (gone(float(one)) || dice() < .58f) loose(k, Harm::Dragging); else { split(k, float(one) * W * dice(-.10f, .40f), float(one), dice); loose(k, Harm::Split); } }
        else { const float s0 = h[0] < h[2] ? 1.f : -1.f; if (dice() < std::clamp(.22f + .11f * (worst - 2.4f), .18f, .52f)) { off(k, dice); return; } if (!gone(-s0) && dice() < .45f) { split(k, -s0 * W * dice(-.05f, .45f), -s0, dice); me.free = uint8_t(s0 > 0 ? 6 : 3); loose(k, Harm::Split); } else { me.free = uint8_t(s0 > 0 ? 6 : 3); loose(k, Harm::Dragging); } }
    }

    // ---------------------------------------------------------------- how it hangs
    float lowest(const std::vector<F3>& p, const PieceBend& b, const std::vector<F3>& rest) const { float y = 9; for (size_t i = 0; i < p.size(); ++i) y = std::min(y, bent(b, p[i], rest[i]).y); return y; }
    void swings(CrashCar::Piece& me, F3 pivot, F3 a, float low, float high, F3 b, float low2, float high2, float rate, float damp) { auto& s = me.swing; s.on = true; put(s.pivot, pivot); put(s.axis[0], unit(a)); put(s.axis[1], unit(b)); s.low[0] = low; s.high[0] = high; s.low[1] = low2; s.high[1] = high2; s.rate = rate; s.damp = damp; }

    // Nothing hangs into the road: what the arrangement brought too low, with whatever is fixed to it, comes up again.
    void offRoad(const std::vector<size_t>& order) {
        std::vector<std::vector<F3>> base(D.size()), rest(D.size()); std::vector<uint8_t> moved(D.size(), 0), gone(D.size(), 0); for (size_t k = 1; k < D.size(); ++k) { gone[k] = rootOff(D, car, int(k)) != 0; for (int q = int(k); q > 0 && !gone[k]; q = D[size_t(q)].parent) moved[k] |= !car.pieces[size_t(q)].bends.empty(); }
        for (size_t k = 1; k < D.size(); ++k) if (moved[k] && D[k].wheel < 0) { const Look& L = looks[k]; const auto& me = car.pieces[k]; Mover M; stiffness(M, D[k].name, car.model->feel[k], F); const bool away = me.harm == Harm::OnWires || me.harm == Harm::Dragging; if (me.harm == Harm::OnWires) M.stiff = std::max(M.stiff, .92f); if (me.harm == Harm::Dragging) M.stiff = std::max(M.stiff, .45f);
            const bool cover = starts(D[k].name, "Bumper"), grate = starts(D[k].name, "Grille"); const auto& hem = car.model->hem[k]; const size_t own = L.rest.size(), all = cover ? 2 * own : own;      // a cover: its lower edge too, all along
            for (size_t n = 0; n < all + hem.size() / 3; ++n) { const size_t i = n % std::max<size_t>(1, own); F3 r = n < all ? L.rest[i] : v3(&hem[3 * (n - all)]); if (n < all && n != i) r.y = L.lo.y; bool off = false; for (auto& g : me.lost) off = off || (!g.paint && dot(r - v3(g.cut.point), v3(g.cut.normal)) > .07f); if (off) continue; const float x[3] = {r.x, r.y, r.z};
                F3 y = v3(F.at(x, cover || grate ? .6f : .3f).pos), d = (L.own(r) - y) * M.stiff; const float l = len(d); if (!away && l > .014f) d = d * (.014f / l); base[k].push_back(y + d); rest[k].push_back(r); } }
        auto low = [&](size_t k) { float y = 9; for (size_t e = 1; e < D.size(); ++e) { if (base[e].empty()) continue; bool under = false; for (int q = int(e); q > 0; q = D[size_t(q)].parent) under = under || q == int(k); if (!under) continue; for (size_t i = 0; i < base[e].size(); ++i) { F3 x = base[e][i]; for (int q = int(e); q > 0; q = D[size_t(q)].parent) for (auto& b : car.pieces[size_t(q)].bends) x = bent(b, x, rest[e][i]); y = std::min(y, x.y); } } return y; };
        for (size_t n = order.size(); n-- > 0;) { const size_t k = order[n]; auto& me = car.pieces[k]; if (gone[k] || me.bends.empty()) continue; for (int round = 0; round < 24 && low(k) < .018f; ++round) { for (auto& b : me.bends) { b.angle *= .86f; for (float& x : b.shift) x *= .86f; } for (int a = 0; a < 2; ++a) { me.swing.low[a] *= .86f; me.swing.high[a] *= .86f; } }
            const float y = low(k), mid = .5f * (looks[k].lo.y + looks[k].hi.y); if (y < .016f && (D[k].parent <= 0 || starts(D[k].name, "Grille"))) { PieceBend up{}; up.axis[1] = 1; up.shift[1] = std::min(.09f, .024f - y); up.dir[1] = -1; up.from = -mid; up.to = -looks[k].lo.y; me.bends.push_back(up); } }      // still too low: its lower edge is pushed up
    }
    void arrange(size_t k) {
        auto& me = car.pieces[k]; const DamagePiece& q = D[k]; if (q.wheel >= 0 || me.state == PieceState::Fixed) return; Look& L = looks[k]; const Kind kind = kindOf(q); Dice dice{mixed(me.seed + 101u)};
        if (me.state == PieceState::Off) { if (me.wires.state == 2) stub(k); return; } me.bends.clear(); me.swing.on = false; const F3 c0 = L.own(v3(q.center));
        std::vector<F3> hold; F3 piv{0, 0, 0}; for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) { hold.push_back(now(v3(q.attach[j].pos))); piv = piv + hold.back(); } if (!hold.empty()) piv = piv * (1.f / float(hold.size())); else piv = c0;
        switch (kind) {
        case DOOR: case LID: panel(k, dice); return;
        case BUMPER: cover(k, dice); return;
        case LAMP: {
            const float s = q.center[2] > 0 ? 1.f : -1.f; const F3 out{0, 0, s}; if (me.harm == Harm::OnWires) { onWires(k, 2, s, dice); return; }
            // some of its lugs broke: it turns about the edge that still holds
            const int edge = pick(dice, {.32f, .32f, .18f, .18f}); const F3 e{edge == 0 ? L.lo.x : edge == 1 ? L.hi.x : .5f * (L.lo.x + L.hi.x), edge == 2 ? L.lo.y : edge == 3 ? L.hi.y : .5f * (L.lo.y + L.hi.y), .5f * (L.lo.z + L.hi.z)}; const F3 p = L.own(e), r = c0 - p, ax = cross(r, out); const float arm = std::max(.05f, len(r)); const bool in = me.harm == Harm::PushedIn; const float deep = in ? dice(.010f, .036f) : -dice(.014f, .040f);
            const float much = dice(.7f, 1.3f), sag = dice(.001f, .007f); me.bends.push_back(bendOf(p, len(ax) > .01f ? ax : F3{0, 1, 0}, (in ? -1.f : 1.f) * std::min(.30f, std::fabs(deep) / arm * much), out * (in ? -.55f * deep : .004f) + F3{0, -sag, 0})); if (edge < 2) me.bends.push_back(bendOf(c0, out, dice(-.05f, .05f)));
            if (!in) swings(me, p, ax, -.02f, .05f, out, -.01f, .01f, 26, 4); return;
        }
        case MIRROR: {
            const float s = q.center[0] > 0 ? 1.f : -1.f; if (me.harm == Harm::OnWires) { onWires(k, 0, s, dice); return; } const F3 base = L.own(F3{s > 0 ? L.lo.x : L.hi.x, .5f * (L.lo.y + L.hi.y), .5f * (L.lo.z + L.hi.z)}); const float back = dice() < (lost.z > 3 ? .45f : .75f) ? 1.f : -1.f;      // flat against the glass, or thrown forward
            const float turn = dice(.45f, 1.15f); const F3 post{dice(-.12f, .12f), 1, dice(-.12f, .12f)}; me.bends.push_back(bendOf(base, post, s * back * turn)); swings(me, base, {0, 1, 0}, -.03f, .03f, {0, 0, 1}, -.02f, .02f, 22, 5); return;
        }
        case PLATE: {
            const F3 n = unit(F3{0, 0, q.center[2] > 0 ? 1.f : -1.f}); const float sx = dice() < .5f ? 1.f : -1.f; const F3 screw = L.own(F3{sx > 0 ? L.hi.x - .06f : L.lo.x + .06f, L.hi.y - .02f, .5f * (L.lo.z + L.hi.z)}); const float full = std::atan2(L.hi.x - L.lo.x - .12f, L.hi.y - L.lo.y), a = dice() < .6f ? dice(.06f, .35f) : full * dice(.45f, 1.0f);
            PieceBend b = bendOf(screw, n, (n.z * sx > 0 ? 1.f : -1.f) * a); std::vector<F3> p; for (int i = 0; i <= 14; ++i) for (int j = 0; j <= 4; ++j) { const F3 x{L.lo.x + (L.hi.x - L.lo.x) * float(i) / 14.f, L.lo.y + (L.hi.y - L.lo.y) * float(j) / 4.f, n.z > 0 ? L.lo.z : L.hi.z}; p.push_back(bent(b, L.own(x), x)); } put(b.shift, n * std::clamp(clear(k, p, 2, n.z), .002f, .16f)); me.bends.push_back(b); swings(me, screw, n, -.35f, .35f, {1, 0, 0}, -.02f, .02f, 9, 1.4f); return;
        }
        case WING: {      // the end whose bolts are gone stands away from the car
            const float s = q.center[0] > 0 ? 1.f : -1.f, z0 = L.lo.z, z1 = L.hi.z; float at = 0, n = 0; for (size_t j = 0; j < q.attach.size(); ++j) if (me.broken[j]) { at += q.attach[j].pos[2]; n += 1; } at /= std::max(1.f, n); const bool fore = at > .5f * (z0 + z1) - .05f; const float d = fore ? 1.f : -1.f, a0 = dice(.05f, .16f), a = a0 + .14f * dice() * smooth(.1f, .35f, L.strain), from = fore ? z0 + .30f * (z1 - z0) : -(z1 - .35f * (z1 - z0)), to = fore ? z1 : -z0; const F3 p = now(F3{s * .5f * (std::fabs(L.lo.x) + std::fabs(L.hi.x)), .5f * (L.lo.y + L.hi.y), d * from});
            me.bends.push_back(bendOf(p, F3{0, s * d, dice(-.25f, .25f)}, a, {0, 0, 0}, {0, 0, d}, from, to)); swings(me, p, F3{0, s * d, 0}, -.012f, .03f, {0, 0, 1}, -.006f, .006f, 30, 4); return;
        }
        case GRILLE: {
            if (me.harm == Harm::PushedIn) { const float a = dice(-.10f, .10f); const F3 ax{dice(-1, 1), dice(-1, 1), dice(-.3f, .3f)}, in{0, -dice(0, .012f), -dice(.012f, .035f)}; me.bends.push_back(bendOf(c0, ax, a, in)); return; }
            const float s = dice() < .5f ? 1.f : -1.f, w = .5f * (L.hi.x - L.lo.x); const F3 p = L.own(F3{s > 0 ? L.hi.x : L.lo.x, L.hi.y, .5f * (L.lo.z + L.hi.z)}); me.bends.push_back(bendOf(p, F3{0, -s * .35f, s}, std::min(.45f, .10f / std::max(.1f, w)) * dice(.5f, 1.5f), F3{0, 0, .018f})); swings(me, p, F3{0, 0, 1}, -.05f, .05f, {0, 1, 0}, -.04f, .04f, 12, 2); return;
        }
        case ONTOP: {
            if (starts(q.name, "Wiper")) { const F3 p = L.own(F3{0, L.lo.y, L.hi.z}); me.bends.push_back(bendOf(p, {1, 0, 0}, dice(.03f, .22f), {0, .004f, 0})); return; }
            const float z = dice() < .5f ? 1.f : -1.f, span = L.hi.z - L.lo.z; if (starts(q.name, "Roof_") && span > .5f && dice() < .6f) { const float from = z > 0 ? L.lo.z + .35f * span : -(L.hi.z - .35f * span), to = z > 0 ? L.hi.z : -L.lo.z; me.bends.push_back(bendOf(now(F3{c0.x, L.lo.y, z * from}), {1, 0, 0}, -z * dice(.02f, .10f), {0, .004f, 0}, {0, 0, z}, from, to)); return; }
            me.bends.push_back(bendOf(c0, {0, 1, 0}, dice(-.03f, .03f), F3{0, .006f, 0})); return;
        }
        default: strip(k, piv, c0, dice); return;
        }
    }

    // trim, skirts, a tail pipe: held at one end, the other end hangs
    void strip(size_t k, F3 piv, F3 c0, Dice& dice) {
        auto& me = car.pieces[k]; Look& L = looks[k]; const F3 size = L.hi - L.lo; const int a = size.x > size.z ? (size.x > size.y ? 0 : 1) : (size.z > size.y ? 2 : 1); const float span = (&size.x)[a]; F3 held{0, 0, 0}; float n = 0; for (size_t j = 0; j < D[k].attach.size(); ++j) if (!me.broken[j]) { held = held + v3(D[k].attach[j].pos); n += 1; } held = held * (1 / std::max(1.f, n));
        const float mid = .5f * ((&L.lo.x)[a] + (&L.hi.x)[a]), s = (&held.x)[a] > mid ? -1.f : 1.f, h = s * (&held.x)[a], to = s > 0 ? (&L.hi.x)[a] : -(&L.lo.x)[a]; const F3 dir = axisF(a, s), out = unit(F3{std::fabs(c0.x) > .55f ? c0.x : 0, 0, std::fabs(c0.x) > .55f ? .0f : c0.z});
        if (span < .22f || a == 1 || to - h < .1f) { const F3 r = c0 - piv; const F3 ax = len(cross(F3{0, 1, 0}, r)) > .01f ? cross(F3{0, 1, 0}, r) : F3{1, 0, 0}; me.bends.push_back(bendOf(piv, ax, dice(.08f, .40f), out * .008f)); swings(me, piv, ax, -.1f, .1f, out, -.15f, .15f, 14, 2); return; }
        const F3 p = now(F3{a == 0 ? s * h : held.x, held.y, a == 2 ? s * h : held.z}), down = cross(F3{0, 1, 0}, dir) * 1.f, side = cross(dir, out); PieceBend b = bendOf(p, down, 0, out * .004f, dir, h, to); float most = dice(.10f, .42f), best = 0; for (float t = .02f; t < most; t += .02f) { b.angle = t; if (lowest(L.now, b, L.rest) < .016f) break; best = t; } b.angle = best; me.bends.push_back(b); me.bends.push_back(bendOf(p, len(side) > .1f ? side : F3{0, 1, 0}, dice(.02f, .16f), {0, 0, 0}, dir, h, to));
        swings(me, p, down, -.5f * best, std::max(.01f, .3f * best), len(side) > .1f ? side : F3{0, 1, 0}, -.02f, .05f, 13, 1.8f);
    }

    void cover(size_t k, Dice& dice) {
        auto& me = car.pieces[k]; Look& L = looks[k]; const float W = std::max(.3f, std::max(L.hi.x, -L.lo.x)), end = L.lo.z + L.hi.z > 0 ? 1.f : -1.f, ym = .5f * (L.lo.y + L.hi.y); auto zAt = [&](float x) { float z = -9; for (auto& r : L.rest) if (std::fabs(r.x - x) < .12f * W) z = std::max(z, end * r.z); return z < -8 ? end * .5f * (L.lo.z + L.hi.z) : z; }; auto gone = [&](float s) { for (auto& l : me.lost) if (l.cut.normal[0] * s > 0) return true; return false; };
        if (me.harm == Harm::Leaning) { const F3 p = now(F3{0, L.lo.y + .06f, end * zAt(0)}); const float a = dice(.09f, .26f), skew = dice(-.12f, .12f); me.bends.push_back(bendOf(p, F3{end, 0, skew}, a, F3{0, -.004f, end * .004f}, {0, 1, 0}, L.lo.y + .02f, L.hi.y)); swings(me, p, F3{end, 0, 0}, -.4f * a, .25f * a, {0, 0, 1}, -.01f, .01f, 17, 2.4f); return; }
        auto corner = [&](float s, float open) {      // from the middle outwards it stands off the wing and sags
            const float from = dice(.12f, .42f) * W; const F3 p = now(F3{s * from, ym, end * zAt(s * from)}); const float yaw = open, sag = dice(.015f, .09f); PieceBend b = bendOf(p, F3{0, -s * end * yaw, -s * sag}, std::hypot(yaw, sag), {0, 0, 0}, {s, 0, 0}, from, W); while (b.angle > .02f && lowest(L.now, b, L.rest) < .014f) { b.angle *= .85f; } me.bends.push_back(b); return b; };
        const bool l = me.free & 1, r = me.free & 4, m = me.free & 2; if (!m || me.harm == Harm::CornerOut) { PieceBend b{}; bool any = false; if (l && !gone(1)) { b = corner(1, dice(.06f, .26f)); any = true; } if (r && !gone(-1)) { b = corner(-1, dice(.06f, .26f)); any = true; } if (!any && (l || r)) { const float s = l ? 1.f : -1.f; PieceBend q = bendOf(now(F3{0, ym, end * zAt(0)}), F3{0, -s * end * .7f, -s}, dice(.02f, .06f), {0, 0, 0}, {s, 0, 0}, 0, .7f * W); me.bends.push_back(q); b = q; } if (!me.bends.empty()) swings(me, v3(b.pivot), v3(b.axis), -.35f * b.angle, .30f * b.angle, {0, 0, 1}, -.012f, .012f, 16, 2.2f); return; }
        // held at one end only: the far end comes down, as far as the road lets it, and swings out
        const float s = l && !r ? -1.f : r && !l ? 1.f : dice() < .5f ? 1.f : -1.f, h = .86f * W; const F3 p = now(F3{s * h, ym, end * zAt(s * h)}); const bool broke = gone(-s); PieceBend b = bendOf(p, F3{0, 0, s}, 0, F3{0, -.006f, end * .010f}, {-s, 0, 0}, -h, broke ? .35f * W : W); std::vector<F3> now2 = L.now, rest2 = L.rest; if (broke) { now2.clear(); rest2.clear(); for (size_t i = 0; i < L.rest.size(); ++i) { bool off = false; for (auto& g : me.lost) if (!g.paint && dot(L.rest[i] - v3(g.cut.point), v3(g.cut.normal)) > 0) off = true; if (!off) { now2.push_back(L.now[i]); rest2.push_back(L.rest[i]); } } }
        const float most = broke ? dice(.08f, .30f) : dice() < .72f ? .9f : dice(.10f, .22f); float best = 0; for (float t = .01f; t < most; t += .01f) { b.angle = t; if (lowest(now2, b, rest2) < .012f) break; best = t; } b.angle = best; me.bends.push_back(b); PieceBend y = bendOf(p, F3{0, s * end, 0}, dice(.03f, broke ? .22f : .34f), {0, 0, 0}, {-s, 0, 0}, -h, broke ? .35f * W : W); me.bends.push_back(y);
        swings(me, p, F3{0, s * end, 0}, -.4f * y.angle, .12f, F3{0, 0, s}, -.35f * best, broke ? .3f * best : 0.f, broke ? 9.f : 6.f, 1.6f);
    }

    void panel(size_t k, Dice& dice) {
        auto& me = car.pieces[k]; const DamagePiece& q = D[k]; Look& L = looks[k]; const bool door = starts(q.name, "Door_"); F3 hinge{0, 0, 0}, axis{0, 1, 0}, h{0, 0, 0}, l{0, 0, 0}; int hinges = 0, latches = 0; F3 lastHinge{0, 0, 0}, tornAt{0, 0, 0}; bool torn = false;
        for (size_t j = 0; j < q.attach.size(); ++j) { const auto& a = q.attach[j]; const F3 w = now(v3(a.pos)); (a.kind == AK_HINGE ? h : l) = v3(a.pos); if (a.kind == AK_HINGE) axis = v3(a.axis); if (me.broken[j]) { if (a.kind == AK_HINGE) { torn = true; tornAt = w; } continue; } if (a.kind == AK_HINGE) { ++hinges; hinge = hinge + w; lastHinge = w; } else ++latches; }
        if (hinges) hinge = hinge * (1.f / float(hinges)); const F3 ax = L.own.turn(axis), free = L.own(l), c0 = L.own(v3(q.center)), out = door ? F3{free.x > 0 ? 1.f : -1.f, 0, 0} : F3{0, 1, 0}; const float jam = 1 - smooth(.05f, .16f, L.strain);
        if (hinges && !latches) {
            const float s = dot(cross(ax, free - hinge), out) > 0 ? 1.f : -1.f; float turn = door ? dice(.04f, .26f) * (.25f + .75f * jam) : dice(.04f, .15f); if (me.harm == Harm::FlungOpen) turn = door ? dice(.45f, 1.05f) * (.45f + .55f * jam) : q.name == "Hood" ? dice(.40f, .95f) : dice(.35f, 1.0f); if (me.harm == Harm::HingeTorn) turn = door ? dice(.10f, .5f) : dice(.05f, .30f);
            if (!door && hinge.z * free.z > 0 && q.name == "Hood" && hinge.z > free.z) turn = std::min(turn, .20f);      // hinged at the nose: the wind of the crash keeps it down
            me.bends.push_back(bendOf(hinge, ax, s * turn)); if (torn) { if (door) me.bends.push_back(bendOf(lastHinge, cross(F3{0, 1, 0}, c0 - lastHinge), dice(.03f, .11f))); else { const float skew = dice(.02f, .10f), rise = dice(0, .03f); me.bends.push_back(bendOf(lastHinge, F3{0, 1, 0}, (tornAt.x > lastHinge.x ? -1.f : 1.f) * skew * (free.z > hinge.z ? 1.f : -1.f), F3{0, rise, 0})); } }
            const float low = std::min(.9f * turn, door ? .5f : .10f); swings(me, hinge, ax * s, -low, door ? .35f : me.harm == Harm::FlungOpen ? .06f : .10f, {0, 1, 0}, 0, 0, door ? 1.6f : me.harm == Harm::FlungOpen ? 5.f : 9.f, door ? .9f : 1.8f); return;
        }
        // the hinges went, the lock holds: that edge stands off
        F3 piv{0, 0, 0}; int n = 0; for (size_t j = 0; j < q.attach.size(); ++j) if (!me.broken[j]) { piv = piv + now(v3(q.attach[j].pos)); ++n; } piv = piv * (1.f / float(std::max(1, n))); const F3 r = c0 - piv; me.bends.push_back(bendOf(piv, cross(r, out), dice(.03f, .11f))); me.bends.push_back(bendOf(piv, cross(F3{0, 1, 0}, r), dice(.01f, .05f))); swings(me, piv, cross(r, out), -.02f, .02f, {0, 1, 0}, -.01f, .01f, 18, 3);
    }

    // ---- wires
    bool there(const CrashModel::Bump& b, size_t me, F3* at) const {      // a point of the outside as it is now; seen from a piece that hangs on another, that one stands still
        F3 x = v3(b.pos), y = now(x); for (int k = b.piece; k > 0; k = D[size_t(k)].parent) { const auto& q = car.pieces[size_t(k)]; if (q.state == PieceState::Off) { if (starts(D[size_t(b.piece)].name, "Bumper")) { y.z -= (b.view == 0 ? .075f : -.075f); *at = y; return true; } return false; } for (auto& g : q.lost) if (!g.paint && dot(x - v3(g.cut.point), v3(g.cut.normal)) > 0) { y.z -= (b.view == 0 ? .075f : -.075f); *at = y; return true; } bool mine = false; for (int a = D[me].parent; a > 0; a = D[size_t(a)].parent) mine |= a == k; if (!mine) for (auto& e : q.bends) y = bent(e, y, x); } *at = y; return true;
    }
    // the way out of the pocket: from the plug behind the lamp over the lower edge of the opening
    void route(size_t k, int a, float s) {
        auto& me = car.pieces[k]; Look& L = looks[k]; const int u = a == 0 ? 2 : 0; const F3 c = v3(D[k].center); const float hu = .5f * ((&L.hi.x)[u] - (&L.lo.x)[u]), cu = .5f * ((&L.hi.x)[u] + (&L.lo.x)[u]); float back = 9, front = -9, low = 9; for (auto& r : L.rest) if (std::fabs((&r.x)[u] - cu) < std::max(.02f, .22f * hu)) { back = std::min(back, s * (&r.x)[a]); front = std::max(front, s * (&r.x)[a]); low = std::min(low, r.y); } if (front < back) { back = s * (&L.lo.x)[a]; front = s * (&L.hi.x)[a]; low = L.lo.y; }
        F3 plug = c; (&plug.x)[u] = cu; (&plug.x)[a] = s * back; if (a == 0) { float in = 9; for (auto& r : L.rest) if (s * r.x < in) { in = s * r.x; plug = r; } }      // a mirror: its foot
        put(me.wires.plug, plug); F3 lip = plug; lip.y = low - .006f; (&lip.x)[a] = s * front; F3 root = now(plug), edge = now(lip); (&root.x)[a] -= s * .012f; if (a == 0) { edge = root; edge.y -= .012f; edge.x += s * .016f; }
        float far = -9; for (auto& b : car.model->bumps) if (b.view == (a == 2 ? (s > 0 ? 0 : 1) : (s > 0 ? 2 : 3)) && size_t(b.piece) != k) { F3 at; if (!there(b, k, &at)) continue; if (std::fabs((&at.x)[u] - (&edge.x)[u]) < .05f && at.y > edge.y - .07f && at.y < edge.y + .012f) far = std::max(far, s * (&at.x)[a]); } if (far > -8) (&edge.x)[a] = s * std::clamp(far + .006f, s * (&edge.x)[a] - .08f, s * (&edge.x)[a] + .08f); put(me.wires.root, root); put(me.wires.lip, edge);
    }
    void stub(size_t k) { const DamagePiece& q = D[k]; const bool side = starts(q.name, "Mirror"); route(k, side ? 0 : 2, (side ? q.center[0] : q.center[2]) > 0 ? 1.f : -1.f); }
    // how far points must still go outwards until they just lie against what is in front of them (< 0: they could come closer)
    float clear(size_t k, const std::vector<F3>& p, int a, float s) const {
        const int u = a == 0 ? 2 : 0; constexpr float g = .032f; std::unordered_map<int, float> skin; for (auto& x : p) { const int i = int(std::floor((&x.x)[u] / g)), j = int(std::floor(x.y / g)); for (int e = -1; e <= 1; ++e) for (int h = -1; h <= 1; ++h) { auto it = skin.emplace((i + e + 512) * 1024 + j + h, 9.f).first; it->second = std::min(it->second, s * (&x.x)[a]); } }
        float shift = -9; for (auto& b : car.model->bumps) if (b.view == (a == 2 ? (s > 0 ? 0 : 1) : (s > 0 ? 2 : 3)) && size_t(b.piece) != k) { F3 y; if (!there(b, k, &y)) continue; auto it = skin.find((int(std::floor((&y.x)[u] / g)) + 512) * 1024 + int(std::floor(y.y / g))); if (it != skin.end()) shift = std::max(shift, s * (&y.x)[a] + .007f - it->second); } return shift;
    }
    void onWires(size_t k, int a, float s, Dice& dice) {
        auto& me = car.pieces[k]; Look& L = looks[k]; route(k, a, s); const int u = a == 0 ? 2 : 0; const F3 out = axisF(a, s), up{0, 1, 0}, lip = v3(me.wires.lip), plug = L.own(v3(me.wires.plug));
        // a lamp that sweeps back with the corner of the car turns about its own length, so that it still lies along the bodywork below it
        F3 face = out; float span = (&L.hi.x)[u] - (&L.lo.x)[u]; if (a == 2 && L.rest.size() > 3) { F3 m{0, 0, 0}; std::vector<F3> q; for (auto& r : L.rest) { q.push_back(L.own(r)); m = m + q.back(); } m = m * (1.f / float(q.size())); float xx = 0, zz = 0, xz = 0; for (auto& r : q) { const F3 d = r - m; xx += d.x * d.x; zz += d.z * d.z; xz += d.x * d.z; } const float w = std::hypot(xx - zz, 2 * xz), longer = w / std::max(1e-9f, xx + zz), turn = std::clamp(.5f * std::atan2(2 * xz, xx - zz), -1.f, 1.f) * smooth(.55f, .85f, longer); const F3 along{std::cos(turn), 0, std::sin(turn)}; float lo = 9, hi = -9; for (auto& r : q) { lo = std::min(lo, dot(r, along)); hi = std::max(hi, dot(r, along)); } span = std::max(span, hi - lo); face = cross(along, up) * s; }
        const bool lens = a == 2 && dice() < .38f;      // slid straight down, lens outwards; else its nose hangs down
        Rigid t = about({0, 0, 0}, cross(face, up) * -1.f, lens ? dice(-.15f, .55f) : dice(.75f, 1.55f)); const float wide = smooth(.35f, .8f, span); t = after(about({0, 0, 0}, face, dice(-.42f, .42f) * (1 - .6f * wide)), t); t = after(about({0, 0, 0}, up, dice(-.55f, .55f) * (1 - .8f * wide)), t);
        if (a == 0) {      // a mirror: its head is heavy and hangs below its foot
            F3 mid{0, 0, 0}; for (auto& r : L.rest) mid = mid + L.own(r) * (1.f / float(std::max<size_t>(1, L.rest.size()))); const F3 g = unit(mid - plug); const float to = std::acos(std::clamp(-g.y, -1.f, 1.f)) * dice(.80f, .97f), twist = dice(-.7f, .7f); const F3 way = cross(g, up * -1.f); t = after(about({0, 0, 0}, up, twist), about({0, 0, 0}, len(way) > .01f ? way : F3{1, 0, 0}, to)); }
        // as far down as its wires let it, but off the road, and out until it lies against what is in front of it
        float slack = dice(.03f, .13f); std::vector<F3> p(L.rest.size()); F3 at{0, 0, 0};
        if (a == 2 && span > .3f) {      // a long one comes to rest where it hangs closest to the car
            float best = 9, yaw = 0; for (int i = 0; i < 9; ++i) { const float e = .17f * float((i + 1) / 2) * (i & 1 ? 1.f : -1.f); const Rigid q = after(about({0, 0, 0}, up, e), t); F3 m{0, 0, 0}; const F3 o = lip + out * .015f - up * slack; for (size_t j = 0; j < p.size(); ++j) { p[j] = q.turn(L.own(L.rest[j]) - plug) + o; m = m + p[j] * (1.f / float(p.size())); } const float d = s * m.z + std::clamp(clear(k, p, a, s), -.06f, .35f) + .02f * std::fabs(e); if (d < best - 1e-4f) { best = d; yaw = e; } }
            t = after(about({0, 0, 0}, up, yaw), t); face = about({0, 0, 0}, up, yaw).turn(face); }
        F3 ax; float an; turnOf(t, &ax, &an); for (int round = 0; round < 6; ++round) { at = lip + out * .015f - up * slack; float low = 9; for (size_t i = 0; i < p.size(); ++i) { p[i] = t.turn(L.own(L.rest[i]) - plug) + at; low = std::min(low, p[i].y); } if (low > .035f) break; slack -= .04f + .02f * float(round); }
        const float shift = std::clamp(clear(k, p, a, s), -.06f, .35f); at = at + out * shift;
        me.bends.push_back(bendOf(plug, ax, an, at - plug)); float half = 0; for (auto& x : p) half = std::max(half, len(x + out * shift - at)); swings(me, lip, cross(face, up), -.015f, .8f, face, -.5f, .5f, std::sqrt(9.81f / (slack + .5f * half + .03f)), .55f);
    }
};
}  // namespace

std::vector<CrashEvent> CrashCar::settle(const Crushed& c, const float before[3]) {
    if (!model) return {}; const auto electric = [&] { return model->electric; }; const auto& D = model->pieces; Fates T(*this, c, before); Dice dice{T.luck}; auto now = [&](const float* x) { return v3(T.F.at(x, 0).pos); };
    // parents before what hangs on them
    std::vector<size_t> order; for (int depth = 0; depth < 3; ++depth) for (size_t k = 1; k < D.size(); ++k) { int d = 0; for (int q = D[k].parent; q > 0; q = D[size_t(q)].parent) ++d; if (d == depth) order.push_back(k); }
    for (size_t k : order) {
        const DamagePiece& q = D[k]; Piece& me = pieces[k]; if (me.state == PieceState::Off && q.wheel >= 0) continue; { const int gone = rootOff(D, *this, int(k)); if (gone && gone != int(k)) continue; }      // left together with what it sat on
        if (q.wheel >= 0) {
            float R[9], t[3]; const float r = model->crush->frame.tyreR[q.wheel]; T.F.rigid(model->crush->frame.hub[q.wheel], r, R, t); const float far = len(v3(t));
            for (int a = 0; a < 3; ++a) drive.shift[q.wheel][a] = t[a]; drive.toe[q.wheel] = std::clamp(std::atan2(R[2], R[8]), -.6f, .6f); drive.camber[q.wheel] = std::clamp(std::atan2(R[3], R[0]), -.5f, .5f);
            const CrushPoint at = T.F.at(model->crush->frame.hub[q.wheel], 0); if (!drive.burst[q.wheel] && (far > dice(.17f, .32f) || (at.scrape > .35f && far > .03f))) { drive.burst[q.wheel] = true; T.tell(CrashEventKind::TyreBurst, int(k), 0, -1, v3(at.pos)); }
            if (far > dice(.30f, .40f)) { me.state = PieceState::Off; me.harm = Harm::Gone; me.broken[0] = 1; drive.lost[q.wheel] = true; me.frozen = std::make_shared<std::vector<float>>(crush.pos); auto& e = T.tell(CrashEventKind::PieceOff, int(k), 0, -1, v3(at.pos)); T.leaves(e, v3(at.pos), dice); }
            continue;
        }
        T.look(k); if (me.state != PieceState::Off) T.decide(k);
        if (const Kind kind = kindOf(q); kind == DOOR || kind == LID || kind == WING) { Dice own{mixed(me.seed + 991u + uint32_t(crush.hits) * 31u)}; T.tearSheet(k, own); }
    }
    for (int pass = 0; pass < 2; ++pass) for (size_t k : order) if (!T.looks[k].rest.empty()) { const int gone = rootOff(D, *this, int(k)); if (gone && gone != int(k)) continue; const bool wires = pieces[k].wires.state != 0; if (wires == (pass == 1)) T.arrange(k); }
    T.offRoad(order);
    std::vector<CrashEvent> ev = std::move(T.ev); auto tell = [&](CrashEventKind k, int piece, int joint, int pane, F3 at) -> CrashEvent& { CrashEvent e; e.kind = k; e.piece = piece; e.joint = joint; e.pane = pane; put(e.pos, at); ev.push_back(e); return ev.back(); };
    // ---- glass does not bend
    for (size_t i = 0; i < panes.size(); ++i) {
        const auto& g = model->panes[i]; Pane& me = panes[i]; if (me.state == PaneState::Gone) continue; const bool away = g.piece > 0 && pieces[size_t(rootOf(D, g.piece))].state == PieceState::Off; std::vector<F3> p, r; F3 at = v3(g.center); float most = 0, bend = 0; for (size_t k = 0; k + 2 < g.rim.size(); k += 3) { const CrushPoint q = T.F.at(&g.rim[k], 0); p.push_back(v3(&g.rim[k])); r.push_back(v3(q.pos)); if (q.squeeze + 2 * q.scrape > most) { most = q.squeeze + 2 * q.scrape; at = p.back(); } }
        const Rigid own = fit(p, r); for (size_t k = 0; k < p.size(); ++k) { const float e = len(own(p[k]) - r[k]); if (e > bend) { bend = e; if (most < .05f) at = p[k]; } }
        const float flung = g.piece > 0 && pieces[size_t(g.piece)].harm == Harm::FlungOpen ? .6f : 1.f; PaneState to = me.state; if (g.laminated) { if (bend > .010f || most > .10f) to = PaneState::Cracked; if (bend > .30f) to = PaneState::Gone; } else if (away || bend > .013f * flung * dice(.75f, 1.4f) || most > .16f * dice(.75f, 1.4f)) to = PaneState::Gone;
        if (to == me.state) { if (g.laminated && to == PaneState::Cracked) me.hurt = std::max(me.hurt, bend); continue; } if (me.state == PaneState::Whole) { const float w = dice(.35f, .95f); put(me.at, at * w + v3(g.center) * (1 - w) + F3{dice(-.12f, .12f), 0, 0}); } me.hurt = std::max(me.hurt, bend); me.state = to; auto& e = tell(to == PaneState::Gone ? CrashEventKind::GlassBroken : CrashEventKind::GlassCracked, g.piece, -1, int(i), now(me.at)); if (to == PaneState::Gone) T.leaves(e, now(me.at), dice);
    }
    // ---- lamps, engine, cooling, steering
    for (size_t k = 1; k < D.size(); ++k) {
        if (!isLamp(D[k].name)) continue; Piece& me = pieces[k]; if (me.harm == Harm::None && me.state == PieceState::Fixed && !rootOff(D, *this, int(k))) continue; Dice own{mixed(me.seed + 55u)}; const bool main = starts(D[k].name, "Headlamp") || starts(D[k].name, "Taillamp"), left = D[k].center[0] > .1f, right = D[k].center[0] < -.1f, wide = !left && !right;
        const float dead = me.harm == Harm::Smashed ? .85f : me.harm == Harm::OnWires ? .45f : me.harm == Harm::Cracked ? (me.chips > .1f ? .4f : .08f) : .35f; const bool cut = rootOff(D, *this, int(k)) > 0; bool lit = false;      // torn off its wires, it is dark for good
        for (int s = 0; s < 2; ++s) { const float r = own(); if (s ? left : right) continue; const float near = !wide ? 1.f : (s ? -me.star[0] : me.star[0]) > 0 ? 1.3f : .4f; const bool out = me.dark || cut || r < dead * near; lit = lit || !out; if (!main || !out) continue; bool& on = drive.lamp[(D[k].center[2] < 0 ? 2 : 0) + s]; if (on) { on = false; tell(CrashEventKind::LampOut, int(k), -1, -1, now(D[k].center)); } }
        me.dark = !lit;
    }
    const CarFrame& f = model->crush->frame; const float e[3] = {0, .5f * (f.engineLo[1] + f.engineHi[1]), .5f * (f.engineLo[2] + f.engineHi[2])}, rad[3] = {0, f.beamF - .05f, f.front - .32f}; const CrushPoint en = T.F.at(e, 0), ra = T.F.at(rad, 0); const float moved = len(v3(en.pos) - v3(e)), power = moved > .30f ? 0 : 1 - .75f * smooth(.04f, .30f, moved), cool = 1 - smooth(.05f, .16f, len(v3(ra.pos) - v3(rad)));
    if (power < drive.power) { if (power == 0 && drive.power > 0) tell(CrashEventKind::EngineDead, 0, -1, -1, v3(en.pos)); drive.power = power; } if (cool < drive.cooling) { if (cool < .3f && drive.cooling >= .3f) tell(CrashEventKind::RadiatorHoled, 0, -1, -1, v3(ra.pos)); drive.cooling = cool; }
    if (!electric()) {      // the sump under the engine, the tank ahead of the rear axle (behind the seats where the engine is in the back)
        const float sump[3] = {0, f.engineLo[1] + .02f, .5f * (f.engineLo[2] + f.engineHi[2])}, tank[3] = {.12f, .30f, f.rearEngine ? f.firewall - .15f : f.bulkhead + .05f}; const CrushPoint su = T.F.at(sump, 0), ta = T.F.at(tank, 0); const float o = .035f * smooth(.10f, .34f, su.squeeze + .4f * len(v3(su.pos) - v3(sump))), l = .06f * smooth(.14f, .40f, ta.squeeze + .25f * std::max(0.f, len(v3(ta.pos) - v3(tank)) - .05f));
        if (o > drive.oil + .001f) { if (drive.oil == 0) tell(CrashEventKind::OilLeak, 0, -1, -1, v3(su.pos)); drive.oil = o; } if (l > drive.fuel + .001f) { if (drive.fuel == 0) tell(CrashEventKind::FuelLeak, 0, -1, -1, v3(ta.pos)); drive.fuel = l; } }
    {      // airbags: a hard stop to the front, or the side struck
        const F3 lost = v3(before) - v3(c.velocity); const auto fire = [&](int k, F3 at) { if (drive.airbag[k]) return; drive.airbag[k] = true; tell(CrashEventKind::Airbag, 0, -1, -1, at).joint = k; }; if (c.peakG > 9 && lost.z > 6.5f) { fire(0, {.36f, .95f, f.firewall - .55f}); fire(1, {-.36f, .95f, f.firewall - .35f}); } if (c.peakG > 9 && std::fabs(lost.x) > 4.5f) fire(lost.x > 0 ? 2 : 3, {lost.x > 0 ? .62f : -.62f, .85f, f.pillarB + .1f}); }
    { const float bat[3] = {.45f, f.beltY - .22f, f.rearEngine ? f.rear + .6f : f.firewall + .25f}; const CrushPoint b = T.F.at(bat, 0); if (b.squeeze > .30f || len(v3(b.pos) - v3(bat)) > .28f) drive.battery = false; if (drive.power < .35f) drive.starter = false; }
    drive.pull = .5f * (drive.toe[0] + drive.toe[1]) - .5f * (drive.toe[2] + drive.toe[3]) + .12f * (drive.shift[0][2] - drive.shift[1][2]); drive.drag = 0; for (int k = 0; k < 4; ++k) drive.drag += .25f * (drive.lost[k] ? .5f : (drive.burst[k] ? .06f : 0.f) + .4f * std::fabs(std::sin(drive.toe[k])));
    for (size_t k = 1; k < D.size(); ++k) if (pieces[k].state != PieceState::Fixed || !pieces[k].lost.empty() || !pieces[k].gashes.empty() || (pieces[k].harm == Harm::Smashed && isLamp(D[k].name))) opened(D[k]);
    return ev;
}
void CrashCar::opened(const DamagePiece& q) {
    const std::string& n = q.name; if (n == "Bumper_F" || n == "Grille" || starts(n, "Lamp_Front_") || starts(n, "Headlamp") || (n == "Hood" && !model->crush->frame.rearEngine) || starts(n, "Fender_")) openFront = true;
    if (n == "Bumper_R" || starts(n, "Lamp_Rear_") || starts(n, "Taillamp") || n == "Tail_Vent" || n == "Tail_Panel" || n == "Tail_Mesh" || n == "Trunk_Lid" || n == "Tailgate") openRear = true;
}
void CrashCar::detach(int k) {
    if (k <= 0 || size_t(k) >= pieces.size() || pieces[size_t(k)].state == PieceState::Off) return; Piece& me = pieces[size_t(k)]; me.state = PieceState::Off; me.harm = Harm::Gone; me.bends.clear(); me.swing.on = false; if (me.wires.state == 1) me.wires.state = 2; std::fill(me.broken.begin(), me.broken.end(), uint8_t(1)); me.frozen = std::make_shared<std::vector<float>>(crush.pos); me.frozenScrape = std::make_shared<std::vector<float>>(crush.scrape);
    const auto& q = model->pieces[size_t(k)]; if (q.wheel >= 0) drive.lost[q.wheel] = true; (q.center[2] > 0 ? openFront : openRear) = true; for (size_t i = 0; i < panes.size(); ++i) if (model->panes[i].piece == k) panes[i].state = PaneState::Gone;
}
}  // namespace vg
