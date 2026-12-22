# tools/blender_gen/surf_ref.py
# Reference dumper for the C++ port of proportions.py / body_surface.py (core/vk_bsurf.*).
# Plain python + numpy (no Blender):   python tools/blender_gen/surf_ref.py <out_dir>
# Writes one text file per archetype, <out_dir>/<slug>.ref, read by tools/surftest.cpp.
#
# Format, one record per line:
#   S <key> <text...>          a string (several lines with the same key keep their order, e.g. notes)
#   V <key> <n> <v1> ... <vn>  doubles in repr form (round-trip exact)
# Inputs of every sampled quantity are written as records too, so the C++ side evaluates exactly the same
# arguments.

import os
import sys
import time

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import archetypes        # noqa: E402
import proportions       # noqa: E402
import body_surface      # noqa: E402


class Out:
    def __init__(self, path):
        self.f = open(path, "w", encoding="utf-8", newline="\n")

    def s(self, key, text):
        self.f.write(f"S {key} {text}\n")

    def v(self, key, vals):
        a = np.asarray(vals, float).ravel()
        self.f.write(f"V {key} {len(a)} " + " ".join(repr(float(x)) for x in a) + "\n")

    def close(self):
        self.f.close()


ARCH_NUM = ["doors", "L", "W", "H", "WB", "FOH", "tyre_r_f", "tyre_r_r", "tyre_w_f", "tyre_w_r", "rim_r_f",
            "rim_r_r", "arch_gap_f", "arch_gap_r", "tuck_f", "tuck_r", "sill_y", "nose_tip_y", "hood_front_y",
            "cowl_y", "belt_f_y", "belt_r_y", "deck_front_y", "deck_tip_y", "tail_bot_y", "dash_to_axle", "ws_len",
            "roof_len", "rw_len", "tumblehome", "roof_crown", "plan_taper_f", "plan_taper_r", "nose_curve",
            "tail_curve", "flare_f", "flare_r", "waist_tuck", "undercut", "catwalk", "arch_trap", "cladding",
            "default_wheel"]
MOD_KEYS = ["headlamp", "grille", "bumper_f", "bumper_r", "taillamp", "hood_mod", "spoiler", "mirror"]


def dump(cfg, out_dir):
    o = Out(os.path.join(out_dir, cfg["slug"] + ".ref"))
    # ---- archetype table
    for k in ("slug", "name", "desc", "body_style"):
        o.s("arch." + k, cfg[k])
    for k in ARCH_NUM:
        o.v("arch." + k, [float(cfg[k])])
    for k in ("paint", "leather", "caliper"):
        o.v("arch." + k, cfg[k])
    o.v("arch.default_mods", [cfg["default_mods"][k] for k in MOD_KEYS])

    # ---- solver
    d, notes = proportions.resolve(cfg)
    for n in notes:
        o.s("note", n)
    o.v("note_count", [len(notes)])
    for k, val in d.items():
        if isinstance(val, str):
            o.s("d." + k, val)
        elif isinstance(val, dict):
            o.v("d." + k, [val[m] for m in MOD_KEYS])
        elif isinstance(val, (tuple, list)):
            o.v("d." + k, val)
        else:
            o.v("d." + k, [float(val)])
    r = proportions.ratios(d)
    for k, val in r.items():
        o.v("r." + k, [val])

    t0 = time.perf_counter()
    b = body_surface.Body(d)
    t_build = time.perf_counter() - t0

    # ---- body scalars
    for k in ("z_A", "z_C", "crease_off", "crease_k", "z_nose_top", "z_tail_top", "tanA", "sW", "sB", "x_gh"):
        o.v("b." + k, [getattr(b, k)])
    o.v("b.hl", b.hl)
    o.v("b.ye_m", b.ye_curve.m)
    o.v("b.yl_m", b.yl_curve.m)
    o.v("b.sh_x", b.sh_x)
    o.v("b.edge_z", b.edge_z)
    o.v("b.edge_x", b.edge_x)
    o.v("b.cl_l", b.cl_l)
    b._bk_foot(0.0)
    o.v("b.foot_z", b._foot[1])

    D = d
    z0, z1 = D["z_tail"] - 0.05, D["z_nose"] + 0.05
    zg = np.linspace(z0, z1, 301)
    o.v("in.z", zg)
    o.v("y_e", b.y_e(zg))
    o.v("y_low", b.y_low(zg))
    o.v("w_plan", b.w_plan(zg))
    o.v("crown", b.crown(zg))
    o.v("x_e", b.x_e(zg))
    o.v("x_sh", b.x_sh(zg))
    o.v("x_bw", b.x_bw(zg))
    o.v("ell", b.ell(zg))
    o.v("E_x", [b.E(z)[0] for z in zg])
    # side profiles: fewer samples (each is 240 X evaluations)
    zp = np.linspace(b.z_rc - 0.02, b.z_fc + 0.02, 61)
    o.v("in.zp", zp)
    o.v("prof_v_end", [b.side_profile(z)[2][-1] for z in zp])
    o.v("prof_x_mid", [b.side_profile(z)[0][120] for z in zp])
    yq = [D["y_sill"] + 0.1, D["y_belt_f"] - 0.1, D["y_sill"] - 0.05]
    o.v("in.yq", yq)
    o.v("side_v_of_y", [b.side_v_of_y(z, y) for z in zp for y in yq])
    vq = [-0.02, 0.1, 0.35]
    o.v("in.vq", vq)
    o.v("side_point", [b.side_point(z, v)[:2] for z in zp for v in vq])

    # X(z, y)
    zx = np.linspace(z0, z1, 61)
    yx = np.linspace(D["y_sill"] - 0.05, D["y_belt_r"] + 0.05, 41)
    Z, Y = np.meshgrid(zx, yx, indexing="ij")
    o.v("in.X.z", Z)
    o.v("in.X.y", Y)
    o.v("X", b.X(Z, Y))

    # TOP functions on an (x, z) grid; top_y is evaluated row by row like section() does
    xg = np.linspace(-0.05, D["w_base"] + 0.05, 41)
    zt = np.linspace(z0, z1, 61)
    o.v("in.tx", xg)
    o.v("in.tz", zt)
    Hs, Gs, Ws, Ts = [], [], [], []
    for z in zt:
        Hs.append(b.H(xg, z))
        Gs.append(b.Gt(xg, z))
        Ws.append(b.wall(xg, z))
        Ts.append(b.top_y(xg, z))
    o.v("H", Hs)
    o.v("Gt", Gs)
    o.v("wall", Ws)
    o.v("top_y", Ts)

    xf = np.linspace(-0.1, 1.3, 300)
    o.v("in.xf", xf)
    o.v("bk_foot", b._bk_foot(xf))

    # sections
    zs = np.linspace(b.z_tail_top + 0.01, b.z_nose_top - 0.01, 40)
    o.v("in.zs", zs)
    fr = np.linspace(0.0, 1.0, 11)
    L, uR, uB, gh, n, px, py, ux = [], [], [], [], [], [], [], []
    for z in zs:
        s = b.section(z)
        L.append(s["L"])
        uR.append(s["uR"])
        uB.append(s["uB"])
        gh.append(1.0 if s["has_gh"] else 0.0)
        n.append(len(s["x"]))
        for f in fr:
            p = b.top_point(z, f * s["L"])
            px.append(p[0])
            py.append(p[1])
        ux.append(b.top_u_at_x(z, 0.5 * s["x"][-1]))
    o.v("sec.L", L)
    o.v("sec.uR", uR)
    o.v("sec.uB", uB)
    o.v("sec.has_gh", gh)
    o.v("sec.n", n)
    o.v("sec.px", px)
    o.v("sec.py", py)
    o.v("sec.u_at_x", ux)

    lg = np.linspace(-0.1, b.cl_l[-1] + 0.1, 200)
    o.v("in.l", lg)
    o.v("z_of_ell", b.z_of_ell(lg))

    # end charts
    phis = np.linspace(0.0, 1.0, 41)
    taus = np.linspace(0.0, 1.0, 21)
    o.v("in.phi", phis)
    o.v("in.tau", taus)
    for nm, ec in (("front", b.front), ("rear", b.rear)):
        o.v(nm + ".scalars", [ec.phi_c, ec.S_ref, ec.r_top, ec.rake, ec.bow, ec.step, ec.yl_end, ec.ye_end,
                              ec.y_top_c, ec.top_slope])
        o.v(nm + ".top_phi_y", ec.top_phi[1])
        o.v(nm + ".points", [ec.points(float(p), taus) for p in phis])
        o.v(nm + ".prof_v_end", [ec.profile(float(p))[1][-1] for p in phis])
        o.v(nm + ".point", [ec.point(float(p), v)[k] for p in phis for v in (-0.03, 0.2) for k in range(3)])
        o.v(nm + ".v_of_tau", [ec.v_of_tau(float(p), 0.6) for p in phis])
        ez, ex = ec.top_edge_plan()
        o.v(nm + ".tep_z", ez)
        o.v(nm + ".tep_x", ex)
        xs = [0.1, 0.3, 0.5]
        ev = []
        for x in xs:
            P, ph = ec.eval_xt(x, 0.5)
            ev += [P[0], P[1], P[2], ph]
        o.v(nm + ".eval_xt", ev)

    if b.gate is not None:
        g = b.gate
        o.v("gate", [g["x"], g["c"], g["tau"], g["z"]])
        o.v("gate_phis", b.gate_phis(0.0045))
    else:
        o.v("gate", [])
    o.v("py_build_s", [t_build])
    o.close()
    return t_build


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)
    for cfg in archetypes.ARCHETYPES:
        t = dump(cfg, out_dir)
        print(f"{cfg['slug']:10s} Body() {t * 1000:.0f} ms", flush=True)


if __name__ == "__main__":
    main()
