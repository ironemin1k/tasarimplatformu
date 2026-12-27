// camtest.cpp - looks at a finished car from many places outside and counts the pixels where something of the cabin is met with no
// glass in front of it: a hole in a pillar, a gap one can look through, trim or a mirror foot that stands out through a pane.
// Window seals and dark strips do not count, nor what lies below the sills. An open car has no use for it.
//
//   camtest valtorre.vkit car.vveh [most, per mille] [picture.ppm]      LEAK_CELLS=1: also where they are;  LEAK_AT="view x y": what one ray meets
#include "../core/vehgen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
using namespace vg;
typedef std::array<double, 3> V3;
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    std::string err; auto kit = loadKitFile(argv[1], &err); Spec s; if (!kit || !loadSpecFile(argv[2], s, &err)) { std::printf("%s\n", err.c_str()); return 2; }
    const double most = argc > 3 ? std::atof(argv[3]) : .15; GenOptions o; o.runtimeBody = true; const VehicleMesh m = assemble(*kit, s, o);
    struct Tri { V3 p[3]; int part; }; std::vector<Tri> tris; std::vector<std::string> names;
    auto take = [&](const Part& p, const float* at, bool mirror) { for (auto& q : p.submeshes) { const Material& mt = m.materials[size_t(q.material)]; const bool gl = mt.opacity < .99f || mt.name.find("Glass") != std::string::npos || mt.name.find("Lens") != std::string::npos; names.push_back((gl ? "CAM " : "") + p.name + " / " + mt.name);
        for (uint32_t i = q.firstIndex; i + 2 < q.firstIndex + q.indexCount; i += 3) { Tri t; t.part = int(names.size()) - 1; for (int k = 0; k < 3; ++k) { const auto& v = p.verts[p.indices[i + uint32_t(mirror ? 2 - k : k)]]; t.p[k] = {(mirror ? -v.pos[0] : v.pos[0]) + at[0], v.pos[1] + at[1], v.pos[2] + at[2]}; } tris.push_back(t); } } };
    const float none[3] = {0, 0, 0}; for (auto& p : m.parts) take(p, none, false); for (auto& w : m.wheels) for (auto& p : w.front ? m.wheel : m.wheelRear) take(p, w.pos, w.leftSide);
    int askV = -1, askX = 0, askY = 0; if (const char* e = std::getenv("LEAK_AT")) std::sscanf(e, "%d %d %d", &askV, &askX, &askY);      // everything one ray meets
    const bool cells = std::getenv("LEAK_CELLS") != nullptr; std::map<std::string, size_t> cell;      // where the holes are, by part and place
    const int W = 640, H = 300; std::map<std::string, std::pair<size_t, V3>> who; size_t seen = 0, holes = 0; double worst = 0; int worstAt = 0; std::vector<uint8_t> best; int view = 0;
    for (double pitch : {.05, .30, .75}) for (int a = 0; a < 12; ++a, ++view) {
        const double yaw = (a + .37) * 2 * 3.14159265 / 12, cp = std::cos(pitch), sp = std::sin(pitch); const V3 f{-std::sin(yaw) * cp, -sp, -std::cos(yaw) * cp}, r{std::cos(yaw), 0, -std::sin(yaw)}, u{r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
        const double dist = 9, F = W * 1.75; const V3 eye{-f[0] * dist, .6 - f[1] * dist, -f[2] * dist}; const double up = u[1] < 0 ? -1 : 1;
        std::vector<float> zf(size_t(W * H), 1e9f), zb(size_t(W * H), 1e9f); std::vector<int> id(size_t(W * H), -1), idf(size_t(W * H), -1); std::vector<float> zg(size_t(W * H), 1e9f);
        for (auto& t : tris) {
            double x[3], y[3], z[3]; for (int k = 0; k < 3; ++k) { const V3 d{t.p[k][0] - eye[0], t.p[k][1] - eye[1], t.p[k][2] - eye[2]}; z[k] = d[0] * f[0] + d[1] * f[1] + d[2] * f[2]; x[k] = W / 2 + F * (d[0] * r[0] + d[2] * r[2]) / z[k]; y[k] = H / 2 - F * up * (d[0] * u[0] + d[1] * u[1] + d[2] * u[2]) / z[k]; }
            V3 e1, e2, c; for (int k = 0; k < 3; ++k) { e1[k] = t.p[1][k] - t.p[0][k]; e2[k] = t.p[2][k] - t.p[0][k]; c[k] = eye[k] - t.p[0][k]; } const bool front = c[0] * (e1[1] * e2[2] - e1[2] * e2[1]) + c[1] * (e1[2] * e2[0] - e1[0] * e2[2]) + c[2] * (e1[0] * e2[1] - e1[1] * e2[0]) > 0;
            const double A = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (std::fabs(A) < 1e-9) continue;
            const int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(W - 1, int(std::ceil(std::max({x[0], x[1], x[2]})))), y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(H - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
            for (int Y = y0; Y <= y1; ++Y) for (int X = x0; X <= x1; ++X) { const double px = X + .5, py = Y + .5, b = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / A, g = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / A; if (b < 0 || g < 0 || b + g > 1) continue; const float d = float(z[0] + b * (z[1] - z[0]) + g * (z[2] - z[0])); const size_t q = size_t(Y * W + X); if (names[size_t(t.part)].rfind("CAM ", 0) == 0) { if (d < zg[q]) zg[q] = d; continue; } if (front) { if (d < zf[q]) { zf[q] = d; idf[q] = t.part; } } else if (d < zb[q]) { zb[q] = d; id[q] = t.part; } }
        }
        std::vector<uint8_t> img(size_t(W * H * 3), 255); size_t n = 0, on = 0;
        for (size_t q = 0; q < zf.size(); ++q) { const bool car = zf[q] < 1e8f || zb[q] < 1e8f; if (!car) continue; ++on; const std::string fn = idf[q] >= 0 ? names[size_t(idf[q])] : std::string(); const double high = eye[1] + f[1] * zf[q] + (H / 2 - double(q / size_t(W)) - .5) / F * zf[q] * up * u[1];
            const bool hole = zf[q] < zb[q] && zg[q] > zf[q] && high > .45 && fn.rfind("Interior", 0) == 0 && fn.find("Dash_Rubber") == std::string::npos && fn.find("Panel_Gap") == std::string::npos; if (hole) { zb[q] = zf[q]; id[q] = idf[q]; ++n; auto& w = who[names[size_t(id[q])]]; const double X = (double(q % size_t(W)) + .5 - W / 2) / F * zb[q], Y = (H / 2 - double(q / size_t(W)) - .5) / F * zb[q] * up; V3 at; for (int k = 0; k < 3; ++k) at[size_t(k)] = eye[size_t(k)] + f[size_t(k)] * zb[q] + r[size_t(k)] * X + u[size_t(k)] * Y; if (!w.first++) w.second = at; if (cells) { char c[260]; std::snprintf(c, sizeof c, "%-44s %5.1f %5.1f %5.1f", names[size_t(id[q])].c_str(), std::fabs(std::round(at[0] * 10) / 10), std::round(at[1] * 10) / 10, std::round(at[2] * 5) / 5); ++cell[c]; static std::map<std::string, bool> told; if (std::getenv("LEAK_FROM") && !told[c]) { told[c] = true; std::printf("  %s <- %d %d %d\n", c, view, int(q % size_t(W)), int(q / size_t(W))); } } }
            const uint8_t g = uint8_t(std::clamp(230 - (std::min(zf[q], zb[q]) - 6.5) * 34, 40.0, 230.0)); img[q * 3] = hole ? 255 : g; img[q * 3 + 1] = hole ? 0 : g; img[q * 3 + 2] = hole ? 0 : g; }
        seen += on; holes += n; const double pm = 1000. * double(n) / double(std::max<size_t>(1, on)); if (pm > worst) { worst = pm; worstAt = view; best = img; }
        if (argc > 5) { FILE* fp = std::fopen((std::string(argv[4]) + std::to_string(view) + ".ppm").c_str(), "wb"); if (fp) { std::fprintf(fp, "P6 %d %d 255\n", W, H); std::fwrite(img.data(), 1, img.size(), fp); std::fclose(fp); } }
    }
    std::vector<std::pair<size_t, std::string>> l; for (auto& k : who) { char b[200]; std::snprintf(b, sizeof b, "%s  (%.2f %.2f %.2f)", k.first.c_str(), k.second.second[0], k.second.second[1], k.second.second[2]); l.push_back({k.second.first, b}); } std::sort(l.rbegin(), l.rend());
    const double all = 1000. * double(holes) / double(std::max<size_t>(1, seen)); std::printf("%s: %.2f per mille of the car shows its cabin without glass in front, worst view %d with %.2f\n", s.name, all, worstAt, worst); for (size_t i = 0; i < l.size() && i < 14; ++i) std::printf("  %6zu  %s\n", l[i].first, l[i].second.c_str());
    if (cells) { std::vector<std::pair<size_t, std::string>> q; for (auto& k : cell) q.push_back({k.second, k.first}); std::sort(q.rbegin(), q.rend()); for (size_t i = 0; i < q.size() && i < 60; ++i) std::printf("  %5zu  %s\n", q[i].first, q[i].second.c_str()); }
    if (askV >= 0) return 0; if (argc > 4 && !best.empty()) { FILE* fp = std::fopen((std::string(argv[4]) + ".ppm").c_str(), "wb"); if (fp) { std::fprintf(fp, "P6 %d %d 255\n", W, H); std::fwrite(best.data(), 1, best.size(), fp); std::fclose(fp); } }
    return all > most ? 1 : 0;
}
