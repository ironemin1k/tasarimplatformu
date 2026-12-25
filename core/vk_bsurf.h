// vk_bsurf.h - analytic car body surface and proportion solver (runtime port of the Blender generator).
//
// C++ port of tools/blender_gen/archetypes.py, proportions.py and body_surface.py. The port is numerically
// faithful to the Python (double precision, same operation order, numpy semantics: np.interp clamps at the
// ends, np.clip == min(max()), np.gradient second order inside, Pchip with searchsorted side='left', ...).
// tools/blender_gen/surf_ref.py dumps references and tools/surftest.cpp checks the port against them.
//
// Engine coordinates: +X left, +Y up, +Z forward, metres. Only the left half (x >= 0) is described.
//
// Name mapping to the Python: private-looking Python methods drop their underscore
// (_arch_y -> arch_y, _bk_foot -> bk_foot, _stand -> stand, _belt -> belt, _plan -> plan, _zc -> zc,
//  _build_* -> build_*). Python dicts become structs with the same field names.
//
// Scalar vs batch semantics: numpy evaluates `s ** 2` as s*s on arrays but as pow(s, 2.0) on scalars, which can
// differ in the last bit. Python calls y_e / y_low / H / top_y / Gt / wall sometimes with a scalar z (sections,
// shoulder samples, end charts) and sometimes with an array z (centre line, X). To stay bit-identical the scalar
// entry points here reproduce Python's scalar-z behaviour and the batch entry points with a z array reproduce
// the array behaviour; entry points taking an x array and one z (H, top_y) are scalar-z, like Python's
// section(). The difference is at most an ulp before amplification (~1e-9 m worst case), never a shape change.
// pow / exp / sin come from the C runtime this is linked with; the static CRT's pow differs from the
// ucrtbase.dll pow that Python uses in the last bit for some arguments (neither is always correctly rounded).
// At y == y_e exactly X() sits on the infinite slope of the shoulder roll, where that ulp shows up as ~1.6e-9 m.
//
// Threading: a Body is immutable after construction except for its memo caches (side_profile, section,
// EndChart::profile), which are sharded and mutex protected, so every const method may be called from
// several threads at once. Cached objects are handed out as shared_ptr<const ...>: they stay valid even
// if the cache is cleared later.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vg::gen {

// ------------------------------------------------------------------------------------------ archetypes
// The first seven are the Blender generator's; the rest exist only at runtime (see STYLE_TEMPLATES).
enum class BodyStyle { sedan, fastback, fastback_gt, supercar, hatch, suv, offroad, rear_engine, wagon, van, pickup };
constexpr int BODY_STYLE_COUNT = 11;
const char* body_style_name(BodyStyle s);
bool body_style_from_name(const std::string& name, BodyStyle& out);

struct DefaultMods {  // archetypes.py "default_mods", slot name -> module index
    int headlamp, grille, bumper_f, bumper_r, taillamp, hood_mod, spoiler, mirror;
};

struct Archetype {
    const char* slug;
    const char* name;
    const char* desc;
    int doors;
    const char* body_style;
    double L, W, H, WB, FOH;
    double tyre_r_f, tyre_r_r, tyre_w_f, tyre_w_r, rim_r_f, rim_r_r;
    double arch_gap_f, arch_gap_r, tuck_f, tuck_r;
    double sill_y, nose_tip_y, hood_front_y, cowl_y, belt_f_y, belt_r_y;
    double deck_front_y, deck_tip_y, tail_bot_y, dash_to_axle;
    double ws_len, roof_len, rw_len, tumblehome, roof_crown;
    double plan_taper_f, plan_taper_r, nose_curve, tail_curve;
    double flare_f, flare_r, waist_tuck, undercut, catwalk, arch_trap;
    bool cladding;
    float paint[3], leather[3], caliper[3];
    int default_wheel;
    DefaultMods default_mods;
    bool blind = false;
};

constexpr int ARCHETYPE_COUNT = 9;
extern const Archetype ARCHETYPES[ARCHETYPE_COUNT];
// The proportions a free style choice starts from: the archetype of the style, or a template of its own for the
// styles no archetype has. `donor` is the kit body whose tested ride travel the style takes over.
const Archetype& style_template(BodyStyle s, int* donor = nullptr);

// ------------------------------------------------------------------------------------------ proportions
struct StyleWindow {  // proportions.STYLE[style]; every entry is (lo, hi)
    double WB_D[2], L_D[2], FOH_L[2], ROH_L[2], H_D[2], W_D[2], belt_H[2], ws[2], bl[2], tumble[2], roof_L[2];
};
const StyleWindow& style_window(BodyStyle s);

// A drawn curve: points joined by a monotone cubic, then smoothed so that reflections run over it without a break.
// Evaluated from a uniform table; goes on straight beyond its ends.
struct FormCurve {
    double x0 = 0, step = 1;
    std::vector<double> v;
    bool empty() const { return v.empty(); }
    double at(double x) const;
    void build(const std::vector<double>& xs, const std::vector<double>& ys, double sigma, int n = 400);
};

// proportions.resolve() result: exactly the keys of the returned dict, plus the solver notes.
struct Design {
    std::string slug, name, style;
    int doors = 0;
    double D = 0, rf = 0, rr = 0, twf = 0, twr = 0, rimf = 0, rimr = 0;
    bool cladding = false, blind = false;
    double arch_trap = 0;
    double L = 0, WB = 0, FOH = 0, ROH = 0, Raf = 0, Rar = 0, zF = 0, zR = 0, z_nose = 0, z_tail = 0, H = 0, W = 0;
    double y_sill = 0, flare_f = 0, flare_r = 0, w_base = 0, waist = 0, undercut = 0, r_top = 0, y_chin = 0,
           y_tail_bot = 0;
    double y_belt_f = 0, y_belt_r = 0, d_ledge = 0, y_hf = 0, y_fender_f = 0, y_fender_r = 0, y_tt = 0;
    double hood_crown = 0, deck_crown = 0, hood_pow = 0, hood_dome = 0, crease = 0, bumper_step = 0;
    bool is_hatch = false, gate_rear = false;
    bool lid_rear = false;              // the boot lid reaches down the tail to the bumper
    double H_roof = 0, z_cowl = 0, y_cowl = 0, ws_rake = 0, z_hdr = 0, roof_len = 0, bl_rake = 0, z_rhdr = 0,
           z_blb = 0, y_blb = 0;
    double tumble = 0, roof_crown = 0, ws_wrap = 0, bk_wrap = 0, gh_taper_f = 0, gh_taper_r = 0;
    double z_fc = 0, z_rc = 0, front_face = 0, prow = 0, rear_face = 0, bow_f = 0, bow_r = 0, taper_f = 0,
           taper_r = 0;
    double r_top_f = 0, r_top_r = 0, r_chin = 0, r_val = 0, front_rake = 0, rear_rake = 0, side_bulge = 0;
    float paint[3] = {0, 0, 0}, leather[3] = {0, 0, 0}, caliper[3] = {0, 0, 0};
    int default_wheel = 0;
    DefaultMods default_mods{};
    std::string desc;
    double tuck_f = 0, tuck_r = 0;
    // Travel in body coordinates. The generated road stance adds at least
    // 50 mm minus the nominal arch gap to the clearance of low-slung forms.
    double lift = 1.0;                   // how much of that gap the ride height makes up at most (m)
    double bumpTravel(int axle) const {
        const double gap = axle ? Rar - rr : Raf - rf;
        return form ? 0.100 - (gap < 0.050 ? std::min(0.050 - gap, lift) : 0.0) : 0.050;
    }
    // runtime shape vocabulary (the defaults leave the Blender generator's surface untouched)
    double face = 0;                     // worked bumper faces: a crisp shelf and recessed corners beside the middle (0..1)
    double hood_line = 0;                // pair of sharp lines that run over the bonnet to the grille (0..1.5)
    double track_f = 0, track_r = 0;      // drawn forms: tyre centre to tyre centre as the real cars have it (m), 0: the style's tuck
    double lamp_bay[4] = {-1, 0, 0, 0}, grille_bay[3] = {-1, 0, 0}; // drawn cars: the stretch of the face lamps and grille may lie on (vk_bodyaux)
    double tail_shelf = 0, tail_cove = 0; // drawn forms: the lamp band of the tail lies this far in under the deck's lip, above a bumper that stands proud (m); the middle of the band this much deeper again
    double hood_run = 0;                 // share of hood_line left at the edge of the nose
    double nose_edge = 0;                // 0: the nose rolls over from the bonnet .. 1: a tight edge, with the shut line, lamps and grille right at it
    double fender_f = 0, fender_r = 0;   // separate fenders: height of the ridge over the wheels above the hood / deck
    double k_hdr = 0.11, k_rail = 0.065; // roof edge radii: windscreen header and side rail
    bool two_tone = false;               // the skin above the belt line is a paint area of its own
    bool open_bed = false;               // pickup: the deck is an open load bed, the tailgate folds down
    double z_bed = 0, z_split = 0;       // front edge of the bed opening; shut line between cab and bed
    double gate_x = 0.90;                // half width of the tailgate as a share of the shoulder
    double bump_f = 0.32, prow_w = 0.84;         // height (share) of the nose's foremost line; how wide the prow is
    double cowl_inset = 0.15, wall_curv = 0.8;   // how far the screen pillars' feet stand in from the shoulder at the bonnet; how much the glass walls curve in
    double deck_inset = 0.12;            // how far the greenhouse stands in from the shoulder at the tail
    bool soft = false;                   // flares blend without a jump in curvature (not in Python)
    double line = 0, swage = 0;          // sharp character line under the shoulder, scallop over the sill (0..1; not in Python)
    double arch_wf = 0.27, arch_wr = 0.33, arch_lip = 0;   // distance over which the flares fade, rolled lip at the wheel opening
    double c_pillar = 0, dlo_lean = 0;   // side window: how far its rear end stays ahead of where the pillar would end it, dz/dy of that edge
    double roof_arc = 0.018, roof_peak = 0, k_rhdr = 0;    // drop of the roof line towards its ends, its highest point ahead of the middle, radius into the rear screen (0 = k_hdr)
    double rail = 0.030;                 // skin between the side windows and the edge of the roof
    double ledge_end = -1e9;             // the step under the side glass has faded out here, behind the last window
    int cabin = 0;                       // P_CABIN
    int engine = 0;                      // P_ENGINE
    double scoop = 0;                    // side intake ahead of the rear wheels (0..1)
    double chin_f = 0.025, chin_r = 0.025;   // how far the ends tuck in below the bumper
    // body forms (vk_form): the lines of the car are drawn, not derived
    bool form = false;
    bool uprightCab() const { return form && (open_bed || style == "offroad" || style == "van"); }
    // The steel post, trim and belt anchor follow the same slope as the glass.
    double postZ(double z, double y) const {
        if (!form || y <= y_belt_f) return z;
        return z - (y - y_belt_f) * (uprightCab() ? 0.055 : 0.135);
    }
    FormCurve f_shoulder, f_valley, f_plan;      // over z: height of the shoulder, how far the middle of bonnet and deck lies below it, half width without flares
    FormCurve f_nose, f_tail;                    // over the height of the end face (0..1): how far it stands back from the foremost point
    double blister = 0;                      // share of the flare that rings the wheel opening; the rest swells the whole fender up to the shoulder
    double ws_bow = 0, bk_bow = 0;           // how far screens bulge out of the straight line between foot and roof
    std::vector<std::string> notes;  // the solver's notes (second value of resolve())
};

// Free adjustments of the solver itself, all [-1, 1], 0 = the style's own value.
struct Tune {
    double roofline = 0;   // -1 upright notchback / square tail .. +1 fastback sweep
    double deck_len = 0;   // boot lid / bed length
    double nose_drop = 0;  // the bonnet stays level longer and dives to a lower nose
    bool exact = false;      // the numbers are a drawn form's: no style windows, no raising of nose and belt
    bool free_nose = false;  // a low nose is kept by bending the bonnet later instead of raising everything
};
Design resolve(const Archetype& cfg, const Tune& tune = Tune());
// Boxy (+1) or round (-1) sections, corners, plan view and roof edges.
void apply_box(Design& d, double box);

struct Ratios {
    double L_D, WB_D, FOH_L, ROH_L, H_D, W_D, belt_H, ws, bl, tumble;
};
Ratios ratios(const Design& d);

// ------------------------------------------------------------------------------------------ helpers
double sstep(double t);
double smin(double a, double b, double k);
double smax(double a, double b, double k);
double eroll(double q);
// np.interp(x, xp, fp): xp ascending (duplicates allowed), clamps to fp[0] / fp[n-1] outside.
double np_interp(double x, const double* xp, const double* fp, std::size_t n);
inline double np_interp(double x, const std::vector<double>& xp, const std::vector<double>& fp) {
    return np_interp(x, xp.data(), fp.data(), xp.size());
}
std::vector<double> np_linspace(double a, double b, std::size_t n);

struct Vec3 {
    double x, y, z;
};

// Monotone cubic (Fritsch-Carlson), body_surface.Pchip.
class Pchip {
public:
    Pchip() = default;
    Pchip(const std::vector<double>& xs, const std::vector<double>& ys);
    double operator()(double t, bool scalar_call = false) const;  // scalar_call: numpy scalar (pow) semantics
    std::vector<double> x, y, m;
};

// Thread-safe memo: int64 key -> shared_ptr<const V>. Sharded to keep lock contention low.
template <class V>
class MemoCache {
public:
    explicit MemoCache(std::size_t max_entries) : cap_(max_entries / kShards + 1) {}
    std::shared_ptr<const V> find(int64_t key) const {
        Shard& s = shard(key);
        std::lock_guard<std::mutex> lk(s.m);
        auto it = s.map.find(key);
        return it == s.map.end() ? nullptr : it->second;
    }
    // Inserts unless another thread was first; returns the entry that is in the cache.
    std::shared_ptr<const V> insert(int64_t key, std::shared_ptr<const V> v) const {
        Shard& s = shard(key);
        std::lock_guard<std::mutex> lk(s.m);
        auto it = s.map.find(key);
        if (it != s.map.end()) return it->second;
        if (s.map.size() > cap_) s.map.clear();
        s.map.emplace(key, v);
        return v;
    }
    void clear() const {
        for (auto& s : shards_) {
            std::lock_guard<std::mutex> lk(s.m);
            s.map.clear();
        }
    }

private:
    static constexpr std::size_t kShards = 64;
    struct Shard {
        std::mutex m;
        std::unordered_map<int64_t, std::shared_ptr<const V>> map;
    };
    Shard& shard(int64_t key) const {
        uint64_t h = static_cast<uint64_t>(key) * 0x9E3779B97F4A7C15ull;
        return shards_[(h >> 58) & (kShards - 1)];
    }
    std::size_t cap_;
    mutable std::array<Shard, kShards> shards_;
};

// ------------------------------------------------------------------------------------------ surface
class Body;

struct SideProfile {  // Body::side_profile: flank section from the lower edge (v = 0) to the shoulder
    std::vector<double> x, y, v;
};

struct Section {  // Body::section: TOP section at z, centre line (u = 0) -> shoulder
    double z = 0;
    std::vector<double> x, y, u;
    double L = 0, uR = 0, uB = 0;
    bool has_gh = false;
    std::vector<double> h, gt, yw;
};

struct TopParts {  // Body::top_y(..., parts=True)
    double y, h, gt, yw, ghw;
};

struct EndProfile {  // EndChart::profile
    std::vector<Vec3> pts;
    std::vector<double> v, tau;
};

// Front (sgn=+1) or rear (sgn=-1) corner + face. phi: 0 at the side chart, 1 at the centre line.
// tau: 0 at the lower edge, 1 at the top edge.
class EndChart {
public:
    EndChart(const Body& body, int sgn);

    // Python _plan() for one tau (the plan depends only on tau).
    struct Plan {
        double Ps[2], ts[2], Pf[2], tf[2], zc, xff;
    };
    Plan plan(double tau) const;

    double y_side(double tau) const;
    double zc(double tau) const;
    Vec3 point_from_plan(double phi, double tau, const Plan& P) const;
    Vec3 points(double phi, double tau) const;
    void points(double phi, const double* tau, std::size_t n, Vec3* out) const;  // batch
    std::vector<Vec3> points(double phi, const std::vector<double>& tau) const;
    std::shared_ptr<const EndProfile> profile(double phi) const;
    Vec3 point(double phi, double v) const;
    double v_of_tau(double phi, double tau) const;
    std::pair<std::vector<double>, std::vector<double>> top_edge_plan() const;  // (z, x)
    std::pair<Vec3, double> eval_xt(double x, double tau) const;                // (point, phi)

    const Body* b;
    int sgn;
    double z_end, z_tip, y_bot_c, r_top, r_bot, rake, bow, face, prow;
    double tau_bump, step, chin, t_step[2], fit = 1.0;
    double pk_d = 0, pk_h = 0.5;                                                // recessed corners: depth, height of the face
    double pocket_x(double tau) const;                                          // their inner edge
    double pocket(double x, double phi, double tau) const;
    double sculpt(double x, double phi, double tau, const Plan& P) const;      // drawn forms: the worked tail (m inwards)
    double yl_end, ye_end, y_top_c, top_slope;
    double phi_c, S_ref;
    bool has_top_phi = false;
    std::vector<double> top_phi_ph, top_phi_y;  // Python top_phi = (ph, yt)

private:
    Plan plan_top_;                      // plan(1.0), shared by every top-edge sample
    std::vector<double> prof_tau_;       // the fixed 150 tau samples of profile()
    std::vector<Plan> prof_plans_;       // plan() at those taus
    MemoCache<EndProfile> cache_{40000};
};

class Body {
public:
    explicit Body(const Design& d);
    Body(const Body&) = delete;
    Body& operator=(const Body&) = delete;

    // ---- side chart
    double y_e(double z) const { return y_e(z, true); }
    double y_e(double z, bool scalar_call) const;
    // sharp lines of the flank: which = 0 under the shoulder, 1 over the sill; height at z and strength there (0..1)
    struct FlankCtx {
        double z = 0;                    // what X needs of z alone
        double yl, ye, h, hb, ht, mq, w_plan, waist, k0, k1, y1, ap[2], R[2], yh[2], wa[2], p; bool nearArch[2]; double hip[2], dzh[2];
    };
    FlankCtx flank(double z) const;
    double X_at(const FlankCtx& c, double y) const;
    double soft_stand(double ra, double sa, double rb, double sb) const;
    double line_y(int which, double z) const;
    double line_k(int which, double z) const;
    // side intake: a ramp behind the door that deepens towards a dark mouth just ahead of the rear arch
    struct Scoop { double z0 = 0, z1 = 0, zv = 0; };      // start of the ramp, back wall, front edge of the dark part
    Scoop scoop;
    void scoop_span(double z, double& lo, double& hi) const;     // lower and upper edge (y) at z
    double scoop_depth(double z, double y) const;
    double hood_k(double z) const;       // the lines on the bonnet: strength and x at z
    double hood_x(double z) const;
    double fender_bump(double z) const;  // height the separate fenders add to the shoulder
    void y_e(const double* z, double* out, std::size_t n) const;
    double arch_y(int axle, double z) const;
    double crown(double z) const;
    double y_low(double z) const { return y_low(z, true); }
    double y_low(double z, bool scalar_call) const;
    void y_low(const double* z, double* out, std::size_t n) const;
    double w_plan(double z) const;
    double arch_dist(int axle, double z, double y, double* R = nullptr) const;
    double X(double z, double y) const;
    void X(const double* z, const double* y, double* out, std::size_t n) const;
    std::shared_ptr<const SideProfile> side_profile(double z) const;
    double side_v_of_y(double z, double y) const;
    Vec3 side_point(double z, double v) const;
    std::pair<double, double> E(double z) const;  // (x, y) of the shoulder point

    // ---- edge loop and TOP
    double x_e(double z) const;
    std::pair<double, double> zone(double z) const;  // (wh, wd)
    double x_sh(double z) const;
    double H(double x, double z) const;
    void H(const double* x, const double* z, double* out, std::size_t n) const;  // batch, z per point
    void H(const double* x, double z, double* out, std::size_t n) const;         // batch, one z
    double gh_taper(double z) const;
    double x_bw(double z) const;
    double W(double x, double z) const;
    double Rf(double x, double z, bool scalar_call = true) const;
    double bk_foot(double x) const;
    double Bk(double x, double z) const;
    double Gt(double x, double z) const;
    double wall(double x, double z) const;
    static double stand(double rise, double s);
    static double soft_foot(double rise, double s);
    double belt(double x, double z, double h, double gt, double yw) const;
    double top_y(double x, double z) const;
    TopParts top_y_parts(double x, double z) const;
    void top_y(const double* x, const double* z, double* out, std::size_t n) const;  // batch, z per point
    void top_y(const double* x, double z, double* out, std::size_t n) const;         // batch, one z
    std::shared_ptr<const Section> section(double z) const;
    double ell(double z) const;
    double z_of_ell(double l) const;
    Vec3 top_point(double z, double u) const;
    double top_x_at_u(double z, double u) const;
    double top_u_at_x(double z, double x) const;

    // ---- tailgate
    struct Gate {
        double x, c, tau, z;
    };
    std::array<double, 2> gate_phis(double gap) const;

    // ---- data (same names as the Python attributes)
    Design d;                            // only the constructor changes it (the drawn forms' wheel track)
    double zF, zR, z_fc, z_rc, k_hdr, k_rail, tanA, sW, sB, ws_crown, bk_crown, x_gh, wall_curv;
    double z_A, z_C;
    struct HoodLine {
        double zA, yA, mA, Lz, yN, p;
    } hl;
    Pchip ye_curve, yl_curve;
    double crease_off, crease_k;
    std::vector<double> sh_z, sh_x;
    std::unique_ptr<EndChart> front, rear;
    std::vector<double> edge_z, edge_x, fe_x, fe_z, re_x, re_z;
    double z_nose_top, z_tail_top;
    std::vector<double> foot_x, foot_z;  // Python _foot
    std::vector<double> cl_z, cl_l;
    std::optional<Gate> gate;

    // Everything top_y needs that depends on z only (exposed for the mesher's own batching).
    struct ZCtx {
        double z, wh, wd, wc, xsh, ye, crown, ledge, dome, qd, xb, Pw, rf_y, valley, hk = 0, hx = 0;
    };
    ZCtx zctx(double z, bool scalar_call = true) const;
    void zctx_h(double z, bool scalar_call, ZCtx& c) const;  // only the fields H needs
    double H_at(const ZCtx& c, double x) const;
    double wall_at(const ZCtx& c, double x) const;
    double Gt_at(const ZCtx& c, double x, double foot) const;
    TopParts top_y_at(const ZCtx& c, const ZCtx& cp, const ZCtx& cm, double x) const;  // cp/cm at z +- 0.0015

private:
    void build_shoulder();
    void build_edge_loop();
    void build_foot();
    void build_centerline();
    void build_gate();
    double foot_inv_ = 0, sh_inv_ = 0, cl_inv_ = 0;  // 1 / spacing of the uniform tables foot_x, sh_z, cl_z
    MemoCache<SideProfile> prof_cache_{60000};
    MemoCache<Section> sec_cache_{30000};
};

}  // namespace vg::gen
