# tools/blender_gen/proportions.py
# Proportion limits measured on the reference cars in "örnek arabalar/" and a self-correcting solver.
#
# The reference models are only *measured* (tools: scratch analyze script, see docs/oranlar.md). No geometry
# from them is used. Every ratio below is normalised by the tyre diameter D (the one dimension every car
# shares with the road) or by the overall length / height, so the limits are scale free.
#
# Measured (tyre diameter D = 1.0):
#             L/D   WB/D  FOH/L ROH/L  H/D   belt/H  hood@axle/D  deck@axle/D  roofrail/belt
#   sedan     7.86  4.43  0.207 0.229  2.21  0.687   1.47         1.99         0.74
#   coupe A   7.38  4.36  0.197 0.213  1.98  0.676   1.36         1.59         0.76
#   coupe B   7.18  4.19  0.198 0.219  1.91  0.715   1.35         1.74         0.87
#   suv       6.24  3.48  0.214 0.229  2.44  0.632   2.27         1.53         0.72
#   offroad   5.71  3.50  0.173 0.213  2.27  0.755   1.53         1.14         0.78
#
# The solver never rejects a design: it clamps every free value into its style's window, then re-derives
# the dependent values (greenhouse stations from rake angles, fender height from the arch, corner sizes
# from the overhangs) so that the geometry builder always receives a consistent, buildable car.

import math

# Per-style windows. Values are (lo, hi). Angles are degrees from vertical.
STYLE = {
    "sedan":       dict(WB_D=(3.95, 4.60), L_D=(6.6, 8.1), FOH_L=(0.170, 0.215), ROH_L=(0.200, 0.250), H_D=(1.95, 2.30),
                        W_D=(2.55, 2.90), belt_H=(0.60, 0.70), ws=(56, 64), bl=(58, 70), tumble=(20, 27), roof_L=(0.20, 0.30)),
    "fastback":    dict(WB_D=(4.00, 4.60), L_D=(6.8, 8.1), FOH_L=(0.170, 0.210), ROH_L=(0.195, 0.240), H_D=(1.90, 2.15),
                        W_D=(2.60, 2.95), belt_H=(0.60, 0.70), ws=(58, 66), bl=(66, 76), tumble=(22, 30), roof_L=(0.16, 0.24)),
    "fastback_gt": dict(WB_D=(3.95, 4.40), L_D=(6.6, 7.6), FOH_L=(0.180, 0.215), ROH_L=(0.190, 0.235), H_D=(1.85, 2.10),
                        W_D=(2.65, 2.95), belt_H=(0.62, 0.72), ws=(58, 66), bl=(66, 76), tumble=(22, 30), roof_L=(0.13, 0.20)),
    "supercar":    dict(WB_D=(3.70, 4.10), L_D=(6.2, 7.0), FOH_L=(0.190, 0.230), ROH_L=(0.200, 0.250), H_D=(1.60, 1.85),
                        W_D=(2.75, 3.05), belt_H=(0.62, 0.72), ws=(64, 72), bl=(68, 80), tumble=(28, 36), roof_L=(0.11, 0.17)),
    "hatch":       dict(WB_D=(3.80, 4.20), L_D=(5.8, 6.7), FOH_L=(0.175, 0.215), ROH_L=(0.150, 0.200), H_D=(2.05, 2.35),
                        W_D=(2.60, 2.85), belt_H=(0.60, 0.68), ws=(55, 62), bl=(30, 52), tumble=(18, 25), roof_L=(0.30, 0.40)),
    "suv":         dict(WB_D=(3.45, 4.00), L_D=(5.9, 7.0), FOH_L=(0.180, 0.220), ROH_L=(0.190, 0.240), H_D=(2.20, 2.55),
                        W_D=(2.45, 2.80), belt_H=(0.60, 0.68), ws=(52, 60), bl=(28, 48), tumble=(16, 23), roof_L=(0.32, 0.42)),
    "offroad":     dict(WB_D=(3.30, 3.70), L_D=(5.5, 6.2), FOH_L=(0.160, 0.200), ROH_L=(0.180, 0.230), H_D=(2.20, 2.50),
                        W_D=(2.30, 2.60), belt_H=(0.60, 0.68), ws=(30, 48), bl=(6, 22), tumble=(8, 16), roof_L=(0.38, 0.48)),
}


def clamp(v, a, b):
    return a if v < a else (b if v > b else v)


def resolve(cfg):
    """cfg: one archetype dict (archetypes.py). Returns (design, notes). design holds every value the
    surface builder reads, all in metres / degrees, engine coordinates (+Z forward, +Y up, +X left)."""
    notes = []
    st = cfg["body_style"]
    S = STYLE[st]

    def fit(name, v, lo, hi):
        w = clamp(v, lo, hi)
        if abs(w - v) > 1e-6:
            notes.append(f"{name}: {v:.3f} -> {w:.3f}")
        return w

    rf, rr = cfg["tyre_r_f"], cfg["tyre_r_r"]
    D = 2.0 * max(rf, rr)
    d = dict(slug=cfg["slug"], name=cfg["name"], style=st, doors=cfg["doors"], D=D)
    d["rf"], d["rr"] = rf, rr
    d["twf"], d["twr"] = cfg["tyre_w_f"], cfg["tyre_w_r"]
    d["rimf"], d["rimr"] = cfg["rim_r_f"], cfg["rim_r_r"]
    d["cladding"] = cfg["cladding"]
    d["arch_trap"] = cfg["arch_trap"]

    # ---- 1. footprint
    WB = fit("WB", cfg["WB"], S["WB_D"][0] * D, S["WB_D"][1] * D)
    L = fit("L", cfg["L"], S["L_D"][0] * D, S["L_D"][1] * D)
    FOH = fit("FOH", cfg["FOH"], S["FOH_L"][0] * L, S["FOH_L"][1] * L)
    ROH = fit("ROH", L - WB - FOH, S["ROH_L"][0] * L, S["ROH_L"][1] * L)
    # gaps must leave room for the wheel arch plus a corner: FOH >= arch radius + flare margin + 0.14 corner
    gap_f = clamp(cfg["arch_gap_f"], 0.022 * D / 0.7, 0.13 * D / 0.7 if st == "offroad" else 0.075 * D / 0.7)
    gap_r = clamp(cfg["arch_gap_r"], 0.022 * D / 0.7, 0.13 * D / 0.7 if st == "offroad" else 0.075 * D / 0.7)
    Raf, Rar = rf + gap_f, rr + gap_r
    FOH = max(FOH, Raf + 0.08 + 0.16)
    ROH = max(ROH, Rar + 0.08 + 0.16)
    L = WB + FOH + ROH
    d.update(L=L, WB=WB, FOH=FOH, ROH=ROH, Raf=Raf, Rar=Rar)
    d["zF"], d["zR"] = 0.5 * WB, -0.5 * WB
    d["z_nose"], d["z_tail"] = d["zF"] + FOH, d["zR"] - ROH

    H = fit("H", cfg["H"], S["H_D"][0] * D, S["H_D"][1] * D)
    W = fit("W", cfg["W"], S["W_D"][0] * D, S["W_D"][1] * D)
    d["H"], d["W"] = H, W

    # ---- 2. lower body: ride height, rocker, flares
    d["y_sill"] = clamp(cfg["sill_y"], 0.18 * D, 0.45 * D)
    d["flare_f"] = clamp(cfg["flare_f"], 0.0, 0.06)
    d["flare_r"] = clamp(cfg["flare_r"], 0.0, 0.07)
    d["w_base"] = 0.5 * W - max(d["flare_f"], d["flare_r"])
    d["waist"] = clamp(cfg["waist_tuck"], 0.0, 0.035)
    d["undercut"] = clamp(cfg["undercut"], 0.035, 0.075)
    d["r_top"] = clamp(cfg["catwalk"], 0.028, 0.050)          # shoulder roll inset
    d["y_chin"] = d["y_sill"] + (0.07 if st in ("suv", "offroad") else 0.03)
    d["y_tail_bot"] = clamp(cfg["tail_bot_y"], d["y_sill"] + 0.04, 0.45 * H)

    # ---- 3. belt / shoulder / hood heights
    belt_lo, belt_hi = S["belt_H"][0] * H, S["belt_H"][1] * H
    d["y_belt_f"] = fit("belt_f", cfg["belt_f_y"], belt_lo, belt_hi)
    d["y_belt_r"] = fit("belt_r", cfg["belt_r_y"], d["y_belt_f"], min(belt_hi + 0.04 * H, d["y_belt_f"] + 0.09))
    d["d_ledge"] = 0.014 if st not in ("offroad",) else 0.010
    arch_top_f = rf + Raf
    arch_top_r = rr + Rar
    # front top edge (hood leading edge): at least 0.06 above the bumper beam zone, below the cowl
    d["y_hf"] = clamp(cfg["hood_front_y"], d["y_chin"] + 0.30, d["y_belt_f"] - 0.05)
    # fender above the arch: the shoulder must clear the arch opening by >= 7 cm of metal
    d["y_fender_f"] = max(arch_top_f + (0.062 if st == "supercar" else 0.075), min(d["y_belt_f"] - 0.02, d["y_hf"] + 0.06))
    d["y_fender_r"] = max(arch_top_r + 0.075, d["y_belt_r"] - 0.03)
    if d["y_fender_f"] > d["y_belt_f"] - d["d_ledge"]:
        notes.append("belt_f raised to clear front arch")
        d["y_belt_f"] = d["y_fender_f"] + d["d_ledge"] + 0.01
        d["y_belt_r"] = max(d["y_belt_r"], d["y_belt_f"])
    d["y_tt"] = clamp(cfg["deck_tip_y"], d["y_tail_bot"] + 0.30, d["y_belt_r"] + 0.02)
    d["hood_crown"] = clamp(cfg.get("roof_crown", 0.04) * 0.95, 0.030, 0.048)
    d["deck_crown"] = 0.026 if st not in ("offroad",) else 0.018
    d["hood_pow"] = {"supercar": 1.55, "offroad": 2.4, "suv": 1.9}.get(st, 1.75)
    d["hood_dome"] = {"supercar": 0.008, "fastback_gt": 0.012, "fastback": 0.009, "offroad": 0.010}.get(st, 0.007)
    d["crease"] = {"offroad": 0.10, "suv": 0.20, "supercar": 0.22}.get(st, 0.24)
    d["bumper_step"] = {"offroad": 0.030, "suv": 0.022, "supercar": 0.012}.get(st, 0.016)

    # ---- 4. greenhouse (all stations derived from angles, so the glass always reads as a car)
    d["is_hatch"] = st in ("hatch", "suv", "offroad", "fastback", "fastback_gt")
    d["gate_rear"] = st in ("hatch", "suv", "offroad")         # tailgate reaches down the rear face
    d["H_roof"] = H
    dash = clamp(cfg["dash_to_axle"], 0.18 if st == "supercar" else 0.26, 0.60)
    d["z_cowl"] = d["zF"] - dash
    d["y_cowl"] = d["y_belt_f"] - (0.015 if st != "offroad" else 0.0)
    # the hood line (see Body.y_e) must leave at least 6-7 cm of metal over the whole front arch: raise the nose
    # first, then the belt, until it does
    p = 2.0 + 1.4 * d["arch_trap"]
    raised = False
    for _ in range(80):
        zA, yA, Lz = d["z_cowl"], d["y_belt_f"] - d["d_ledge"], d["z_nose"] - d["z_cowl"]
        worst, at = 9.0, 0.0
        for k in range(-20, 21):
            f = k / 20.0
            za = d["zF"] + f * Raf
            ya = rf + Raf * max(0.0, 1.0 - abs(f) ** p) ** (1.0 / p)
            yh = yA - (yA - d["y_hf"]) * (max(0.0, za - zA) / Lz) ** d["hood_pow"]
            if yh - ya < worst:
                worst, at = yh - ya, f
        if worst >= (0.058 if st == "supercar" else 0.070):
            break
        raised = True
        if at > 0.0 and d["y_hf"] < d["y_belt_f"] - 0.10:
            d["y_hf"] += 0.01
        else:
            d["y_belt_f"] += 0.01
            d["y_belt_r"] = max(d["y_belt_r"], d["y_belt_f"])
    if raised:
        notes.append(f"nose/belt raised over the front arch: y_hf {d['y_hf']:.2f}, belt {d['y_belt_f']:.2f}")
        d["y_cowl"] = d["y_belt_f"] - (0.015 if st != "offroad" else 0.0)
    ws = fit("ws_rake", math.degrees(math.atan2(cfg["ws_len"], max(0.2, H - d["y_cowl"]))), S["ws"][0], S["ws"][1])
    d["ws_rake"] = ws
    d["z_hdr"] = d["z_cowl"] - (H - d["y_cowl"]) * math.tan(math.radians(ws))
    # The greenhouse is solved from the tail forwards: the deck length (backlight base -> tail) is a style
    # constant, then backlight rake and roof length trade against each other inside their windows.
    roof_lo, roof_hi = S["roof_L"][0] * L, S["roof_L"][1] * L
    bl = fit("bl_rake", math.degrees(math.atan2(cfg["rw_len"], max(0.2, H - cfg["deck_front_y"]))), S["bl"][0], S["bl"][1])
    deck = {"sedan": 0.185, "fastback": 0.085, "fastback_gt": 0.090, "supercar": 0.17,
            "hatch": 0.021, "suv": 0.020, "offroad": 0.017}[st] * L
    if d["is_hatch"] and st not in ("fastback", "fastback_gt"):
        y_blb = d["y_tt"] + 0.02
    elif st in ("fastback", "fastback_gt"):
        y_blb = d["y_tt"] + 0.03
    else:
        y_blb = clamp(cfg["deck_front_y"], d["y_belt_r"] + 0.0, d["y_belt_r"] + 0.06)
    hb = max(0.2, H - y_blb)
    z_blb = d["z_tail"] + deck
    roof_len = d["z_hdr"] - z_blb - hb * math.tan(math.radians(bl))
    if roof_len < roof_lo or roof_len > roof_hi:
        target = clamp(roof_len, roof_lo, roof_hi)
        bl_new = clamp(math.degrees(math.atan2(max(0.0, d["z_hdr"] - target - z_blb), hb)), S["bl"][0], S["bl"][1])
        notes.append(f"bl_rake: {bl:.1f} -> {bl_new:.1f} (roof {roof_len:.2f} -> window)")
        bl = bl_new
        roof_len = d["z_hdr"] - z_blb - hb * math.tan(math.radians(bl))
    if roof_len < roof_lo:
        # still too short: shorten the deck (move the backlight base back), never past the tail
        z_blb = max(d["z_tail"] + 0.04, d["z_hdr"] - roof_lo - hb * math.tan(math.radians(bl)))
        roof_len = d["z_hdr"] - z_blb - hb * math.tan(math.radians(bl))
        notes.append("deck shortened for roof length")
    z_rhdr = d["z_hdr"] - roof_len
    d.update(roof_len=roof_len, bl_rake=bl, z_rhdr=z_rhdr, z_blb=z_blb, y_blb=y_blb)
    d["tumble"] = fit("tumble", math.degrees(math.atan(max(0.05, 1.0 - cfg["tumblehome"]) * 1.25)), S["tumble"][0], S["tumble"][1])
    d["roof_crown"] = clamp(cfg["roof_crown"], 0.025, 0.055)
    d["ws_wrap"] = 0.10 if st not in ("offroad",) else 0.03
    d["bk_wrap"] = 0.08 if st not in ("offroad",) else 0.045
    d["gh_taper_f"] = 0.06 if st in ("supercar", "fastback", "fastback_gt") else 0.035
    d["gh_taper_r"] = 0.09 if st in ("supercar", "fastback_gt") else 0.04

    # ---- 5. plan view and ends
    d["z_fc"] = d["zF"] + Raf + 0.05
    d["z_rc"] = d["zR"] - Rar - 0.08
    soft = {"supercar": 0.55, "fastback": 0.50, "fastback_gt": 0.42, "sedan": 0.45, "hatch": 0.45, "suv": 0.40, "offroad": 0.22}[st]
    d["front_face"] = 1.0 - soft * 0.88        # fraction of half width that is front face (rest is corner)
    d["prow"] = {"supercar": 0.010, "fastback_gt": 0.022, "suv": 0.018, "offroad": 0.020}.get(st, 0.016)
    d["rear_face"] = 1.0 - soft * 0.65
    d["bow_f"] = clamp(cfg["nose_curve"] * 0.55, 0.04, 0.17)
    d["bow_r"] = clamp(cfg["tail_curve"] * 0.40, 0.02, 0.05 if d["gate_rear"] else 0.10)
    d["taper_f"] = clamp((1.0 - cfg["plan_taper_f"]) * d["w_base"] * 0.62, 0.01, 0.10)
    d["taper_r"] = clamp((1.0 - cfg["plan_taper_r"]) * d["w_base"] * 0.55, 0.01, 0.09)
    d["r_top_f"] = {"supercar": 0.12, "fastback": 0.08, "fastback_gt": 0.07, "sedan": 0.065, "hatch": 0.065, "suv": 0.055, "offroad": 0.03}[st]
    d["r_top_r"] = {"supercar": 0.10, "fastback": 0.08, "fastback_gt": 0.07, "sedan": 0.07, "hatch": 0.032, "suv": 0.032, "offroad": 0.025}[st]
    d["r_chin"] = 0.07 if st not in ("offroad",) else 0.04
    d["r_val"] = 0.08 if st not in ("offroad",) else 0.04
    d["front_rake"] = {"supercar": 0.16, "fastback": 0.12, "fastback_gt": 0.08, "sedan": 0.10, "hatch": 0.10, "suv": 0.08, "offroad": 0.02}[st]
    d["rear_rake"] = {"supercar": 0.05, "fastback": 0.05, "fastback_gt": 0.03, "sedan": 0.05, "hatch": 0.018, "suv": 0.018, "offroad": 0.01}[st]

    d["side_bulge"] = {"supercar": 0.030, "fastback": 0.028, "fastback_gt": 0.028, "sedan": 0.024, "hatch": 0.024, "suv": 0.022, "offroad": 0.010}[st]

    # ---- 6. paint / trim
    d["paint"], d["leather"], d["caliper"] = cfg["paint"], cfg["leather"], cfg["caliper"]
    d["default_wheel"], d["default_mods"] = cfg["default_wheel"], cfg["default_mods"]
    d["desc"] = cfg["desc"]
    d["tuck_f"], d["tuck_r"] = cfg["tuck_f"], cfg["tuck_r"]
    return d, notes


def ratios(d):
    """Normalised ratios of a resolved design, for the report and for tests."""
    D = d["D"]
    return dict(L_D=d["L"] / D, WB_D=d["WB"] / D, FOH_L=d["FOH"] / d["L"], ROH_L=d["ROH"] / d["L"], H_D=d["H"] / D,
                W_D=d["W"] / D, belt_H=d["y_belt_f"] / d["H"], ws=d["ws_rake"], bl=d["bl_rake"], tumble=d["tumble"])
