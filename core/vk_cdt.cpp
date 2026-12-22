// vk_cdt.cpp - constrained Delaunay triangulation + chart mesher, see vk_cdt.h
#include "vk_cdt.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <unordered_map>
#include <utility>

namespace vg { namespace gen {

namespace {

// =====================================================================================================
// Exact arithmetic (Shewchuk-style expansions) and filtered predicates
// =====================================================================================================
constexpr double kEpsM = 1.1102230246251565e-16;          // 2^-53
constexpr double kSplitter = 134217729.0;                 // 2^27 + 1
constexpr double kCcwErrA = (3.0 + 16.0 * kEpsM) * kEpsM;
constexpr double kIccErrA = (10.0 + 96.0 * kEpsM) * kEpsM;

inline void twoSum(double a, double b, double& x, double& y) {
    x = a + b; double bv = x - a; double av = x - bv; y = (a - av) + (b - bv);
}
inline void twoDiff(double a, double b, double& x, double& y) {
    x = a - b; double bv = a - x; double av = x + bv; y = (a - av) + (bv - b);
}
inline void splitD(double a, double& hi, double& lo) {
    double c = kSplitter * a; double ab = c - a; hi = c - ab; lo = a - hi;
}
inline void twoProdPresplit(double a, double b, double bh, double bl, double& x, double& y) {
    x = a * b; double ah, al; splitD(a, ah, al);
    double e1 = x - ah * bh; double e2 = e1 - al * bh; double e3 = e2 - ah * bl; y = al * bl - e3;
}

// h = e + f (zero-eliminated, nonoverlapping, increasing magnitude). en, fn >= 1.
int expSum(int en, const double* e, int fn, const double* f, double* h) {
    int i = 0, j = 0, k = 0;
    auto next = [&]() -> double {
        if (j >= fn || (i < en && ((f[j] > e[i]) == (f[j] > -e[i])))) return e[i++];
        return f[j++];
    };
    double Q = next();
    while (i < en || j < fn) {
        double g = next(), Qn, hh;
        twoSum(Q, g, Qn, hh);
        Q = Qn;
        if (hh != 0.0) h[k++] = hh;
    }
    if (Q != 0.0 || k == 0) h[k++] = Q;
    return k;
}
// h = e * b
int expScale(int en, const double* e, double b, double* h) {
    double bh, bl; splitD(b, bh, bl);
    double Q, hh; int k = 0;
    twoProdPresplit(e[0], b, bh, bl, Q, hh);
    if (hh != 0.0) h[k++] = hh;
    for (int i = 1; i < en; ++i) {
        double p1, p0, s;
        twoProdPresplit(e[i], b, bh, bl, p1, p0);
        twoSum(Q, p0, s, hh);
        if (hh != 0.0) h[k++] = hh;
        double x = p1 + s; double bv = x - p1; hh = s - bv; Q = x;   // fast two sum
        if (hh != 0.0) h[k++] = hh;
    }
    if (Q != 0.0 || k == 0) h[k++] = Q;
    return k;
}
// h = e * f. scratch: >= 2*en doubles; tmp: same capacity as h (2*en*fn).
int expMul(int en, const double* e, int fn, const double* f, double* h, double* scratch, double* tmp) {
    // the accumulator alternates between h and tmp; start so that the final result lands in h
    double* bufs[2] = {(fn % 2) ? h : tmp, (fn % 2) ? tmp : h};
    int n = expScale(en, e, f[0], bufs[0]);
    int cur = 0;
    for (int j = 1; j < fn; ++j) {
        int ns = expScale(en, e, f[j], scratch);
        n = expSum(n, bufs[cur], ns, scratch, bufs[cur ^ 1]);
        cur ^= 1;
    }
    if (bufs[cur] != h) std::copy(bufs[cur], bufs[cur] + n, h);
    return n;
}
inline int expDiff(double a, double b, double* out) {
    double x, y; twoDiff(a, b, x, y);
    if (y != 0.0) { out[0] = y; out[1] = x; return 2; }
    out[0] = x; return 1;
}
inline void expNeg(int n, double* e) { for (int i = 0; i < n; ++i) e[i] = -e[i]; }

double orientExact(V2 a, V2 b, V2 c) {
    double acx[2], acy[2], bcx[2], bcy[2];
    int nacx = expDiff(a.x, c.x, acx), nacy = expDiff(a.y, c.y, acy);
    int nbcx = expDiff(b.x, c.x, bcx), nbcy = expDiff(b.y, c.y, bcy);
    double t1[8], t2[8], sc[8], tm[8], d[16];
    int n1 = expMul(nacx, acx, nbcy, bcy, t1, sc, tm);
    int n2 = expMul(nacy, acy, nbcx, bcx, t2, sc, tm);
    expNeg(n2, t2);
    int n = expSum(n1, t1, n2, t2, d);
    return d[n - 1];
}

double incircleExact(V2 a, V2 b, V2 c, V2 d) {
    double adx[2], ady[2], bdx[2], bdy[2], cdx[2], cdy[2];
    int nadx = expDiff(a.x, d.x, adx), nady = expDiff(a.y, d.y, ady);
    int nbdx = expDiff(b.x, d.x, bdx), nbdy = expDiff(b.y, d.y, bdy);
    int ncdx = expDiff(c.x, d.x, cdx), ncdy = expDiff(c.y, d.y, cdy);
    if ((nadx | nady | nbdx | nbdy | ncdx | ncdy) == 1) {
        // all differences are exact doubles (typical for nearby points): det = sum lift_r * cross_r, with the
        // lifts applied as two scalings by the (exact) differences
        const double X[3] = {adx[0], bdx[0], cdx[0]}, Y[3] = {ady[0], bdy[0], cdy[0]};
        double fin[2][96], cr[4], s1[8], s2[16], s3[8], s4[16], det[32];
        int nf = 0, cf = 0;
        for (int r = 0; r < 3; ++r) {
            int p = (r + 1) % 3, q = (r + 2) % 3;
            double p1[2], p2[2];
            {
                double bh, bl; splitD(Y[q], bh, bl); twoProdPresplit(X[p], Y[q], bh, bl, p1[1], p1[0]);
                splitD(Y[p], bh, bl); twoProdPresplit(X[q], Y[p], bh, bl, p2[1], p2[0]);
            }
            double e1[2], e2[2]; int n1 = 0, n2 = 0;
            if (p1[0] != 0.0) e1[n1++] = p1[0];
            e1[n1++] = p1[1];
            if (p2[0] != 0.0) e2[n2++] = -p2[0];
            e2[n2++] = -p2[1];
            int nc = expSum(n1, e1, n2, e2, cr);
            int k1 = expScale(nc, cr, X[r], s1);
            int k2 = expScale(k1, s1, X[r], s2);
            int k3 = expScale(nc, cr, Y[r], s3);
            int k4 = expScale(k3, s3, Y[r], s4);
            int nd = expSum(k2, s2, k4, s4, det);
            if (r == 0) { std::copy(det, det + nd, fin[0]); nf = nd; }
            else { nf = expSum(nf, fin[cf], nd, det, fin[cf ^ 1]); cf ^= 1; }
        }
        return fin[cf][nf - 1];
    }
    double t1[8], t2[8], sc[64], tm[512];
    double lift[16], cr[16], term[512], acc1[1536], acc2[1536];
    int nacc = 0;
    double* acc = acc1; double* oth = acc2;
    const double* X[3][2] = {{adx, ady}, {bdx, bdy}, {cdx, cdy}};
    const int NX[3][2] = {{nadx, nady}, {nbdx, nbdy}, {ncdx, ncdy}};
    for (int r = 0; r < 3; ++r) {
        int p = (r + 1) % 3, q = (r + 2) % 3;
        // lift_r = x_r^2 + y_r^2
        int n1 = expMul(NX[r][0], X[r][0], NX[r][0], X[r][0], t1, sc, tm);
        int n2 = expMul(NX[r][1], X[r][1], NX[r][1], X[r][1], t2, sc, tm);
        int nl = expSum(n1, t1, n2, t2, lift);
        // cross_r = x_p * y_q - x_q * y_p
        n1 = expMul(NX[p][0], X[p][0], NX[q][1], X[q][1], t1, sc, tm);
        n2 = expMul(NX[q][0], X[q][0], NX[p][1], X[p][1], t2, sc, tm);
        expNeg(n2, t2);
        int nc = expSum(n1, t1, n2, t2, cr);
        int nt = expMul(nl, lift, nc, cr, term, sc, tm);
        if (nacc == 0) { std::copy(term, term + nt, acc); nacc = nt; }
        else { nacc = expSum(nacc, acc, nt, term, oth); std::swap(acc, oth); }
    }
    return acc[nacc - 1];
}

inline double orientF(const V2& a, const V2& b, const V2& c) {
    double dl = (a.x - c.x) * (b.y - c.y);
    double dr = (a.y - c.y) * (b.x - c.x);
    double det = dl - dr;
    double eb = kCcwErrA * (std::fabs(dl) + std::fabs(dr));
    if (det > eb || -det > eb) return det;
    if (!((dl > 0.0 && dr > 0.0) || (dl < 0.0 && dr < 0.0))) return det;   // terms of opposite sign (or zero): sign is exact
    return orientExact(a, b, c);
}

inline double incircleF(const V2& a, const V2& b, const V2& c, const V2& d) {
    double adx = a.x - d.x, bdx = b.x - d.x, cdx = c.x - d.x;
    double ady = a.y - d.y, bdy = b.y - d.y, cdy = c.y - d.y;
    double bdxcdy = bdx * cdy, cdxbdy = cdx * bdy;
    double alift = adx * adx + ady * ady;
    double cdxady = cdx * ady, adxcdy = adx * cdy;
    double blift = bdx * bdx + bdy * bdy;
    double adxbdy = adx * bdy, bdxady = bdx * ady;
    double clift = cdx * cdx + cdy * cdy;
    double det = alift * (bdxcdy - cdxbdy) + blift * (cdxady - adxcdy) + clift * (adxbdy - bdxady);
    double perm = (std::fabs(bdxcdy) + std::fabs(cdxbdy)) * alift + (std::fabs(cdxady) + std::fabs(adxcdy)) * blift +
                  (std::fabs(adxbdy) + std::fabs(bdxady)) * clift;
    double eb = kIccErrA * perm;
    if (det > eb || -det > eb) return det;
    return incircleExact(a, b, c, d);
}

// =====================================================================================================
// Triangulation
// =====================================================================================================
constexpr int GH = -1;      // the ghost (infinite) vertex
constexpr int DEAD = -2;

struct Tri {
    int v[3];
    int n[3];               // n[k]: neighbour across the edge opposite v[k]
    unsigned char c;        // bit k: edge opposite v[k] is constrained
    int mark;               // traversal stamp
};

inline int nx(int k) { return k == 2 ? 0 : k + 1; }
inline int pv(int k) { return k == 0 ? 2 : k - 1; }

uint32_t hilbertKey(uint32_t x, uint32_t y, int bits) {
    // classic xy -> d conversion, written without branches
    uint32_t d = 0, m = (1u << bits) - 1u;
    for (int i = bits - 1; i >= 0; --i) {
        uint32_t rx = (x >> i) & 1u, ry = (y >> i) & 1u;
        d = (d << 2) | ((3u * rx) ^ ry);
        uint32_t flip = (0u - (rx & (ry ^ 1u))) & m;
        x ^= flip; y ^= flip;
        uint32_t sw = (0u - (ry ^ 1u)) & (x ^ y);
        x ^= sw; y ^= sw;
    }
    return d;
}

class Builder {
public:
    std::vector<V2> P;          // vertex coordinates (internal ids)
    std::vector<int> src;       // smallest input index merged into the vertex, -1: intersection point
    std::vector<Tri> T;
    std::vector<int> freeT;
    std::vector<int> vtri;      // some live triangle around each vertex
    int epoch = 0;
    int hint = -1;
    double eps2 = 0.0;
    double eps = 0.0;           // vertices closer than this to a constraint segment split it
    int failed = 0;
    bool ok2d = false;
    uint32_t walkRot = 0;

    // scratch
    std::vector<int> stk, cav;
    struct BEdge { int x, y, o, os; unsigned char c; };
    std::vector<BEdge> bnd;
    std::vector<int> startOf, endOf;    // indexed by vertex + 1

    bool isGhost(const Tri& t) const { return t.v[0] < 0 || t.v[1] < 0 || t.v[2] < 0; }
    bool isGhost(int t) const { return isGhost(T[t]); }
    bool close(const V2& a, const V2& b) const {
        double dx = a.x - b.x, dy = a.y - b.y, d2 = dx * dx + dy * dy;
        return d2 < eps2 || (dx == 0.0 && dy == 0.0);
    }
    int newTri() {
        if (!freeT.empty()) { int t = freeT.back(); freeT.pop_back(); return t; }
        T.push_back(Tri{{DEAD, DEAD, DEAD}, {-1, -1, -1}, 0, 0});
        return (int)T.size() - 1;
    }
    void killTri(int t) { T[t].v[0] = T[t].v[1] = T[t].v[2] = DEAD; freeT.push_back(t); }
    int addVertex(V2 p, int s) {
        P.push_back(p); src.push_back(s); vtri.push_back(-1);
        if (startOf.size() < P.size() + 1) { startOf.resize(P.size() * 2 + 2); endOf.resize(P.size() * 2 + 2); }
        return (int)P.size() - 1;
    }
    int slotOf(int t, int v) const {
        const Tri& tr = T[t];
        return tr.v[0] == v ? 0 : tr.v[1] == v ? 1 : 2;
    }
    int nbSlot(int o, int t) const {
        const Tri& tr = T[o];
        return tr.n[0] == t ? 0 : tr.n[1] == t ? 1 : 2;
    }
    void setVt(int v, int t) { if (v >= 0) vtri[v] = t; }

    // ------------------------------------------------------------------ location
    // visibility walk; returns a triangle (real or ghost) whose closure contains p
    int locate(const V2& p, int t, bool limit) {
        long long steps = 0, maxSteps = limit ? (long long)T.size() * 3 + 100 : -1;
        for (;;) {
            const Tri& tr = T[t];
            if (isGhost(tr)) return t;
            int r = (int)(++walkRot % 3u);
            int moved = -1;
            for (int kk = 0; kk < 3; ++kk) {
                int k = (r + kk) % 3;
                if (orientF(P[tr.v[nx(k)]], P[tr.v[pv(k)]], p) < 0.0) { moved = tr.n[k]; break; }
            }
            if (moved < 0) return t;
            t = moved;
            if (limit && ++steps > maxSteps) break;
        }
        // fallback: brute force
        for (int i = 0; i < (int)T.size(); ++i) {
            const Tri& tr = T[i];
            if (tr.v[0] == DEAD || isGhost(tr)) continue;
            if (orientF(P[tr.v[0]], P[tr.v[1]], p) >= 0 && orientF(P[tr.v[1]], P[tr.v[2]], p) >= 0 &&
                orientF(P[tr.v[2]], P[tr.v[0]], p) >= 0) return i;
        }
        return -1;
    }

    bool strictlyBetween(const V2& a, const V2& b, const V2& p) const {
        if (a.x != b.x) return (p.x > a.x && p.x < b.x) || (p.x < a.x && p.x > b.x);
        return (p.y > a.y && p.y < b.y) || (p.y < a.y && p.y > b.y);
    }
    bool conflict(int t, const V2& p) const {
        const Tri& tr = T[t];
        int g = tr.v[0] < 0 ? 0 : tr.v[1] < 0 ? 1 : tr.v[2] < 0 ? 2 : -1;
        if (g < 0) return incircleF(P[tr.v[0]], P[tr.v[1]], P[tr.v[2]], p) > 0.0;
        const V2& a = P[tr.v[nx(g)]];
        const V2& b = P[tr.v[pv(g)]];
        double o = orientF(a, b, p);
        if (o > 0.0) return true;
        if (o < 0.0) return false;
        return strictlyBetween(a, b, p);
    }

    // ------------------------------------------------------------------ initial triangle
    void linkBrute(const std::vector<int>& ts) {
        for (int t : ts)
            for (int k = 0; k < 3; ++k) {
                int a = T[t].v[nx(k)], b = T[t].v[pv(k)];
                for (int o : ts) {
                    if (o == t) continue;
                    for (int j = 0; j < 3; ++j)
                        if (T[o].v[nx(j)] == b && T[o].v[pv(j)] == a) T[t].n[k] = o;
                }
            }
    }
    void initTriangle(int a, int b, int c) {
        int r = newTri(), g0 = newTri(), g1 = newTri(), g2 = newTri();
        T[r] = Tri{{a, b, c}, {-1, -1, -1}, 0, 0};
        T[g0] = Tri{{c, b, GH}, {-1, -1, -1}, 0, 0};
        T[g1] = Tri{{a, c, GH}, {-1, -1, -1}, 0, 0};
        T[g2] = Tri{{b, a, GH}, {-1, -1, -1}, 0, 0};
        linkBrute({r, g0, g1, g2});
        vtri[a] = vtri[b] = vtri[c] = r;
        hint = r;
    }

    // ------------------------------------------------------------------ Bowyer-Watson insertion (no constraints yet)
    // returns the vertex id (an existing one if p merges into it)
    int insertBW(const V2& p, int srcIdx) {
        int t = locate(p, hint, false);
        for (int k = 0; k < 3; ++k) {
            int v = T[t].v[k];
            if (v >= 0 && close(P[v], p)) { src[v] = std::min(src[v], srcIdx); return v; }
        }
        ++epoch;
        stk.clear(); cav.clear(); bnd.clear();
        stk.push_back(t); cav.push_back(t); T[t].mark = epoch;
        while (!stk.empty()) {
            int c = stk.back(); stk.pop_back();
            for (int k = 0; k < 3; ++k) {
                int o = T[c].n[k];
                if (T[o].mark == epoch) continue;
                bool inC = false;
                if (T[o].mark != -epoch) {
                    inC = conflict(o, p);
                    T[o].mark = inC ? epoch : -epoch;
                }
                if (inC) { cav.push_back(o); stk.push_back(o); }
                else bnd.push_back(BEdge{T[c].v[nx(k)], T[c].v[pv(k)], o, nbSlot(o, c), (unsigned char)((T[c].c >> k) & 1)});
            }
        }
        for (const BEdge& e : bnd)
            if (e.x >= 0 && close(P[e.x], p)) { src[e.x] = std::min(src[e.x], srcIdx); return e.x; }
        int id = addVertex(p, srcIdx);
        size_t nb = bnd.size();
        for (size_t i = cav.size(); i < nb; ++i) cav.push_back(newTri());
        for (size_t i = cav.size(); i > nb; --i) { killTri(cav.back()); cav.pop_back(); }   // (cannot happen)
        int realT = -1;
        for (size_t i = 0; i < nb; ++i) {
            const BEdge& e = bnd[i];
            int nt = cav[i];
            Tri& tr = T[nt];
            tr.v[0] = e.x; tr.v[1] = e.y; tr.v[2] = id;
            tr.n[2] = e.o; tr.c = (unsigned char)(e.c << 2);
            T[e.o].n[e.os] = nt;
            startOf[e.x + 1] = nt; endOf[e.y + 1] = nt;
            setVt(e.x, nt); setVt(e.y, nt);
            if (e.x >= 0 && e.y >= 0) realT = nt;
        }
        for (size_t i = 0; i < nb; ++i) {
            Tri& tr = T[cav[i]];
            tr.n[0] = startOf[tr.v[1] + 1];
            tr.n[1] = endOf[tr.v[0] + 1];
        }
        vtri[id] = realT >= 0 ? realT : cav[0];
        if (realT >= 0) hint = realT;
        return id;
    }

    // ------------------------------------------------------------------ edges, flips
    bool findEdge(int a, int b, int& t, int& k) const {
        int t0 = vtri[a];
        if (t0 < 0) return false;
        int cur = t0;
        for (int guard = 0; guard < 100000; ++guard) {
            int i = slotOf(cur, a);
            const Tri& tr = T[cur];
            if (tr.v[nx(i)] == b) { t = cur; k = pv(i); return true; }
            if (tr.v[pv(i)] == b) { t = cur; k = nx(i); return true; }
            cur = tr.n[nx(i)];
            if (cur == t0) break;
        }
        return false;
    }
    void setC(int t, int k, bool on) {
        int o = T[t].n[k];
        int j = nbSlot(o, t);
        if (on) { T[t].c |= (unsigned char)(1 << k); T[o].c |= (unsigned char)(1 << j); }
        else { T[t].c &= (unsigned char)~(1 << k); T[o].c &= (unsigned char)~(1 << j); }
    }
    void replaceNb(int o, int oldT, int newT) {
        Tri& tr = T[o];
        for (int j = 0; j < 3; ++j) if (tr.n[j] == oldT) { tr.n[j] = newT; return; }
    }
    // flip the edge opposite slot k of t
    void flip(int t, int k) {
        int o = T[t].n[k];
        int j = nbSlot(o, t);
        Tri A = T[t], B = T[o];
        int p = A.v[k], q = A.v[nx(k)], r = A.v[pv(k)], d = B.v[j];
        int Npq = A.n[pv(k)], Nrp = A.n[nx(k)];
        unsigned char cpq = (A.c >> pv(k)) & 1, crp = (A.c >> nx(k)) & 1;
        // B = (d, r, q): edge (q,d) opposite r = slot nx(j), edge (d,r) opposite q = slot pv(j)
        int Nqd = B.n[nx(j)], Ndr = B.n[pv(j)];
        unsigned char cqd = (B.c >> nx(j)) & 1, cdr = (B.c >> pv(j)) & 1;
        T[t] = Tri{{p, q, d}, {Nqd, o, Npq}, (unsigned char)(cqd | (cpq << 2)), 0};
        T[o] = Tri{{d, r, p}, {Nrp, t, Ndr}, (unsigned char)(crp | (cdr << 2)), 0};
        replaceNb(Nqd, o, t);
        replaceNb(Nrp, t, o);
        setVt(p, t); setVt(q, t); setVt(d, t); setVt(r, o);
    }
    void legalize(std::vector<std::pair<int, int>>& st) {
        while (!st.empty()) {
            auto [t, k] = st.back(); st.pop_back();
            const Tri& tr = T[t];
            if (tr.v[0] == DEAD || isGhost(tr) || ((tr.c >> k) & 1)) continue;
            int o = tr.n[k];
            if (isGhost(o)) continue;
            int j = nbSlot(o, t);
            int d = T[o].v[j];
            if (incircleF(P[tr.v[0]], P[tr.v[1]], P[tr.v[2]], P[d]) > 0.0) {
                flip(t, k);
                st.push_back({t, 0}); st.push_back({t, 2}); st.push_back({o, 0}); st.push_back({o, 2});
            }
        }
    }

    // ------------------------------------------------------------------ point insertion into the CDT (flips)
    std::vector<std::pair<int, int>> lst;
    int insertCDT(const V2& x, int start) {
        int t = locate(x, start, true);
        if (t < 0 || isGhost(t)) return -1;
        for (int k = 0; k < 3; ++k) if (close(P[T[t].v[k]], x)) return T[t].v[k];
        double o[3];
        int zeros = 0, ek = -1;
        for (int k = 0; k < 3; ++k) {
            o[k] = orientF(P[T[t].v[nx(k)]], P[T[t].v[pv(k)]], x);
            if (o[k] == 0.0) { ++zeros; ek = k; }
        }
        if (zeros >= 2) return -1;     // equal to a vertex (caught by close() unless eps < 0)
        int id = addVertex(x, -1);
        lst.clear();
        if (ek < 0) {
            Tri A = T[t];
            int a = A.v[0], b = A.v[1], c = A.v[2];
            int t0 = t, t1 = newTri(), t2 = newTri();
            int na = A.n[0], nb = A.n[1], nc = A.n[2];
            unsigned char ca = A.c & 1, cb = (A.c >> 1) & 1, cc = (A.c >> 2) & 1;
            T[t0] = Tri{{a, b, id}, {t1, t2, nc}, (unsigned char)(cc << 2), 0};
            T[t1] = Tri{{b, c, id}, {t2, t0, na}, (unsigned char)(ca << 2), 0};
            T[t2] = Tri{{c, a, id}, {t0, t1, nb}, (unsigned char)(cb << 2), 0};
            replaceNb(na, t, t1);
            replaceNb(nb, t, t2);
            setVt(a, t0); setVt(b, t0); setVt(c, t1); vtri[id] = t0;
            lst.push_back({t0, 2}); lst.push_back({t1, 2}); lst.push_back({t2, 2});
        } else {
            int k = ek;
            int ot = T[t].n[k];
            int j = nbSlot(ot, t);
            Tri A = T[t], B = T[ot];
            int a = A.v[k], q = A.v[nx(k)], r = A.v[pv(k)], d = B.v[j];
            unsigned char cqr = (A.c >> k) & 1;
            int Nra = A.n[nx(k)], Naq = A.n[pv(k)];
            unsigned char cra = (A.c >> nx(k)) & 1, caq = (A.c >> pv(k)) & 1;
            int Nqd = B.n[nx(j)], Ndr = B.n[pv(j)];
            unsigned char cqd = (B.c >> nx(j)) & 1, cdr = (B.c >> pv(j)) & 1;
            int t1 = newTri(), o1 = newTri();
            T[t] = Tri{{a, q, id}, {o1, t1, Naq}, (unsigned char)(cqr | (caq << 2)), 0};
            T[t1] = Tri{{a, id, r}, {ot, Nra, t}, (unsigned char)(cqr | (cra << 1)), 0};
            T[ot] = Tri{{d, r, id}, {t1, o1, Ndr}, (unsigned char)(cqr | (cdr << 2)), 0};
            T[o1] = Tri{{d, id, q}, {t, Nqd, ot}, (unsigned char)(cqr | (cqd << 1)), 0};
            replaceNb(Nra, t, t1);
            replaceNb(Nqd, ot, o1);
            setVt(a, t); setVt(q, t); setVt(r, t1); setVt(d, ot); vtri[id] = t;
            lst.push_back({t, 2}); lst.push_back({t1, 1}); lst.push_back({ot, 2}); lst.push_back({o1, 1});
        }
        legalize(lst);
        return id;
    }

    // ------------------------------------------------------------------ constraint segments
    std::vector<int> strip, Lc, Rc;
    struct HE { int lo, hi, t, k; int o, os; unsigned char c; bool bnd; };
    std::vector<HE> hes;
    std::vector<std::array<int, 3>> ntri;

    void reroute(int u, int w, int y, int depth) {
        int t, k;
        if (findEdge(u, w, t, k)) setC(t, k, false);
        insertSegment(u, y, depth);
        insertSegment(y, w, depth);
        if (findEdge(u, w, t, k) && !((T[t].c >> k) & 1)) {
            std::vector<std::pair<int, int>> st{{t, k}};
            legalize(st);
        }
    }

    void triangulateChain(const std::vector<int>& C) {
        // polygon C[0], C[1..m-2], C[m-1]; base edge (C[0], C[m-1]); emits CCW (start, end, apex)
        std::vector<std::pair<int, int>> jobs{{0, (int)C.size() - 1}};
        while (!jobs.empty()) {
            auto [i0, i1] = jobs.back(); jobs.pop_back();
            if (i1 - i0 < 2) continue;
            const V2& s = P[C[i0]]; const V2& e = P[C[i1]];
            int c = i0 + 1;
            for (int j = i0 + 2; j < i1; ++j)
                if (incircleF(s, e, P[C[c]], P[C[j]]) > 0.0) c = j;
            ntri.push_back({C[i0], C[i1], C[c]});
            jobs.push_back({i0, c});
            jobs.push_back({c, i1});
        }
    }

    // Blender semantics: a vertex within eps of the open segment (a, b) lies on it (the segment is split there)
    bool nearSeg(const V2& a, const V2& b, const V2& v, double o) const {
        if (eps <= 0.0 || o == 0.0) return false;
        double dx = b.x - a.x, dy = b.y - a.y, L2 = dx * dx + dy * dy;
        if (o * o > eps2 * L2) return false;                       // distance |o| / |ab| > eps
        double t1 = (v.x - a.x) * dx + (v.y - a.y) * dy, t2 = (v.x - b.x) * dx + (v.y - b.y) * dy;
        return t1 > 0.0 && t2 < 0.0;
    }
    // ending the strip at s instead of on the segment end keeps every chain vertex on its side of (a, s)?
    bool chainSidesOk(const V2& pa, const V2& ps) const {
        for (size_t i = 1; i < Lc.size(); ++i) if (!(orientF(pa, ps, P[Lc[i]]) > 0.0)) return false;
        for (size_t i = 1; i < Rc.size(); ++i) if (!(orientF(pa, ps, P[Rc[i]]) < 0.0)) return false;
        return true;
    }

    void insertSegment(int a, int b, int depth) {
        if (depth > 64) { ++failed; return; }
        while (a != b) {
            int t, k;
            if (findEdge(a, b, t, k)) { setC(t, k, true); return; }
            const V2 pa = P[a], pb = P[b];
            // find the triangle around a that the segment leaves through
            int t0 = -1, i0 = -1, through = -1;
            {
                int s0 = vtri[a], cur = s0;
                for (int guard = 0; guard < 100000; ++guard) {
                    int i = slotOf(cur, a);
                    const Tri& tr = T[cur];
                    int u = tr.v[nx(i)], w = tr.v[pv(i)];
                    if (u >= 0 && w >= 0) {
                        double o1 = orientF(pa, pb, P[u]), o2 = orientF(pa, pb, P[w]);
                        if (o1 == 0.0 && (P[u].x - pa.x) * (pb.x - pa.x) + (P[u].y - pa.y) * (pb.y - pa.y) > 0.0) { through = u; break; }
                        if (o2 == 0.0 && (P[w].x - pa.x) * (pb.x - pa.x) + (P[w].y - pa.y) * (pb.y - pa.y) > 0.0) { through = w; break; }
                        if (nearSeg(pa, pb, P[u], o1)) { through = u; break; }
                        if (nearSeg(pa, pb, P[w], o2)) { through = w; break; }
                        if (o1 < 0.0 && o2 > 0.0) { t0 = cur; i0 = i; break; }
                    }
                    cur = tr.n[nx(i)];
                    if (cur == s0) break;
                }
            }
            if (through >= 0) {
                if (findEdge(a, through, t, k)) setC(t, k, true);
                a = through;
                continue;
            }
            if (t0 < 0) { ++failed; return; }
            // walk the strip
            strip.clear(); Lc.clear(); Rc.clear();
            int u = T[t0].v[nx(i0)], w = T[t0].v[pv(i0)];
            Lc.push_back(a); Lc.push_back(w); Rc.push_back(a); Rc.push_back(u);
            strip.push_back(t0);
            int cur = t0, ck = i0, end = -1;
            bool hitC = false, bad = false;
            for (;;) {
                if ((T[cur].c >> ck) & 1) { hitC = true; break; }
                int o = T[cur].n[ck];
                if (isGhost(o)) { bad = true; break; }
                int j = nbSlot(o, cur);
                int s = T[o].v[j];
                strip.push_back(o);
                if (s == b) { Lc.push_back(b); Rc.push_back(b); end = b; break; }
                double os = orientF(pa, pb, P[s]);
                if (os == 0.0 || (nearSeg(pa, pb, P[s], os) && chainSidesOk(pa, P[s]))) { Lc.push_back(s); Rc.push_back(s); end = s; break; }
                if (os > 0.0) { ck = nx(j); w = s; Lc.push_back(s); }
                else { ck = pv(j); u = s; Rc.push_back(s); }
                cur = o;
            }
            if (bad) { ++failed; return; }
            if (hitC) {
                // the segment crosses the constrained edge (u, w): split both at the crossing point
                const V2 pu = P[u], pw = P[w];
                double dx = pb.x - pa.x, dy = pb.y - pa.y, ex = pw.x - pu.x, ey = pw.y - pu.y;
                double den = dx * ey - dy * ex;
                double tt = den != 0.0 ? ((pu.x - pa.x) * ey - (pu.y - pa.y) * ex) / den : 0.5;
                tt = std::min(1.0, std::max(0.0, tt));
                V2 x{pa.x + tt * dx, pa.y + tt * dy};
                if (close(x, pa) || close(x, pb)) { reroute(u, w, close(x, pa) ? a : b, depth + 1); continue; }
                if (close(x, pu)) { insertSegment(a, u, depth + 1); a = u; continue; }
                if (close(x, pw)) { insertSegment(a, w, depth + 1); a = w; continue; }
                int vx = insertCDT(x, cur);
                if (vx < 0) {
                    double du = (x.x - pu.x) * (x.x - pu.x) + (x.y - pu.y) * (x.y - pu.y);
                    double dw = (x.x - pw.x) * (x.x - pw.x) + (x.y - pw.y) * (x.y - pw.y);
                    int y = du <= dw ? u : w;
                    insertSegment(a, y, depth + 1); a = y; continue;
                }
                if (vx != u && vx != w) reroute(u, w, vx, depth + 1);
                if (vx == a || vx == b) continue;
                insertSegment(a, vx, depth + 1);
                a = vx;
                continue;
            }
            retriangulateStrip(a, end);
            a = end;
        }
    }

    void retriangulateStrip(int a, int end) {
        ++epoch;
        for (int t : strip) T[t].mark = epoch;
        hes.clear(); ntri.clear();
        for (int t : strip)
            for (int k = 0; k < 3; ++k) {
                int o = T[t].n[k];
                if (T[o].mark == epoch) continue;
                int x = T[t].v[nx(k)], y = T[t].v[pv(k)];
                hes.push_back(HE{std::min(x, y), std::max(x, y), -1, -1, o, nbSlot(o, t), (unsigned char)((T[t].c >> k) & 1), true});
            }
        triangulateChain(Lc);
        std::reverse(Rc.begin(), Rc.end());
        triangulateChain(Rc);
        if (ntri.size() != strip.size()) { ++failed; return; }   // cannot happen for a valid strip
        for (size_t i = 0; i < ntri.size(); ++i) {
            int t = strip[i];
            T[t] = Tri{{ntri[i][0], ntri[i][1], ntri[i][2]}, {-1, -1, -1}, 0, 0};
            for (int k = 0; k < 3; ++k) {
                int x = ntri[i][nx(k)], y = ntri[i][pv(k)];
                hes.push_back(HE{std::min(x, y), std::max(x, y), t, k, -1, -1, 0, false});
            }
            for (int k = 0; k < 3; ++k) vtri[ntri[i][k]] = t;
        }
        std::sort(hes.begin(), hes.end(), [](const HE& p, const HE& q) {
            return p.lo != q.lo ? p.lo < q.lo : p.hi != q.hi ? p.hi < q.hi : p.bnd < q.bnd;
        });
        int segLo = std::min(a, end), segHi = std::max(a, end);
        for (size_t i = 0; i + 1 < hes.size(); i += 2) {
            HE& p = hes[i]; HE& q = hes[i + 1];
            if (p.lo != q.lo || p.hi != q.hi) { ++failed; return; }
            if (!p.bnd && !q.bnd) {
                T[p.t].n[p.k] = q.t; T[q.t].n[q.k] = p.t;
                if (p.lo == segLo && p.hi == segHi) {
                    T[p.t].c |= (unsigned char)(1 << p.k); T[q.t].c |= (unsigned char)(1 << q.k);
                }
            } else {
                HE& nw = p.bnd ? q : p; HE& bd = p.bnd ? p : q;
                T[nw.t].n[nw.k] = bd.o;
                T[bd.o].n[bd.os] = nw.t;
                if (bd.c) T[nw.t].c |= (unsigned char)(1 << nw.k);
            }
        }
    }
};

} // namespace

double orient2d(V2 a, V2 b, V2 c) { return orientF(a, b, c); }
double incircle(V2 a, V2 b, V2 c, V2 d) { return incircleF(a, b, c, d); }

// =====================================================================================================
// cdt()
// =====================================================================================================
namespace {
struct CdtInternal {
    Builder B;
    std::vector<int> vid;      // input -> internal vertex
};

void runCdt(CdtInternal& C, const std::vector<V2>& pts, const std::vector<std::array<int, 2>>& edges, double eps) {
    Builder& B = C.B;
    const int n = (int)pts.size();
    B.eps2 = eps > 0.0 ? eps * eps : 0.0;
    B.eps = eps > 0.0 ? eps : 0.0;
    C.vid.assign(n, -1);
    B.P.reserve(n + 16); B.src.reserve(n + 16); B.vtri.reserve(n + 16);
    B.T.reserve((size_t)n * 2 + 16);
    B.startOf.assign((size_t)n + 2, -1); B.endOf.assign((size_t)n + 2, -1);
    if (n == 0) return;

    // ---- BRIO: random rounds, Hilbert order inside each round
    double x0 = pts[0].x, x1 = x0, y0 = pts[0].y, y1 = y0;
    for (const V2& p : pts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    double ext = std::max(x1 - x0, y1 - y0);
    // Hilbert resolution: about 1..4 cells per point, at most 2^13 per axis (keys stay below 2^26)
    int bits = 4;
    while (bits < 13 && (1ll << (2 * bits)) < (long long)n) ++bits;
    const double cells = (double)((1u << bits) - 1);
    double sc = ext > 0.0 ? cells / ext : 0.0;
    // round: geometric (the last round holds about half of the points, the first ones at least ~256 points)
    int maxR = 0;
    while (maxR < 20 && (n >> (maxR + 1)) >= 256) ++maxR;
    std::vector<int> order(n);
    {
        std::vector<uint64_t> keys(n), tmp(n);
        uint64_t r = 0x2545F4914F6CDD1Dull;
        for (int i = 0; i < n; ++i) {
            r ^= r << 13; r ^= r >> 7; r ^= r << 17;
            uint64_t rb = r >> 11;
            int z = 0;
            while (z < maxR && (rb & 1)) { ++z; rb >>= 1; }   // geometric, P(z >= k) = 2^-k
            uint32_t round = (uint32_t)(maxR - z);
            const V2& p = pts[i];
            uint32_t hx = (uint32_t)std::min(cells, std::max(0.0, (p.x - x0) * sc));
            uint32_t hy = (uint32_t)std::min(cells, std::max(0.0, (p.y - y0) * sc));
            uint32_t hk = hilbertKey(hx, hy, bits);
            keys[i] = ((uint64_t)((round << 26) | hk) << 32) | (uint32_t)i;
        }
        // LSD radix sort on the 31-bit key (3 passes of 11 bits); stable, so ties keep input order
        std::vector<int> cnt(2048);
        for (int pass = 0; pass < 3; ++pass) {
            int sh = 32 + 11 * pass;
            std::fill(cnt.begin(), cnt.end(), 0);
            for (int i = 0; i < n; ++i) cnt[(keys[i] >> sh) & 2047]++;
            int sum = 0;
            for (int d = 0; d < 2048; ++d) { int c = cnt[d]; cnt[d] = sum; sum += c; }
            for (int i = 0; i < n; ++i) tmp[cnt[(keys[i] >> sh) & 2047]++] = keys[i];
            keys.swap(tmp);
        }
        for (int i = 0; i < n; ++i) order[i] = (int)(uint32_t)keys[i];
    }
    // ---- first non-degenerate triangle
    int i0 = order[0], i1 = -1, i2 = -1;
    int k1 = -1, k2 = -1;
    for (int k = 1; k < n; ++k) {
        const V2& p = pts[order[k]];
        double dx = p.x - pts[i0].x, dy = p.y - pts[i0].y;
        if (!(dx * dx + dy * dy < B.eps2 || (dx == 0.0 && dy == 0.0))) { i1 = order[k]; k1 = k; break; }
    }
    if (i1 >= 0)
        for (int k = k1 + 1; k < n; ++k)
            if (orientF(pts[i0], pts[i1], pts[order[k]]) != 0.0) { i2 = order[k]; k2 = k; break; }
    if (i2 < 0) {
        // all collinear (or one point): vertices only
        for (int k = 0; k < n; ++k) {
            int i = order[k];
            int found = -1;
            for (int v = 0; v < (int)B.P.size() && found < 0; ++v) if (B.close(B.P[v], pts[i])) found = v;
            if (found >= 0) { C.vid[i] = found; B.src[found] = std::min(B.src[found], i); }
            else C.vid[i] = B.addVertex(pts[i], i);
        }
        return;
    }
    int a = B.addVertex(pts[i0], i0), b = B.addVertex(pts[i1], i1), c = B.addVertex(pts[i2], i2);
    C.vid[i0] = a; C.vid[i1] = b; C.vid[i2] = c;
    if (orientF(pts[i0], pts[i1], pts[i2]) > 0.0) B.initTriangle(a, b, c);
    else B.initTriangle(a, c, b);
    B.ok2d = true;
    for (int k = 1; k < n; ++k) {
        if (k == k1 || k == k2) continue;
        int i = order[k];
        C.vid[i] = B.insertBW(pts[i], i);
    }
    // ---- constraints
    for (const auto& e : edges) {
        if (e[0] < 0 || e[1] < 0 || e[0] >= n || e[1] >= n) continue;
        int va = C.vid[e[0]], vb = C.vid[e[1]];
        if (va == vb) continue;
        B.insertSegment(va, vb, 0);
    }
}

void exportCdt(CdtInternal& C, CdtResult& R) {
    Builder& B = C.B;
    const int nv = (int)B.P.size();
    // input-derived vertices by their smallest input index, then intersection points in creation order
    std::vector<int> ord;
    ord.reserve(nv);
    for (size_t i = 0; i < C.vid.size(); ++i) {
        int v = C.vid[i];
        if (v >= 0 && B.src[v] == (int)i) ord.push_back(v);
    }
    for (int v = 0; v < nv; ++v) if (B.src[v] < 0) ord.push_back(v);
    std::vector<int> remap(nv);
    R.verts.resize(nv); R.origOf.resize(nv);
    for (int i = 0; i < nv; ++i) { remap[ord[i]] = i; R.verts[i] = B.P[ord[i]]; R.origOf[i] = B.src[ord[i]]; }
    R.outOf.resize(C.vid.size());
    for (size_t i = 0; i < C.vid.size(); ++i) R.outOf[i] = C.vid[i] >= 0 ? remap[C.vid[i]] : -1;
    R.tris.clear(); R.cedges.clear();
    R.tris.reserve(B.T.size());
    if (B.ok2d)
        for (int t = 0; t < (int)B.T.size(); ++t) {
            const Tri& tr = B.T[t];
            if (tr.v[0] == DEAD || B.isGhost(tr)) continue;
            R.tris.push_back({remap[tr.v[0]], remap[tr.v[1]], remap[tr.v[2]]});
            for (int k = 0; k < 3; ++k) {
                if (!((tr.c >> k) & 1)) continue;
                int o = tr.n[k];
                if (!B.isGhost(o) && o < t) continue;
                R.cedges.push_back({remap[tr.v[nx(k)]], remap[tr.v[pv(k)]]});
            }
        }
    R.failedSegments = B.failed;
}
} // namespace

CdtResult cdt(const std::vector<V2>& points, const std::vector<std::array<int, 2>>& edges, double eps) {
    CdtInternal C;
    runCdt(C, points, edges, eps);
    CdtResult R;
    exportCdt(C, R);
    return R;
}

// =====================================================================================================
// helpers
// =====================================================================================================
std::vector<V2> resamplePolyline(const std::vector<V2>& in, double h, bool closed) {
    std::vector<V2> pts = in;
    if (pts.empty()) return pts;
    if (closed) pts.push_back(pts[0]);
    std::vector<V2> out{pts[0]};
    for (size_t i = 1; i < pts.size(); ++i) {
        V2 a = pts[i - 1], b = pts[i];
        double L = std::hypot(b.x - a.x, b.y - a.y);
        int n = std::max(1, (int)std::ceil(L / h - 1e-9));
        for (int k = 1; k < n; ++k) {
            double f = (double)k / (double)n;
            out.push_back({a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f});
        }
        out.push_back(b);
    }
    if (closed) out.pop_back();
    return out;
}

static inline bool pipCross(double px, double Y, double a1, double b1, double a2, double b2) {
    if ((b1 > Y) == (b2 > Y)) return false;
    double xi = (a2 - a1) * (Y - b1) / (b2 - b1) + a1;
    return px < xi;
}

bool pip(V2 p, const std::vector<V2>& poly) {
    size_t m = poly.size();
    bool in = false;
    for (size_t i = 0; i < m; ++i) {
        const V2& q1 = poly[i]; const V2& q2 = poly[(i + 1) % m];
        if (pipCross(p.x, p.y, q1.x, q1.y, q2.x, q2.y)) in = !in;
    }
    return in;
}

PipIndex::PipIndex(const std::vector<V2>& poly) {
    size_t m = poly.size();
    if (m == 0) return;
    x1_.resize(m); y1_.resize(m); x2_.resize(m); y2_.resize(m);
    y0_ = poly[0].y; y1max_ = poly[0].y;
    for (size_t i = 0; i < m; ++i) {
        x1_[i] = poly[i].x; y1_[i] = poly[i].y;
        x2_[i] = poly[(i + 1) % m].x; y2_[i] = poly[(i + 1) % m].y;
        y0_ = std::min(y0_, poly[i].y); y1max_ = std::max(y1max_, poly[i].y);
    }
    ns_ = (int)std::min<size_t>(4096, std::max<size_t>(1, m / 2));
    double range = y1max_ - y0_;
    inv_ = range > 0.0 ? ns_ / range : 0.0;
    auto slab = [&](double y) { int s = (int)((y - y0_) * inv_); return std::min(ns_ - 1, std::max(0, s)); };
    std::vector<int> cnt(ns_ + 1, 0);
    for (size_t i = 0; i < m; ++i) {
        int s0 = slab(std::min(y1_[i], y2_[i])), s1 = slab(std::max(y1_[i], y2_[i]));
        for (int s = s0; s <= s1; ++s) cnt[s + 1]++;
    }
    for (int s = 0; s < ns_; ++s) cnt[s + 1] += cnt[s];
    start_ = cnt;
    items_.resize(cnt[ns_]);
    for (size_t i = 0; i < m; ++i) {
        int s0 = slab(std::min(y1_[i], y2_[i])), s1 = slab(std::max(y1_[i], y2_[i]));
        for (int s = s0; s <= s1; ++s) items_[cnt[s]++] = (int)i;
    }
}

bool PipIndex::inside(V2 p) const {
    if (ns_ == 0 || !(p.y >= y0_ && p.y <= y1max_)) return false;
    int s = std::min(ns_ - 1, std::max(0, (int)((p.y - y0_) * inv_)));
    bool in = false;
    for (int q = start_[s]; q < start_[s + 1]; ++q) {
        int i = items_[q];
        if (pipCross(p.x, p.y, x1_[i], y1_[i], x2_[i], y2_[i])) in = !in;
    }
    return in;
}

// =====================================================================================================
// Chart
// =====================================================================================================
void Chart::setBoundary(std::vector<V2> pts, std::vector<std::optional<V3d>> exact) {
    boundary = std::move(pts);
    boundaryExact = std::move(exact);
    boundaryExact.resize(boundary.size());
}

void Chart::addLine(std::vector<V2> pts, bool closed, std::vector<std::optional<V3d>> exact, bool resample) {
    if (resample && exact.empty()) pts = resamplePolyline(pts, hc, closed);
    exact.resize(pts.size());
    lines.push_back(Line{std::move(pts), closed, std::move(exact)});
}

void Chart::addRegion(int label, std::vector<V2> poly) { regions.emplace_back(label, std::move(poly)); }
void Chart::addExtraPoint(V2 p) { extraPts.push_back(p); }

namespace {
// numpy.arange(start, stop, step) for doubles
void npArange(double start, double stop, double step, std::vector<double>& out) {
    out.clear();
    double len = std::ceil((stop - start) / step);
    if (!(len > 0.0)) return;
    double delta = (start + step) - start;
    size_t n = (size_t)len;
    out.resize(n);
    out[0] = start;
    if (n > 1) out[1] = start + step;
    for (size_t i = 2; i < n; ++i) out[i] = start + (double)i * delta;
}
} // namespace

void Chart::build(int staggerAxis) {
    uv.clear(); P.clear(); N.clear(); tris.clear(); labels.clear(); failedSegments = 0;
    const bool warp = (bool)warpFwd && (bool)warpBack;
    std::vector<V2> verts;
    std::vector<const std::optional<V3d>*> exact;
    std::vector<std::array<int, 2>> edges;
    auto addLoop = [&](const std::vector<V2>& pts, bool closed, const std::vector<std::optional<V3d>>& ex) {
        int base = (int)verts.size();
        int n = (int)pts.size();
        for (int i = 0; i < n; ++i) { verts.push_back(pts[i]); exact.push_back(i < (int)ex.size() ? &ex[i] : nullptr); }
        for (int i = 0; i < n - 1; ++i) edges.push_back({base + i, base + i + 1});
        if (closed && n > 2) edges.push_back({base + n - 1, base});
    };
    addLoop(boundary, true, boundaryExact);
    for (const Line& l : lines) addLoop(l.pts, l.closed, l.exact);
    if (warp) for (V2& v : verts) v = warpFwd(v);
    const int nb = (int)boundary.size();
    std::vector<V2> bndW(verts.begin(), verts.begin() + nb);
    PipIndex bpip(bndW);

    // constraint samples (densified for the distance test), in a uniform grid
    std::vector<V2> cpts;
    const double cstep = 0.5 * hc;
    for (const auto& e : edges) {
        V2 a = verts[e[0]], b = verts[e[1]];
        double L = std::hypot(b.x - a.x, b.y - a.y);
        int n = std::max(1, (int)(L / cstep));
        for (int k = 0; k < n; ++k) {
            double f = (double)k / (double)n;
            cpts.push_back({a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f});
        }
    }

    // candidate interior points
    std::vector<V2> G;
    std::vector<double> sp;
    if (pointsFn) {
        pointsFn(G, sp);
        sp.resize(G.size(), h);
    } else if (nb > 0) {
        double bmin[2] = {boundary[0].x, boundary[0].y}, bmax[2] = {boundary[0].x, boundary[0].y};
        for (const V2& p : boundary) {
            bmin[0] = std::min(bmin[0], p.x); bmin[1] = std::min(bmin[1], p.y);
            bmax[0] = std::max(bmax[0], p.x); bmax[1] = std::max(bmax[1], p.y);
        }
        int ax = staggerAxis ? 1 : 0, bx = 1 - ax;
        double hr = h * 0.8660254;
        std::vector<double> A, Bv;
        npArange(bmin[ax] + 0.5 * hr, bmax[ax], hr, A);
        for (size_t i = 0; i < A.size(); ++i) {
            double off = (i % 2) ? 0.5 * h : 0.0;
            npArange(bmin[bx] + off, bmax[bx], h, Bv);
            for (double bv : Bv) {
                double q[2]; q[ax] = A[i]; q[bx] = bv;
                G.push_back({q[0], q[1]});
            }
        }
        sp.assign(G.size(), h);
    }
    if (warp) {
        for (size_t i = 0; i < G.size(); ++i) {
            V2 W = warpFwd(G[i]);
            V2 W2 = warpFwd(V2{G[i].x + 0.0, G[i].y + 1e-4});
            double f = (W2.y - W.y) / 1e-4;
            f = std::min(1.5, std::max(0.4, f));
            sp[i] = sp[i] * f;
            G[i] = W;
        }
    }

    // grid over the constraint samples
    double gx0 = 0, gy0 = 0, cs = 1.0; int gnx = 1, gny = 1;
    std::vector<int> gstart, gitems;
    if (!cpts.empty()) {
        double gx1 = cpts[0].x, gy1 = cpts[0].y; gx0 = gx1; gy0 = gy1;
        for (const V2& p : cpts) { gx0 = std::min(gx0, p.x); gx1 = std::max(gx1, p.x); gy0 = std::min(gy0, p.y); gy1 = std::max(gy1, p.y); }
        std::vector<double> s2 = sp;
        double med = h;
        if (!s2.empty()) { std::nth_element(s2.begin(), s2.begin() + s2.size() / 2, s2.end()); med = s2[s2.size() / 2]; }
        cs = std::max(0.55 * med, 1e-9);
        double ext = std::max(gx1 - gx0, gy1 - gy0);
        cs = std::max(cs, ext / 2048.0);
        cs = std::max(cs, 1e-12);
        gnx = (int)((gx1 - gx0) / cs) + 1; gny = (int)((gy1 - gy0) / cs) + 1;
        gstart.assign((size_t)gnx * gny + 1, 0);
        std::vector<int> cell(cpts.size());
        for (size_t i = 0; i < cpts.size(); ++i) {
            int cx = std::min(gnx - 1, (int)((cpts[i].x - gx0) / cs)), cy = std::min(gny - 1, (int)((cpts[i].y - gy0) / cs));
            cell[i] = cy * gnx + cx;
            gstart[cell[i] + 1]++;
        }
        for (size_t c = 0; c + 1 < gstart.size(); ++c) gstart[c + 1] += gstart[c];
        gitems.resize(cpts.size());
        std::vector<int> fill(gstart.begin(), gstart.end() - 1);
        for (size_t i = 0; i < cpts.size(); ++i) gitems[fill[cell[i]]++] = (int)i;
    }
    auto farEnough = [&](V2 p, double s) {
        if (cpts.empty()) return true;
        double r = 0.55 * s, r2 = r * r;
        int cx0 = (int)std::floor((p.x - r - gx0) / cs), cx1 = (int)std::floor((p.x + r - gx0) / cs);
        int cy0 = (int)std::floor((p.y - r - gy0) / cs), cy1 = (int)std::floor((p.y + r - gy0) / cs);
        cx0 = std::max(cx0, 0); cy0 = std::max(cy0, 0); cx1 = std::min(cx1, gnx - 1); cy1 = std::min(cy1, gny - 1);
        for (int cy = cy0; cy <= cy1; ++cy)
            for (int cx = cx0; cx <= cx1; ++cx) {
                int c = cy * gnx + cx;
                for (int q = gstart[c]; q < gstart[c + 1]; ++q) {
                    const V2& s0 = cpts[gitems[q]];
                    double dx = s0.x - p.x, dy = s0.y - p.y;
                    if (dx * dx + dy * dy < r2) return false;
                }
            }
        return true;
    };
    for (size_t i = 0; i < G.size(); ++i) {
        if (!bpip.inside(G[i])) continue;
        if (farEnough(G[i], sp[i])) { verts.push_back(G[i]); exact.push_back(nullptr); }
    }
    for (const V2& p : extraPts) { verts.push_back(warp ? warpFwd(p) : p); exact.push_back(nullptr); }

    // triangulate
    CdtInternal C;
    runCdt(C, verts, edges, eps);
    CdtResult R;
    exportCdt(C, R);
    failedSegments = R.failedSegments;
    const size_t nv = R.verts.size();

    // keep triangles whose centroid is inside the (warped) boundary. A sliver (three nearly collinear points,
    // e.g. boundary samples of a straight boundary bent slightly by the warp, on the convex hull) has its
    // centroid on the boundary within rounding, so pip cannot classify it. Slivers are decided topologically:
    // all three vertices on the boundary -> inside iff their loop order agrees with the triangle's (CCW)
    // orientation; one edge on a boundary edge -> the side of that edge.
    const size_t nvR = R.verts.size();
    std::vector<int> bidx(nvR, -1);                  // output vertex -> boundary sample index (-2: several)
    std::unordered_map<uint64_t, int> bdir;          // boundary edge (out ids) -> +1 / -1 along the loop
    double loopA = 0.0;
    for (int i = 0; i < nb; ++i) {
        const V2& p = bndW[i]; const V2& q = bndW[(i + 1) % nb];
        loopA += p.x * q.y - p.y * q.x;
        int u = R.outOf[i];
        bidx[u] = bidx[u] == -1 ? i : -2;
        if (nb < 3) continue;
        int w = R.outOf[(i + 1) % nb];
        if (u == w) continue;
        bdir[((uint64_t)(uint32_t)std::min(u, w) << 32) | (uint32_t)std::max(u, w)] = u < w ? 1 : -1;
    }
    const bool loopCCW = loopA > 0.0;
    std::vector<std::array<int, 3>> kept;
    kept.reserve(R.tris.size());
    for (const auto& t : R.tris) {
        const V2& a = R.verts[t[0]]; const V2& b = R.verts[t[1]]; const V2& c = R.verts[t[2]];
        int side = 0;
        if (nb >= 3) {
            double l0 = (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y);
            double l1 = (c.x - b.x) * (c.x - b.x) + (c.y - b.y) * (c.y - b.y);
            double l2 = (a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y);
            double A2 = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::fabs(A2) <= 1e-6 * std::max(l0, std::max(l1, l2))) {
                int i0 = bidx[t[0]], i1 = bidx[t[1]], i2 = bidx[t[2]];
                if (i0 >= 0 && i1 >= 0 && i2 >= 0) {
                    bool cyc = (i0 < i1 && i1 < i2) || (i1 < i2 && i2 < i0) || (i2 < i0 && i0 < i1);
                    side = (cyc == loopCCW) ? 1 : -1;
                }
                for (int k = 0; k < 3 && side == 0; ++k) {
                    int u = t[k], w = t[(k + 1) % 3];
                    auto it = bdir.find(((uint64_t)(uint32_t)std::min(u, w) << 32) | (uint32_t)std::max(u, w));
                    if (it == bdir.end()) continue;
                    bool along = (it->second > 0) == (u < w);   // the triangle runs u -> w in the loop's direction
                    side = (along == loopCCW) ? 1 : -1;
                }
            }
        }
        if (side == 0) {
            V2 cc{(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0};
            side = bpip.inside(cc) ? 1 : -1;
        }
        if (side > 0) kept.push_back(t);
    }
    // drop unused vertices
    std::vector<int> remap(nv, -1);
    int nu = 0;
    for (const auto& t : kept) for (int k = 0; k < 3; ++k) if (remap[t[k]] < 0) remap[t[k]] = -2;
    std::vector<int> usedList;
    for (size_t v = 0; v < nv; ++v) if (remap[v] == -2) { remap[v] = nu++; usedList.push_back((int)v); }
    uv.resize(nu);
    for (int i = 0; i < nu; ++i) uv[i] = warp ? warpBack(R.verts[usedList[i]]) : R.verts[usedList[i]];
    tris.resize(kept.size());
    for (size_t i = 0; i < kept.size(); ++i) tris[i] = {remap[kept[i][0]], remap[kept[i][1]], remap[kept[i][2]]};

    // labels (centroids of the unwarped uv)
    std::vector<V2> cen(tris.size());
    for (size_t i = 0; i < tris.size(); ++i) {
        const V2& a = uv[tris[i][0]]; const V2& b = uv[tris[i][1]]; const V2& c = uv[tris[i][2]];
        cen[i] = {(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0};
    }
    labels.assign(tris.size(), 0);
    if (labelFn && !tris.empty()) labelFn(cen.data(), cen.size(), labels.data());
    if (!regions.empty()) {
        std::vector<char> unset(tris.size(), 1);
        for (const auto& rg : regions) {
            PipIndex rp(rg.second);
            for (size_t i = 0; i < tris.size(); ++i)
                if (unset[i] && rp.inside(cen[i])) { labels[i] = rg.first; unset[i] = 0; }
        }
    }

    // 3D positions: exact where known, mapped otherwise
    P.resize(nu);
    if (mapFn && nu > 0) mapFn(uv.data(), (size_t)nu, P.data());
    std::vector<char> done(nv, 0);
    for (size_t i = 0; i < exact.size(); ++i) {
        const std::optional<V3d>* e = exact[i];
        if (!e || !e->has_value()) continue;
        int k = R.outOf[i];
        if (k < 0 || done[k]) continue;
        done[k] = 1;
        if (remap[k] >= 0) P[remap[k]] = **e;
    }
    N.assign(nu, V3d{0.0, 0.0, 0.0});
    if (normalFn && nu > 0) normalFn(uv.data(), (size_t)nu, N.data());
}

}} // namespace vg::gen
