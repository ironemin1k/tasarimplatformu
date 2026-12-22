// auxtest - runtime cabin / underbody / bays / sockets (core/vk_bodyaux) on every archetype.
//   auxtest [objdir] [refdir] [kit]
// objdir: one OBJ per body (mirrored half body + interior + underbody) for inspection.
// refdir: <slug>.auxref files written by a python reference dump of body_builder.py (front/rear points, tray_y,
//         arch outline, hubs, undertray outline, compute_bays) compared to the C++ port.
// kit:    valtorre.vkit; compares the headliner orientation with the Blender built kit.
#include "../core/vk_bodyaux.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
using namespace vg;
using namespace vg::gen;

static const char* kMats[] = {"Carpet", "Dash_Soft", "Screen_UI", "Leather_Main", "Leather_Secondary",
                              "Headliner_Alcantara", "Wheelhouse_Liner", "Undertray", "Plastic_Black_Satin"};
static int matIndex(const char* n) {
    for (int i = 0; i < 9; ++i)
        if (!std::strcmp(kMats[i], n)) return i;
    return -1;
}
static const char* kBayNames[BAY_COUNT] = {"BAY_HEADLAMP", "BAY_GRILLE", "BAY_BUMPER_F", "BAY_BUMPER_R", "BAY_TAILLAMP",
                                           "BAY_TAILBAR", "BAY_HOOD", "BAY_SPOILER_DECK", "BAY_SPOILER_ROOF", "BAY_MIRROR"};

static std::map<std::string, std::vector<double>> readRef(const std::string& path) {
    std::map<std::string, std::vector<double>> m;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream is(line);
        std::string tag, key;
        size_t n = 0;
        is >> tag >> key >> n;
        if (tag != "V") continue;
        std::vector<double> v(n);
        for (auto& x : v) is >> x;
        m[key] = v;
    }
    return m;
}

struct PartStats {
    size_t tris = 0, degenerate = 0, outside = 0, badIndex = 0, flippedNormals = 0, flippedTiny = 0;   // tiny: under 40 mm2; a handful sit unseen in the corners of the lining
    double volume = 0, maxOut = 0;   // signed volume, largest excursion outside the body box
};
static PartStats checkPart(const Part& p, const float bmin[3], const float bmax[3], float tol) {
    PartStats s;
    s.tris = p.indices.size() / 3;
    uint32_t covered = 0;
    for (size_t i = 0; i < p.submeshes.size(); ++i) {
        if (i && p.submeshes[i].material <= p.submeshes[i - 1].material) ++s.badIndex;
        if (p.submeshes[i].firstIndex != covered) ++s.badIndex;
        covered += p.submeshes[i].indexCount;
    }
    if (covered != p.indices.size()) ++s.badIndex;
    for (const Vertex& v : p.verts)
        for (int k = 0; k < 3; ++k) {
            s.maxOut = std::max({s.maxOut, double(bmin[k] - v.pos[k]), double(v.pos[k] - bmax[k])});
            if (!std::isfinite(v.pos[k]) || v.pos[k] < bmin[k] - tol || v.pos[k] > bmax[k] + tol) {
                ++s.outside;
                break;
            }
        }
    for (size_t t = 0; t + 2 < p.indices.size(); t += 3) {
        uint32_t ia = p.indices[t], ib = p.indices[t + 1], ic = p.indices[t + 2];
        if (ia >= p.verts.size() || ib >= p.verts.size() || ic >= p.verts.size()) { ++s.badIndex; continue; }
        const float *a = p.verts[ia].pos, *b = p.verts[ib].pos, *c = p.verts[ic].pos;
        double u[3] = {double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]};
        double w[3] = {double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
        double n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        double area = 0.5 * std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (!(area > 1e-10)) ++s.degenerate;
        double vn[3] = {0, 0, 0};
        for (uint32_t i : {ia, ib, ic})
            for (int k = 0; k < 3; ++k) vn[k] += p.verts[i].nrm[k];
        if (n[0] * vn[0] + n[1] * vn[1] + n[2] * vn[2] < 0) {
            if (area > 40e-6) std::printf("    flipped %.0f mm2 at %.3f %.3f %.3f\n", area * 1e6, (double(a[0]) + b[0] + c[0]) / 3, (double(a[1]) + b[1] + c[1]) / 3, (double(a[2]) + b[2] + c[2]) / 3);
            ++(area > 40e-6 ? s.flippedNormals : s.flippedTiny);
        }
        s.volume += (a[0] * (double(b[1]) * c[2] - double(b[2]) * c[1]) - a[1] * (double(b[0]) * c[2] - double(b[2]) * c[0]) +
                     a[2] * (double(b[0]) * c[1] - double(b[1]) * c[0])) / 6.0;
    }
    return s;
}

static void writeObj(const std::string& path, const HalfMesh& hm, const AuxResult& r) {
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return;
    size_t base = 1;
    std::fprintf(f, "o Body\n");
    for (const Vec3& p : hm.P) std::fprintf(f, "v %.5f %.5f %.5f\n", p.x, p.y, p.z);
    for (const Vec3& p : hm.P) std::fprintf(f, "v %.5f %.5f %.5f\n", -p.x, p.y, p.z);
    size_t n = hm.P.size();
    for (auto& t : hm.T) {
        std::fprintf(f, "f %zu %zu %zu\n", base + size_t(t[0]), base + size_t(t[1]), base + size_t(t[2]));
        std::fprintf(f, "f %zu %zu %zu\n", base + n + size_t(t[0]), base + n + size_t(t[2]), base + n + size_t(t[1]));
    }
    base += 2 * n;
    size_t nbase = 1;
    for (const Part* p : {&r.interior, &r.underbody}) {
        std::fprintf(f, "o %s\n", p->name.c_str());
        for (const Vertex& v : p->verts) std::fprintf(f, "v %.5f %.5f %.5f\n", v.pos[0], v.pos[1], v.pos[2]);
        for (const Vertex& v : p->verts) std::fprintf(f, "vn %.4f %.4f %.4f\n", v.nrm[0], v.nrm[1], v.nrm[2]);
        for (const Submesh& sm : p->submeshes) {
            std::fprintf(f, "g %s_%s\nusemtl %s\n", p->name.c_str(), kMats[sm.material], kMats[sm.material]);
            for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                size_t a = p->indices[i], b = p->indices[i + 1], c = p->indices[i + 2];
                std::fprintf(f, "f %zu//%zu %zu//%zu %zu//%zu\n", base + a, nbase + a, base + b, nbase + b, base + c, nbase + c);
            }
        }
        base += p->verts.size();
        nbase += p->verts.size();
    }
    std::fclose(f);
}

// bounding box and area of the triangles of one material (several parts)
struct MatBox {
    double mn[3] = {1e9, 1e9, 1e9}, mx[3] = {-1e9, -1e9, -1e9}, area = 0, quad[4][2] = {};
    void add(const Part& p, int mat) {
        for (const Submesh& sm : p.submeshes) {
            if (sm.material != mat) continue;
            for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                const float *a = p.verts[p.indices[i]].pos, *b = p.verts[p.indices[i + 1]].pos, *c = p.verts[p.indices[i + 2]].pos;
                for (const float* q : {a, b, c})
                    for (int k = 0; k < 3; ++k) mn[k] = std::min(mn[k], double(q[k])), mx[k] = std::max(mx[k], double(q[k]));
                double u[3] = {double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]};
                double w[3] = {double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
                double n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
                double ar = 0.5 * std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                area += ar;
                int qd = (a[2] > 0 ? 0 : 2) + (a[0] > 0 ? 0 : 1);
                quad[qd][std::fabs(n[0]) > 0.95 * 2 * ar ? 1 : 0] += ar;
            }
        }
    }
};

// mean normal y of the headliner triangles (area weighted), sign tells which side it faces
static double headlinerNy(const Part& p, int mat) {
    double ny = 0;
    for (const Submesh& sm : p.submeshes) {
        if (sm.material != mat) continue;
        for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
            const float *a = p.verts[p.indices[i]].pos, *b = p.verts[p.indices[i + 1]].pos, *c = p.verts[p.indices[i + 2]].pos;
            double u[3] = {double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]};
            double w[3] = {double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
            ny += 0.5 * (u[2] * w[0] - u[0] * w[2]);
        }
    }
    return ny;
}

int main(int argc, char** argv) {
    std::string objdir = argc > 1 ? argv[1] : "";
    std::string refdir = argc > 2 ? argv[2] : "";
    std::string kitpath = argc > 3 ? argv[3] : "";
    int bad = 0;
    struct Res {
        Design d;
        std::unique_ptr<Body> b;
        HalfMesh hm;
        AuxResult r, rLow;
        double msHalf = 0, msAux = 0, msLow = 0;
    };
    std::vector<Res> res(ARCHETYPE_COUNT);
    auto t0 = std::chrono::high_resolution_clock::now();
    {
        std::atomic<int> next{0};
        std::vector<std::thread> th;
        unsigned nt = std::max(1u, std::min(unsigned(ARCHETYPE_COUNT), std::thread::hardware_concurrency()));
        const bool verbose = std::getenv("AUXTEST_SEQ") != nullptr;   // one thread, progress on stderr
        if (verbose) nt = 1;
        for (unsigned t = 0; t < nt; ++t)
            th.emplace_back([&] {
                for (int a; (a = next++) < ARCHETYPE_COUNT;) {
                    Res& R = res[size_t(a)];
                    R.d = resolve(ARCHETYPES[a]);
                    R.b = std::make_unique<Body>(R.d);
                    auto q0 = std::chrono::high_resolution_clock::now();
                    if (verbose) std::fprintf(stderr, "[%s] half...\n", ARCHETYPES[a].slug);
                    R.hm = buildHalf(*R.b);
                    if (verbose) std::fprintf(stderr, "[%s] aux...\n", ARCHETYPES[a].slug);
                    auto q1 = std::chrono::high_resolution_clock::now();
                    R.r = buildAux(*R.b, R.hm, matIndex, 1.0);
                    auto q2 = std::chrono::high_resolution_clock::now();
                    R.rLow = buildAux(*R.b, R.hm, matIndex, 3.4);
                    auto q3 = std::chrono::high_resolution_clock::now();
                    R.msHalf = std::chrono::duration<double, std::milli>(q1 - q0).count();
                    R.msAux = std::chrono::duration<double, std::milli>(q2 - q1).count();
                    R.msLow = std::chrono::duration<double, std::milli>(q3 - q2).count();
                }
            });
        for (auto& t : th) t.join();
    }
    double wall = std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - t0).count();

    std::shared_ptr<Kit> kit;
    if (!kitpath.empty()) kit = loadKitFile(kitpath.c_str());

    for (int a = 0; a < ARCHETYPE_COUNT; ++a) {
        const Archetype& cfg = ARCHETYPES[a];
        Res& R = res[size_t(a)];
        const AuxResult& r = R.r;
        float bmin[3] = {1e9f, 1e9f, 1e9f}, bmax[3] = {-1e9f, -1e9f, -1e9f};
        for (const Vec3& p : R.hm.P) {
            float c[3] = {float(p.x), float(p.y), float(p.z)};
            for (int k = 0; k < 3; ++k) bmin[k] = std::min(bmin[k], c[k]), bmax[k] = std::max(bmax[k], c[k]);
        }
        bmin[0] = -bmax[0];
        const float tol = 0.02f;
        PartStats si = checkPart(r.interior, bmin, bmax, tol), su = checkPart(r.underbody, bmin, bmax, tol);
        PartStats sl = checkPart(R.rLow.interior, bmin, bmax, tol), sul = checkPart(R.rLow.underbody, bmin, bmax, tol);
        int errs = 0;
        for (const PartStats* s : {&si, &su, &sl, &sul}) errs += int(s->degenerate + s->outside + s->badIndex + s->flippedNormals + (s->flippedTiny > 8 ? s->flippedTiny : 0));
        // bays
        int bayErr = 0;
        for (int k = 0; k < BAY_COUNT; ++k) {
            const BayPatch& bp = r.bays[k];
            if (!bp.valid) ++bayErr;
            for (int iv = 0; iv < 5; ++iv)
                for (int iu = 0; iu < 5; ++iu) {
                    const float* n = bp.nrm[iv][iu];
                    if (std::fabs(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) - 1.f) > 1e-4f) ++bayErr;
                    for (int c = 0; c < 3; ++c)
                        if (!std::isfinite(bp.pos[iv][iu][c])) ++bayErr;
                }
        }
        if (!(r.bays[BAY_HEADLAMP].pos[2][2][0] > 0 && r.bays[BAY_HEADLAMP].nrm[2][2][2] > 0)) ++bayErr;
        if (!(r.bays[BAY_TAILLAMP].pos[2][2][0] > 0 && r.bays[BAY_TAILLAMP].nrm[2][2][2] < 0)) ++bayErr;
        int hubErr = 0;
        for (int i = 0; i < 4; i += 2)
            if (r.hubs[i][0] <= 0 || r.hubs[i + 1][0] != -r.hubs[i][0] || r.hubs[i + 1][1] != r.hubs[i][1] ||
                r.hubs[i + 1][2] != r.hubs[i][2])
                ++hubErr;
        if (!(r.hubs[0][2] > r.hubs[2][2])) ++hubErr;
        if (r.sockets.size() != 9) ++hubErr;
        std::printf("%-8s half %6.0f ms | aux %5.1f ms: interior %6zu tris (vol %.3f m3), underbody %5zu tris (vol %.4f m3)"
                    " | lod3.4 %4.1f ms: %5zu + %4zu tris | outside box %.1f / %.1f mm | errors %d bays %d hubs %d tiny flips %zu\n",
                    cfg.slug, R.msHalf, R.msAux, si.tris, si.volume, su.tris, su.volume, R.msLow, sl.tris, sul.tris,
                    1000 * si.maxOut, 1000 * su.maxOut, errs, bayErr, hubErr, si.flippedTiny + su.flippedTiny + sl.flippedTiny + sul.flippedTiny);
        if (errs || bayErr || hubErr) {
            ++bad;
            for (const PartStats* s : {&si, &su, &sl, &sul})
                std::printf("    degenerate %zu outside %zu badIndex %zu flippedNormals %zu (tiny %zu)\n", s->degenerate, s->outside,
                            s->badIndex, s->flippedNormals, s->flippedTiny);
        }
        if (!objdir.empty()) writeObj(objdir + "/" + cfg.slug + ".obj", R.hm, r);

        // ---- python reference
        if (!refdir.empty()) {
            auto ref = readRef(refdir + "/" + cfg.slug + ".auxref");
            if (!ref.empty() && !ref.count("host_BAY_MIRROR")) std::printf("    python reference incomplete\n");
            if (ref.count("host_BAY_MIRROR")) {
                const Body& b = *R.b;
                double eHub = 0, eTray = 0, eEx = 0, eArch = 0, eUt = 0, eRaw = 0, ePos = 0, eNrm = 0, eSt = 0;
                int hostBad = 0, nUt = 0, nUtRef = 0;
                const Design& d = R.d;
                eSt = std::fabs(ref["z_df"][0] - R.hm.st.z_df);
                eHub = std::max(std::fabs(ref["hubs"][0] - (b.X(b.zF, d.rf) - d.tuck_f - 0.5 * d.twf)),
                                std::fabs(ref["hubs"][1] - (b.X(b.zR, d.rr) - d.tuck_r - 0.5 * d.twr)));
                auto& tz = ref["tray_z"];
                for (size_t i = 0; i < tz.size(); ++i) eTray = std::max(eTray, std::fabs(ref["tray_y"][i] - auxTrayY(b, tz[i])));
                V3a ex = auxRearPoint(b, 0.52, 0.10);
                eEx = std::max({std::fabs(ex.x - ref["exhaust"][0]), std::fabs(ex.y - ref["exhaust"][1]), std::fabs(ex.z - ref["exhaust"][2])});
                for (int ax = 0; ax < 2; ++ax) {
                    auto pts = auxArchOutline(b, ax);
                    auto& rv = ref[ax ? "arch1" : "arch0"];
                    if (rv.size() != pts.size() * 2) { eArch = 1e9; continue; }
                    for (size_t i = 0; i < pts.size(); ++i)
                        eArch = std::max({eArch, std::fabs(pts[i].first - rv[2 * i]), std::fabs(pts[i].second - rv[2 * i + 1])});
                }
                {
                    auto pts = auxUndertrayOutline(b);
                    auto& rv = ref["undertray"];
                    nUt = int(pts.size()), nUtRef = int(rv.size() / 2);
                    if (rv.size() == pts.size() * 2)
                        for (size_t i = 0; i < pts.size(); ++i)
                            eUt = std::max({eUt, std::fabs(pts[i].first - rv[2 * i]), std::fabs(pts[i].second - rv[2 * i + 1])});
                    else
                        eUt = 1e9;
                }
                for (int k = 0; k < BAY_COUNT; ++k) {
                    double raw[5][5][3];
                    auxRawBayGrid(b, R.hm.st, k, raw);
                    auto& rr = ref[std::string("raw_") + kBayNames[k]];
                    auto& rp = ref[std::string("pos_") + kBayNames[k]];
                    auto& rn = ref[std::string("nrm_") + kBayNames[k]];
                    if (int(ref[std::string("host_") + kBayNames[k]][0]) != r.bays[k].hostKind) ++hostBad;
                    for (int iv = 0; iv < 5; ++iv)
                        for (int iu = 0; iu < 5; ++iu)
                            for (int c = 0; c < 3; ++c) {
                                size_t q = size_t((iv * 5 + iu) * 3 + c);
                                eRaw = std::max(eRaw, std::fabs(raw[iv][iu][c] - rr[q]));
                                ePos = std::max(ePos, std::fabs(double(r.bays[k].pos[iv][iu][c]) - rp[q]));
                                eNrm = std::max(eNrm, std::fabs(double(r.bays[k].nrm[iv][iu][c]) - rn[q]));
                            }
                }
                bool ok = eSt < 1e-12 && eHub < 1e-9 && eTray < 1e-9 && eEx < 1e-6 && eArch < 1e-9 && eUt < 1e-6 &&
                          eRaw < 1e-6 && ePos < 2e-5 && eNrm < 2e-5 && !hostBad;
                std::printf("    vs python: z_df %.1e hubs %.1e tray_y %.1e exhaust %.1e arch %.1e undertray(%d/%d pts) %.1e |"
                            " bays raw %.1e, final pos %.1e nrm %.1e (float32 + 5 decimals), host %s -> %s\n",
                            eSt, eHub, eTray, eEx, eArch, nUt, nUtRef, eUt, eRaw, ePos, eNrm, hostBad ? "BAD" : "ok",
                            ok ? "OK" : "MISMATCH");
                if (!ok) ++bad;
            }
        }
        // ---- the Blender built kit: which side does the headliner face?
        if (kit) {
            for (int i = 0; i < kitBodyCount(*kit); ++i) {
                if (std::strcmp(kitBodyName(*kit, i), cfg.name)) continue;
                Spec s = factorySpec(*kit, i);
                VehicleMesh vm = assemble(*kit, s);
                int hm = -1;
                for (size_t m = 0; m < vm.materials.size(); ++m)
                    if (vm.materials[m].name == "Headliner_Alcantara") hm = int(m);
                double kny = 0;
                for (const Part& p : vm.parts) kny += headlinerNy(p, hm);
                double myNy = headlinerNy(r.interior, matIndex("Headliner_Alcantara"));
                std::printf("    headliner faces (area weighted normal y): kit %+.3f, port %+.3f -> %s\n", kny, myNy,
                            (kny > 0) == (myNy > 0) ? "same side" : "DIFFERENT");
                for (const char* mn : {"Dash_Soft", "Screen_UI", "Leather_Main", "Headliner_Alcantara", "Wheelhouse_Liner", "Undertray", "Carpet"}) {
                    int km = -1;
                    for (size_t m = 0; m < vm.materials.size(); ++m)
                        if (vm.materials[m].name == mn) km = int(m);
                    MatBox kb, pb;
                    for (const Part& p : vm.parts) kb.add(p, km);
                    pb.add(r.interior, matIndex(mn));
                    pb.add(r.underbody, matIndex(mn));
                    double e = 0;
                    for (int k = 0; k < 3; ++k) e = std::max({e, std::fabs(kb.mn[k] - pb.mn[k]), std::fabs(kb.mx[k] - pb.mx[k])});
                    std::printf("      %-20s bbox max diff %.4f m, area kit %.3f port %.3f m2\n", mn, e, kb.area, pb.area);
                    if (!std::strcmp(mn, "Wheelhouse_Liner"))
                        for (int q = 0; q < 4; ++q)
                            std::printf("        liner %d: walls kit %.3f port %.3f, rest kit %.3f port %.3f\n", q, kb.quad[q][1],
                                        pb.quad[q][1], kb.quad[q][0], pb.quad[q][0]);
                }
            }
        }
    }
    std::printf("total wall %.1f s (%u threads), %s\n", wall,
                std::max(1u, std::min(unsigned(ARCHETYPE_COUNT), std::thread::hardware_concurrency())), bad ? "FAILED" : "all ok");
    return bad ? 2 : 0;
}
