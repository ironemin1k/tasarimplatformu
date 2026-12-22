// normcheck - measures how far the vertex normals of an assembled car lean away from
// the faces they shade. A corner whose normal leans more than 25 degrees off its own
// triangle shades that triangle as if it were tilted; on the large triangles of glass
// and rolled panel edges this showed as teeth in the reflections along the pillars.
//
//   normcheck <kit.vkit> [body#]
//
// For every body: the factory car, all proportion sliders at their maximum and at their
// minimum, each at LOD0..3. Printed: bent corners on the outside (paint, glass, trim)
// as a share of their triangle area, and the count of such corners.
#include "../core/vehgen.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace vg;

struct Res { double bentArea = 0, area = 0; size_t bent = 0; };

static bool outside(const Material& m) {
    const std::string& n = m.name;
    if (m.role == R_PAINT || m.role == R_PAINT2 || m.role == R_GLASS) return true;
    for (const char* k : {"Chrome", "Plastic_Black", "Trim", "Grille", "Carbon", "Alu_"}) if (n.find(k) != std::string::npos) return true;
    return false;
}

static Res measure(const VehicleMesh& m, float limitDeg) {
    Res r;
    float cs = std::cos(limitDeg * 3.14159265f / 180.f);
    for (auto& p : m.parts)
        for (auto& sm : p.submeshes) {
            if (!outside(m.materials[sm.material])) continue;
            for (uint32_t i = 0; i + 2 < sm.indexCount; i += 3) {
                const Vertex* v[3];
                for (int k = 0; k < 3; ++k) v[k] = &p.verts[p.indices[sm.firstIndex + i + k]];
                float u[3], w[3];
                for (int a = 0; a < 3; ++a) { u[a] = v[1]->pos[a] - v[0]->pos[a]; w[a] = v[2]->pos[a] - v[0]->pos[a]; }
                float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
                float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (l < 1e-12f) continue;
                float area = 0.5f * l;
                for (int a = 0; a < 3; ++a) n[a] /= l;
                int bent = 0;
                for (int k = 0; k < 3; ++k) {
                    // double sided: a normal may point to either side of the face
                    float d = std::fabs(n[0] * v[k]->nrm[0] + n[1] * v[k]->nrm[1] + n[2] * v[k]->nrm[2]);
                    if (d < cs) ++bent;
                }
                r.area += area;
                r.bentArea += area * bent / 3.0;
                r.bent += bent;
            }
        }
    return r;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("normcheck <kit.vkit> [body#]\n"); return 1; }
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("%s\n", err.c_str()); return 1; }
    int b0 = argc > 2 ? std::atoi(argv[2]) : 0, b1 = argc > 2 ? b0 + 1 : kitBodyCount(*kit);
    float limit = getenv("NORM_LIMIT") ? float(std::atof(getenv("NORM_LIMIT"))) : 25.f;
    std::printf("bent corners (normal > %.0f deg off its triangle) on paint, glass and trim: share of area / count\n", limit);
    for (int b = b0; b < b1; ++b) {
        Spec f = factorySpec(*kit, b), hi = f, lo = f;
        for (int p : {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE, P_WHEEL_SIZE, P_TRACK}) { hi.q[p] = 255; lo.q[p] = 0; }
        std::printf("%-8s\n", kitBodyName(*kit, b));
        const char* names[3] = {"factory", "max    ", "min    "};
        const Spec* specs[3] = {&f, &hi, &lo};
        for (int s = 0; s < 3; ++s) {
            std::printf("   %s", names[s]);
            for (int lod = 0; lod < 4; ++lod) {
                GenOptions o; o.lod = lod;
                Res r = measure(assemble(*kit, *specs[s], o), limit);
                std::printf("  L%d %5.2f%% %6zu", lod, r.area > 0 ? 100.0 * r.bentArea / r.area : 0.0, r.bent);
            }
            std::printf("\n");
        }
        std::fflush(stdout);
    }
    return 0;
}
