// smoothnormals.h - recomputes the normals of a surface with a crease angle.
//
// The thick glass panes were exported with each rim vertex shared by the face
// of the pane and the thin wall around it, so the normal there leans 30 to 50
// degrees towards the wall. Interpolated over the large triangles of the pane
// that lean turns into triangular patches in the reflections: teeth along the
// pillars. Every triangle corner gets the area weighted mean of the faces
// around its position that point within `angleDeg` of the triangle itself;
// corners that disagree get their own vertex.
//
// Header only.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

namespace smoothnormals {

// pos/nrm per vertex (3 floats each, separate arrays); idx triangles of one surface.
// New vertices are appended to pos/nrm; copyVertex(src) is called for each so the caller can copy
// any other attributes. Returns the number of vertices added.
template <class CopyVertex>
static inline size_t run(std::vector<std::array<float, 3>>& pos, std::vector<std::array<float, 3>>& nrm, uint32_t* idx, size_t ni,
                         CopyVertex copyVertex, float angleDeg = 30.f) {
    size_t nt = ni / 3;
    std::vector<std::array<double, 3>> fn(nt), fu(nt);
    for (size_t t = 0; t < nt; ++t) {
        const auto &A = pos[idx[t * 3]], &B = pos[idx[t * 3 + 1]], &C = pos[idx[t * 3 + 2]];
        double u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
        fn[t] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        double l = std::sqrt(fn[t][0] * fn[t][0] + fn[t][1] * fn[t][1] + fn[t][2] * fn[t][2]);
        fu[t] = l > 0 ? std::array<double, 3>{fn[t][0] / l, fn[t][1] / l, fn[t][2] / l} : std::array<double, 3>{0, 0, 0};
    }
    auto key = [&](uint32_t v) { return std::array<int64_t, 3>{std::llround(pos[v][0] * 2e5), std::llround(pos[v][1] * 2e5), std::llround(pos[v][2] * 2e5)}; };
    std::map<std::array<int64_t, 3>, std::vector<uint32_t>> at;
    for (size_t t = 0; t < nt; ++t) for (int k = 0; k < 3; ++k) at[key(idx[t * 3 + k])].push_back(uint32_t(t));
    double cs = std::cos(angleDeg * 3.14159265 / 180.0);
    // corner normals, then one vertex per (source vertex, normal)
    std::map<std::pair<uint32_t, std::array<int32_t, 3>>, uint32_t> made;
    std::vector<char> assigned(pos.size(), 0);   // the first normal given to a vertex reuses it, later ones get a copy
    size_t added = 0;
    for (size_t t = 0; t < nt; ++t)
        for (int k = 0; k < 3; ++k) {
            uint32_t vi = idx[t * 3 + k];
            std::array<double, 3> acc = {0, 0, 0};
            for (uint32_t f : at[key(vi)]) {
                double d = fu[f][0] * fu[t][0] + fu[f][1] * fu[t][1] + fu[f][2] * fu[t][2];
                if (d < cs) continue;
                for (int a = 0; a < 3; ++a) acc[a] += fn[f][a];
            }
            double l = std::sqrt(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
            if (l <= 0) continue;
            std::array<float, 3> n = {float(acc[0] / l), float(acc[1] / l), float(acc[2] / l)};
            std::array<int32_t, 3> q = {int32_t(std::lround(n[0] * 1000)), int32_t(std::lround(n[1] * 1000)), int32_t(std::lround(n[2] * 1000))};
            auto it = made.find({vi, q});
            if (it != made.end()) { idx[t * 3 + k] = it->second; continue; }
            uint32_t use = vi;
            if (assigned[vi]) { use = uint32_t(pos.size()); pos.push_back(pos[vi]); nrm.push_back(n); copyVertex(vi); ++added; }
            else { assigned[vi] = 1; nrm[vi] = n; }
            made[{vi, q}] = use;
            idx[t * 3 + k] = use;
        }
    return added;
}

}  // namespace smoothnormals
