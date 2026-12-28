// vk_break.h - inside the module: mesh work for things that break. Lenses fall apart into shards, covers split along ragged lines, a lamp gets the
// back it shows once it is out of its pocket, and wires hang where something was plugged in. Used by vk_wreck.cpp.
#pragma once
#include "vk_crash_move.h"

namespace vg {
namespace wreck {
void append(Part& to, const Part& q);                          // vertices and submeshes of q after those of to
void bySameMaterial(Part& p);                                  // one submesh per material

// one round of cutting edges in two wherever cut(a, b) says so; it must judge an edge by its two ends alone, so that both triangles along it agree
template <class Cut> bool cutEdges(Part& p, const Cut& cut) {
    std::unordered_map<uint64_t, uint32_t> mids; bool any = false; std::vector<uint32_t> idx; idx.reserve(p.indices.size() + p.indices.size() / 4);
    auto mid = [&](uint32_t a, uint32_t b) -> uint32_t {
        const uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b); auto it = mids.find(key); if (it != mids.end()) return it->second; if (!cut(a, b)) return mids[key] = UINT32_MAX;
        Vertex v = p.verts[a]; const Vertex w = p.verts[b]; put(v.pos, (v3(v.pos) + v3(w.pos)) * .5f); put(v.nrm, unit(v3(v.nrm) + v3(w.nrm))); v.uv[0] = std::max(v.uv[0], w.uv[0]); p.verts.push_back(v); any = true; return mids[key] = uint32_t(p.verts.size() - 1);
    };
    for (auto& s : p.submeshes) {
        const uint32_t first = uint32_t(idx.size());
        for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) {
            const uint32_t v[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]}; if (v[0] == v[1] && v[0] == v[2]) continue; uint32_t e[3]; int n = 0; for (int k = 0; k < 3; ++k) { e[k] = mid(v[k], v[(k + 1) % 3]); n += e[k] != UINT32_MAX; }
            auto T = [&](uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); };
            if (n == 0) T(v[0], v[1], v[2]); else if (n == 3) { T(v[0], e[0], e[2]); T(e[0], v[1], e[1]); T(e[2], e[1], v[2]); T(e[0], e[1], e[2]); }
            else { int k = 0; if (n == 1) while (e[k] == UINT32_MAX) ++k; else while (e[k] != UINT32_MAX) ++k; const uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3]; if (n == 1) { T(a, e[k], c); T(e[k], b, c); } else { const uint32_t x = e[(k + 1) % 3], y = e[(k + 2) % 3]; T(a, b, x); T(a, x, y); T(y, x, c); } }
        }
        s.firstIndex = first; s.indexCount = uint32_t(idx.size()) - first;
    }
    p.indices.swap(idx); return any;
}

struct Pieces {                                                // what a brittle surface fell into
    Part stays, bits; struct Bit { uint32_t vertex, vertices, index, indices; float center[3], half; uint32_t id; }; std::vector<Bit> bit;
};
// The triangles `tris` (first index of each) of part p as shards about `star`. share: how much of the area is missing; the rest stays where it was,
// cracked. white: material of the cracks. bits: also build what is missing (at most `most` of them).
Pieces brittle(const VehicleMesh& m, const Part& p, const std::vector<uint32_t>& tris, F3 star, float share, float size, float thick, int lod, uint32_t seed, int white, int most);

float ripAt(const Rip& r, F3 x);                               // which side of a ragged break x lies on (m)
// Right through the part: `away` gets the side the normal points to. raw: material of the broken edge, thick: how thick the sheet is there.
void cutThrough(Part& p, const Rip& r, Part& away, float fine, int raw, float thick, const std::vector<uint8_t>& outer);
void openGash(Part& p, const Rip& r, float fine, int raw, float thick, const std::vector<uint8_t>& outer);

struct Paints { int black, wire[4], pin, raw, pin2; };               // plastic, three coloured wires and the corrugated sleeve, metal of a plug, broken plastic edge, a screw
// The moulded back of a lamp, fitted to whatever the lamp is made of. side: +1 faces forward, -1 back. plug: where its connector sits.
Part lampBack(const std::vector<const Part*>& lamp, float side, F3& plug, int lod, uint32_t seed, const Paints& k);      // plug: put onto the back it got
// Where the sheet runs on behind a lamp that came off, it gets the opening the lamp sat in, with a shallow tray behind it. host: which part carries
// that tray; an empty part: there was an opening already. sunk: how much deeper than usual (a lamp was shoved into it). root, lip: where its wire comes
// through and where it goes over the edge. outer: per material, painted or moulded skin.
Part openSocket(const std::vector<Part*>& hosts, const std::vector<const Part*>& lamp, float side, int lod, uint32_t seed, const Paints& k, const std::vector<uint8_t>& outer, bool painted, float sunk, int& host, F3& root, F3& lip);
// Takes out bits of a grille that hang in the air after some of it broke away: what is left of a bar must still reach one of its ends.
void dropFloating(Part& p, const std::vector<uint32_t>& before);
bool studsOnWall(const Part& p, const std::vector<uint8_t>& wall);      // a grille of studs that only its dark back wall carries; wall: per material
// Wires over the lip of the pocket: to a lamp that hangs on them, or torn. In the bent car's space; hold: per vertex, how firmly it is held by the car (255).
void wiring(Part& to, std::vector<uint8_t>& hold, const CrashCar::Wires& w, F3 plug, F3 into, F3 out, int lod, uint32_t seed, const Paints& k);
}  // namespace wreck
}  // namespace vg
