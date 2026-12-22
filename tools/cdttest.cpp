// cdttest.cpp - tests for the constrained Delaunay triangulation and the chart mesher (core/vk_cdt.*)
#include "vk_cdt.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace vg::gen;

namespace {

int g_fail = 0, g_pass = 0;

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 2654435761ull + 1) {}
    double u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (double)(s >> 11) * (1.0 / 9007199254740992.0); }
    int i(int n) { return (int)(u() * n) % n; }
};

double nowMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

uint64_t ekey(int a, int b) { return ((uint64_t)(uint32_t)a << 32) | (uint32_t)b; }

double hullArea(std::vector<V2> p) {
    std::sort(p.begin(), p.end(), [](const V2& a, const V2& b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
    p.erase(std::unique(p.begin(), p.end(), [](const V2& a, const V2& b) { return a.x == b.x && a.y == b.y; }), p.end());
    if (p.size() < 3) return 0.0;
    std::vector<V2> h(2 * p.size());
    size_t k = 0;
    for (size_t i = 0; i < p.size(); ++i) {
        while (k >= 2 && orient2d(h[k - 2], h[k - 1], p[i]) <= 0) --k;
        h[k++] = p[i];
    }
    for (size_t i = p.size() - 1, t = k + 1; i > 0; --i) {
        while (k >= t && orient2d(h[k - 2], h[k - 1], p[i - 1]) <= 0) --k;
        h[k++] = p[i - 1];
    }
    h.resize(k - 1);
    double A = 0;
    for (size_t i = 0; i < h.size(); ++i) { const V2& a = h[i]; const V2& b = h[(i + 1) % h.size()]; A += a.x * b.y - a.y * b.x; }
    return 0.5 * A;
}

double polyArea(const std::vector<V2>& h) {
    double A = 0;
    for (size_t i = 0; i < h.size(); ++i) { const V2& a = h[i]; const V2& b = h[(i + 1) % h.size()]; A += a.x * b.y - a.y * b.x; }
    return 0.5 * A;
}

double segDist(V2 p, V2 a, V2 b) {
    double dx = b.x - a.x, dy = b.y - a.y, L2 = dx * dx + dy * dy;
    double t = L2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / L2 : 0.0;
    t = std::min(1.0, std::max(0.0, t));
    double ex = a.x + t * dx - p.x, ey = a.y + t * dy - p.y;
    return std::sqrt(ex * ex + ey * ey);
}

// Mesh validity: positive triangles, edge manifold with opposite orientation, constrained Delaunay property,
// constraints present and covering every input segment, every input point represented, full hull coverage.
bool validate(const char* name, const std::vector<V2>& pts, const std::vector<std::array<int, 2>>& edges, const CdtResult& R,
              double eps, bool verbose = true) {
    std::vector<std::string> errs;
    auto err = [&](const std::string& s) { if (errs.size() < 8) errs.push_back(s); else if (errs.size() == 8) errs.push_back("..."); };
    const int nv = (int)R.verts.size();
    std::unordered_map<uint64_t, int> de;   // directed edge -> tri*3+k
    de.reserve(R.tris.size() * 4);
    double area = 0;
    std::vector<char> used(nv, 0);
    for (size_t t = 0; t < R.tris.size(); ++t) {
        const auto& T = R.tris[t];
        for (int k = 0; k < 3; ++k) if (T[k] < 0 || T[k] >= nv) { err("bad index"); return false; }
        double o = orient2d(R.verts[T[0]], R.verts[T[1]], R.verts[T[2]]);
        if (!(o > 0)) err("non-positive triangle " + std::to_string(t));
        const V2& a = R.verts[T[0]]; const V2& b = R.verts[T[1]]; const V2& c = R.verts[T[2]];
        area += 0.5 * ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
        for (int k = 0; k < 3; ++k) {
            used[T[k]] = 1;
            uint64_t key = ekey(T[k], T[(k + 1) % 3]);
            if (!de.emplace(key, (int)(t * 3 + k)).second) err("directed edge used twice (overlap)");
        }
    }
    std::unordered_set<uint64_t> cset;
    for (const auto& e : R.cedges) {
        cset.insert(ekey(std::min(e[0], e[1]), std::max(e[0], e[1])));
        if (!de.count(ekey(e[0], e[1])) && !de.count(ekey(e[1], e[0]))) err("constrained edge is not a mesh edge");
    }
    int nbnd = 0;
    long long cdtChecks = 0;
    for (const auto& kv : de) {
        int a = (int)(kv.first >> 32), b = (int)(uint32_t)kv.first;
        auto it = de.find(ekey(b, a));
        if (it == de.end()) { ++nbnd; continue; }
        if (a > b) continue;
        if (cset.count(ekey(std::min(a, b), std::max(a, b)))) continue;
        const auto& T1 = R.tris[kv.second / 3];
        const auto& T2 = R.tris[it->second / 3];
        int d = T2[(it->second % 3 + 2) % 3];
        ++cdtChecks;
        if (incircle(R.verts[T1[0]], R.verts[T1[1]], R.verts[T1[2]], R.verts[d]) > 0) err("not constrained Delaunay at an edge");
    }
    double ha = hullArea(R.verts);
    if (std::fabs(area - ha) > 1e-9 * std::max(1.0, std::fabs(ha))) err("area " + std::to_string(area) + " != hull area " + std::to_string(ha));
    for (int v = 0; v < nv; ++v) if (!used[v]) { err("vertex " + std::to_string(v) + " not in any triangle"); break; }
    // input points
    if (R.outOf.size() != pts.size()) err("outOf size");
    else
        for (size_t i = 0; i < pts.size(); ++i) {
            int v = R.outOf[i];
            if (v < 0 || v >= nv) { err("input point without vertex"); break; }
            double dx = R.verts[v].x - pts[i].x, dy = R.verts[v].y - pts[i].y;
            if (!(dx * dx + dy * dy < eps * eps || (dx == 0 && dy == 0))) { err("input point moved more than eps"); break; }
        }
    // coverage of the input segments by chains of constrained edges
    std::vector<std::vector<int>> cadj(nv);
    for (const auto& e : R.cedges) { cadj[e[0]].push_back(e[1]); cadj[e[1]].push_back(e[0]); }
    double scale = 0;
    for (const V2& p : R.verts) scale = std::max(scale, std::max(std::fabs(p.x), std::fabs(p.y)));
    int missing = 0;
    std::vector<int> seen(nv, -1), q;
    for (size_t ei = 0; ei < edges.size(); ++ei) {
        int va = R.outOf[edges[ei][0]], vb = R.outOf[edges[ei][1]];
        if (va == vb) continue;
        V2 A = R.verts[va], B = R.verts[vb];
        double tol = 1e-9 * std::max(1.0, scale) + 2 * eps;
        q.clear(); q.push_back(va); seen[va] = (int)ei;
        bool found = false;
        for (size_t h = 0; h < q.size() && !found; ++h) {
            for (int w : cadj[q[h]]) {
                if (seen[w] == (int)ei) continue;
                if (segDist(R.verts[w], A, B) > tol) continue;
                seen[w] = (int)ei;
                if (w == vb) { found = true; break; }
                q.push_back(w);
            }
        }
        if (!found) ++missing;
    }
    if (missing) err(std::to_string(missing) + " input segments not covered by constrained edges");
    if (R.failedSegments) err(std::to_string(R.failedSegments) + " failed segment insertions");
    bool ok = errs.empty();
    if (verbose || !ok)
        std::printf("  [%s] %-44s verts %7d tris %7d cedges %6d bnd %5d cdt-checks %7lld\n", ok ? "ok" : "FAIL", name, nv,
                    (int)R.tris.size(), (int)R.cedges.size(), nbnd, cdtChecks);
    for (auto& e : errs) std::printf("        %s\n", e.c_str());
    if (ok) ++g_pass; else ++g_fail;
    return ok;
}

// triangles whose |orient2d| is below 1e-14 * scale^2 (zero-area slivers)
int tinyTris(const std::vector<V2>& v, const std::vector<std::array<int, 3>>& tris) {
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (const V2& p : v) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    double sc = std::max(x1 - x0, y1 - y0), lim = 1e-14 * sc * sc;
    int n = 0;
    for (const auto& t : tris) if (std::fabs(orient2d(v[t[0]], v[t[1]], v[t[2]])) < lim) ++n;
    return n;
}

void expect(bool c, const char* what) {
    if (c) ++g_pass;
    else { ++g_fail; std::printf("  [FAIL] %s\n", what); }
}

// polyline -> points + edges appended
void addPoly(std::vector<V2>& pts, std::vector<std::array<int, 2>>& edges, const std::vector<V2>& poly, bool closed) {
    int base = (int)pts.size();
    for (const V2& p : poly) pts.push_back(p);
    int n = (int)poly.size();
    for (int i = 0; i + 1 < n; ++i) edges.push_back({base + i, base + i + 1});
    if (closed && n > 2) edges.push_back({base + n - 1, base});
}

std::vector<V2> circle(V2 c, double r, double h) {
    int n = std::max(8, (int)std::ceil(2 * 3.141592653589793 * r / h));
    std::vector<V2> out;
    for (int i = 0; i < n; ++i) { double t = 2 * 3.141592653589793 * i / n; out.push_back({c.x + r * std::cos(t), c.y + r * std::sin(t)}); }
    return out;
}

std::vector<V2> squareLattice(int nx, int ny, double h) {
    std::vector<V2> p;
    for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) p.push_back({i * h, j * h});
    return p;
}
std::vector<V2> staggered(int nx, int ny, double h) {
    std::vector<V2> p;
    double hr = h * 0.8660254;
    for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) p.push_back({i * h + ((j & 1) ? 0.5 * h : 0.0), j * hr});
    return p;
}

// ------------------------------------------------------------------------------------------------------
void testPredicates() {
    std::printf("predicates\n");
    // collinear points that floating point gets wrong
    int bad = 0;
    for (int i = 0; i < 2000; ++i) {
        double x = 0.5 + i * 1e-17;
        V2 a{12, 12}, b{24, 24}, c{x, x};
        if (orient2d(a, b, c) != 0) ++bad;
    }
    expect(bad == 0, "orient2d exact zero on collinear points");
    // cocircular lattice points
    bad = 0;
    for (int i = 0; i < 500; ++i) {
        double h = 0.024, x0 = i * h, y0 = (i % 37) * h;
        V2 a{x0, y0}, b{x0 + h, y0}, c{x0 + h, y0 + h}, d{x0, y0 + h};
        double s = incircle(a, b, c, d);
        // the exact answer depends on the rounded coordinates; verify consistency under rotation of a,b,c
        double s2 = incircle(b, c, a, d), s3 = incircle(c, a, b, d);
        if ((s > 0) != (s2 > 0) || (s > 0) != (s3 > 0) || (s < 0) != (s2 < 0) || (s < 0) != (s3 < 0)) ++bad;
    }
    expect(bad == 0, "incircle sign consistent under rotation");
    expect(incircle({0, 0}, {1, 0}, {1, 1}, {0, 1}) == 0, "incircle exact zero on unit square");
    expect(incircle({0, 0}, {1, 0}, {0, 1}, {0.25, 0.25}) > 0, "incircle inside");
    expect(incircle({0, 0}, {1, 0}, {0, 1}, {2, 2}) < 0, "incircle outside");
    // tiny perturbations must be detected
    expect(incircle({0, 0}, {1, 0}, {1, 1}, {0, 1 + 1e-15}) < 0, "incircle tiny outside");
    expect(incircle({0, 0}, {1, 0}, {1, 1}, {1e-16, 1}) > 0, "incircle tiny inside");
    std::printf("  predicates done\n");
}

void testRandom() {
    Rng r(1);
    std::vector<V2> pts;
    for (int i = 0; i < 20000; ++i) pts.push_back({r.u(), r.u()});
    std::vector<std::array<int, 2>> e;
    double t0 = nowMs();
    CdtResult R = cdt(pts, e);
    double t1 = nowMs();
    validate("random 20k points", pts, e, R, 1e-7);
    std::printf("        time %.2f ms\n", t1 - t0);
    for (int i = 0; i < 300; ++i) e.push_back({r.i(20000), r.i(20000)});
    t0 = nowMs();
    R = cdt(pts, e);
    t1 = nowMs();
    validate("random 20k + 300 long crossing segments", pts, e, R, 1e-7);
    std::printf("        time %.2f ms (%d intersection vertices)\n", t1 - t0, (int)R.verts.size() - 20000);
}

void testLattices() {
    {
        auto pts = squareLattice(300, 300, 0.024);
        std::vector<std::array<int, 2>> e;
        double t0 = nowMs();
        CdtResult R = cdt(pts, e);
        double t1 = nowMs();
        validate("square lattice 300x300 (cocircular)", pts, e, R, 1e-7);
        std::printf("        time %.2f ms\n", t1 - t0);
    }
    {
        auto pts = squareLattice(200, 200, 1.0);   // exactly representable, exactly cocircular
        std::vector<std::array<int, 2>> e;
        CdtResult R = cdt(pts, e);
        validate("integer lattice 200x200", pts, e, R, 1e-7);
    }
    {
        auto pts = staggered(300, 300, 0.024);
        std::vector<std::array<int, 2>> e;
        double t0 = nowMs();
        CdtResult R = cdt(pts, e);
        double t1 = nowMs();
        validate("staggered lattice 300x300", pts, e, R, 1e-7);
        std::printf("        time %.2f ms\n", t1 - t0);
    }
}

void testLatticeConstraints() {
    auto pts = staggered(200, 230, 0.024);       // 4.8 x 4.78
    std::vector<std::array<int, 2>> e;
    addPoly(pts, e, circle({2.4, 2.4}, 1.5, 0.006), true);
    addPoly(pts, e, circle({1.7, 2.0}, 0.6, 0.012), true);
    addPoly(pts, e, resamplePolyline({{0.1, 0.3}, {4.6, 4.2}}, 0.012), false);
    addPoly(pts, e, resamplePolyline({{0.2, 4.5}, {4.5, 0.4}}, 0.012), false);
    addPoly(pts, e, resamplePolyline({{0.05, 2.41}, {4.7, 2.39}}, 0.012), false);
    addPoly(pts, e, resamplePolyline({{2.401, 0.05}, {2.399, 4.7}, {0.3, 4.7}}, 0.012), false);
    double t0 = nowMs();
    CdtResult R = cdt(pts, e);
    double t1 = nowMs();
    validate("lattice + dense circles + crossing lines", pts, e, R, 1e-7);
    std::printf("        time %.2f ms, %d constraint segments\n", t1 - t0, (int)e.size());
}

void testThroughVertices() {
    // integer lattice (exact): constraints run exactly through lattice points, overlap, cross at points and between
    std::vector<V2> pts = squareLattice(100, 100, 0.5);
    auto id = [](int i, int j) { return j * 100 + i; };
    std::vector<std::array<int, 2>> e;
    e.push_back({id(0, 0), id(99, 99)});          // through every diagonal point
    e.push_back({id(0, 99), id(99, 0)});          // crosses the first at a lattice point region
    e.push_back({id(0, 10), id(99, 43)});         // slope 1/3: through every third column point
    e.push_back({id(5, 50), id(90, 50)});         // along a row
    e.push_back({id(20, 50), id(70, 50)});        // overlapping the previous one
    e.push_back({id(50, 0), id(50, 99)});         // along a column, crossing at (50,50)
    e.push_back({id(1, 2), id(98, 97)});          // crosses others between points
    e.push_back({id(3, 0), id(4, 99)});           // steep, crosses rows between points
    e.push_back({id(0, 37), id(99, 38)});
    Rng r(7);
    for (int k = 0; k < 200; ++k) e.push_back({id(r.i(100), r.i(100)), id(r.i(100), r.i(100))});
    double t0 = nowMs();
    CdtResult R = cdt(pts, e);
    double t1 = nowMs();
    validate("constraints through lattice points (exact)", pts, e, R, 1e-7);
    std::printf("        time %.2f ms, %d intersection vertices\n", t1 - t0, (int)R.verts.size() - 10000);
    // same with inexact (0.024) coordinates: lines pass within rounding error of points
    std::vector<V2> p2 = squareLattice(100, 100, 0.024);
    R = cdt(p2, e);
    validate("constraints through lattice points (0.024)", p2, e, R, 1e-7);
    // eps = 0: no merging/snapping at all
    R = cdt(p2, e, 0.0);
    validate("constraints through lattice points (eps 0)", p2, e, R, 0.0);
}

// Straight constrained polylines with many collinear points (through lattice points), exact and perturbed by
// 1e-12: no output triangle may be (nearly) flat.
void testCollinearConstraints() {
    const double h = 0.024, hr = h * 0.8660254;
    for (int variant = 0; variant < 3; ++variant) {
        auto pts = staggered(150, 170, h);
        std::vector<std::array<int, 2>> e;
        Rng r(11);
        double pert = variant == 1 ? 1e-12 : 0.0;
        auto jit = [&](V2 p) { return V2{p.x + pert * (2 * r.u() - 1), p.y + pert * (2 * r.u() - 1)}; };
        std::vector<V2> l1, l2, l3, l4;
        for (int k = 0; k <= 1100; ++k) l1.push_back(jit({30 * h, 0.1 + 0.003 * k}));             // vertical, through even-row lattice points
        for (int k = 0; k <= 800; ++k) l2.push_back(jit({0.05 + 0.004 * k, 60 * hr}));            // along a lattice row
        for (int k = 0; k <= 700; ++k) l3.push_back(jit({0.2 + 0.0035 * k, 0.3 + 0.0035 * k}));    // diagonal, crosses both
        for (int k = 0; k <= 300; ++k) l4.push_back(jit({51 * h, 1.0 + 0.004 * k}));             // a second vertical line ...
        for (int k = 0; k <= 300; ++k) l4.push_back(jit({51 * h, 1.0 + 0.004 * 300 - 0.002 - 0.004 * k}));   // ... folding back on itself
        addPoly(pts, e, l1, false); addPoly(pts, e, l2, false); addPoly(pts, e, l3, false); addPoly(pts, e, l4, false);
        double eps = variant == 2 ? 0.0 : 1e-7;
        CdtResult R = cdt(pts, e, eps);
        const char* nm = variant == 0 ? "collinear constrained polylines" : variant == 1 ? "collinear polylines perturbed 1e-12" : "collinear constrained polylines (eps 0)";
        validate(nm, pts, e, R, eps);
        int tiny = tinyTris(R.verts, R.tris);
        if (tiny) std::printf("        %d flat triangles\n", tiny);
        expect(tiny == 0, "no flat triangles along straight constraints");
    }
    // the same inside a chart (lattice points kept close to the lines, as with a small local spacing)
    for (int variant = 0; variant < 2; ++variant) {
        Chart ch;
        ch.setBoundary({{0, 0}, {2, 0}, {2, 1}, {0, 1}});
        ch.mapFn = [](const V2* uv, size_t n, V3d* out) { for (size_t i = 0; i < n; ++i) out[i] = V3d{uv[i].x, uv[i].y, 0.0}; };
        Rng r(5);
        double pert = variant ? 1e-12 : 0.0;
        std::vector<V2> l;
        for (int k = 0; k <= 300; ++k) l.push_back({-0.32325 + 1.0 + pert * (2 * r.u() - 1), 0.05 + 0.003 * k});
        ch.addLine(l, false, {}, false);
        ch.pointsFn = [](std::vector<V2>& G, std::vector<double>& sp) {
            for (int i = 0; i <= 400; ++i)
                for (int j = 0; j <= 250; ++j) { G.push_back({i * 0.005, j * 0.004}); sp.push_back(0.004); }
            for (int j = 0; j <= 250; ++j) { G.push_back({-0.32325 + 1.0, 0.0013 + j * 0.004}); sp.push_back(0.004); }   // on the line
        };
        ch.build();
        int tiny = tinyTris(ch.uv, ch.tris);
        bool ok = tiny == 0 && ch.failedSegments == 0;
        std::printf("  [%s] chart: straight line%-31s verts %7d tris %7d flat %d\n", ok ? "ok" : "FAIL", variant ? " perturbed 1e-12" : "",
                    (int)ch.uv.size(), (int)ch.tris.size(), tiny);
        expect(ok, "chart: no flat triangles on a straight line");
    }
}

void testNearDuplicates() {
    Rng r(3);
    std::vector<V2> pts;
    const int n = 5000;
    for (int i = 0; i < n; ++i) pts.push_back({r.u(), r.u()});
    for (int i = 0; i < n; ++i) {
        double a = r.u() * 6.283185307179586;
        pts.push_back({pts[i].x + 1e-9 * std::cos(a), pts[i].y + 1e-9 * std::sin(a)});
    }
    std::vector<std::array<int, 2>> e;
    for (int k = 0; k < 100; ++k) { int i = r.i(n); int j = r.i(n); e.push_back({i, j + n}); }   // endpoints on duplicates
    // a polyline whose samples are 1e-9 apart from lattice-like points
    CdtResult R = cdt(pts, e);
    validate("near duplicates (1e-9 apart, eps 1e-7)", pts, e, R, 1e-7);
    int inter = 0;
    for (int o : R.origOf) if (o < 0) ++inter;
    expect((int)R.verts.size() - inter == n, "near duplicates merged to one vertex each");
    bool firstIdx = true;
    for (int i = 0; i < n; ++i) if (R.origOf[R.outOf[i]] != i || R.outOf[i + n] != R.outOf[i]) firstIdx = false;
    expect(firstIdx, "merged vertex reports its first input index");
    // exact duplicates and collinear degeneracies
    std::vector<V2> p2 = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 0}, {1, 0}, {1.5, 1}, {1.5, -1}, {1.5, 0}, {1.5, 0}};
    std::vector<std::array<int, 2>> e2 = {{0, 3}, {6, 7}, {4, 5}};
    R = cdt(p2, e2);
    validate("exact duplicates + collinear constraints", p2, e2, R, 1e-7);
    // collinear points inserted before the first triangle exists
    std::vector<V2> p3;
    for (int i = 0; i < 50; ++i) p3.push_back({i * 0.1, i * 0.05});
    p3.push_back({1, 3});
    p3.push_back({2, -3});
    R = cdt(p3, {});
    validate("collinear prefix", p3, {}, R, 1e-7);
}

// ------------------------------------------------------------------------------------------------------
bool checkChart(const char* name, const Chart& ch, bool warped) {
    std::vector<std::string> errs;
    auto err = [&](const std::string& s) { if (errs.size() < 8) errs.push_back(s); };
    const int nv = (int)ch.uv.size();
    if (ch.P.size() != ch.uv.size() || ch.N.size() != ch.uv.size() || ch.labels.size() != ch.tris.size()) err("output sizes");
    std::unordered_map<uint64_t, int> de;
    double area = 0;
    std::vector<char> used(nv, 0);
    for (size_t t = 0; t < ch.tris.size(); ++t) {
        const auto& T = ch.tris[t];
        const V2& a = ch.uv[T[0]]; const V2& b = ch.uv[T[1]]; const V2& c = ch.uv[T[2]];
        if (!(orient2d(a, b, c) > 0)) err("non-positive triangle in uv");
        area += 0.5 * ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
        for (int k = 0; k < 3; ++k) {
            used[T[k]] = 1;
            if (!de.emplace(ekey(T[k], T[(k + 1) % 3]), (int)t).second) err("directed edge twice");
        }
    }
    for (int v = 0; v < nv; ++v) if (!used[v]) { err("unused vertex kept"); break; }
    if (int tiny = tinyTris(ch.uv, ch.tris)) err(std::to_string(tiny) + " flat triangles in uv");
    int nbnd = 0;
    for (const auto& kv : de) if (!de.count(ekey((int)(uint32_t)kv.first, (int)(kv.first >> 32)))) ++nbnd;
    double pa = polyArea(ch.boundary);
    if (std::fabs(area - std::fabs(pa)) > 1e-9) err("area " + std::to_string(area) + " != boundary area " + std::to_string(pa));
    if (nbnd != (int)ch.boundary.size()) err("mesh boundary edges " + std::to_string(nbnd) + " != boundary samples " + std::to_string(ch.boundary.size()));
    if (ch.failedSegments) err("failed segments");
    // exact seam positions, bit for bit
    int nexact = 0, found = 0, bitsOk = 0;
    for (size_t i = 0; i < ch.boundary.size(); ++i) {
        if (!ch.boundaryExact[i]) continue;
        ++nexact;
        V2 q = ch.boundary[i];
        int best = -1; double bd = 1e300;
        for (int v = 0; v < nv; ++v) {
            double d = std::hypot(ch.uv[v].x - q.x, ch.uv[v].y - q.y);
            if (d < bd) { bd = d; best = v; }
        }
        if (best >= 0 && bd < (warped ? 1e-9 : 0.0) + 1e-300) {
            ++found;
            if (std::memcmp(&ch.P[best], &*ch.boundaryExact[i], sizeof(V3d)) == 0) ++bitsOk;
        }
    }
    if (found != nexact) err("exact seam points missing: " + std::to_string(nexact - found));
    if (bitsOk != nexact) err("exact seam positions not bit-identical: " + std::to_string(nexact - bitsOk));
    bool ok = errs.empty();
    std::printf("  [%s] %-44s verts %7d tris %7d seam %d/%d exact\n", ok ? "ok" : "FAIL", name, nv, (int)ch.tris.size(), bitsOk, nexact);
    for (auto& e : errs) std::printf("        %s\n", e.c_str());
    if (ok) ++g_pass; else ++g_fail;
    return ok;
}

void setupChart(Chart& ch) {
    const double hc = ch.hc;
    // rectangle [0,2]x[0,1] with a wheel arch (semicircle r=0.3 at (1,0)) cut out of the bottom edge
    std::vector<V2> bnd;
    std::vector<std::optional<V3d>> ex;
    auto seg = [&](V2 a, V2 b, bool exact) {
        int n = std::max(1, (int)std::ceil(std::hypot(b.x - a.x, b.y - a.y) / hc));
        for (int k = 0; k < n; ++k) {
            double f = (double)k / n;
            V2 p{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f};
            bnd.push_back(p);
            if (exact) ex.push_back(V3d{p.x + 1e-3, p.y, 0.05 + 0.25 * p.x * p.x});   // differs from mapFn on purpose
            else ex.push_back(std::nullopt);
        }
    };
    seg({0, 0}, {0.7, 0}, false);
    int na = (int)std::ceil(3.141592653589793 * 0.3 / hc);
    for (int k = 0; k < na; ++k) {
        double t = 3.141592653589793 * (1.0 - (double)k / na);
        bnd.push_back({1.0 + 0.3 * std::cos(t), 0.3 * std::sin(t)});
        ex.push_back(std::nullopt);
    }
    seg({1.3, 0}, {2, 0}, false);
    seg({2, 0}, {2, 1}, false);
    seg({2, 1}, {0, 1}, true);        // exact seam along the top edge
    seg({0, 1}, {0, 0}, false);
    ch.setBoundary(bnd, ex);
    ch.mapFn = [](const V2* uv, size_t n, V3d* out) {
        for (size_t i = 0; i < n; ++i) out[i] = V3d{uv[i].x, uv[i].y, 0.1 * std::sin(3 * uv[i].x) * std::cos(2 * uv[i].y)};
    };
    ch.normalFn = [](const V2* uv, size_t n, V3d* out) {
        for (size_t i = 0; i < n; ++i) {
            double dx = 0.3 * std::cos(3 * uv[i].x) * std::cos(2 * uv[i].y), dy = -0.2 * std::sin(3 * uv[i].x) * std::sin(2 * uv[i].y);
            double l = std::sqrt(dx * dx + dy * dy + 1);
            out[i] = V3d{-dx / l, -dy / l, 1 / l};
        }
    };
    ch.labelFn = [](const V2* c, size_t n, int* lab) { for (size_t i = 0; i < n; ++i) lab[i] = c[i].x > 1.5 ? 1 : 0; };
    // a window outline (feature line) and the window region
    std::vector<V2> win = {{0.3, 0.5}, {0.85, 0.5}, {0.8, 0.85}, {0.35, 0.85}};
    ch.addLine(win, true);
    ch.addRegion(2, win);
    // an open shut line crossing the window outline and touching nothing else
    ch.addLine({{0.6, 0.3}, {0.6, 0.95}}, false);
}

void testChart() {
    for (int variant = 0; variant < 3; ++variant) {
        Chart ch;
        setupChart(ch);
        const char* name = "chart: notch + seam + window + region";
        if (variant == 1) {
            name = "chart: same with warp";
            ch.warpFwd = [](V2 p) { return V2{p.x, p.y * (1.0 + 0.5 * p.x)}; };
            ch.warpBack = [](V2 p) { return V2{p.x, p.y / (1.0 + 0.5 * p.x)}; };
        }
        if (variant == 2) {
            name = "chart: points_fn rows + stagger axis 1";
            ch.pointsFn = [](std::vector<V2>& G, std::vector<double>& sp) {
                for (double z = 0.01; z < 2.0; z += 0.02)
                    for (double v = 0.0; v < 1.0; v += 0.012 + 0.012 * v) { G.push_back({z, v}); sp.push_back(0.012 + 0.012 * v); }
            };
            ch.addExtraPoint({1.7, 0.5});
        }
        double t0 = nowMs();
        ch.build(variant == 2 ? 1 : 0);
        double t1 = nowMs();
        bool ok = checkChart(name, ch, variant == 1);
        std::printf("        build %.2f ms\n", t1 - t0);
        if (!ok) continue;
        // labels: region first, then label_fn
        int badLab = 0;
        for (size_t t = 0; t < ch.tris.size(); ++t) {
            const auto& T = ch.tris[t];
            V2 c{(ch.uv[T[0]].x + ch.uv[T[1]].x + ch.uv[T[2]].x) / 3, (ch.uv[T[0]].y + ch.uv[T[1]].y + ch.uv[T[2]].y) / 3};
            int want = pip(c, ch.regions[0].second) ? 2 : (c.x > 1.5 ? 1 : 0);
            if (ch.labels[t] != want) ++badLab;
            if (!pip(c, ch.boundary)) ++badLab;
        }
        expect(badLab == 0, "chart labels / triangles inside the boundary");
        // mapped positions and normals for non-seam vertices
        int badP = 0;
        for (size_t v = 0; v < ch.uv.size(); ++v) {
            if (std::fabs(ch.uv[v].y - 1.0) < 1e-12) continue;
            V3d want{ch.uv[v].x, ch.uv[v].y, 0.1 * std::sin(3 * ch.uv[v].x) * std::cos(2 * ch.uv[v].y)};
            if (std::memcmp(&want, &ch.P[v], sizeof(V3d)) != 0) ++badP;
            if (std::fabs(ch.N[v].z) < 0.5) ++badP;
        }
        expect(badP == 0, "chart mapped positions / normals");
        // no triangle crosses the window outline: every window sample is a vertex and the window edges are mesh edges
        int lab2 = 0;
        for (int l : ch.labels) if (l == 2) ++lab2;
        double wa = 0;
        for (size_t t = 0; t < ch.tris.size(); ++t)
            if (ch.labels[t] == 2) {
                const auto& T = ch.tris[t];
                const V2& a = ch.uv[T[0]]; const V2& b = ch.uv[T[1]]; const V2& c = ch.uv[T[2]];
                wa += 0.5 * ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
            }
        double wantA = polyArea(ch.regions[0].second);
        expect(lab2 > 0 && std::fabs(wa - wantA) < (variant == 1 ? 1e-3 : 1e-9), "window region tiled exactly by its triangles");
    }
}

void testTiming() {
    std::printf("timing (Release, single thread)\n");
    for (int big = 0; big < 2; ++big) {
        int nx = big ? 450 : 142, ny = big ? 445 : 141;
        double h = 0.024;
        auto pts = staggered(nx, ny, h);
        int nlat = (int)pts.size();
        std::vector<std::array<int, 2>> e;
        double W = nx * h, H = ny * h * 0.866;
        addPoly(pts, e, circle({W * 0.5, H * 0.5}, std::min(W, H) * 0.35, big ? 0.012 : 0.012), true);
        addPoly(pts, e, resamplePolyline({{0.1, 0.2}, {W - 0.1, H - 0.3}}, 0.012), false);
        addPoly(pts, e, resamplePolyline({{0.1, H - 0.2}, {W - 0.2, 0.25}}, 0.012), false);
        addPoly(pts, e, resamplePolyline({{0.05, H * 0.37}, {W - 0.05, H * 0.37}}, 0.012), false);
        double best = 1e300, bestP = 1e300;
        CdtResult R;
        for (int rep = 0; rep < (big ? 3 : 10); ++rep) {
            double t0 = nowMs();
            R = cdt(pts, e);
            double t1 = nowMs();
            best = std::min(best, t1 - t0);
            std::vector<std::array<int, 2>> none;
            t0 = nowMs();
            CdtResult R2 = cdt(pts, none);
            t1 = nowMs();
            bestP = std::min(bestP, t1 - t0);
        }
        char nm[96];
        std::snprintf(nm, sizeof nm, "timing %dk lattice + %d segments", nlat / 1000, (int)e.size());
        validate(nm, pts, e, R, 1e-7);
        std::printf("        %d points: points only %.1f ms, with %d constraint segments %.1f ms (best of reps)\n", (int)pts.size(), bestP,
                    (int)e.size(), best);
    }
    // a realistic chart
    double best = 1e300;
    for (int rep = 0; rep < 5; ++rep) {
        Chart c2;
        c2.h = 0.012; c2.hc = 0.006;
        setupChart(c2);
        double t0 = nowMs();
        c2.build();
        best = std::min(best, nowMs() - t0);
        if (rep == 0) checkChart("chart h=0.012", c2, false);
    }
    std::printf("        chart h=0.012 build %.2f ms\n", best);
}

} // namespace

int main() {
    double t0 = nowMs();
    testPredicates();
    std::printf("cdt\n");
    testRandom();
    testLattices();
    testLatticeConstraints();
    testThroughVertices();
    testCollinearConstraints();
    testNearDuplicates();
    std::printf("chart\n");
    testChart();
    testTiming();
    std::printf("\n%s: %d passed, %d failed (%.1f s)\n", g_fail ? "FAILED" : "ALL OK", g_pass, g_fail, (nowMs() - t0) / 1000.0);
    return g_fail ? 1 : 0;
}
