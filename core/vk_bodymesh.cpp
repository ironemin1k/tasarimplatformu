// vk_bodymesh.cpp - half body mesh: charts, seams, feature lines and labels.
// Port of tools/blender_gen/body_mesh.py + body_features.py. Comments that explain *why* a construction is the way
// it is live in the Python originals; here only what differs from them is noted.
#include "vk_bodymesh.h"
#include "vk_cdt.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <functional>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>

namespace vg::gen {

namespace {

const double kPi = 3.14159265358979323846;
using std::vector;

// ------------------------------------------------------------------------------------------ small helpers
// Worker threads that stay alive between calls: starting fifteen threads for every small loop cost more than the loop.
// The caller always works too and takes back what no worker has started, so nested and concurrent calls cannot block.
class Pool {
    struct Job { std::function<void()> work; int open = 0, running = 0; };
    std::mutex m_;
    std::condition_variable wake_, done_;
    std::deque<Job*> q_;
    Pool() {
        unsigned hw = std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
        // Leave headroom for rendering, input and the driver while a car is being rebuilt.
        if (hw >= 4) --hw;
        for (unsigned t = 1; t < hw; ++t) std::thread([this] { loop(); }).detach();
        helpers = int(hw) - 1;
    }
    void loop() {
        std::unique_lock<std::mutex> l(m_);
        for (;;) {
            wake_.wait(l, [&] { return !q_.empty(); });
            Job* j = q_.front();
            if (--j->open == 0) q_.pop_front();
            ++j->running;
            l.unlock(); j->work(); l.lock();
            if (--j->running == 0) done_.notify_all();
        }
    }
public:
    int helpers = 0;
    static Pool& get() { static Pool* p = new Pool; return *p; }   // never destroyed: its threads end with the program
    void run(int extra, std::function<void()> work) {
        Job j; j.work = std::move(work); j.open = std::min(extra, helpers);
        if (j.open > 0) {
            { std::lock_guard<std::mutex> l(m_); q_.push_back(&j); }
            wake_.notify_all();
        }
        j.work();
        std::unique_lock<std::mutex> l(m_);
        if (j.open > 0) { q_.erase(std::find(q_.begin(), q_.end(), &j)); j.open = 0; }
        done_.wait(l, [&] { return j.running == 0; });
    }
};

template <class F>
void parallelFor(int n, F&& fn, int serialBelow = 64) {
    if (n < serialBelow || n < 2) { for (int i = 0; i < n; ++i) fn(i); return; }
    std::atomic<int> next{0};
    Pool::get().run(n - 1, [&] { for (int i; (i = next.fetch_add(1)) < n;) fn(i); });
}

// The same for many cheap items: handed out in blocks of 32.
template <class F>
void parallelBlocks(size_t n, F&& fn) {
    parallelFor(int((n + 31) / 32), [&](int b) { for (size_t i = size_t(b) * 32, e = std::min(n, i + 32); i < e; ++i) fn(i); }, 4);
}

double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }

vector<double> arange(double a, double b, double step) {
    long n = long(std::ceil((b - a) / step));
    vector<double> o(size_t(std::max(0L, n)));
    for (size_t i = 0; i < o.size(); ++i) o[i] = a + double(i) * step;
    return o;
}

double interp(double x, const vector<double>& xp, const vector<double>& fp) { return np_interp(x, xp, fp); }

V3d toV3(const Vec3& p) { return {p.x, p.y, p.z}; }
Vec3 toVec(const V3d& p) { return {p.x, p.y, p.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double norm(Vec3 a) { return std::sqrt(dot(a, a)); }
Vec3 crossUnit(Vec3 a, Vec3 b) {
    Vec3 n = cross(a, b);
    if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) n = {0, 0, 0};
    double l = std::max(norm(n), 1e-12);
    return {n.x / l, n.y / l, n.z / l};
}

vector<double> arclen(const vector<Vec3>& P) {
    vector<double> s(P.size(), 0.0);
    for (size_t i = 1; i < P.size(); ++i) s[i] = s[i - 1] + norm(sub(P[i], P[i - 1]));
    return s;
}
vector<double> arclen2(const vector<V2>& P) {
    vector<double> s(P.size(), 0.0);
    for (size_t i = 1; i < P.size(); ++i) s[i] = s[i - 1] + std::hypot(P[i].x - P[i - 1].x, P[i].y - P[i - 1].y);
    return s;
}

// np.gradient along a 1-D array with unit spacing (edge_order 1)
vector<double> grad1(const vector<double>& f) {
    size_t n = f.size();
    vector<double> g(n, 0.0);
    if (n < 2) return g;
    g[0] = f[1] - f[0];
    g[n - 1] = f[n - 1] - f[n - 2];
    for (size_t i = 1; i + 1 < n; ++i) g[i] = 0.5 * (f[i + 1] - f[i - 1]);
    return g;
}
vector<Vec3> grad3(const vector<Vec3>& f) {
    size_t n = f.size();
    vector<Vec3> g(n, Vec3{0, 0, 0});
    if (n < 2) return g;
    g[0] = sub(f[1], f[0]);
    g[n - 1] = sub(f[n - 1], f[n - 2]);
    for (size_t i = 1; i + 1 < n; ++i) { Vec3 d = sub(f[i + 1], f[i - 1]); g[i] = {0.5 * d.x, 0.5 * d.y, 0.5 * d.z}; }
    return g;
}

double median(vector<double> v) {
    if (v.empty()) return 0;
    size_t n = v.size();
    std::sort(v.begin(), v.end());
    return (n % 2) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

// body_mesh.curvature_spacing
vector<double> curvatureSpacing(const vector<Vec3>& P, const vector<double>& s, double hMin, double hMax, double theta) {
    size_t n = P.size();
    vector<double> ds = grad1(s);
    for (double& d : ds) d = std::max(d, 1e-9);
    vector<Vec3> t = grad3(P);
    for (size_t i = 0; i < n; ++i) {
        t[i] = {t[i].x / ds[i], t[i].y / ds[i], t[i].z / ds[i]};
        double l = std::max(norm(t[i]), 1e-12);
        t[i] = {t[i].x / l, t[i].y / l, t[i].z / l};
    }
    vector<Vec3> dt = grad3(t);
    vector<double> k(n);
    for (size_t i = 0; i < n; ++i) k[i] = norm(dt[i]) / ds[i];
    int w = std::max(1, int(0.012 / std::max(median(ds), 1e-4)));
    if (w > 1) {
        vector<double> kp(n);
        for (size_t i = 0; i < n; ++i) {
            double m = -1e300;
            for (int j = -w; j <= w; ++j) m = std::max(m, k[size_t(clampd(double(long(i) + j), 0, double(n - 1)))]);
            kp[i] = m;
        }
        k.swap(kp);
    }
    vector<double> sp(n);
    for (size_t i = 0; i < n; ++i) sp[i] = clampd(theta / std::max(k[i], 1e-6), hMin, hMax);
    return sp;
}

// body_mesh.adaptive_positions
void adaptivePositions(const vector<double>& s, const vector<double>& spacing, double margin, const double* anchor,
                       vector<double>& posOut, vector<double>& spOut) {
    posOut.clear(); spOut.clear();
    size_t m = s.size();
    if (m < 2) return;
    vector<double> nn(m, 0.0);
    for (size_t i = 1; i < m; ++i) nn[i] = nn[i - 1] + 0.5 * (1.0 / spacing[i] + 1.0 / spacing[i - 1]) * (s[i] - s[i - 1]);
    double nb = nn.back();
    long N = long(std::nearbyint(nb));
    if (N < 2) return;
    vector<double> k;
    if (!anchor) {
        for (long j = 1; j < N; ++j) k.push_back(double(j) * (nb / double(N)));
    } else {
        double na = interp(*anchor, s, nn);
        for (long j = -long(na); j <= long(nb - na); ++j) k.push_back(na + double(j));
    }
    for (double kk : k) {
        double pos = interp(kk, nn, s);
        double sp = interp(pos, s, spacing);
        if (pos - s.front() > margin * sp && s.back() - pos > margin * sp) { posOut.push_back(pos); spOut.push_back(sp); }
    }
}

vector<double> linspace(double a, double b, size_t n) { return np_linspace(a, b, n); }

// body_features.resample
vector<V2> resample(const vector<V2>& pts, bool closed, double h) {
    vector<V2> P = pts;
    if (closed) P.push_back(pts.front());
    vector<double> s = arclen2(P);
    long n = std::max(closed ? 3L : 1L, long(std::ceil(s.back() / h)));
    vector<double> t = linspace(0.0, s.back(), size_t(n + 1));
    if (closed) t.pop_back();
    vector<double> xs(P.size()), ys(P.size());
    for (size_t i = 0; i < P.size(); ++i) { xs[i] = P[i].x; ys[i] = P[i].y; }
    vector<V2> o(t.size());
    for (size_t i = 0; i < t.size(); ++i) o[i] = {interp(t[i], s, xs), interp(t[i], s, ys)};
    return o;
}

// body_features.clip_line
vector<vector<V2>> clipLine(const vector<V2>& pts, const std::function<double(V2)>& inside, const vector<V2>& snaps) {
    vector<double> f(pts.size());
    parallelFor(int(pts.size()), [&](int k) { f[size_t(k)] = inside(pts[size_t(k)]); }, 0);
    auto crossAt = [&](size_t a, size_t b) {
        double fa = f[a], fb = f[b];
        double t = fa != fb ? fa / (fa - fb) : 0.5;
        V2 q{pts[a].x + (pts[b].x - pts[a].x) * t, pts[a].y + (pts[b].y - pts[a].y) * t};
        const V2* best = nullptr; double bd = 1e300;
        for (auto& s : snaps) { double d = std::hypot(s.x - q.x, s.y - q.y); if (d < bd) { bd = d; best = &s; } }
        return (best && bd < 0.006) ? *best : q;
    };
    vector<vector<V2>> runs; vector<V2> cur;
    for (size_t k = 0; k < pts.size(); ++k) {
        if (f[k] > 0) {
            if (cur.empty() && k > 0) cur.push_back(crossAt(k - 1, k));
            cur.push_back(pts[k]);
        } else if (!cur.empty()) {
            cur.push_back(crossAt(k - 1, k));
            runs.push_back(cur); cur.clear();
        }
    }
    if (!cur.empty()) runs.push_back(cur);
    vector<vector<V2>> out;
    for (auto& r : runs) if (r.size() >= 3) out.push_back(r);
    return out;
}

// ------------------------------------------------------------------------------------------ field grid
struct FieldGrid {
    vector<double> A, B;
    double da = 0, db = 0;
    size_t na = 0, nb = 0;
    FieldGrid(vector<double> a, vector<double> b) : A(std::move(a)), B(std::move(b)) {
        da = A[1] - A[0]; db = B[1] - B[0]; na = A.size(); nb = B.size();
    }
    using F = vector<double>;
    F make() const { return F(na * nb, 0.0); }
    F sd(const F& f) const {
        F o(f.size());
        parallelFor(int(na), [&](int ii) {
            size_t i = size_t(ii);
            for (size_t j = 0; j < nb; ++j) {
                double ga, gb;
                if (na < 2) ga = 0;
                else if (i == 0) ga = (f[nb + j] - f[j]) / da;
                else if (i == na - 1) ga = (f[i * nb + j] - f[(i - 1) * nb + j]) / da;
                else ga = (f[(i + 1) * nb + j] - f[(i - 1) * nb + j]) / (2 * da);
                if (nb < 2) gb = 0;
                else if (j == 0) gb = (f[i * nb + 1] - f[i * nb]) / db;
                else if (j == nb - 1) gb = (f[i * nb + j] - f[i * nb + j - 1]) / db;
                else gb = (f[i * nb + j + 1] - f[i * nb + j - 1]) / (2 * db);
                double g = std::sqrt(ga * ga + gb * gb);
                o[i * nb + j] = f[i * nb + j] / std::max(g, 0.05);
            }
        });
        return o;
    }
    double sample(const F& f, V2 p) const {
        double a = (p.x - A[0]) / da, b = (p.y - B[0]) / db;
        long i = std::min(std::max(long(std::floor(a)), 0L), long(na) - 2);
        long j = std::min(std::max(long(std::floor(b)), 0L), long(nb) - 2);
        double ta = clampd(a - double(i), 0, 1), tb = clampd(b - double(j), 0, 1);
        double f00 = f[size_t(i) * nb + size_t(j)], f10 = f[size_t(i + 1) * nb + size_t(j)];
        double f01 = f[size_t(i) * nb + size_t(j + 1)], f11 = f[size_t(i + 1) * nb + size_t(j + 1)];
        return f00 * (1 - ta) * (1 - tb) + f10 * ta * (1 - tb) + f01 * (1 - ta) * tb + f11 * ta * tb;
    }
    // marching squares, chained like body_features.FieldGrid.contours
    vector<std::pair<vector<V2>, bool>> contours(const F& Fin, double level, double minLen = 0.03) const {
        struct Node { V2 p; vector<int> adj; };
        vector<Node> nodes;
        std::unordered_map<int64_t, int> idx;
        auto node = [&](int64_t key, V2 p) {
            auto it = idx.find(key);
            if (it != idx.end()) return it->second;
            int k = int(nodes.size());
            idx.emplace(key, k);
            nodes.push_back({p, {}});
            return k;
        };
        auto keyA = [&](size_t i, size_t j) { return int64_t((0 * (na + 1) + i) * (nb + 1) + j); };
        auto keyB = [&](size_t i, size_t j) { return int64_t((1 * (na + 1) + i) * (nb + 1) + j); };
        auto G = [&](size_t i, size_t j) { return Fin[i * nb + j] - level; };
        for (size_t i = 0; i + 1 < na; ++i) {
            for (size_t j = 0; j + 1 < nb; ++j) {
                double v00 = G(i, j), v10 = G(i + 1, j), v11 = G(i + 1, j + 1), v01 = G(i, j + 1);
                int c = (v00 > 0 ? 1 : 0) + (v10 > 0 ? 2 : 0) + (v11 > 0 ? 4 : 0) + (v01 > 0 ? 8 : 0);
                if (c == 0 || c == 15) continue;
                struct E { bool has = false; int64_t key; V2 p; } es[4];   // s e n w
                if ((v00 > 0) != (v10 > 0)) { double t = v00 / (v00 - v10); es[0] = {true, keyA(i, j), {A[i] + t * da, B[j]}}; }
                if ((v10 > 0) != (v11 > 0)) { double t = v10 / (v10 - v11); es[1] = {true, keyB(i + 1, j), {A[i + 1], B[j] + t * db}}; }
                if ((v01 > 0) != (v11 > 0)) { double t = v01 / (v01 - v11); es[2] = {true, keyA(i, j + 1), {A[i] + t * da, B[j + 1]}}; }
                if ((v00 > 0) != (v01 > 0)) { double t = v00 / (v00 - v01); es[3] = {true, keyB(i, j), {A[i], B[j] + t * db}}; }
                int ks[4], nk = 0;
                for (int q = 0; q < 4; ++q) if (es[q].has) ks[nk++] = q;
                int pairs[2][2], np_ = 0;
                if (nk == 2) { pairs[0][0] = ks[0]; pairs[0][1] = ks[1]; np_ = 1; }
                else if (nk == 4) {
                    double ctr = 0.25 * (v00 + v10 + v01 + v11);
                    bool se_nw;
                    if (c == 5) se_nw = ctr <= 0;
                    else se_nw = !(ctr <= 0);
                    if (se_nw) { pairs[0][0] = 0; pairs[0][1] = 1; pairs[1][0] = 2; pairs[1][1] = 3; }
                    else { pairs[0][0] = 0; pairs[0][1] = 3; pairs[1][0] = 2; pairs[1][1] = 1; }
                    np_ = 2;
                } else continue;
                for (int q = 0; q < np_; ++q) {
                    const E& ea = es[pairs[q][0]]; const E& eb = es[pairs[q][1]];
                    int a = node(ea.key, ea.p), b = node(eb.key, eb.p);
                    nodes[size_t(a)].adj.push_back(b); nodes[size_t(b)].adj.push_back(a);
                }
            }
        }
        vector<std::pair<vector<V2>, bool>> out;
        vector<char> seen(nodes.size(), 0);
        vector<int> starts;
        for (size_t k = 0; k < nodes.size(); ++k) if (nodes[k].adj.size() == 1) starts.push_back(int(k));
        for (size_t k = 0; k < nodes.size(); ++k) starts.push_back(int(k));
        for (int s : starts) {
            if (seen[size_t(s)]) continue;
            vector<int> chain{s};
            seen[size_t(s)] = 1;
            int prev = -1, cur = s;
            bool closed = false;
            for (;;) {
                int nxt = -1;
                for (int n : nodes[size_t(cur)].adj) if (n != prev) { nxt = n; break; }
                if (nxt < 0) break;
                if (nxt == s) { closed = true; break; }
                if (seen[size_t(nxt)]) break;
                seen[size_t(nxt)] = 1;
                chain.push_back(nxt);
                prev = cur; cur = nxt;
            }
            if (chain.size() < 3) continue;
            vector<V2> pts;
            for (int k : chain) pts.push_back(nodes[size_t(k)].p);
            double L = 0;
            for (size_t k = 1; k < pts.size(); ++k) L += std::hypot(pts[k].x - pts[k - 1].x, pts[k].y - pts[k - 1].y);
            if (L < minLen) continue;
            out.push_back({pts, closed});
        }
        return out;
    }
};
using Field = FieldGrid::F;

Field fsmin(const Field& a, const Field& b, double k) { Field o(a.size()); for (size_t i = 0; i < a.size(); ++i) o[i] = smin(a[i], b[i], k); return o; }
Field fsmax(const Field& a, const Field& b, double k) { Field o(a.size()); for (size_t i = 0; i < a.size(); ++i) o[i] = smax(a[i], b[i], k); return o; }
template <class Fn> Field fmap(size_t n, Fn fn) { Field o(n); for (size_t i = 0; i < n; ++i) o[i] = fn(i); return o; }

// ------------------------------------------------------------------------------------------ mesher
const double EPS_L = 0.002, EPS_A = 0.006;

// Rows along the shoulder line, as heights from it: where its bend starts and where it has settled, and the edge
// where the round of the shoulder begins (Body::X_at: ye - ht). The curvature jumps there, so without a row on it the
// highlight gets teeth.
double roundEdge(const Body& b) { return b.crease_off - 0.060; }
vector<double> lineRows(const Body& b) {
    vector<double> o{-0.0130, -0.0045, 0.0045, 0.0130};
    const double e = roundEdge(b);
    size_t k = 0;
    for (size_t i = 1; i < o.size(); ++i) if (std::fabs(o[i] - e) < std::fabs(o[k] - e)) k = i;
    if (std::fabs(o[k] - e) < 0.0060) o[k] = e; else o.push_back(e);
    std::sort(o.begin(), o.end());
    return o;
}

struct Mesher {
    const Body& b;
    MeshDensity dn;
    vector<double> specialZ;
    vector<double> rowsL, rowsSp;
    vector<double> shZ;
    vector<Vec3> shPts;
    vector<double> gatePhis;
    Chart side, top, front, rear;
    // sections of the top chart on a fine grid along the centre line (shared with the top features)
    std::shared_ptr<vector<double>> topGl;
    std::shared_ptr<vector<std::shared_ptr<const Section>>> topSecs;
    // x and the remaining length of the section at centre line distance l, u along it: interpolated between the two
    // grid sections around l at the same fraction of their lengths
    void topXAt(double l, double u, double& x, double& rest) const {
        const vector<double>& G = *topGl;
        size_t j = size_t(std::upper_bound(G.begin(), G.end(), l) - G.begin());
        j = j == 0 ? 0 : std::min(j - 1, G.size() - 2);
        double t = clampd((l - G[j]) / (G[j + 1] - G[j]), 0.0, 1.0);
        const Section& s0 = *(*topSecs)[j];
        const Section& s1 = *(*topSecs)[j + 1];
        double L = (1 - t) * s0.L + t * s1.L;
        double f = L > 0 ? clampd(u, 0.0, L) / L : 0.0;
        x = (1 - t) * interp(f * s0.L, s0.u, s0.x) + t * interp(f * s1.L, s1.u, s1.x);
        double xe = (1 - t) * s0.x.back() + t * s1.x.back();
        if (u > L) x = xe + (u - L);
        rest = L - u;
    }

    Mesher(const Body& body, const MeshDensity& d) : b(body), dn(d) {}

    vector<double> cs(const vector<Vec3>& P, const vector<double>& s, double hMax) const {
        return curvatureSpacing(P, s, dn.hMin, hMax, dn.theta);
    }

    void topRows() {
        double l0 = b.ell(b.z_tail_top), l1 = b.ell(b.z_nose_top);
        vector<double> ls = linspace(l0, l1, 1500);
        size_t n = ls.size();
        vector<double> zs(n);
        for (size_t i = 0; i < n; ++i) zs[i] = b.z_of_ell(ls[i]);
        vector<double> sp(n, dn.rowMax);
        for (double fx : {0.0, 0.2, 0.4, 0.55, 0.7, 0.8, 0.88}) {
            vector<Vec3> P(n);
            for (size_t i = 0; i < n; ++i) {
                double xx = std::min(fx * b.x_gh, b.x_e(zs[i]) - 0.02);
                P[i] = {zs[i], b.top_y(xx, zs[i]), 0.0};
            }
            vector<double> c = cs(P, ls, dn.rowMax);
            for (size_t i = 0; i < n; ++i) sp[i] = std::min(sp[i], c[i]);
        }
        {
            vector<Vec3> P(n);
            for (size_t i = 0; i < n; ++i) P[i] = {zs[i], b.y_e(zs[i]), b.x_e(zs[i])};
            vector<double> c = cs(P, ls, dn.rowMax);
            for (size_t i = 0; i < n; ++i) sp[i] = std::min(sp[i], c[i]);
        }
        adaptivePositions(ls, sp, 0.3, nullptr, rowsL, rowsSp);
    }

    void shoulderSamples() {
        vector<double> zs{b.z_rc};
        for (double l : rowsL) { double z = b.z_of_ell(l); if (z > b.z_rc + 0.004 && z < b.z_fc - 0.004) zs.push_back(z); }
        zs.push_back(b.z_fc);
        vector<double> sp;
        for (double z : specialZ) if (b.z_rc < z && z < b.z_fc) sp.push_back(z);
        if (!sp.empty()) {
            std::set<double> keep;
            for (double z : zs) {
                double m = 1e300;
                for (double q : sp) m = std::min(m, std::fabs(z - q));
                if (m > 0.004) keep.insert(z);
            }
            for (double q : sp) keep.insert(q);
            zs.assign(keep.begin(), keep.end());
        }
        shZ = zs;
        shPts.resize(zs.size());
        for (size_t i = 0; i < zs.size(); ++i) { auto e = b.E(zs[i]); shPts[i] = {e.first, e.second, zs[i]}; }
    }

    void columnSamples(double z, vector<double>& vs, vector<Vec3>& pts) const {
        auto pr = b.side_profile(z);
        vector<Vec3> P(pr->x.size());
        for (size_t i = 0; i < P.size(); ++i) P[i] = {pr->x[i], pr->y[i], 0};
        vector<double> sp = cs(P, pr->v, dn.hc), pos, ps;
        adaptivePositions(pr->v, sp, 0.3, nullptr, pos, ps);
        if (b.d.line > 0.0) {      // the rows beside the shoulder line run on into the end charts
            const vector<double> rows = lineRows(b);
            const double at = interp(b.line_y(0, z), pr->y, pr->v);
            pos.erase(std::remove_if(pos.begin(), pos.end(), [&](double v) { for (double r : rows) if (std::fabs(v - at - r) < 0.0062) return true; return std::fabs(v - at) < 0.0190; }), pos.end());
            for (double off : rows) pos.push_back(interp(b.line_y(0, z) + off, pr->y, pr->v));
            std::sort(pos.begin(), pos.end());
        }
        vs.assign(1, 0.0);
        vs.insert(vs.end(), pos.begin(), pos.end());
        vs.push_back(pr->v.back());
        pts.resize(vs.size());
        for (size_t i = 0; i < vs.size(); ++i) pts[i] = {interp(vs[i], pr->v, pr->x), interp(vs[i], pr->v, pr->y), z};
        auto e = b.E(z);
        pts.back() = {e.first, e.second, z};
    }

    void endTopSamples(const EndChart& ec, const vector<double>& special, vector<double>& phis, vector<Vec3>& pts) const {
        vector<double> ph = linspace(0.0, 1.0, 1200);
        vector<Vec3> P(ph.size());
        for (size_t i = 0; i < ph.size(); ++i) P[i] = ec.points(ph[i], 1.0);
        vector<double> s = arclen(P);
        long n = std::max(8L, long(std::ceil(s.back() / dn.hc)));
        vector<double> st = linspace(0.0, s.back(), size_t(n + 1));
        phis.resize(st.size());
        for (size_t i = 0; i < st.size(); ++i) phis[i] = interp(st[i], s, ph);
        phis.front() = 0.0; phis.back() = 1.0;
        if (!special.empty()) {
            double tol = 0.35 * dn.hc / s.back();
            std::set<double> keep;
            for (double p : phis) {
                double m = 1e300;
                for (double q : special) m = std::min(m, std::fabs(p - q));
                if (m > tol || p == 0.0 || p == 1.0) keep.insert(p);
            }
            for (double q : special) keep.insert(q);
            phis.assign(keep.begin(), keep.end());
        }
        pts.resize(phis.size());
        for (size_t i = 0; i < phis.size(); ++i) pts[i] = ec.points(phis[i], 1.0);
        pts.back().x = 0.0;
    }

    // ..................................................................... side chart
    void sideChart(const vector<double>& colFv, const vector<Vec3>& colFp, const vector<double>& colRv, const vector<Vec3>& colRp) {
        const Design& D = b.d;
        Chart& ch = side;
        ch.h = dn.h; ch.hc = dn.hc;
        ch.mapFn = [this](const V2* uv, size_t n, V3d* out) {
            parallelBlocks(n, [&](size_t i) {
                auto pr = b.side_profile(uv[i].x);
                out[i] = {interp(uv[i].y, pr->v, pr->x), interp(uv[i].y, pr->v, pr->y), uv[i].x};
                if (b.d.line > 0.0 || b.d.swage > 0.0 || b.d.scoop > 0.0) out[i].x = b.X(uv[i].x, out[i].y);     // the sampled profile rounds the sharp lines off unevenly
            });
        };
        ch.normalFn = [this](const V2* uv, size_t n, V3d* out) {
            parallelBlocks(n, [&](size_t i) {
                double z = uv[i].x;
                auto pr = b.side_profile(z);
                double y = interp(uv[i].y, pr->v, pr->y);
                double yl = b.y_low(z), ye = b.y_e(z);
                double th = std::acos(clampd(1.0 - 2.0 * (y - yl) / (ye - yl), -1.0, 1.0));
                auto pt = [&](double zz, double tt) {
                    double lo = b.y_low(zz), hi = b.y_e(zz);
                    double yy = lo + (hi - lo) * (0.5 - 0.5 * std::cos(clampd(tt, 0.0, kPi)));
                    return Vec3{b.X(zz, yy), yy, zz};
                };
                out[i] = toV3(crossUnit(sub(pt(z + EPS_L, th), pt(z - EPS_L, th)), sub(pt(z, th + EPS_A), pt(z, th - EPS_A))));
            });
        };
        ch.pointsFn = [this](vector<V2>& pts, vector<double>& spc) {
            const Design& D = b.d;
            for (size_t k = 1; k + 1 < shZ.size(); ++k) {
                double z = shZ[k];
                auto pr = b.side_profile(z);
                vector<Vec3> P(pr->x.size());
                for (size_t i = 0; i < P.size(); ++i) P[i] = {pr->x[i], pr->y[i], 0};
                vector<double> sp = cs(P, pr->v, dn.hMax), pos, ps;
                // the sharp lines have rows of their own: a stray point between those makes the edge ragged. Their bend also
                // must not drive the spacing, and the rows run parallel to the shoulder line, so reflections stay calm.
                double keepOff[2] = {-1, -1}, anchor = 0;
                const bool lined = b.d.line > 0.0;
                if (lined) anchor = interp(b.line_y(0, z), pr->y, pr->v);
                for (int w = 0; w < 2; ++w) if ((w ? b.d.swage : b.d.line) > 0.0 && (w ? b.line_k(w, z) >= 0.10 : true)) keepOff[w] = interp(b.line_y(w, z), pr->y, pr->v);
                if (lined) {
                    const double na = std::min((std::fabs(z - b.zF) - D.Raf) / 0.30, (std::fabs(z - b.zR) - D.Rar) / 0.36), fine = dn.rowMax * (0.75 + 0.45 * sstep(na - 0.4));
                    for (size_t i = 0; i < sp.size(); ++i) {
                        if (std::fabs(pr->v[i] - anchor) < 0.030 || (keepOff[1] >= 0 && std::fabs(pr->v[i] - keepOff[1]) < 0.030)) sp[i] = fine;
                        if (pr->y[i] > D.rf) sp[i] = std::min(sp[i], fine);
                    }
                }
                adaptivePositions(pr->v, sp, 0.5, lined ? &anchor : nullptr, pos, ps);
                for (size_t i = 0; i < pos.size(); ++i) {
                    bool stray = false; for (double k : keepOff) stray |= k >= 0 && std::fabs(pos[i] - k) < 0.020;
                    if (lined && std::fabs(pos[i] - anchor - roundEdge(b)) < 0.0064) stray = true;
                    if (D.arch_lip > 0.0 && !stray) {      // the rolled lip has rows of its own (sideFeatures)
                        const double y = interp(pos[i], pr->v, pr->y);
                        for (int a = 0; a < 2; ++a) { double R; const double q = b.arch_dist(a, z, y, &R); stray |= (q - 1.0) * R < 0.034; }
                    }
                    if (!stray && D.scoop > 0.0 && z < b.scoop.z0 && z > b.scoop.z1 - 0.008) {     // the walls of the intake have rows of their own
                        const double y = interp(pos[i], pr->v, pr->y); double lo, hi; b.scoop_span(std::max(z, b.scoop.z1), lo, hi);
                        stray = (y > lo - 0.006 && y < lo + 0.032) || (y > hi - 0.026 && y < hi + 0.006) || (y > lo && y < hi && z < b.scoop.z1 + 0.018);
                    }
                    if (!stray) { pts.push_back({z, pos[i]}); spc.push_back(std::min(ps[i], dn.rowMax)); }
                }
            }
        };
        vector<V2> bnd;
        vector<std::optional<V3d>> ex;
        auto archPoly = [&](int axle) {
            double zh = axle == 0 ? b.zF : b.zR, yh = axle == 0 ? D.rf : D.rr, R = axle == 0 ? D.Raf : D.Rar;
            double p = 2.0 + 1.4 * D.arch_trap;
            vector<std::pair<double, double>> pts;
            double ylo = b.y_low(zh - R);
            int n0 = std::max(2, int((yh - ylo) / dn.hc));
            for (int k = 0; k < n0; ++k) pts.push_back({zh - R, ylo + (yh - ylo) * k / n0});
            int na = std::max(24, int(kPi * R / dn.hc));
            for (int k = 0; k <= na; ++k) {
                double t = kPi * (1.0 - double(k) / na);
                double c = std::cos(t), s = std::sin(t);
                double rr = 1.0 / std::pow(std::pow(std::fabs(c), p) + std::pow(std::fabs(s), p), 1.0 / p);
                pts.push_back({zh + R * c * rr, yh + R * s * rr});
            }
            double ylo2 = b.y_low(zh + R);
            for (int k = 1; k <= n0; ++k) pts.push_back({zh + R, yh + (ylo2 - yh) * k / n0});
            vector<V2> o;
            for (auto& q : pts) o.push_back({q.first, b.side_v_of_y(q.first, q.second)});
            return o;
        };
        struct Cut { double z0, z1; int axle; } zc[2] = {{b.zR - D.Rar, b.zR + D.Rar, 1}, {b.zF - D.Raf, b.zF + D.Raf, 0}};
        std::pair<double, double> segs[3] = {{b.z_rc, zc[0].z0}, {zc[0].z1, zc[1].z0}, {zc[1].z1, b.z_fc}};
        for (int si = 0; si < 3; ++si) {
            double z0 = segs[si].first, z1 = segs[si].second;
            int n = std::max(2, int((z1 - z0) / dn.hc));
            for (int k = 0; k < n; ++k) { bnd.push_back({z0 + (z1 - z0) * k / n, 0.0}); ex.push_back(std::nullopt); }
            if (si < 2) {
                vector<V2> ap = archPoly(zc[si].axle);
                for (size_t q = 0; q + 1 < ap.size(); ++q) { bnd.push_back(ap[q]); ex.push_back(std::nullopt); }
            }
        }
        for (size_t k = 0; k + 1 < colFv.size(); ++k) { bnd.push_back({b.z_fc, colFv[k]}); ex.push_back(toV3(colFp[k])); }
        for (size_t k = shZ.size() - 1; k >= 1; --k) {
            bnd.push_back({shZ[k], b.side_profile(shZ[k])->v.back()}); ex.push_back(toV3(shPts[k]));
        }
        for (size_t k = colRv.size() - 1; k >= 1; --k) { bnd.push_back({b.z_rc, colRv[k]}); ex.push_back(toV3(colRp[k])); }
        ch.setBoundary(bnd, ex);
    }

    // ..................................................................... top chart
    void topChart(const vector<double>& fph, const vector<Vec3>& fpts, const vector<double>& rph, const vector<Vec3>& rpts) {
        Chart& ch = top;
        ch.h = dn.h; ch.hc = dn.hc;
        // Sections on a fine grid along the centre line. A point between two of them takes its x from both (at the same
        // fraction of the section length) and its height from the surface itself, so it lies exactly on the skin; the
        // Python built a whole section for every new l, which was nearly all of the mesher's time.
        auto gl = std::make_shared<vector<double>>(linspace(b.ell(b.z_tail_top), b.ell(b.z_nose_top), size_t(std::max(300.0, 1600.0 / (dn.scale * dn.scale)))));
        auto secs = std::make_shared<vector<std::shared_ptr<const Section>>>(gl->size());
        auto ts0 = std::chrono::high_resolution_clock::now();
        parallelFor(int(gl->size()), [&](int i) { (*secs)[size_t(i)] = b.section(b.z_of_ell((*gl)[size_t(i)])); });
        topGl = gl; topSecs = secs;
        if (std::getenv("VG_PROF")) std::fprintf(stderr, "        top sections %zu: %.1f ms\n", gl->size(),
            std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - ts0).count());
        struct TopEval { double x, y, z; };
        auto evalTop = [this, gl, secs](double l, double u, bool wantY) {
            double z = b.z_of_ell(l);
            const vector<double>& G = *gl;
            size_t j = size_t(std::upper_bound(G.begin(), G.end(), l) - G.begin());
            j = j == 0 ? 0 : std::min(j - 1, G.size() - 2);
            double t = clampd((l - G[j]) / (G[j + 1] - G[j]), 0.0, 1.0);
            const Section& s0 = *(*secs)[j];
            const Section& s1 = *(*secs)[j + 1];
            double L = (1 - t) * s0.L + t * s1.L;
            double f = L > 0 ? clampd(u, 0.0, L) / L : 0.0;
            double x = (1 - t) * interp(f * s0.L, s0.u, s0.x) + t * interp(f * s1.L, s1.u, s1.x);
            double y = 0;
            if (wantY) {
                double xe = b.x_e(z);
                double xlast = (1 - t) * s0.x[s0.x.size() - 2] + t * s1.x[s1.x.size() - 2];
                if (x < xlast) y = b.top_y(x, z);
                else {   // the last step belongs to the shoulder: on the chord from the last surface sample to the shoulder
                    // past the corners the section ends at the edge of nose or tail, which lies on the bonnet, not at the shoulder
                    double y2 = b.top_y(xlast, z), ye = b.d.soft && (z > b.z_fc || z < b.z_rc) ? b.H(xe, z) : b.y_e(z);
                    double w = xe > xlast ? clampd((x - xlast) / (xe - xlast), 0.0, 1.0) : 1.0;
                    y = y2 + (ye - y2) * w;
                }
            }
            return TopEval{x, y, z};
        };
        ch.mapFn = [evalTop](const V2* uv, size_t n, V3d* out) {
            parallelBlocks(n, [&](size_t i) { TopEval e = evalTop(uv[i].x, uv[i].y, true); out[i] = {e.x, e.y, e.z}; });
        };
        ch.normalFn = [this, evalTop](const V2* uv, size_t n, V3d* out) {
            parallelBlocks(n, [&](size_t i) {
                TopEval e = evalTop(uv[i].x, uv[i].y, false);
                double z = e.z, x = e.x;
                double w = clampd(x / std::max(b.x_e(z), 1e-6), 0.0, 1.0);
                auto pt = [&](double zz, double ww) { double xx = clampd(ww, 0.0, 1.0) * b.x_e(zz); return Vec3{xx, b.top_y(xx, zz), zz}; };
                double zf = z + EPS_L, zb = z - EPS_L;
                Vec3 along{0.0, b.top_y(x, zf) - b.top_y(x, zb), zf - zb};
                out[i] = toV3(crossUnit(along, sub(pt(z, w + 0.0025), pt(z, w - 0.0025))));
            });
        };
        // the plane the triangles are made in: the belt sits at its distance from the centre line
        auto uB = std::make_shared<vector<double>>(gl->size()), xB = std::make_shared<vector<double>>(gl->size());
        for (size_t i = 0; i < gl->size(); ++i) {
            const Section& s = *(*secs)[i];
            (*uB)[i] = s.uB; (*xB)[i] = interp(s.uB, s.u, s.x);
        }
        auto warp = [gl, uB, xB](V2 q, bool inv) {
            double a = interp(q.x, *gl, *uB), c = interp(q.x, *gl, *xB);
            if (inv) std::swap(a, c);
            double r = a > 1e-3 ? c / std::max(a, 1e-3) : 1.0;
            double v = q.y < a ? q.y * r : q.y + (c - a);
            return V2{q.x, v};
        };
        ch.warpFwd = [warp](V2 q) { return warp(q, false); };
        ch.warpBack = [warp](V2 q) { return warp(q, true); };
        ch.pointsFn = [this](vector<V2>& pts, vector<double>& spc) {
            vector<vector<V2>> rp(rowsL.size());
            vector<vector<double>> rs(rowsL.size());
            parallelFor(int(rowsL.size()), [&](int r) {
                double l = rowsL[size_t(r)], q = rowsSp[size_t(r)];
                double z = b.z_of_ell(l);
                auto sec = b.section(z);
                vector<Vec3> P(sec->x.size());
                for (size_t i = 0; i < P.size(); ++i) P[i] = {sec->x[i], sec->y[i], 0};
                vector<double> spu = cs(P, sec->u, dn.hMax), pos, ps;
                const double ul = b.hood_k(z) > 0.10 ? interp(b.hood_x(z), sec->x, sec->u) : -1.0;      // the bonnet's sharp line has rows of its own
                if (ul >= 0) for (size_t i = 0; i < spu.size(); ++i) if (std::fabs(sec->u[i] - ul) < 0.034) spu[i] = dn.rowMax;
                double anc = sec->uB;
                adaptivePositions(sec->u, spu, 0.5, sec->has_gh ? &anc : nullptr, pos, ps);
                for (size_t i = 0; i < pos.size(); ++i) { if (ul >= 0 && std::fabs(pos[i] - ul) < 0.020) continue; rp[size_t(r)].push_back({l, pos[i]}); rs[size_t(r)].push_back(std::min(ps[i], q)); }
            });
            for (size_t r = 0; r < rp.size(); ++r) { pts.insert(pts.end(), rp[r].begin(), rp[r].end()); spc.insert(spc.end(), rs[r].begin(), rs[r].end()); }
        };
        {   // the boundary below asks for many sections one after another: fill the body's cache in parallel first
            vector<double> zs(shZ.begin(), shZ.end());
            for (size_t k = 1; k < fph.size(); ++k) zs.push_back(fpts[k].z);
            for (size_t k = 1; k < rph.size(); ++k) zs.push_back(rpts[k].z);
            parallelFor(int(zs.size()), [&](int i) { b.section(zs[size_t(i)]); });
        }
        vector<V2> bnd;
        vector<std::optional<V3d>> ex;
        double l0 = b.ell(b.z_tail_top), l1 = b.ell(b.z_nose_top);
        int n = int((l1 - l0) / dn.hc);
        for (int k = 0; k < n; ++k) { bnd.push_back({l0 + (l1 - l0) * k / n, 0.0}); ex.push_back(std::nullopt); }
        for (size_t k = fph.size() - 1; k >= 1; --k) {
            const Vec3& P = fpts[k];
            bnd.push_back({b.ell(P.z), k < fph.size() - 1 ? b.top_u_at_x(P.z, P.x) : 0.0}); ex.push_back(toV3(P));
        }
        for (size_t kk = shZ.size(); kk-- > 0;) { bnd.push_back({b.ell(shZ[kk]), b.section(shZ[kk])->L}); ex.push_back(toV3(shPts[kk])); }
        for (size_t k = 1; k < rph.size(); ++k) {
            const Vec3& P = rpts[k];
            bnd.push_back({b.ell(P.z), k < rph.size() - 1 ? b.top_u_at_x(P.z, P.x) : 0.0}); ex.push_back(toV3(P));
        }
        if (std::fabs(bnd.front().x - bnd.back().x) < 1e-9 && std::fabs(bnd.back().y) < 1e-9) {
            bnd.erase(bnd.begin());
            if (ex.size() > bnd.size()) ex.erase(ex.begin());
        }
        ch.setBoundary(bnd, ex);
    }

    // ..................................................................... end charts
    void endChart(Chart& ch, const EndChart& ec, const vector<double>& colV, const vector<Vec3>& colP,
                  const vector<double>& phis, const vector<Vec3>& tp) {
        double S = ec.S_ref;
        ch.h = dn.h; ch.hc = dn.hc;
        const EndChart* e = &ec;
        ch.mapFn = [e, S](const V2* uv, size_t n, V3d* out) {
            for (size_t i = 0; i < n; ++i) {
                double ph = clampd(uv[i].x / S, 0.0, 1.0);
                auto pr = e->profile(ph);
                out[i] = toV3(e->points(ph, interp(uv[i].y, pr->v, pr->tau)));
            }
        };
        ch.normalFn = [e, S](const V2* uv, size_t n, V3d* out) {
            for (size_t i = 0; i < n; ++i) {
                double ph = clampd(uv[i].x / S, 0.0, 1.0);
                auto pr = e->profile(ph);
                double th = std::acos(clampd(1.0 - 2.0 * interp(uv[i].y, pr->v, pr->tau), -1.0, 1.0));
                auto at = [&](double p, double t) { return e->points(clampd(p, 0.0, 1.0), 0.5 - 0.5 * std::cos(clampd(t, 0.0, kPi))); };
                out[i] = toV3(crossUnit(sub(at(ph + EPS_L / S, th), at(ph - EPS_L / S, th)), sub(at(ph, th + EPS_A), at(ph, th - EPS_A))));
            }
        };
        auto topPhis = std::make_shared<vector<double>>(phis);
        // the round of the shoulder starts at the same height all along the end: one row runs along that edge
        const double edge = b.d.line > 0.0 ? (b.line_y(0, colP.front().z) + roundEdge(b) - ec.yl_end) / (ec.ye_end - ec.yl_end) : -1.0;
        struct Work { vector<double> rows, cols; double t0, t1, tb; };
        std::shared_ptr<Work> work;
        if (ec.pk_d > 0.0) {
            work = std::make_shared<Work>(); const double hh = ec.pk_h, a = ec.t_step[0], c = ec.t_step[1];
            const int up = int(clampd(std::lround((c - a) * hh / (0.22 * dn.hc)), 3, 8)), dn1 = int(clampd(std::lround(0.026 / (0.30 * dn.hc)), 2, 6));
            for (int k = 0; k <= up; ++k) work->rows.push_back(a + (c - a) * k / up);
            for (int k = 1; k <= dn1; ++k) work->rows.push_back(a - 0.0275 / hh * k / dn1);
            for (int k = 0; k <= dn1; ++k) work->cols.push_back(0.0310 * k / dn1 - 0.0005);
            work->tb = a - 0.0345 / hh; work->t0 = a; work->t1 = c;
        }
        ch.pointsFn = [this, e, S, topPhis, edge, work](vector<V2>& pts, vector<double>& spc) {
            for (size_t k = 1; k + 1 < topPhis->size(); ++k) {
                double sg = (*topPhis)[k] * S;
                auto pr = e->profile(sg / S);
                vector<double> sp = cs(pr->pts, pr->v, dn.hMax), pos, ps;
                double at = 0;
                if (edge > 0.0) {
                    at = interp(edge, pr->tau, pr->v);
                    for (size_t i = 0; i < sp.size(); ++i) if (std::fabs(pr->v[i] - at) < 0.030) sp[i] = std::min(sp[i], 0.75 * dn.rowMax);
                }
                adaptivePositions(pr->v, sp, 0.5, edge > 0.0 ? &at : nullptr, pos, ps);
                for (size_t i = 0; i < pos.size(); ++i) {
                    if (work && (*topPhis)[k] >= 0.115) {
                        const double t = interp(pos[i], pr->v, pr->tau), hh = e->pk_h, clear = 0.30 * dn.hc;
                        if (t > work->t0 - clear / hh && t < work->t1 + clear / hh) continue;
                        if (t <= work->t0) {
                            const double x = e->points((*topPhis)[k], t).x - e->pocket_x(t);
                            if (x > 0.030 && t > work->t0 - 0.0275 / hh - clear / hh) continue;
                            if (x > -clear && x < 0.031 + clear) continue;
                        }
                    }
                    if (edge > 0.0 && std::fabs(pos[i] - at) < 0.0040 && (*topPhis)[k] <= 0.85 * e->phi_c) continue;      // on the line below
                    pts.push_back({sg, pos[i]}); spc.push_back(std::min(ps[i], dn.rowMax)); }
            }
        };
        vector<V2> bnd;
        vector<std::optional<V3d>> ex;
        int n = std::max(4, int(S / dn.hc));
        for (int k = 0; k < n; ++k) { bnd.push_back({S * k / n, 0.0}); ex.push_back(std::nullopt); }
        auto p1 = ec.profile(1.0);
        n = std::max(4, int(p1->v.back() / dn.hc));
        {
            vector<double> vs; for (int k = 0; k < n; ++k) vs.push_back(p1->v.back() * k / n);
            if (work) {      // the middle takes up the rows
                const double lo = ec.v_of_tau(1.0, work->t0), hi = ec.v_of_tau(1.0, work->t1);
                vs.erase(std::remove_if(vs.begin(), vs.end(), [&](double v) { return v > lo - 0.35 * dn.hc && v < hi + 0.35 * dn.hc; }), vs.end());
                for (double t : work->rows) if (t >= work->t0 - 1e-9) vs.push_back(ec.v_of_tau(1.0, t));
                std::sort(vs.begin(), vs.end());
            }
            for (double v : vs) { bnd.push_back({S, v}); ex.push_back(std::nullopt); }
        }
        for (size_t k = phis.size() - 1; k >= 1; --k) { bnd.push_back({phis[k] * S, ec.profile(phis[k])->v.back()}); ex.push_back(toV3(tp[k])); }
        double yl = ec.yl_end, ye = ec.ye_end;
        for (size_t k = colV.size() - 1; k >= 1; --k) {
            double tau = (colP[k].y - yl) / (ye - yl);
            bnd.push_back({0.0, k < colV.size() - 1 ? ec.v_of_tau(0.0, tau) : ec.profile(0.0)->v.back()}); ex.push_back(toV3(colP[k]));
        }
        ch.setBoundary(bnd, ex);
        if (edge > 0.0) {      // held as a line, or triangles reach across it and the highlight gets teeth
            vector<V2> ln;
            for (size_t k = 1; k + 1 < phis.size() && phis[k] <= 0.85 * ec.phi_c; ++k) { auto pr = ec.profile(phis[k]); ln.push_back({phis[k] * S, interp(edge, pr->tau, pr->v)}); }
            if (ln.size() > 2) ch.addLine(ln, false, {}, false);
        }
        // The shelf and the edges of the recessed corners: rows with their points one above the other, close together
        // where the skin bends; the loose points keep out of there (pointsFn above).
        if (work) {
            for (double t : work->rows) {
                const bool low = t < ec.t_step[0] - 1e-9; vector<V2> ln;
                for (size_t k = phis.size() - 2; k >= 1; --k) { const double ph = phis[k]; if (ph < 0.12) break; if (low && ec.points(ph, t).x < ec.pocket_x(t) + 0.036) continue; ln.push_back({ph * S, ec.v_of_tau(ph, t)}); }
                if (ln.size() > 3) ch.addLine(ln, false, {}, false);
            }
            for (double o : work->cols) {
                vector<V2> ln; const double ta = 0.030 / ec.pk_h, tb = work->tb; const int m = std::max(4, int((tb - ta) * ec.pk_h / dn.hc));
                for (int k = 0; k <= m; ++k) { const double t = ta + (tb - ta) * k / m, ph = ec.eval_xt(ec.pocket_x(t) + o, t).second; ln.push_back({ph * S, ec.v_of_tau(ph, t)}); }
                ch.addLine(ln, false, {}, false);
            }
        }
    }

    void buildCharts() {
        static const bool prof = std::getenv("VG_PROF") != nullptr;
        auto tp = std::chrono::high_resolution_clock::now();
        auto mark = [&](const char* w) {
            if (!prof) return;
            auto t = std::chrono::high_resolution_clock::now();
            std::fprintf(stderr, "      charts %-10s %6.1f ms\n", w, std::chrono::duration<double, std::milli>(t - tp).count());
            tp = t;
        };
        topRows();
        mark("rows");
        shoulderSamples();
        mark("shoulder");
        vector<double> cFv, cRv, fph, rph;
        vector<Vec3> cFp, cRp, fpts, rpts;
        columnSamples(b.z_fc, cFv, cFp);
        columnSamples(b.z_rc, cRv, cRp);
        endTopSamples(*b.front, {}, fph, fpts);
        if (b.gate) { auto g = b.gate_phis(GAP); gatePhis.assign(g.begin(), g.end()); }
        endTopSamples(*b.rear, gatePhis, rph, rpts);
        mark("samples");
        fpts.front() = shPts.back(); cFp.back() = shPts.back();
        rpts.front() = shPts.front(); cRp.back() = shPts.front();
        sideChart(cFv, cFp, cRv, cRp);
        mark("side");
        topChart(fph, fpts, rph, rpts);
        mark("top");
        endChart(front, *b.front, cFv, cFp, fph, fpts);
        endChart(rear, *b.rear, cRv, cRp, rph, rpts);
        mark("ends");
    }
};

// ------------------------------------------------------------------------------------------ features
void topFeatures(const Body& b, Chart& chart, const Stations& st, const Mesher& ms, double STEP) {
    const Design& D = b.d;
    bool isHatch = D.is_hatch;
    static const bool prof = std::getenv("VG_PROF") != nullptr;
    auto tp = std::chrono::steady_clock::now();
    auto mark = [&](const char* w) {
        if (!prof) return;
        auto t = std::chrono::steady_clock::now();
        std::fprintf(stderr, "      feat %-10s %7.1f ms\n", w, std::chrono::duration<double, std::milli>(t - tp).count());
        tp = t;
    };
    double l0 = b.ell(b.z_tail_top), l1 = b.ell(b.z_nose_top);
    vector<double> A = arange(l0 - 2 * STEP, l1 + 2 * STEP, STEP);
    double Lmax = 0;
    for (double l : linspace(l0, l1, 60)) Lmax = std::max(Lmax, b.section(b.z_of_ell(l))->L);
    vector<double> Bv = arange(0.0, Lmax + 0.04, STEP);
    auto G = std::make_shared<FieldGrid>(A, Bv);
    size_t nA = A.size(), nB = Bv.size(), N = nA * nB;
    Field X(N), Z(N), ES(N), Hh(N), W(N), Rf(N), Bk(N), yw(N), Gt(N);
    parallelFor(int(nA), [&](int ii) {
        size_t i = size_t(ii);
        double l = clampd(A[i], l0, l1), z = b.z_of_ell(l);
        for (size_t j = 0; j < nB; ++j) {
            double u = Bv[j], x, rest;
            ms.topXAt(l, u, x, rest);
            size_t k = i * nB + j;
            X[k] = x; Z[k] = z; ES[k] = rest;
            Hh[k] = b.H(x, z); W[k] = b.W(x, z); Rf[k] = b.Rf(x, z); Bk[k] = b.Bk(x, z); yw[k] = b.wall(x, z); Gt[k] = b.Gt(x, z);
        }
    });
    mark("sample");
    auto sd = [&](const Field& f) { return G->sd(f); };
    auto diff = [&](const Field& a, const Field& c) { return fmap(N, [&](size_t i) { return a[i] - c[i]; }); };
    Field sW = sd(diff(Rf, W)), sWy = sd(diff(yw, W)), sWH = sd(diff(W, Hh));
    Field sB = sd(diff(Rf, Bk)), sBy = sd(diff(yw, Bk)), sBH = sd(diff(Bk, Hh));
    // An upright tailgate is squeezed to a narrow strip in this chart where the tail bows forward at its sides, and the estimate
    // above loses its scale: take the length along the tailgate itself, and along the roof ahead of its edge.
    const double upright = D.soft && isHatch && !D.open_bed ? clampd((1.0 / std::tan(std::max(1.0, D.bl_rake) * 3.14159265358979 / 180.0) - 1.0) / 0.8, 0.0, 1.0) : 0.0;
    auto Edge = std::make_shared<Field>(N, 0.0);
    if (upright > 0) {
        const double s = 1.0 / std::tan(std::max(1.0, D.bl_rake) * 3.14159265358979 / 180.0), k = std::sqrt(1.0 + 1.0 / (s * s));
        for (size_t i = 0; i < N; ++i) { const double v = Rf[i] - Bk[i]; (*Edge)[i] = v > 0 ? v * k : v / s; }
        const double across = std::sin(std::max(3.0, D.tumble) * 3.14159265358979 / 180.0);      // how far beside a point the side wall is
        for (size_t i = 0; i < N; ++i) { sB[i] += upright * ((*Edge)[i] - sB[i]); if (sBy[i] > 0) sBy[i] += upright * ((yw[i] - Bk[i]) * across - sBy[i]); }
    }
    Field sR = sd(diff(Gt, yw)), sBelt = sd(diff(yw, Hh));
    const double big = 10.0;
    // beyond the corner of the nose its edge runs on level: a jump there would leave a false zero line, a slit in the bonnet
    Field fz = fmap(N, [&](size_t i) { return X[i] <= b.fe_x.back() ? interp(X[i], b.fe_x, b.fe_z) : D.soft ? b.fe_z.back() : big + Z[i]; });
    Field rz = fmap(N, [&](size_t i) { return X[i] <= b.re_x.back() ? interp(X[i], b.re_x, b.re_z) : D.soft ? b.re_z.back() : Z[i] - big; });
    Field eF = sd(diff(fz, Z)), eR = sd(diff(Z, rz));
    if (D.soft) {     // where nose and tail wrap round the corner their edges run almost lengthwise and the estimate above collapses:
        // take the true distance in plan there, or a second, false gap appears beside the bonnet's
        auto real = [&](Field& e, const Field& zEdge, double sgn, const vector<double>& ex, const vector<double>& ez) {
            vector<V2> L; for (size_t i = 0; i < ex.size(); ++i) if (L.empty() || i + 1 == ex.size() || std::hypot(ex[i] - L.back().x, ez[i] - L.back().y) > 0.012) L.push_back({ex[i], ez[i]});
            parallelFor(int(nA), [&](int ii) {
                for (size_t k = size_t(ii) * nB, end = k + nB; k < end; ++k) {
                    if (e[k] > 0.20 || sgn * (zEdge[k] - Z[k]) <= 0.0) continue;
                    double m = 1e9;
                    for (size_t i = 0; i + 1 < L.size(); ++i) {
                        const double ux = L[i + 1].x - L[i].x, uz = L[i + 1].y - L[i].y, px = X[k] - L[i].x, pz = Z[k] - L[i].y;
                        const double t = clampd((px * ux + pz * uz) / (ux * ux + uz * uz + 1e-18), 0.0, 1.0), dx = px - ux * t, dz = pz - uz * t;
                        m = std::min(m, dx * dx + dz * dz);
                    }
                    e[k] = std::max(e[k], std::sqrt(m));
                }
            });
        };
        real(eF, fz, 1.0, b.fe_x, b.fe_z); real(eR, rz, -1.0, b.re_x, b.re_z);
        // the same for the feet of the screens: the edges of bonnet and boot run at a distance from them, and where the
        // surface bends the estimate jumps, which showed as a notch in the shut line
        auto foot = [&](Field& e) {
            vector<V2> L, best;
            for (auto& c : G->contours(e, 0.0)) if (c.first.size() > best.size()) best = c.first;
            for (V2 q : best) { V2 p{G->sample(X, q), G->sample(Z, q)}; if (L.empty() || std::hypot(p.x - L.back().x, p.y - L.back().y) > 0.010) L.push_back(p); }
            if (L.size() < 8) return;
            parallelFor(int(nA), [&](int ii) {
                for (size_t k = size_t(ii) * nB, end = k + nB; k < end; ++k) {
                    if (e[k] > -0.030 || e[k] < -0.25) continue;
                    double m = 1e9;
                    for (size_t i = 0; i + 1 < L.size(); ++i) {
                        const double ux = L[i + 1].x - L[i].x, uz = L[i + 1].y - L[i].y, px = X[k] - L[i].x, pz = Z[k] - L[i].y;
                        const double t = clampd((px * ux + pz * uz) / (ux * ux + uz * uz + 1e-18), 0.0, 1.0), dx = px - ux * t, dz = pz - uz * t;
                        m = std::min(m, dx * dx + dz * dz);
                    }
                    const double w = clampd((-0.030 - e[k]) / 0.020, 0.0, 1.0);
                    e[k] = -(w * std::sqrt(m) - (1.0 - w) * e[k]);
                }
            });
        };
        foot(sWH); if (!isHatch && !D.open_bed) foot(sBH);
    }
    mark("distances");
    const bool utility = D.uprightCab();
    // Raise the moving door edge with the glass. Leaving the belt cut at its
    // old height would suspend a thin strip of metal across the open door.
    const double kc = utility ? 0.055 : 0.03, a_belt = utility ? 0.027 : 0.006;
    const double a_glass = D.soft ? a_belt + 0.005 : a_belt;
    const double header = utility ? 0.082 : 0.050;
    auto F1 = [&](auto fn) { return fmap(N, fn); };
    auto Gws = std::make_shared<Field>(F1([&](size_t i) { return smin(smin(sW[i] - (utility ? 0.060 : 0.045), sWy[i] - header, kc), sWH[i] - 0.012, kc); }));
    auto Gbk = std::make_shared<Field>(F1([&](size_t i) { return smin(smin(sB[i] - 0.040, sBy[i] - 0.050, kc), sBH[i] - 0.012, kc); }));
    Field Gs = F1([&](size_t i) { return smin(sR[i] - (D.soft ? D.rail : 0.030), sBelt[i] - a_glass, kc); });
    if (D.soft) {     // where pillar and belt close in on each other the glass ends in a round corner, not in a needle
        double za = 1e9, zb = -1e9;
        for (size_t i = 0; i < nA; ++i) {
            double open = -1; for (size_t j = 0; j < nB; ++j) open = std::max(open, std::min(sR[i * nB + j] - D.rail, sBelt[i * nB + j] - a_glass));
            if (open > 0.017) { za = std::min(za, Z[i * nB]); zb = std::max(zb, Z[i * nB]); }
        }
        if (zb > za) for (size_t i = 0; i < N; ++i) Gs[i] = smin(Gs[i], smin(Z[i] - za, zb - Z[i], kc), kc);
        if (zb > za && D.c_pillar > 0.0) {      // the pillar behind the window: body colour from here on, its edge leaning as designed
            const double c = 1.0 / std::hypot(1.0, D.dlo_lean), y0 = D.y_belt_r, zr = za + D.c_pillar, mid = 0.5 * std::max(0.0, D.H_roof - y0) * D.dlo_lean;
            for (size_t i = 0; i < N; ++i) Gs[i] = smin(Gs[i], (Z[i] - zr - (std::max(Hh[i], std::min(yw[i], Gt[i])) - y0) * D.dlo_lean + mid) * c, kc);
        }
    }
    double z_df = st.z_df, z_dr = st.z_dr;
    std::optional<double> z_B = st.z_B;
    double zinMin = 1e300; bool anyIn = false;
    for (size_t i = 0; i < N; ++i) if (Gs[i] > FRIT) { anyIn = true; zinMin = std::min(zinMin, Z[i]); }
    bool has_q = anyIn && (z_dr - zinMin) > (D.form ? 0.205 : 0.15);
    struct Piece { int lab; std::optional<double> za, zb; };
    vector<Piece> pieces;
    if (z_B) {
        pieces.push_back({LB_GLASS_SF, *z_B, std::nullopt});
        pieces.push_back({LB_GLASS_SR, has_q ? std::optional<double>(z_dr) : std::nullopt, *z_B});
    } else {
        pieces.push_back({LB_GLASS_SF, has_q ? std::optional<double>(z_dr) : std::nullopt, std::nullopt});
    }
    if (has_q) pieces.push_back({LB_GLASS_SQ, std::nullopt, z_dr});
    auto Gp = std::make_shared<vector<std::pair<int, Field>>>();
    for (auto& pc : pieces) {
        Field g = Gs;
        // Reserve actual sheet between panes. A ceramic border alone comes
        // away with the window when the glass shatters or a door detaches.
        const double post = !D.form ? 0 : utility ? 0.040 : D.gate_rear ? 0.024 : 0.014;
        const double corner = utility ? 0.045 : D.form ? 0.026 : 0.012;
        auto divider = [&](double z, size_t i) {
            return D.postZ(z, std::max(Hh[i], std::min(yw[i], Gt[i])));
        };
        if (pc.za) for (size_t i = 0; i < N; ++i) g[i] = smin(g[i], Z[i] - divider(*pc.za,i) - post, corner);
        if (pc.zb) for (size_t i = 0; i < N; ++i) g[i] = smin(g[i], divider(*pc.zb,i) - Z[i] - post, corner);
        Gp->push_back({pc.lab, std::move(g)});
    }
    const double s_side = 0.060, s_front = 0.035 - 0.022 * D.nose_edge, s_rear = 0.035;
    auto Gh = std::make_shared<Field>(F1([&](size_t i) { return smin(smin(ES[i] - s_side, eF[i] - s_front, 0.06), -sWH[i] - 0.08, 0.05); }));
    auto Gtr = std::make_shared<Field>(N);
    const bool bed = D.open_bed;
    if (bed) {   // the opening of the load bed, out to the tailgate's side gaps
        const auto& g = *b.gate;
        for (size_t i = 0; i < N; ++i) {
            double c = g.c + (1.0 - g.c) * clampd((Z[i] - g.z) / 0.08, 0.0, 1.0);
            (*Gtr)[i] = smin((g.x - X[i]) / c, D.z_bed - Z[i], 0.06);
        }
    } else if (D.lid_rear) {   // over the edge of the tail and down it (rearFeatures)
        const auto& g = *b.gate;
        for (size_t i = 0; i < N; ++i) {
            const double c = g.c + (1.0 - g.c) * clampd((Z[i] - g.z) / 0.08, 0.0, 1.0), lat = (g.x - X[i]) / c;
            (*Gtr)[i] = isHatch ? smin(smin(sB[i] + 0.05, smax(sBy[i] - 0.015, 0.020 - sBH[i], 0.03), 0.04), lat, 0.05) : smin(lat, -sBH[i] - 0.06, 0.05);
        }
    } else if (b.gate) {
        const auto& g = *b.gate;
        Field a1 = F1([&](size_t i) { return smax(yw[i], Hh[i], 0.02) - Bk[i]; });
        Field sa = sd(a1), sHB = sd(diff(Hh, Bk));
        for (size_t i = 0; i < N; ++i) {
            double c = g.c + (1.0 - g.c) * clampd((Z[i] - g.z) / 0.08, 0.0, 1.0);
            double lat = (g.x - X[i]) / c;
            double frame = smax(sa[i] - 0.015, sHB[i] + 0.045, 0.03);
            (*Gtr)[i] = smin(smin(sB[i] + 0.05, frame, 0.04), lat, 0.05);
        }
    } else if (isHatch) {
        for (size_t i = 0; i < N; ++i) (*Gtr)[i] = smin(smin(smin(sB[i] + 0.05, sBy[i] - 0.015, 0.04), ES[i] - s_side, 0.05), eR[i] - s_rear, 0.05);
    } else {
        for (size_t i = 0; i < N; ++i) (*Gtr)[i] = smin(smin(ES[i] - s_side, eR[i] - s_rear, 0.06), -sBH[i] - 0.06, 0.05);
    }
    auto Gdz = std::make_shared<Field>(F1([&](size_t i) { return a_belt - sBelt[i]; }));

    mark("openings");
    if (D.hood_line > 0.0)      // the bonnet's sharp lines: edges on either side keep them crisp
        for (double off : {-0.0130, -0.0045, 0.0045, 0.0130}) {
            vector<V2> cur;
            for (double z : linspace(D.z_cowl, D.z_nose, 220)) if (b.hood_k(z) > 0.12) cur.push_back({b.ell(z), b.top_u_at_x(z, b.hood_x(z) + off)});
            if (cur.size() > 6) chart.addLine(resample(cur, false, chart.hc), false, {}, false);
        }
    // ---- constraint lines
    vector<std::pair<vector<V2>, bool>> lines;
    auto addAll = [&](std::initializer_list<std::pair<const Field*, double>> q) {
        vector<std::pair<const Field*, double>> w(q);
        vector<vector<std::pair<vector<V2>, bool>>> r(w.size());
        parallelFor(int(w.size()), [&](int i) {
            for (auto& c : G->contours(*w[size_t(i)].first, w[size_t(i)].second)) r[size_t(i)].push_back({resample(c.first, c.second, chart.hc), c.second});
        }, 0);
        for (auto& o : r) for (auto& l : o) lines.push_back(std::move(l));
    };
    auto add = [&](const Field& F, double level, const double* zclip) {
        for (auto& c : G->contours(F, level)) {
            const vector<V2>& pts = c.first;
            if (zclip) {
                vector<char> m(pts.size());
                bool any = false;
                for (size_t k = 0; k < pts.size(); ++k) { double zz = b.z_of_ell(pts[k].x); m[k] = zz > zclip[0] && zz < zclip[1]; any |= bool(m[k]); }
                if (!any) continue;
                vector<vector<V2>> runs; vector<V2> cur;
                for (size_t k = 0; k < pts.size(); ++k) {
                    if (m[k]) cur.push_back(pts[k]);
                    else if (!cur.empty()) { runs.push_back(cur); cur.clear(); }
                }
                if (!cur.empty()) runs.push_back(cur);
                for (auto& r : runs) if (r.size() > 2) lines.push_back({resample(r, false, chart.hc), false});
                continue;
            }
            lines.push_back({resample(pts, c.second, chart.hc), c.second});
        }
    };
    addAll({{Gws.get(), 0.0}, {Gws.get(), FRIT}, {Gbk.get(), 0.0}, {Gbk.get(), FRIT}});
    for (auto& g : *Gp) addAll({{&g.second, 0.0}, {&g.second, FRIT}});
    mark("l:glass");
    addAll({{Gh.get(), GAP / 2}, {Gh.get(), -GAP / 2}});
    mark("l:hood");
    if (b.gate) {
        vector<V2> snaps(ms.gatePhis.size());
        parallelFor(int(snaps.size()), [&](int i) { Vec3 q = b.rear->points(ms.gatePhis[size_t(i)], 1.0); snaps[size_t(i)] = {b.ell(q.z), b.top_u_at_x(q.z, q.x)}; }, 0);
        const double zCorner = *std::max_element(b.re_z.begin(), b.re_z.end());
        auto ahead = [&](V2 p) {
            double z = b.z_of_ell(p.x);
            if (p.x > l0 && z > zCorner + 0.04) return z - zCorner;     // clear of the tail: only the sign counts, and a section is dear
            return p.x > l0 ? z - interp(b.top_x_at_u(z, p.y), b.re_x, b.re_z) : p.x - l0;
        };
        for (double lvl : {GAP / 2, -GAP / 2})
            for (auto& c : G->contours(*Gtr, lvl))
                for (auto& run : clipLine(c.first, ahead, snaps)) {
                    vector<V2> r = resample(run, false, chart.hc);
                    r.front() = run.front(); r.back() = run.back();
                    lines.push_back({r, false});
                }
    } else {
        addAll({{Gtr.get(), GAP / 2}, {Gtr.get(), -GAP / 2}});
    }
    mark("l:trunk");
    double zclip[2] = {z_dr - 0.03, z_df + 0.03};
    auto Gup = std::make_shared<Field>();   // two-tone: inside the foot of the front and rear screens
    if (D.two_tone) {
        Field f = sd(diff(Gt, Hh));
        *Gup = F1([&](size_t i) { return f[i] - 0.004; });
        auto part = [&](const Field& F, double level, const Field& keep, double lo) {
            for (auto& c : G->contours(F, level)) {
                vector<V2> cur;
                auto flush = [&] { if (cur.size() > 2) lines.push_back({resample(cur, false, chart.hc), false}); cur.clear(); };
                for (V2 q : c.first) if (G->sample(keep, q) > lo) cur.push_back(q); else flush();
                flush();
            }
        };
        part(*Gdz, 0.0, *Gup, 0.0);
        part(*Gup, 0.0, sBelt, a_belt + 0.004);
    } else
    add(*Gdz, 0.0, zclip);
    mark("l:belt");
    vector<double> cuts{z_df, z_dr};
    if (z_B) cuts.push_back(*z_B);
    if (bed)   // the shut line between cab and bed runs across the whole car
        for (double zz : {D.z_split - GAP / 2, D.z_split + GAP / 2}) {
            double l = b.ell(zz), L = b.section(zz)->L;
            vector<V2> ln;
            for (double u : linspace(L, 0.0, size_t(std::max(2, int(L / chart.hc)) + 1))) ln.push_back({l, u});
            lines.push_back({ln, false});
        }
    for (double zc : cuts) {
        for (double zz : {zc - GAP / 2, zc + GAP / 2}) {
            double l = b.ell(zz);
            auto s = b.section(zz);
            long first = -1;
            for (size_t j = 0; j < nB; ++j) if (G->sample(*Gdz, {l, Bv[j]}) > 0) { first = long(j); break; }
            double u_end = first >= 0 ? Bv[size_t(first)] - 0.02 : s->L - 0.12;
            u_end = std::max(0.0, u_end);
            int n = std::max(2, int((s->L - u_end) / chart.hc));
            vector<double> us = linspace(s->L, u_end, size_t(n + 1));
            vector<V2> ln;
            for (double u : us) ln.push_back({l, u});
            lines.push_back({ln, false});
        }
    }
    mark("lines");
    if (D.soft) {     // rows along the edge between roof, screens and side and along the foot of the side windows: pillars, roof
        // rails and belt reflect in one clean stroke. Where the two sets meet a fine even lattice takes over.
        auto edge = std::make_shared<Field>(sR), above = std::make_shared<Field>(sBelt);
        // the gaps of bonnet and boot have lines of their own; a row that runs into one at a shallow angle would close it
        auto atGap = [=](V2 q) { return G->sample(*Gh, q) > -0.016 || std::fabs(G->sample(*Gtr, q)) < (isHatch ? 0.017 : 0.014); };
        struct RowJob { const Field* F; double lvl; const Field* keep; double lo; bool gapToo; };
        vector<RowJob> jobs;      // read off side by side below, kept in this order
        auto rows = [&](const Field& F, double lvl, const Field& keep, double lo, bool gapToo = false) { jobs.push_back({&F, lvl, &keep, lo, gapToo}); };
        auto trace = [&](const RowJob& J, auto& lines) {
            const Field &F = *J.F, &keep = *J.keep; const double lvl = J.lvl, lo = J.lo; const bool gapToo = J.gapToo;
            for (auto& c : G->contours(F, lvl)) {
                vector<V2> cur;
                auto flush = [&] {
                    if (cur.size() > 12) {       // read off a grid the line trembles by fractions of a millimetre: enough to show in a reflection
                        vector<V2> r = resample(cur, false, 0.5 * chart.hc), t = r;
                        for (int it = 0; it < 40; ++it) {
                            for (size_t k = 1; k + 1 < r.size(); ++k) t[k] = {0.25 * r[k - 1].x + 0.5 * r[k].x + 0.25 * r[k + 1].x, 0.25 * r[k - 1].y + 0.5 * r[k].y + 0.25 * r[k + 1].y};
                            r.swap(t);
                        }
                        if (r.size() > 3) lines.push_back({resample(r, false, chart.hc), false});
                    }
                    cur.clear();
                };
                for (V2 q : c.first) if (G->sample(keep, q) > lo && (gapToo || !atGap(q))) cur.push_back(q); else flush();
                flush();
            }
        };
        // the rows reach as far as the round itself: wide on soft bodies, narrow on angular ones
        const double half = D.k_rail * std::tan(D.tumble * 3.14159265358979 / 180.0);
        const bool wide = half > 0.021;
        const double LO = wide ? 0.044 : 0.030, HI = wide ? 0.030 : 0.014, FOOT = 0.034, EDGE = wide ? 0.056 : 0.045;
        for (double lvl : {-0.030, -0.014, 0.0, 0.014}) rows(*edge, lvl, *above, 0.009);
        if (wide) { rows(*edge, -LO, *above, 0.012); rows(*edge, HI, *above, 0.030); }
        for (double lvl : {-0.013, -0.006, 0.0}) rows(*above, lvl, *edge, -0.030);
        rows(*above, 0.019, *edge, EDGE + 0.004);
        // behind the last window the wall stands on the body with a much wider round
        auto bare = std::make_shared<Field>(F1([&](size_t i) { return std::min((*edge)[i] - EDGE - 0.004, -Gs[i] - 0.014); }));
        const double WIDE = 0.064;
        const bool sweep = D.ledge_end > -1e8;
        if (sweep) for (double lvl : {-0.026, -0.0195, 0.006, 0.0125, 0.034, 0.049}) rows(*above, lvl, *bare, 0.0);
        // a hatch opens along the pillar: its shut line gets a companion on either side there
        const bool alongPillar = isHatch && (!b.gate || D.lid_rear) && !D.open_bed;
        auto pillar = std::make_shared<Field>(F1([&](size_t i) { return std::min(0.046 + sR[i], 0.040 - sR[i]); }));
        if (alongPillar) for (double lvl : {-(GAP / 2 + 0.008), GAP / 2 + 0.008}) rows(*Gtr, lvl, *pillar, 0.0, true);
        // the feet of the screens: rows along the round between glass and bonnet or deck, up to the pillars' own lattice
        auto inward = std::make_shared<Field>(F1([&](size_t i) { return -sR[i]; }));
        auto footW = std::make_shared<Field>(sWH), footB = std::make_shared<Field>(sBH);
        const double FOOT_LO = -0.036, FOOT_HI = 0.012 + FRIT, IN = wide ? 0.060 : 0.050;
        for (auto& f : {footW, footB}) for (double lvl : {-0.030, -0.018, -0.006, 0.004, 0.012 + 0.5 * FRIT}) rows(*f, lvl, *inward, IN);
        const bool top = upright > 0.5; const double ROUND = std::min(0.070, 0.85 * D.k_rhdr);      // the edge between roof and tailgate
        if (top) for (double lvl : {-0.0270, -0.0180, -0.0100, -0.0040, 0.0020, 0.18 * ROUND, 0.42 * ROUND, 0.70 * ROUND, ROUND}) rows(*Edge, lvl, *inward, IN);
        vector<std::decay_t<decltype(lines)>> traced(jobs.size());
        parallelFor(int(jobs.size()), [&](int i) { trace(jobs[size_t(i)], traced[size_t(i)]); }, 0);
        for (auto& t : traced) for (auto& l : t) lines.push_back(std::move(l));
        auto base = chart.pointsFn;
        const double fine = std::max(0.0038, 0.28 * chart.h);
        chart.pointsFn = [=](vector<V2>& p, vector<double>& sp) {
            base(p, sp);
            size_t k = 0;
            for (size_t i = 0; i < p.size(); ++i) {
                const double e = G->sample(*edge, p[i]), a = G->sample(*above, p[i]);
                const bool rail = e > -LO - 0.016 && e < HI + 0.012 && a > -0.020, foot = (a > -0.020 && a < FOOT && e > -LO - 0.016) || (sweep && a > -0.034 && a < WIDE && G->sample(*bare, p[i]) > 0);
                const bool screen = e < -IN && ((G->sample(*footW, p[i]) > FOOT_LO && G->sample(*footW, p[i]) < FOOT_HI) || (G->sample(*footB, p[i]) > FOOT_LO && G->sample(*footB, p[i]) < FOOT_HI));
                const bool gap = alongPillar && G->sample(*pillar, p[i]) > 0 && std::fabs(G->sample(*Gtr, p[i])) < 0.019;
                const double t = top ? G->sample(*Edge, p[i]) : 1.0;
                const bool brow = top && e < -IN && t > -0.0320 && t < ROUND + 0.006;
                if (((!rail && !foot && !screen && !brow) || atGap(p[i])) && !gap) { p[k] = p[i]; sp[k++] = sp[i]; }
            }
            p.resize(k); sp.resize(k);
            for (size_t i = 0; i < nA; ++i) for (size_t j = 0; j < nB; ++j) {      // the corners
                const double e = (*edge)[i * nB + j], a = (*above)[i * nB + j];
                if (a > -0.020 && a < FOOT + 0.004 && e > -LO - 0.016 && e < EDGE + 0.004 && !atGap({A[i], Bv[j]})) {
                    p.push_back({A[i], Bv[j]}); sp.push_back(fine);
                    if (i + 1 < nA && j + 1 < nB) { p.push_back({0.5 * (A[i] + A[i + 1]), 0.5 * (Bv[j] + Bv[j + 1])}); sp.push_back(fine); }
                }
            }
        };
    }
    mark("rows");
    for (auto& ln : lines) chart.addLine(ln.first, ln.second, {}, false);

    // ---- face labels
    struct DoorRange { int lab; double za, zb; };
    auto doors = std::make_shared<vector<DoorRange>>();
    if (z_B) { doors->push_back({LB_DOOR_F, *z_B, z_df}); doors->push_back({LB_DOOR_R, z_dr, *z_B}); }
    else doors->push_back({LB_DOOR_F, z_dr, z_df});
    auto cutsP = std::make_shared<vector<double>>(cuts);
    const Body* bp = &b;
    const double zSplit = D.z_split;
    chart.labelFn = [=](const V2* c, size_t n, int* lab) {
        for (size_t i = 0; i < n; ++i) {
            int out = LB_BODY; bool done = false;
            auto put = [&](bool m, int name) { if (m && !done) { out = name; done = true; } };
            double zc = bp->z_of_ell(c[i].x);
            double gws = G->sample(*Gws, c[i]);
            put(gws > FRIT, LB_GLASS_WS); put(gws > 0, LB_FRIT_WS);
            double gbk = G->sample(*Gbk, c[i]);
            put(gbk > FRIT, LB_GLASS_BK); put(gbk > 0, LB_FRIT_BK);
            for (auto& g : *Gp) { double v = G->sample(g.second, c[i]); put(v > FRIT, g.first); put(v > 0, g.first + 1); }
            double gh = G->sample(*Gh, c[i]);
            put(gh > GAP / 2, LB_HOOD); put(gh > -GAP / 2, LB_GAP);
            double gt = G->sample(*Gtr, c[i]);
            if (bed) { put(gt > -GAP / 2, LB_BED); put(std::fabs(zc - zSplit) < GAP / 2, LB_GAP); }
            put(gt > GAP / 2, LB_TRUNK); put(gt > -GAP / 2, LB_GAP);
            const double gdv = G->sample(*Gdz, c[i]);
            bool gd = gdv > 0;
            if (!gd && gdv > a_belt - a_glass - 0.004) for (auto& g : *Gp) gd |= G->sample(g.second, c[i]) > -0.010;    // the narrow strip under the glass belongs to the door
            for (double z : *cutsP) put(gd && std::fabs(zc - z) < GAP / 2, LB_GAP);
            for (auto& r : *doors) put(gd && zc > r.za && zc < r.zb, r.lab);
            if ((out == LB_BODY || out == LB_TRUNK) && !gd && !Gup->empty() && G->sample(*Gup, c[i]) > 0) out |= LB_UPPER;
            lab[i] = out;
        }
    };
}

void rearFeatures(const Body& b, Chart& chart, const Mesher& ms, double STEP) {
    const EndChart& ec = *b.rear;
    const auto& g = *b.gate;
    double S = ec.S_ref;
    vector<double> A = linspace(0.0, S, size_t(std::ceil(S / STEP)) + 1);
    double Vmax = 0;
    for (double p : linspace(0.0, 1.0, 30)) Vmax = std::max(Vmax, ec.profile(p)->v.back());
    vector<double> Bv = arange(0.0, Vmax + 0.05, STEP);
    auto G = std::make_shared<FieldGrid>(A, Bv);
    size_t nA = A.size(), nB = Bv.size();
    auto F = std::make_shared<Field>(nA * nB);
    parallelFor(int(nA), [&](int ii) {
        size_t i = size_t(ii);
        auto pr = ec.profile(std::min(A[i] / S, 1.0));
        vector<double> px(pr->pts.size()), py(pr->pts.size());
        for (size_t k = 0; k < px.size(); ++k) { px[k] = pr->pts[k].x; py[k] = pr->pts[k].y; }
        double yg = interp(g.tau, pr->tau, py);
        for (size_t j = 0; j < nB; ++j) {
            double x = interp(Bv[j], pr->v, px);
            double y = interp(Bv[j], pr->v, py) + std::max(Bv[j] - pr->v.back(), 0.0);
            (*F)[i * nB + j] = smin((g.x - x) / g.c, y - yg, 0.07);
        }
    });
    vector<V2> snaps;
    for (double ph : ms.gatePhis) snaps.push_back({ph * S, ec.profile(ph)->v.back()});
    auto inside = [&](V2 p) { return ec.profile(std::min(p.x / S, 1.0))->v.back() - p.y; };
    for (double lvl : {GAP / 2, -GAP / 2})
        for (auto& c : G->contours(*F, lvl))
            for (auto& run : clipLine(c.first, inside, snaps)) {
                vector<V2> r = resample(run, false, chart.hc);
                r.front() = run.front(); r.back() = run.back();
                chart.addLine(r, false, {}, false);
            }
    chart.labelFn = [G, F](const V2* c, size_t n, int* lab) {
        for (size_t i = 0; i < n; ++i) {
            double f = G->sample(*F, c[i]);
            lab[i] = f > GAP / 2 ? LB_TRUNK : (f > -GAP / 2 ? LB_GAP : LB_BODY);
        }
    };
}

void sideFeatures(const Body& b, Chart& chart, const Stations& st, double STEP) {
    vector<double> A = arange(b.z_rc - 2 * STEP, b.z_fc + 2 * STEP, STEP);
    double Vmax = 0;
    for (double z : linspace(b.z_rc, b.z_fc, 40)) Vmax = std::max(Vmax, b.side_profile(z)->v.back());
    vector<double> Bv = arange(-0.02, Vmax + 0.06, STEP);
    auto G = std::make_shared<FieldGrid>(A, Bv);
    size_t nA = A.size(), nB = Bv.size(), N = nA * nB;
    Field Y(N), Z(N);
    parallelFor(int(nA), [&](int ii) {
        size_t i = size_t(ii);
        double zz = clampd(A[i], b.z_rc, b.z_fc);
        auto pr = b.side_profile(zz);
        for (size_t j = 0; j < nB; ++j) {
            double v = Bv[j];
            double y = interp(v, pr->v, pr->y);
            if (v > pr->v.back()) y = pr->y.back() + (v - pr->v.back());
            if (v < 0) y = pr->y.front() + v;
            Y[i * nB + j] = y; Z[i * nB + j] = A[i];
        }
    });
    double z_df = st.z_df, z_dr = st.z_dr, y_db = st.y_db;
    std::optional<double> z_B = st.z_B;
    Field arch(N), botRaw(N);
    for (size_t i = 0; i < N; ++i) {
        double Rf_, Rr_;
        double af = b.arch_dist(0, Z[i], Y[i], &Rf_), ar = b.arch_dist(1, Z[i], Y[i], &Rr_);
        arch[i] = std::min((af - 1.0) * Rf_, (ar - 1.0) * Rr_) - 0.035;
        botRaw[i] = Y[i] - y_db;
    }
    Field bot = G->sd(botRaw);
    auto Fd = std::make_shared<Field>(N);
    for (size_t i = 0; i < N; ++i) (*Fd)[i] = smin(std::min(z_df - Z[i], Z[i] - z_dr), smin(bot[i], arch[i], 0.05), 0.05);
    vector<double> specials{z_df - GAP / 2, z_df + GAP / 2, z_dr - GAP / 2, z_dr + GAP / 2};
    if (z_B) { specials.push_back(*z_B - GAP / 2); specials.push_back(*z_B + GAP / 2); }
    auto Vtop = [&](double z) { return b.side_profile(z)->v.back(); };
    auto crossP = [&](V2 p, V2 q) {
        double fp = p.y - Vtop(p.x), fq = q.y - Vtop(q.x);
        double t = fp != fq ? fp / (fp - fq) : 0.5;
        double z = p.x + (q.x - p.x) * t;
        double zs = specials[0];
        for (double s : specials) if (std::fabs(s - z) < std::fabs(zs - z)) zs = s;
        if (std::fabs(zs - z) < 0.003) z = zs;
        return V2{z, Vtop(z)};
    };
    auto clipTop = [&](const vector<V2>& pts) {
        vector<vector<V2>> runs; vector<V2> cur;
        vector<char> in(pts.size());
        for (size_t k = 0; k < pts.size(); ++k) in[k] = pts[k].y <= Vtop(pts[k].x);
        for (size_t k = 0; k < pts.size(); ++k) {
            if (in[k]) {
                if (cur.empty() && k > 0 && !in[k - 1]) cur.push_back(crossP(pts[k - 1], pts[k]));
                cur.push_back(pts[k]);
            } else if (!cur.empty()) {
                cur.push_back(crossP(pts[k - 1], pts[k]));
                runs.push_back(cur); cur.clear();
            }
        }
        if (!cur.empty()) runs.push_back(cur);
        return runs;
    };
    for (double lvl : {GAP / 2, -GAP / 2}) {
        for (auto& c : G->contours(*Fd, lvl)) {
            if (c.second) { chart.addLine(resample(c.first, true, chart.hc), true, {}, false); continue; }
            for (auto& run : clipTop(c.first)) {
                if (run.size() >= 2) {
                    vector<V2> r = resample(run, false, chart.hc);
                    r.front() = run.front(); r.back() = run.back();
                    chart.addLine(r, false, {}, false);
                }
            }
        }
    }
    if (z_B) {
        for (double zz : {*z_B - GAP / 2, *z_B + GAP / 2}) {
            auto pr = b.side_profile(zz);
            double v0 = interp(y_db - GAP / 2 - 0.004, pr->y, pr->v);
            int n = std::max(2, int((pr->v.back() - v0) / chart.hc));
            vector<V2> ln;
            for (double v : linspace(v0, pr->v.back(), size_t(n + 1))) ln.push_back({zz, v});
            chart.addLine(ln, false, {}, false);
        }
    }
    const bool bed = b.d.open_bed;
    const double zSplit = b.d.z_split;
    if (bed)
        for (double zz : {zSplit - GAP / 2, zSplit + GAP / 2}) {
            auto pr = b.side_profile(zz);
            int n = std::max(2, int(pr->v.back() / chart.hc));
            vector<V2> ln;
            for (double v : linspace(0.0, pr->v.back(), size_t(n + 1))) ln.push_back({zz, v});
            chart.addLine(ln, false, {}, false);
        }
    // the sharp lines of the flank get a row of edges on either side, so that they stay crisp
    for (int w = 0; w < 2; ++w) {
        if ((w ? b.d.swage : b.d.line) <= 0.0) continue;
        for (double off : w ? vector<double>{-0.0130, -0.0045, 0.0045, 0.0130} : lineRows(b)) {      // where the bend starts and where it has settled
            vector<V2> cur;
            auto flush = [&] { if (cur.size() > 4) chart.addLine(resample(cur, false, chart.hc), false, {}, false); cur.clear(); };
            for (double z : linspace(b.z_rc + 0.006, b.z_fc - 0.006, 164)) {
                if (w && b.line_k(w, z) < 0.12) { flush(); continue; }     // the shoulder line keeps its rows to the ends of the car
                auto pr = b.side_profile(z);
                cur.push_back({z, interp(b.line_y(w, z) + off, pr->y, pr->v)});
            }
            flush();
        }
    }
    if (b.d.scoop > 0.0) {
        const auto& sc = b.scoop;
        auto at = [&](double z, double y) { auto pr = b.side_profile(z); return V2{z, interp(y, pr->y, pr->v)}; };
        auto edge = [&](bool top, double off, double za) {       // along the lower or upper wall
            vector<V2> l;
            for (double z : linspace(sc.z1 + 0.0125, za, 120)) { double lo, hi; b.scoop_span(z, lo, hi); l.push_back(at(z, top ? hi - off : lo + off)); }
            chart.addLine(resample(l, false, chart.hc), false, {}, false);
        };
        for (double o : {0.0, 0.007, 0.013, 0.019, 0.026}) edge(false, o, sc.z0 - 0.03);
        for (double o : {0.0, 0.0055, 0.010, 0.0145, 0.020}) edge(true, o, sc.z0 - 0.03);
        for (double o : {0.0, 0.004, 0.008}) {      // the back wall
            double lo, hi; b.scoop_span(sc.z1 + o, lo, hi); vector<V2> l;
            for (double q : {0.0, 0.007, 0.013, 0.019, 0.026}) l.push_back(at(sc.z1 + o, lo + q));      // the corners keep the rows of the walls
            const int n = std::max(4, int((hi - lo - 0.046) / chart.hc));
            for (int k = 1; k < n; ++k) l.push_back(at(sc.z1 + o, lo + 0.026 + (hi - lo - 0.046) * k / n));
            for (double q : {0.020, 0.0145, 0.010, 0.0055, 0.0}) l.push_back(at(sc.z1 + o, hi - q));
            chart.addLine(l, false, {}, false);
        }
        vector<V2> l; double lo, hi; b.scoop_span(sc.zv, lo, hi);
        for (double y : linspace(lo + 0.0265, hi - 0.0205, 40)) l.push_back(at(sc.zv, y));
        chart.addLine(resample(l, false, chart.hc), false, {}, false);
    }
    // rows along the rolled lip of the wheel arches: its highlight follows the opening in one clean stroke
    if (b.d.arch_lip > 0.0)
        for (int axle = 0; axle < 2; ++axle) for (double off : {0.0055, 0.0110, 0.0170, 0.0230, 0.0295}) {
            const double zh = axle ? b.zR : b.zF, yh = axle ? b.d.rr : b.d.rf, R = (axle ? b.d.Rar : b.d.Raf) + off, p = 2.0 + 1.4 * b.d.arch_trap;
            vector<V2> cur;
            auto flush = [&] { if (cur.size() > 6) chart.addLine(resample(cur, false, chart.hc), false, {}, false); cur.clear(); };
            auto put = [&](double z, double y) {
                if (z < b.z_rc + 0.012 || z > b.z_fc - 0.012 || y < b.y_low(z) + 0.014) { flush(); return; }
                auto pr = b.side_profile(z);
                const V2 q{z, interp(y, pr->y, pr->v)};
                if (y > pr->y.back() - 0.012 || (b.d.line > 0.0 && y > b.line_y(0, z) - 0.020) || std::fabs(G->sample(*Fd, q)) < GAP / 2 + 0.0022 || (bed && std::fabs(z - zSplit) < 0.008)) { flush(); return; }
                cur.push_back(q);
            };
            const int nl = std::max(8, int((yh - b.d.y_sill) / 0.008));
            for (int k = 0; k < nl; ++k) put(zh - R, (b.d.y_sill - 0.03 + (yh - b.d.y_sill + 0.03) * k / nl));
            for (int k = 0; k <= 200; ++k) {
                const double t = kPi * (1.0 - k / 200.0), c = std::cos(t), s = std::sin(t), rr = 1.0 / std::pow(std::pow(std::fabs(c), p) + std::pow(std::fabs(s), p), 1.0 / p);
                put(zh + R * c * rr, yh + R * s * rr);
            }
            for (int k = nl - 1; k >= 0; --k) put(zh + R, (b.d.y_sill - 0.03 + (yh - b.d.y_sill + 0.03) * k / nl));
            flush();
        }
    const Body* bp = &b;
    chart.labelFn = [G, Fd, z_B, bed, zSplit, bp](const V2* c, size_t n, int* lab) {
        for (size_t i = 0; i < n; ++i) {
            double f = G->sample(*Fd, c[i]), z = c[i].x;
            bool door = f > GAP / 2, gap = std::fabs(f) <= GAP / 2;
            int out = LB_BODY;
            if (z_B) {
                gap = gap || (door && std::fabs(z - *z_B) < GAP / 2);
                door = door && !gap;
                if (door) out = z > *z_B ? LB_DOOR_F : (z < *z_B ? LB_DOOR_R : LB_BODY);
            } else if (door) out = LB_DOOR_F;
            if (bed && std::fabs(z - zSplit) < GAP / 2) gap = true;
            if (gap) out = LB_GAP;
            if (out == LB_BODY && bp->d.scoop > 0.0 && z > bp->scoop.z1 + 0.0002 && z < bp->scoop.zv) {
                double lo, hi; bp->scoop_span(z, lo, hi); auto pr = bp->side_profile(z); const double y = interp(c[i].y, pr->v, pr->y);
                if (y > lo + 0.013 && y < hi - 0.010) out = LB_VENT;
            }
            lab[i] = out;
        }
    };
}

}  // namespace

// ------------------------------------------------------------------------------------------ public
const char* labelName(int l) {
    static const char* n[LB_COUNT] = {"body", "door_f", "door_r", "gap", "hood", "trunk", "glass_ws", "frit_ws", "glass_bk", "frit_bk",
                                      "glass_sf", "frit_sf", "glass_sr", "frit_sr", "glass_sq", "frit_sq", "bed", "vent"};
    return (l >= 0 && l < LB_COUNT) ? n[l] : "?";
}

Stations stations(const Body& b) {
    const Design& D = b.d;
    Stations st;
    st.z_df = std::min(b.zF - D.Raf - 0.07, D.z_cowl + 0.02);
    if (D.doors >= 4) {
        st.z_dr = b.zR + 0.30 * D.Rar;
        st.z_B = st.z_df - 0.53 * (st.z_df - st.z_dr);
    } else {
        st.z_dr = std::max(b.zR + D.Rar + (D.scoop > 0.0 ? 0.50 : 0.10), st.z_df - 1.22);
    }
    if (D.style == "van") {   // the front doors sit over the wheels, a sliding door behind them
        st.z_df = std::min(D.z_cowl - 0.06, b.zF + 0.62 * D.Raf);
        if (D.doors >= 4) {
            st.z_B = std::min(st.z_df - (D.form ? 1.27 : 0.98), b.zF - D.Raf - 0.42);
            st.z_dr = std::max(b.zR + 0.45 * D.Rar, *st.z_B - 1.20);
        } else {
            st.z_dr = std::min(st.z_df - 1.02, b.zF - D.Raf - 0.42);
        }
    }
    if (D.open_bed) {   // the cab ends at the bed
        st.z_dr = std::max(D.z_split + 0.10, D.doors >= 4 ? -1e9 : st.z_df - 1.25);
        if (D.doors >= 4) st.z_B = st.z_df - 0.53 * (st.z_df - st.z_dr);
    }
    if (D.form && st.z_B && D.style != "van") {
        // Preserve rear door room when the wheelbase is shortened.
        const double room = st.z_df - st.z_dr;
        if (room > 0.0) *st.z_B = st.z_df - std::clamp(1.28, 0.52 * room, 0.575 * room);
    }
    st.y_db = D.y_sill + 0.07;
    return st;
}

MeshDensity MeshDensity::scaled(double f) const {
    MeshDensity d = *this;
    // Coarsen straight runs at distance while keeping enough samples to
    // follow the change in normal at arch and rocker transitions.
    const double bendScale = std::min(f, double(2.2f));
    d.h *= f; d.hc *= bendScale; d.hMin *= bendScale; d.hMax *= f; d.rowMax *= f;
    d.theta *= bendScale;
    d.fieldStep = fieldStep * std::min(f, 2.0);
    d.scale = scale * f;
    return d;
}

void parallelTasks(int n, const std::function<void(int)>& fn) { parallelFor(n, fn, 0); }

HalfMesh buildHalf(const Body& b, const MeshDensity& dens) {
    auto t0 = std::chrono::high_resolution_clock::now();
    static const bool prof = std::getenv("VG_PROF") != nullptr;
    auto tm = t0;
    auto mark = [&](const char* what) {
        if (!prof) return;
        auto t = std::chrono::high_resolution_clock::now();
        std::fprintf(stderr, "    half %-10s %7.1f ms\n", what, std::chrono::duration<double, std::milli>(t - tm).count());
        tm = t;
    };
    HalfMesh out;
    out.st = stations(b);
    Mesher ms(b, dens);
    vector<double> sp{out.st.z_df, out.st.z_dr};
    if (out.st.z_B) sp.push_back(*out.st.z_B);
    for (double z : sp) for (int s : {-1, 1}) ms.specialZ.push_back(z + s * GAP / 2);
    ms.buildCharts();
    mark("charts");
    parallelFor(3, [&](int k) {   // each writes its own chart
        if (k == 0) topFeatures(b, ms.top, out.st, ms, dens.fieldStep);
        else if (k == 1) sideFeatures(b, ms.side, out.st, dens.fieldStep);
        else if (b.gate) rearFeatures(b, ms.rear, ms, dens.fieldStep);
    }, 0);
    mark("features");
    out.gatePhis = ms.gatePhis;

    Chart* charts[4] = {&ms.side, &ms.top, &ms.front, &ms.rear};
    // VG_PROF: time spent in each chart's callbacks
    std::atomic<long long> cbNs[4][4] = {};
    if (prof) {
        for (int k = 0; k < 4; ++k) {
            auto wrapMap = [&, k](std::function<void(const V2*, size_t, V3d*)>& f, int slot) {
                if (!f) return;
                auto g = f;
                f = [g, &cbNs, k, slot](const V2* uv, size_t n, V3d* o) {
                    auto t = std::chrono::high_resolution_clock::now(); g(uv, n, o);
                    cbNs[k][slot] += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now() - t).count();
                };
            };
            wrapMap(charts[k]->mapFn, 0); wrapMap(charts[k]->normalFn, 1);
            if (charts[k]->labelFn) { auto g = charts[k]->labelFn; charts[k]->labelFn = [g, &cbNs, k](const V2* c, size_t n, int* l) {
                auto t = std::chrono::high_resolution_clock::now(); g(c, n, l);
                cbNs[k][2] += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now() - t).count(); }; }
            if (charts[k]->pointsFn) { auto g = charts[k]->pointsFn; charts[k]->pointsFn = [g, &cbNs, k](vector<V2>& p, vector<double>& sp) {
                auto t = std::chrono::high_resolution_clock::now(); g(p, sp);
                cbNs[k][3] += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now() - t).count(); }; }
        }
    }
    auto chartMs = [&](int k) {
        auto t0c = std::chrono::high_resolution_clock::now(); charts[k]->build();
        if (prof) std::fprintf(stderr, "      chart %d: %6.1f ms total, map %.1f normal %.1f label %.1f points %.1f, %zu tris\n", k,
            std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0c).count(),
            cbNs[k][0] / 1e6, cbNs[k][1] / 1e6, cbNs[k][2] / 1e6, cbNs[k][3] / 1e6, charts[k]->tris.size());
    };
    {
        const int order[4] = {1, 0, 3, 2};   // the longest first
        parallelFor(4, [&](int k) { chartMs(order[k]); }, 0);
    }
    mark("build");
    const Design& D = b.d;
    double cz = 0.5 * (D.z_nose + D.z_tail);
    vector<Vec3> P, N;
    vector<std::array<int, 3>> T;
    vector<uint8_t> L, chartOf;
    vector<int> localOf;
    for (Chart* c : charts) {
        int base = int(P.size());
        // consistent outward winding
        double s = 0;
        for (auto& t : c->tris) {
            Vec3 a = toVec(c->P[size_t(t[0])]), bb = toVec(c->P[size_t(t[1])]), cc = toVec(c->P[size_t(t[2])]);
            Vec3 n = cross(sub(bb, a), sub(cc, a));
            Vec3 ctr{(a.x + bb.x + cc.x) / 3, (a.y + bb.y + cc.y) / 3, (a.z + bb.z + cc.z) / 3};
            s += dot(n, sub(ctr, Vec3{0.0, 0.45 * D.H, cz}));
        }
        if (s < 0) for (auto& t : c->tris) std::swap(t[1], t[2]);
        // surface normals look the way the triangles do
        vector<Vec3> vn(c->P.size(), Vec3{0, 0, 0});
        for (auto& t : c->tris) {
            Vec3 a = toVec(c->P[size_t(t[0])]), bb = toVec(c->P[size_t(t[1])]), cc = toVec(c->P[size_t(t[2])]);
            Vec3 n = cross(sub(bb, a), sub(cc, a));
            for (int k = 0; k < 3; ++k) { Vec3& v = vn[size_t(t[k])]; v = {v.x + n.x, v.y + n.y, v.z + n.z}; }
        }
        double sg = 0;
        for (size_t i = 0; i < vn.size(); ++i) sg += dot(vn[i], toVec(c->N[i]));
        for (size_t i = 0; i < c->P.size(); ++i) {
            P.push_back(toVec(c->P[i]));
            Vec3 n = toVec(c->N[i]);
            N.push_back(sg < 0 ? Vec3{-n.x, -n.y, -n.z} : n);
        }
        for (size_t k = 0; k < c->tris.size(); ++k) {
            auto t = c->tris[k];
            T.push_back({t[0] + base, t[1] + base, t[2] + base});
            L.push_back(uint8_t(c->labels[k]));
            chartOf.push_back(uint8_t(c == &ms.side ? 0 : c == &ms.top ? 1 : c == &ms.front ? 2 : 3));
            localOf.push_back(int(k));
        }
    }
    // weld identical seam vertices
    struct KeyH { size_t operator()(const std::array<int64_t, 3>& k) const { return size_t(k[0] * 73856093 ^ k[1] * 19349663 ^ k[2] * 83492791); } };
    std::unordered_map<std::array<int64_t, 3>, int, KeyH> map;
    vector<int> inv(P.size());
    vector<Vec3> P2, M;
    for (size_t i = 0; i < P.size(); ++i) {
        std::array<int64_t, 3> key{std::llround(P[i].x * 1e6), std::llround(P[i].y * 1e6), std::llround(P[i].z * 1e6)};
        auto it = map.find(key);
        if (it == map.end()) { it = map.emplace(key, int(P2.size())).first; P2.push_back(P[i]); M.push_back({0, 0, 0}); }
        inv[i] = it->second;
        Vec3& m = M[size_t(it->second)];
        m = {m.x + N[i].x, m.y + N[i].y, m.z + N[i].z};
    }
    for (size_t i = 0; i < P2.size(); ++i) {
        if (std::fabs(P2[i].x) < 1e-6) M[i].x = 0.0;
        double l = std::max(norm(M[i]), 1e-12);
        M[i] = {M[i].x / l, M[i].y / l, M[i].z / l};
    }
    for (size_t k = 0; k < T.size(); ++k) {
        std::array<int, 3> t{inv[size_t(T[k][0])], inv[size_t(T[k][1])], inv[size_t(T[k][2])]};
        if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2]) continue;
        Vec3 fn = cross(sub(P2[size_t(t[1])], P2[size_t(t[0])]), sub(P2[size_t(t[2])], P2[size_t(t[0])]));
        Vec3 ns{M[size_t(t[0])].x + M[size_t(t[1])].x + M[size_t(t[2])].x, M[size_t(t[0])].y + M[size_t(t[1])].y + M[size_t(t[2])].y,
                M[size_t(t[0])].z + M[size_t(t[1])].z + M[size_t(t[2])].z};
        if (norm(fn) > 2e-7 && dot(fn, ns) < 0) {
            ++out.turned;
            if (prof) {
                Vec3 c{(P2[size_t(t[0])].x + P2[size_t(t[1])].x + P2[size_t(t[2])].x) / 3, (P2[size_t(t[0])].y + P2[size_t(t[1])].y + P2[size_t(t[2])].y) / 3,
                       (P2[size_t(t[0])].z + P2[size_t(t[1])].z + P2[size_t(t[2])].z) / 3};
                std::fprintf(stderr, "    turned at %.3f %.3f %.3f label %s chart %d area %.2e\n", c.x, c.y, c.z, labelName(Label(L[k] & ~LB_UPPER)), int(chartOf[k]), 0.5 * norm(fn));
                const Chart& ch = *charts[chartOf[k] == 0 ? 0 : chartOf[k] == 1 ? 1 : chartOf[k] == 2 ? 2 : 3];
                auto lt = ch.tris[size_t(localOf[k])];
                for (int q = 0; q < 3; ++q) {
                    const V2& u = ch.uv[size_t(lt[size_t(q)])]; const V3d& pp = ch.P[size_t(lt[size_t(q)])]; const V3d& nn = ch.N[size_t(lt[size_t(q)])];
                    std::fprintf(stderr, "        uv %.5f %.5f  P %.5f %.5f %.5f  N %.3f %.3f %.3f\n", u.x, u.y, pp.x, pp.y, pp.z, nn.x, nn.y, nn.z);
                }
            }
        }
        out.T.push_back(t);
        out.L.push_back(uint8_t(L[k] & ~LB_UPPER));
        if (b.d.two_tone) out.upper.push_back(L[k] & LB_UPPER ? 1 : 0);
    }
    if (b.d.soft) {      // Where the top edge of a door runs out into the corner of a window single triangles land on the wrong panel and
        // leave teeth in the shut line. A triangle with two neighbours on the other side of that line goes over to them.
        const size_t nt = out.T.size(); std::unordered_map<uint64_t, std::array<int, 2>> em; em.reserve(nt * 2);
        auto key = [](int a, int c) { return (uint64_t(uint32_t(std::min(a, c))) << 32) | uint32_t(std::max(a, c)); };
        auto near = [&](size_t t) {      // only the narrow band at the belt line
            const auto& q = out.T[t]; const double y = (P2[size_t(q[0])].y + P2[size_t(q[1])].y + P2[size_t(q[2])].y) / 3, z = (P2[size_t(q[0])].z + P2[size_t(q[1])].z + P2[size_t(q[2])].z) / 3;
            return (out.L[t] == LB_BODY || out.L[t] == LB_DOOR_F || out.L[t] == LB_DOOR_R) && std::fabs(y - b.y_e(z)) < 0.05;
        };
        vector<int> band; for (size_t t = 0; t < nt; ++t) if (near(t)) band.push_back(int(t));
        for (int t : band) for (int k = 0; k < 3; ++k) { auto it = em.emplace(key(out.T[size_t(t)][size_t(k)], out.T[size_t(t)][size_t((k + 1) % 3)]), std::array<int, 2>{t, -1}); if (!it.second) it.first->second[1] = t; }
        for (int round = 0; round < 4; ++round) {
            vector<std::pair<int, uint8_t>> flip;
            for (int t : band) {
                int n = 0; uint8_t to = 0; const uint8_t me = out.L[size_t(t)];
                for (int k = 0; k < 3; ++k) { const auto& e = em[key(out.T[size_t(t)][size_t(k)], out.T[size_t(t)][size_t((k + 1) % 3)])]; const int o = e[0] == t ? e[1] : e[0]; if (o >= 0 && out.L[size_t(o)] != me && (me == LB_BODY) != (out.L[size_t(o)] == LB_BODY)) ++n, to = out.L[size_t(o)]; }
                if (n >= 2) flip.push_back({t, to});
            }
            if (flip.empty()) break;
            // one side at a time, so that two neighbours never just swap
            const bool toDoor = round % 2 == 0; for (auto& f : flip) if ((f.second != LB_BODY) == toDoor) out.L[size_t(f.first)] = f.second;
        }
    }
    mark("merge");
    out.P = std::move(P2);
    out.N = std::move(M);
    out.ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return out;
}

}  // namespace vg::gen
