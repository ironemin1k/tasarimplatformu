// dent.h - pressed-in spots of the painted skin: an edge longer than 12 mm that runs along the surface normals of both
// its ends connects two different heights of what should be one smooth sheet.
#pragma once
#include "../core/vehgen.h"
#include <cmath>
#include <cstdio>
#include <string>

inline int countDents(const vg::VehicleMesh& m, bool verbose = false) {
    int n = 0;
    for (auto& p : m.parts) for (auto& sm : p.submeshes) {
        const std::string& mat = m.materials[size_t(sm.material)].name;
        if (p.name.rfind("Wheel", 0) == 0 || (mat.find("Paint_Body") == std::string::npos && mat.find("Body_Paint") == std::string::npos)) continue;
        for (uint32_t i = 0; i < sm.indexCount; ++i) {
            const uint32_t t = i - i % 3;
            const vg::Vertex &a = p.verts[p.indices[sm.firstIndex + i]], &b = p.verts[p.indices[sm.firstIndex + t + (i + 1) % 3]];
            const float d[3] = {b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2]};
            const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (l < 0.012f) continue;
            const float u = std::fabs(d[0] * a.nrm[0] + d[1] * a.nrm[1] + d[2] * a.nrm[2]), v = std::fabs(d[0] * b.nrm[0] + d[1] * b.nrm[1] + d[2] * b.nrm[2]);
            if (u < 0.85f * l || v < 0.85f * l) continue;      // the shelf of a bumper in coarse triangles stays below this
            ++n;
            if (verbose) std::printf("    ezik %s (%.3f %.3f %.3f) - (%.3f %.3f %.3f)\n", p.name.c_str(), a.pos[0], a.pos[1], a.pos[2], b.pos[0], b.pos[1], b.pos[2]);
        }
    }
    return n;
}
