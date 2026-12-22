// surftest - parity test of core/vk_bsurf (C++ port) against tools/blender_gen/surf_ref.py references.
//
//   python tools/blender_gen/surf_ref.py <refdir>
//   surftest <refdir> [-v]
//
// For every archetype: evaluates the port on exactly the inputs stored in <refdir>/<slug>.ref, prints the
// max abs error per quantity per body, times Body construction and 1e6 top_y evaluations, and exits non-zero
// if anything is outside tolerance.
#include "vk_bsurf.h"

#include <algorithm>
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

using namespace vg::gen;

namespace {

struct Ref {
    std::map<std::string, std::vector<double>> v;
    std::map<std::string, std::vector<std::string>> s;
    bool ok = false;
};

Ref load(const std::string& path) {
    Ref r;
    std::ifstream f(path, std::ios::binary);
    if (!f) return r;
    std::string line;
    while (std::getline(f, line)) {
        if (line.size() < 3) continue;
        if (line[0] == 'S') {
            size_t sp = line.find(' ', 2);
            std::string key = line.substr(2, sp - 2);
            r.s[key].push_back(sp == std::string::npos ? std::string() : line.substr(sp + 1));
        } else if (line[0] == 'V') {
            const char* p = line.c_str() + 2;
            const char* e = std::strchr(p, ' ');
            std::string key(p, e);
            char* q;
            long n = std::strtol(e, &q, 10);
            std::vector<double> vals(static_cast<size_t>(n));
            for (long i = 0; i < n; ++i) vals[static_cast<size_t>(i)] = std::strtod(q, &q);
            r.v[key] = std::move(vals);
        }
    }
    r.ok = true;
    return r;
}

// Tolerances. Positions are compared at 1e-6 m. Everything is ported with the same operation order, so the
// observed errors are rounding noise (0 .. 4e-15). No quantity needs a relaxed tolerance; the largest error seen is
// 1.6e-9 m on a few shoulder samples (sh_x / edge_x, sovrana): E(z) evaluates X at y == y_e exactly, where the
// shoulder roll eroll() has infinite slope, and the static CRT's pow() differs from Python's ucrtbase pow() by one
// ulp there (see vk_bsurf.h).
constexpr double TOL_POS = 1e-6;
constexpr double TOL_DESIGN = 1e-9;  // pure scalar arithmetic, identical libm (both use the UCRT)

bool g_verbose = false;

struct Row {
    std::string name;
    double err;
    double tol;
    bool discrete;
    bool fail;
};

struct Checker {
    std::vector<Row> rows;
    bool failed = false;
    std::string missing;

    void num(const std::string& name, const std::vector<double>& got, const std::vector<double>& ref, double tol) {
        double e = 0;
        size_t at = 0;
        bool bad = got.size() != ref.size();
        for (size_t i = 0; i < std::min(got.size(), ref.size()); ++i) {
            double d = std::fabs(got[i] - ref[i]);
            if (!(d <= e)) {  // NaN propagates
                e = d;
                at = i;
            }
        }
        if (g_verbose && e > 1e-12)
            std::printf("    %s: max err %.3g at [%zu] c++ %.17g py %.17g\n", name.c_str(), e, at, got[at], ref[at]);
        if (std::isnan(e)) bad = true;
        bool f = bad || !(e <= tol);
        rows.push_back({name, bad ? INFINITY : e, tol, false, f});
        failed |= f;
    }
    void exact(const std::string& name, const std::vector<double>& got, const std::vector<double>& ref) {
        size_t mism = got.size() == ref.size() ? 0 : 1;
        for (size_t i = 0; i < std::min(got.size(), ref.size()); ++i) mism += got[i] != ref[i];
        rows.push_back({name, static_cast<double>(mism), 0.0, true, mism != 0});
        failed |= mism != 0;
    }
};

const std::vector<double>& R(const Ref& r, const std::string& k) {
    static const std::vector<double> empty;
    auto it = r.v.find(k);
    if (it == r.v.end()) {
        std::fprintf(stderr, "missing reference record %s\n", k.c_str());
        return empty;
    }
    return it->second;
}

struct DField {
    const char* name;
    double Design::*p;
};
const DField kDesignD[] = {
    {"D", &Design::D}, {"rf", &Design::rf}, {"rr", &Design::rr}, {"twf", &Design::twf}, {"twr", &Design::twr},
    {"rimf", &Design::rimf}, {"rimr", &Design::rimr}, {"arch_trap", &Design::arch_trap}, {"L", &Design::L},
    {"WB", &Design::WB}, {"FOH", &Design::FOH}, {"ROH", &Design::ROH}, {"Raf", &Design::Raf}, {"Rar", &Design::Rar},
    {"zF", &Design::zF}, {"zR", &Design::zR}, {"z_nose", &Design::z_nose}, {"z_tail", &Design::z_tail},
    {"H", &Design::H}, {"W", &Design::W}, {"y_sill", &Design::y_sill}, {"flare_f", &Design::flare_f},
    {"flare_r", &Design::flare_r}, {"w_base", &Design::w_base}, {"waist", &Design::waist},
    {"undercut", &Design::undercut}, {"r_top", &Design::r_top}, {"y_chin", &Design::y_chin},
    {"y_tail_bot", &Design::y_tail_bot}, {"y_belt_f", &Design::y_belt_f}, {"y_belt_r", &Design::y_belt_r},
    {"d_ledge", &Design::d_ledge}, {"y_hf", &Design::y_hf}, {"y_fender_f", &Design::y_fender_f},
    {"y_fender_r", &Design::y_fender_r}, {"y_tt", &Design::y_tt}, {"hood_crown", &Design::hood_crown},
    {"deck_crown", &Design::deck_crown}, {"hood_pow", &Design::hood_pow}, {"hood_dome", &Design::hood_dome},
    {"crease", &Design::crease}, {"bumper_step", &Design::bumper_step}, {"H_roof", &Design::H_roof},
    {"z_cowl", &Design::z_cowl}, {"y_cowl", &Design::y_cowl}, {"ws_rake", &Design::ws_rake},
    {"z_hdr", &Design::z_hdr}, {"roof_len", &Design::roof_len}, {"bl_rake", &Design::bl_rake},
    {"z_rhdr", &Design::z_rhdr}, {"z_blb", &Design::z_blb}, {"y_blb", &Design::y_blb}, {"tumble", &Design::tumble},
    {"roof_crown", &Design::roof_crown}, {"ws_wrap", &Design::ws_wrap}, {"bk_wrap", &Design::bk_wrap},
    {"gh_taper_f", &Design::gh_taper_f}, {"gh_taper_r", &Design::gh_taper_r}, {"z_fc", &Design::z_fc},
    {"z_rc", &Design::z_rc}, {"front_face", &Design::front_face}, {"prow", &Design::prow},
    {"rear_face", &Design::rear_face}, {"bow_f", &Design::bow_f}, {"bow_r", &Design::bow_r},
    {"taper_f", &Design::taper_f}, {"taper_r", &Design::taper_r}, {"r_top_f", &Design::r_top_f},
    {"r_top_r", &Design::r_top_r}, {"r_chin", &Design::r_chin}, {"r_val", &Design::r_val},
    {"front_rake", &Design::front_rake}, {"rear_rake", &Design::rear_rake}, {"side_bulge", &Design::side_bulge},
    {"tuck_f", &Design::tuck_f}, {"tuck_r", &Design::tuck_r},
};

struct AField {
    const char* name;
    double Archetype::*p;
};
const AField kArchD[] = {
    {"L", &Archetype::L}, {"W", &Archetype::W}, {"H", &Archetype::H}, {"WB", &Archetype::WB},
    {"FOH", &Archetype::FOH}, {"tyre_r_f", &Archetype::tyre_r_f}, {"tyre_r_r", &Archetype::tyre_r_r},
    {"tyre_w_f", &Archetype::tyre_w_f}, {"tyre_w_r", &Archetype::tyre_w_r}, {"rim_r_f", &Archetype::rim_r_f},
    {"rim_r_r", &Archetype::rim_r_r}, {"arch_gap_f", &Archetype::arch_gap_f}, {"arch_gap_r", &Archetype::arch_gap_r},
    {"tuck_f", &Archetype::tuck_f}, {"tuck_r", &Archetype::tuck_r}, {"sill_y", &Archetype::sill_y},
    {"nose_tip_y", &Archetype::nose_tip_y}, {"hood_front_y", &Archetype::hood_front_y},
    {"cowl_y", &Archetype::cowl_y}, {"belt_f_y", &Archetype::belt_f_y}, {"belt_r_y", &Archetype::belt_r_y},
    {"deck_front_y", &Archetype::deck_front_y}, {"deck_tip_y", &Archetype::deck_tip_y},
    {"tail_bot_y", &Archetype::tail_bot_y}, {"dash_to_axle", &Archetype::dash_to_axle},
    {"ws_len", &Archetype::ws_len}, {"roof_len", &Archetype::roof_len}, {"rw_len", &Archetype::rw_len},
    {"tumblehome", &Archetype::tumblehome}, {"roof_crown", &Archetype::roof_crown},
    {"plan_taper_f", &Archetype::plan_taper_f}, {"plan_taper_r", &Archetype::plan_taper_r},
    {"nose_curve", &Archetype::nose_curve}, {"tail_curve", &Archetype::tail_curve},
    {"flare_f", &Archetype::flare_f}, {"flare_r", &Archetype::flare_r}, {"waist_tuck", &Archetype::waist_tuck},
    {"undercut", &Archetype::undercut}, {"catwalk", &Archetype::catwalk}, {"arch_trap", &Archetype::arch_trap},
};

std::vector<double> mods(const DefaultMods& m) {
    return {double(m.headlamp), double(m.grille), double(m.bumper_f), double(m.bumper_r),
            double(m.taillamp), double(m.hood_mod), double(m.spoiler), double(m.mirror)};
}
std::vector<double> f3(const float* a) { return {double(a[0]), double(a[1]), double(a[2])}; }
std::vector<double> as_f3(const std::vector<double>& r) {  // python double -> the float the C++ table stores
    std::vector<double> o;
    for (double x : r) o.push_back(double(float(x)));
    return o;
}

double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

struct BodyTiming {
    double build_ms, topy_grid_ms, topy_scatter_ms, topy_mt_ms;
};

void check_body(const Archetype& A, const Ref& ref, Checker& C, BodyTiming& T, bool verbose) {
    // ---- archetype table
    {
        bool sok = ref.s.count("arch.slug") && ref.s.at("arch.slug")[0] == A.slug &&
                   ref.s.at("arch.name")[0] == A.name && ref.s.at("arch.desc")[0] == A.desc &&
                   ref.s.at("arch.body_style")[0] == A.body_style;
        C.exact("arch.strings", {sok ? 1.0 : 0.0}, {1.0});
        std::vector<double> g, r;
        for (const AField& f : kArchD) {
            g.push_back(A.*f.p);
            r.push_back(R(ref, std::string("arch.") + f.name)[0]);
        }
        C.exact("arch.numbers", g, r);
        C.exact("arch.discrete",
                {double(A.doors), A.cladding ? 1.0 : 0.0, double(A.default_wheel)},
                {R(ref, "arch.doors")[0], R(ref, "arch.cladding")[0], R(ref, "arch.default_wheel")[0]});
        std::vector<double> gc = f3(A.paint), rc = as_f3(R(ref, "arch.paint"));
        for (double x : f3(A.leather)) gc.push_back(x);
        for (double x : as_f3(R(ref, "arch.leather"))) rc.push_back(x);
        for (double x : f3(A.caliper)) gc.push_back(x);
        for (double x : as_f3(R(ref, "arch.caliper"))) rc.push_back(x);
        C.exact("arch.colours(float)", gc, rc);
        C.exact("arch.default_mods", mods(A.default_mods), R(ref, "arch.default_mods"));
    }

    // ---- solver
    Design d = resolve(A);
    {
        std::vector<double> g, r;
        for (const DField& f : kDesignD) {
            g.push_back(d.*f.p);
            r.push_back(R(ref, std::string("d.") + f.name)[0]);
        }
        C.num("design.values", g, r, TOL_DESIGN);
        if (verbose)
            for (size_t i = 0; i < g.size(); ++i)
                if (g[i] != r[i]) std::printf("    design %s: %.17g vs %.17g\n", kDesignD[i].name, g[i], r[i]);
        C.exact("design.discrete",
                {double(d.doors), d.cladding ? 1.0 : 0.0, d.is_hatch ? 1.0 : 0.0, d.gate_rear ? 1.0 : 0.0,
                 double(d.default_wheel)},
                {R(ref, "d.doors")[0], R(ref, "d.cladding")[0], R(ref, "d.is_hatch")[0], R(ref, "d.gate_rear")[0],
                 R(ref, "d.default_wheel")[0]});
        bool sok = ref.s.at("d.slug")[0] == d.slug && ref.s.at("d.name")[0] == d.name &&
                   ref.s.at("d.style")[0] == d.style && ref.s.at("d.desc")[0] == d.desc;
        C.exact("design.strings", {sok ? 1.0 : 0.0}, {1.0});
        C.exact("design.default_mods", mods(d.default_mods), R(ref, "d.default_mods"));
        std::vector<double> gc = f3(d.paint), rc = as_f3(R(ref, "d.paint"));
        C.exact("design.paint(float)", gc, rc);
        std::vector<std::string> rn;
        if (ref.s.count("note")) rn = ref.s.at("note");
        size_t mism = rn.size() == d.notes.size() ? 0 : 1;
        for (size_t i = 0; i < std::min(rn.size(), d.notes.size()); ++i) mism += rn[i] != d.notes[i];
        if (mism && verbose) {
            for (auto& n : d.notes) std::printf("    c++ note: %s\n", n.c_str());
            for (auto& n : rn) std::printf("    py  note: %s\n", n.c_str());
        }
        C.exact("design.notes", {double(mism)}, {0.0});
        Ratios q = ratios(d);
        C.num("ratios", {q.L_D, q.WB_D, q.FOH_L, q.ROH_L, q.H_D, q.W_D, q.belt_H, q.ws, q.bl, q.tumble},
              {R(ref, "r.L_D")[0], R(ref, "r.WB_D")[0], R(ref, "r.FOH_L")[0], R(ref, "r.ROH_L")[0],
               R(ref, "r.H_D")[0], R(ref, "r.W_D")[0], R(ref, "r.belt_H")[0], R(ref, "r.ws")[0], R(ref, "r.bl")[0],
               R(ref, "r.tumble")[0]},
              TOL_DESIGN);
    }

    // ---- body construction (timed: best of 5)
    double best = 1e30;
    for (int k = 0; k < 4; ++k) {
        double t0 = now_ms();
        Body tmp(d);
        best = std::min(best, now_ms() - t0);
    }
    double t0 = now_ms();
    Body b(d);
    best = std::min(best, now_ms() - t0);
    T.build_ms = best;

    C.num("body.scalars",
          {b.z_A, b.z_C, b.crease_off, b.crease_k, b.z_nose_top, b.z_tail_top, b.tanA, b.sW, b.sB, b.x_gh},
          {R(ref, "b.z_A")[0], R(ref, "b.z_C")[0], R(ref, "b.crease_off")[0], R(ref, "b.crease_k")[0],
           R(ref, "b.z_nose_top")[0], R(ref, "b.z_tail_top")[0], R(ref, "b.tanA")[0], R(ref, "b.sW")[0],
           R(ref, "b.sB")[0], R(ref, "b.x_gh")[0]},
          TOL_DESIGN);
    C.num("body.hl", {b.hl.zA, b.hl.yA, b.hl.mA, b.hl.Lz, b.hl.yN, b.hl.p}, R(ref, "b.hl"), TOL_DESIGN);
    C.num("body.pchip_m", [&] {
        std::vector<double> m = b.ye_curve.m;
        m.insert(m.end(), b.yl_curve.m.begin(), b.yl_curve.m.end());
        return m;
    }(), [&] {
        std::vector<double> m = R(ref, "b.ye_m"), m2 = R(ref, "b.yl_m");
        m.insert(m.end(), m2.begin(), m2.end());
        return m;
    }(), TOL_DESIGN);
    C.num("sh_x", b.sh_x, R(ref, "b.sh_x"), TOL_POS);
    C.num("edge_z", b.edge_z, R(ref, "b.edge_z"), TOL_POS);
    C.num("edge_x", b.edge_x, R(ref, "b.edge_x"), TOL_POS);
    C.num("cl_l", b.cl_l, R(ref, "b.cl_l"), TOL_POS);
    C.num("foot_z", b.foot_z, R(ref, "b.foot_z"), TOL_POS);

    // ---- 1D functions of z
    const std::vector<double>& zg = R(ref, "in.z");
    const size_t nz = zg.size();
    std::vector<double> o(nz);
    b.y_e(zg.data(), o.data(), nz);
    C.num("y_e", o, R(ref, "y_e"), TOL_POS);
    b.y_low(zg.data(), o.data(), nz);
    C.num("y_low", o, R(ref, "y_low"), TOL_POS);
    auto map1 = [&](auto fn) {
        std::vector<double> r(nz);
        for (size_t i = 0; i < nz; ++i) r[i] = fn(zg[i]);
        return r;
    };
    C.num("w_plan", map1([&](double z) { return b.w_plan(z); }), R(ref, "w_plan"), TOL_POS);
    C.num("crown", map1([&](double z) { return b.crown(z); }), R(ref, "crown"), TOL_POS);
    C.num("x_e", map1([&](double z) { return b.x_e(z); }), R(ref, "x_e"), TOL_POS);
    C.num("x_sh", map1([&](double z) { return b.x_sh(z); }), R(ref, "x_sh"), TOL_POS);
    C.num("x_bw", map1([&](double z) { return b.x_bw(z); }), R(ref, "x_bw"), TOL_POS);
    C.num("ell", map1([&](double z) { return b.ell(z); }), R(ref, "ell"), TOL_POS);
    C.num("E_x", map1([&](double z) { return b.E(z).first; }), R(ref, "E_x"), TOL_POS);

    // ---- side profiles
    {
        const std::vector<double>& zp = R(ref, "in.zp");
        const std::vector<double>& yq = R(ref, "in.yq");
        const std::vector<double>& vq = R(ref, "in.vq");
        std::vector<double> ve, xm, svy, sp;
        for (double z : zp) {
            auto p = b.side_profile(z);
            ve.push_back(p->v.back());
            xm.push_back(p->x[120]);
        }
        for (double z : zp)
            for (double y : yq) svy.push_back(b.side_v_of_y(z, y));
        for (double z : zp)
            for (double v : vq) {
                Vec3 q = b.side_point(z, v);
                sp.push_back(q.x);
                sp.push_back(q.y);
            }
        C.num("side_profile.v[-1]", ve, R(ref, "prof_v_end"), TOL_POS);
        C.num("side_profile.x[120]", xm, R(ref, "prof_x_mid"), TOL_POS);
        C.num("side_v_of_y", svy, R(ref, "side_v_of_y"), TOL_POS);
        C.num("side_point", sp, R(ref, "side_point"), TOL_POS);
    }

    // ---- X(z, y)
    {
        const std::vector<double>& Z = R(ref, "in.X.z");
        const std::vector<double>& Y = R(ref, "in.X.y");
        std::vector<double> x(Z.size());
        b.X(Z.data(), Y.data(), x.data(), Z.size());
        C.num("X", x, R(ref, "X"), TOL_POS);
    }

    // ---- TOP grid
    {
        const std::vector<double>& xg = R(ref, "in.tx");
        const std::vector<double>& zt = R(ref, "in.tz");
        std::vector<double> Xs, Zs;
        for (double z : zt)
            for (double x : xg) {
                Xs.push_back(x);
                Zs.push_back(z);
            }
        const size_t n = Xs.size(), nx = xg.size();
        std::vector<double> h(n), gt(n), wl(n), ty(n), ha(n), tya(n);
        // the reference evaluates row by row (x array, scalar z) like section(): use the row entry points
        for (size_t r = 0; r < zt.size(); ++r) {
            b.H(xg.data(), zt[r], h.data() + r * nx, nx);
            b.top_y(xg.data(), zt[r], ty.data() + r * nx, nx);
        }
        for (size_t i = 0; i < n; ++i) {
            gt[i] = b.Gt(Xs[i], Zs[i]);
            wl[i] = b.wall(Xs[i], Zs[i]);
        }
        C.num("H", h, R(ref, "H"), TOL_POS);
        C.num("Gt", gt, R(ref, "Gt"), TOL_POS);
        C.num("wall", wl, R(ref, "wall"), TOL_POS);
        C.num("top_y", ty, R(ref, "top_y"), TOL_POS);
        // z-array entry points (numpy array semantics, as in _build_centerline): equal up to last-bit noise
        b.H(Xs.data(), Zs.data(), ha.data(), n);
        b.top_y(Xs.data(), Zs.data(), tya.data(), n);
        C.num("H(z array)", ha, R(ref, "H"), TOL_POS);
        C.num("top_y(z array)", tya, R(ref, "top_y"), TOL_POS);
        // scalar path and the unbatched belt() must agree with the batch
        double e = 0;
        for (size_t i = 0; i < n; i += 7) {
            double h0 = b.H(Xs[i], Zs[i]), g0 = b.Gt(Xs[i], Zs[i]), w0 = b.wall(Xs[i], Zs[i]);
            e = std::max(e, std::fabs(b.belt(Xs[i], Zs[i], h0, g0, w0) - ty[i]));
            e = std::max(e, std::fabs(b.top_y(Xs[i], Zs[i]) - ty[i]));
        }
        C.num("top_y(scalar,belt)", {e}, {0.0}, 1e-12);
    }
    {
        const std::vector<double>& xf = R(ref, "in.xf");
        std::vector<double> f;
        for (double x : xf) f.push_back(b.bk_foot(x));
        C.num("bk_foot", f, R(ref, "bk_foot"), TOL_POS);
    }

    // ---- sections
    {
        const std::vector<double>& zs = R(ref, "in.zs");
        std::vector<double> L, uR, uB, gh, n, px, py, ux;
        for (double z : zs) {
            auto s = b.section(z);
            L.push_back(s->L);
            uR.push_back(s->uR);
            uB.push_back(s->uB);
            gh.push_back(s->has_gh ? 1.0 : 0.0);
            n.push_back(double(s->x.size()));
            for (int k = 0; k <= 10; ++k) {
                // np.linspace(0, 1, 11)[k] * L
                double f = k == 10 ? 1.0 : k * (1.0 / 10.0);
                Vec3 p = b.top_point(z, f * s->L);
                px.push_back(p.x);
                py.push_back(p.y);
            }
            ux.push_back(b.top_u_at_x(z, 0.5 * s->x.back()));
        }
        C.num("section.L", L, R(ref, "sec.L"), TOL_POS);
        C.num("section.uR", uR, R(ref, "sec.uR"), TOL_POS);
        C.num("section.uB", uB, R(ref, "sec.uB"), TOL_POS);
        C.exact("section.has_gh", gh, R(ref, "sec.has_gh"));
        C.exact("section.n", n, R(ref, "sec.n"));
        C.num("section.x(u)", px, R(ref, "sec.px"), TOL_POS);
        C.num("section.y(u)", py, R(ref, "sec.py"), TOL_POS);
        C.num("section.u(x)", ux, R(ref, "sec.u_at_x"), TOL_POS);

        // thread-safety smoke test: 8 threads hammer a fresh body's caches, results must equal the serial ones
        Body b2(d);
        std::atomic<int> bad{0};
        std::vector<std::thread> th;
        for (int t = 0; t < 8; ++t)
            th.emplace_back([&, t] {
                for (int rep = 0; rep < 3; ++rep)
                    for (size_t i = (t * 5) % zs.size(), c = 0; c < zs.size(); ++c, i = (i + 1) % zs.size()) {
                        auto s = b2.section(zs[i]);
                        if (s->L != L[i] || s->uR != uR[i]) ++bad;
                        auto p = b2.front->profile(i / double(zs.size()));
                        auto q = b.front->profile(i / double(zs.size()));
                        if (p->v.back() != q->v.back()) ++bad;
                    }
            });
        for (auto& x : th) x.join();
        C.exact("threads(section,profile)", {double(bad.load())}, {0.0});
    }
    {
        const std::vector<double>& lg = R(ref, "in.l");
        std::vector<double> zz;
        for (double l : lg) zz.push_back(b.z_of_ell(l));
        C.num("z_of_ell", zz, R(ref, "z_of_ell"), TOL_POS);
    }

    // ---- end charts
    {
        const std::vector<double>& phis = R(ref, "in.phi");
        const std::vector<double>& taus = R(ref, "in.tau");
        for (int w = 0; w < 2; ++w) {
            const EndChart& ec = w == 0 ? *b.front : *b.rear;
            const std::string nm = w == 0 ? "front" : "rear";
            C.num(nm + ".scalars",
                  {ec.phi_c, ec.S_ref, ec.r_top, ec.rake, ec.bow, ec.step, ec.yl_end, ec.ye_end, ec.y_top_c,
                   ec.top_slope},
                  R(ref, nm + ".scalars"), TOL_POS);
            C.num(nm + ".top_phi_y", ec.top_phi_y, R(ref, nm + ".top_phi_y"), TOL_POS);
            std::vector<double> pts, ve, pt, vt;
            std::vector<Vec3> buf(taus.size());
            for (double p : phis) {
                ec.points(p, taus.data(), taus.size(), buf.data());
                for (const Vec3& q : buf) {
                    pts.push_back(q.x);
                    pts.push_back(q.y);
                    pts.push_back(q.z);
                }
                ve.push_back(ec.profile(p)->v.back());
                for (double v : {-0.03, 0.2}) {
                    Vec3 q = ec.point(p, v);
                    pt.push_back(q.x);
                    pt.push_back(q.y);
                    pt.push_back(q.z);
                }
                vt.push_back(ec.v_of_tau(p, 0.6));
            }
            C.num(nm + ".points", pts, R(ref, nm + ".points"), TOL_POS);
            C.num(nm + ".profile.v[-1]", ve, R(ref, nm + ".prof_v_end"), TOL_POS);
            C.num(nm + ".point", pt, R(ref, nm + ".point"), TOL_POS);
            C.num(nm + ".v_of_tau", vt, R(ref, nm + ".v_of_tau"), TOL_POS);
            auto tep = ec.top_edge_plan();
            C.num(nm + ".top_edge_plan.z", tep.first, R(ref, nm + ".tep_z"), TOL_POS);
            C.num(nm + ".top_edge_plan.x", tep.second, R(ref, nm + ".tep_x"), TOL_POS);
            std::vector<double> ev;
            for (double x : {0.1, 0.3, 0.5}) {
                auto r = ec.eval_xt(x, 0.5);
                ev.push_back(r.first.x);
                ev.push_back(r.first.y);
                ev.push_back(r.first.z);
                ev.push_back(r.second);
            }
            C.num(nm + ".eval_xt", ev, R(ref, nm + ".eval_xt"), TOL_POS);
        }
    }

    // ---- tailgate
    {
        const std::vector<double>& g = R(ref, "gate");
        C.exact("gate.exists", {b.gate ? 1.0 : 0.0}, {g.empty() ? 0.0 : 1.0});
        if (b.gate && !g.empty()) {
            C.num("gate", {b.gate->x, b.gate->c, b.gate->tau, b.gate->z}, g, TOL_POS);
            auto ph = b.gate_phis(0.0045);
            C.num("gate_phis", {ph[0], ph[1]}, R(ref, "gate_phis"), TOL_POS);
        }
    }

    // ---- top_y throughput: 1e6 points
    {
        const int N = 1000000;
        std::vector<double> xs(N), zs(N), out(N);
        const double z0 = b.z_tail_top, z1 = b.z_nose_top;
        // (a) grid order: 1000 z rows x 1000 x (the mesher's layout: one z per row)
        for (int i = 0; i < 1000; ++i)
            for (int j = 0; j < 1000; ++j) {
                xs[i * 1000 + j] = d.w_base * j / 999.0;
                zs[i * 1000 + j] = z0 + (z1 - z0) * i / 999.0;
            }
        double ta = now_ms();
        for (int i = 0; i < 1000; ++i) b.top_y(xs.data() + i * 1000, zs[i * 1000], out.data() + i * 1000, 1000);
        T.topy_grid_ms = now_ms() - ta;
        // (b) every point its own z (worst case)
        unsigned s = 12345;
        for (int i = 0; i < N; ++i) {
            s = s * 1664525u + 1013904223u;
            xs[i] = d.w_base * ((s >> 8) & 0xffff) / 65535.0;
            s = s * 1664525u + 1013904223u;
            zs[i] = z0 + (z1 - z0) * ((s >> 8) & 0xffff) / 65535.0;
        }
        ta = now_ms();
        b.top_y(xs.data(), zs.data(), out.data(), N);
        T.topy_scatter_ms = now_ms() - ta;
        // (c) same as (b) split over hardware threads
        unsigned nt = std::max(1u, std::thread::hardware_concurrency());
        std::vector<double> out2(N);
        ta = now_ms();
        std::vector<std::thread> th;
        for (unsigned t = 0; t < nt; ++t)
            th.emplace_back([&, t] {
                size_t a = size_t(N) * t / nt, e = size_t(N) * (t + 1) / nt;
                b.top_y(xs.data() + a, zs.data() + a, out2.data() + a, e - a);
            });
        for (auto& x : th) x.join();
        T.topy_mt_ms = now_ms() - ta;
        C.exact("top_y(mt==serial)", {out2 == out ? 1.0 : 0.0}, {1.0});
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: surftest <refdir> [-v]\n");
        return 2;
    }
    const std::string dir = argv[1];
    const bool verbose = argc > 2 && std::strcmp(argv[2], "-v") == 0;
    g_verbose = verbose;
    std::vector<std::string> slugs;
    std::vector<Checker> checks(ARCHETYPE_COUNT);
    std::vector<BodyTiming> times(ARCHETYPE_COUNT);
    bool fail = false;
    const double t_all = now_ms();
    for (int a = 0; a < ARCHETYPE_COUNT; ++a) {
        const Archetype& A = ARCHETYPES[a];
        slugs.push_back(A.slug);
        Ref ref = load(dir + "/" + A.slug + ".ref");
        if (!ref.ok) {
            std::fprintf(stderr, "cannot read %s/%s.ref (run tools/blender_gen/surf_ref.py %s)\n", dir.c_str(), A.slug,
                         dir.c_str());
            return 2;
        }
        check_body(A, ref, checks[a], times[a], verbose);
        fail |= checks[a].failed;
    }

    // ---- table: rows = quantities, columns = bodies
    std::printf("max abs error per quantity (discrete rows: number of mismatches)\n");
    std::printf("%-26s %8s", "quantity", "tol");
    for (auto& s : slugs) std::printf(" %9s", s.c_str());
    std::printf("\n");
    const auto& rows0 = checks[0].rows;
    for (size_t r = 0; r < rows0.size(); ++r) {
        std::printf("%-26s ", rows0[r].name.c_str());
        if (rows0[r].discrete)
            std::printf("%8s", "exact");
        else
            std::printf("%8.0e", rows0[r].tol);
        for (int a = 0; a < ARCHETYPE_COUNT; ++a) {
            const auto& rows = checks[a].rows;
            const Row* row = nullptr;
            for (const Row& x : rows)
                if (x.name == rows0[r].name) row = &x;
            if (!row) {
                std::printf(" %9s", "-");
                continue;
            }
            if (row->discrete)
                std::printf(" %8d%c", int(row->err), row->fail ? '!' : ' ');
            else
                std::printf(" %8.1e%c", row->err, row->fail ? '!' : ' ');
        }
        std::printf("\n");
    }
    // rows that exist only for some bodies (gate)
    for (int a = 0; a < ARCHETYPE_COUNT; ++a)
        for (const Row& x : checks[a].rows) {
            bool in0 = false;
            for (const Row& y : rows0) in0 |= y.name == x.name;
            if (!in0)
                std::printf("  [%s] %-22s %8.1e%s\n", slugs[a].c_str(), x.name.c_str(), x.err, x.fail ? " FAIL" : "");
        }

    std::printf("\ntimings (ms)               ");
    for (auto& s : slugs) std::printf(" %9s", s.c_str());
    std::printf("\n%-27s", "Body() construction");
    for (auto& t : times) std::printf(" %9.2f", t.build_ms);
    std::printf("\n%-27s", "1e6 top_y, z-row batches");
    for (auto& t : times) std::printf(" %9.1f", t.topy_grid_ms);
    std::printf("\n%-27s", "1e6 top_y, scattered z");
    for (auto& t : times) std::printf(" %9.1f", t.topy_scatter_ms);
    std::printf("\n%-27s", "  same, all threads");
    for (auto& t : times) std::printf(" %9.1f", t.topy_mt_ms);
    std::printf("\n\ntotal %.1f s -> %s\n", (now_ms() - t_all) / 1000.0, fail ? "FAIL" : "PASS");
    return fail ? 1 : 0;
}
