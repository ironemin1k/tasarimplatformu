# tools/blender_gen/archetypes.py
# Dimensionless golden automotive proportions derived from the 5 reference .blend analyses
# (executive sedan, generic SUV, sixties fastback, seventies muscle coupe, 4x4 overland SUV - proportions only, no maker's shapes)
# applied to 9 distinct, 100% original, copyright-free vehicle archetypes.
#
# Output engine coordinates (vehgen):
#   +Z forward, +Y up (ground = 0), +X left (right = -X), units = metres.
# Note: kitbuild.cpp reads Blender glTF where Blender +X = car forward (+Z_out),
#       Blender +Z = car up (+Y_out), Blender +Y = car left (+X_out)!
#       Wait: let's verify kitbuild.cpp line 40:
#       glTF export from Blender maps Blender (X_bl, Y_bl, Z_bl) -> glTF (X_bl, Z_bl, -Y_bl),
#       and kitbuild.cpp `toOut(g)` returns `{-g.z, g.y, g.x}` = `{Y_bl, Z_bl, X_bl}`!
#       Therefore, in Blender world coordinates:
#         X_bl = Car Forward (+Z_out)
#         Y_bl = Car Left    (+X_out)
#         Z_bl = Car Up      (+Y_out)
#       Every coordinate in our generator uses (z_fwd, x_left, y_up) and maps to Blender (z_fwd, x_left, y_up)!

ARCHETYPES = [
    # 0: Sferza - Mid-Engine Super GT / Supercar
    # Low, wide, cab-forward teardrop greenhouse, muscular rear haunches, flying buttress engine deck.
    # Ratios: L/DW = 6.61, WB/DW = 3.87, H/DW = 1.69, Belt/H = 0.65, Tumblehome = 0.67
    {
        "slug": "sferza",
        "name": "Sferza",
        "desc": "Orta motorlu süper GT",
        "doors": 2,
        "body_style": "supercar",
        "L": 4.56, "W": 1.95, "H": 1.17,
        "WB": 2.67, "FOH": 0.96,            # zF = +1.385, zR = -1.285
        "tyre_r_f": 0.340, "tyre_r_r": 0.355,
        "tyre_w_f": 0.255, "tyre_w_r": 0.305,
        "rim_r_f": 0.258,  "rim_r_r": 0.270,
        "arch_gap_f": 0.026, "arch_gap_r": 0.028,
        "tuck_f": 0.012, "tuck_r": 0.012,
        "sill_y": 0.115, "nose_tip_y": 0.38, "hood_front_y": 0.56, "cowl_y": 0.75,
        "belt_f_y": 0.74, "belt_r_y": 0.82,
        "deck_front_y": 0.83, "deck_tip_y": 0.78, "tail_bot_y": 0.24,
        "dash_to_axle": 0.24,               # cab-forward!
        "ws_len": 0.86, "roof_len": 0.62, "rw_len": 1.02,
        "tumblehome": 0.67, "roof_crown": 0.042,
        "plan_taper_f": 0.81, "plan_taper_r": 0.85,
        "nose_curve": 0.28, "tail_curve": 0.18,
        "flare_f": 0.036, "flare_r": 0.056, "waist_tuck": 0.034,
        "undercut": 0.072, "catwalk": 0.048,
        "arch_trap": 0.0,                   # 0 = pure circular sport arch
        "cladding": False,
        "paint": (0.04, 0.34, 0.26), "leather": (0.44, 0.23, 0.11), "caliper": (0.94, 0.72, 0.05),
        "default_wheel": 0,
        "default_mods": {"headlamp": 9, "grille": 1, "bumper_f": 1, "bumper_r": 1, "taillamp": 4, "hood_mod": 3, "spoiler": 2, "mirror": 1},
    },

    # 1: Gemma - Compact Athletic 5-Door Hot-Hatch
    # Crisp European hatchback proportions, flush wheels (14mm tuck), taut C-pillar & roof spoiler line.
    # Ratios: L/DW = 6.30, WB/DW = 3.98, H/DW = 2.21, Belt/H = 0.64, Tumblehome = 0.72
    {
        "slug": "gemma",
        "name": "Gemma",
        "desc": "Kompakt spor hatchback",
        "doors": 4,
        "body_style": "hatch",
        "L": 4.12, "W": 1.80, "H": 1.445,
        "WB": 2.60, "FOH": 0.80,
        "tyre_r_f": 0.327, "tyre_r_r": 0.327,
        "tyre_w_f": 0.225, "tyre_w_r": 0.225,
        "rim_r_f": 0.235,  "rim_r_r": 0.235,
        "arch_gap_f": 0.032, "arch_gap_r": 0.032,
        "tuck_f": 0.014, "tuck_r": 0.014,
        "sill_y": 0.155, "nose_tip_y": 0.56, "hood_front_y": 0.75, "cowl_y": 0.91,
        "belt_f_y": 0.90, "belt_r_y": 0.97,
        "deck_front_y": 0.98, "deck_tip_y": 0.95, "tail_bot_y": 0.25,
        "dash_to_axle": 0.30,
        "ws_len": 0.76, "roof_len": 1.38, "rw_len": 0.56,
        "tumblehome": 0.72, "roof_crown": 0.044,
        "plan_taper_f": 0.85, "plan_taper_r": 0.86,
        "nose_curve": 0.22, "tail_curve": 0.16,
        "flare_f": 0.024, "flare_r": 0.028, "waist_tuck": 0.014,
        "undercut": 0.058, "catwalk": 0.034,
        "arch_trap": 0.0,
        "cladding": False,
        "paint": (0.72, 0.10, 0.08), "leather": (0.08, 0.08, 0.09), "caliper": (0.78, 0.06, 0.05),
        "default_wheel": 1,
        "default_mods": {"headlamp": 5, "grille": 1, "bumper_f": 0, "bumper_r": 0, "taillamp": 0, "hood_mod": 0, "spoiler": 4, "mirror": 0},
    },

    # 2: Ondina - Compact Crossover SUV (B/C-SUV)
    # Athletic modern crossover with lower protective trim, sculpted D-pillar, balanced 48mm arch clearance.
    # Ratios: L/DW = 6.22, WB/DW = 3.82, H/DW = 2.26, Belt/H = 0.64, Tumblehome = 0.70
    {
        "slug": "ondina",
        "name": "Ondina",
        "desc": "Kompakt crossover SUV",
        "doors": 4,
        "body_style": "suv",
        "L": 4.33, "W": 1.84, "H": 1.575,
        "WB": 2.66, "FOH": 0.86,
        "tyre_r_f": 0.348, "tyre_r_r": 0.348,
        "tyre_w_f": 0.235, "tyre_w_r": 0.235,
        "rim_r_f": 0.245,  "rim_r_r": 0.245,
        "arch_gap_f": 0.048, "arch_gap_r": 0.048,
        "tuck_f": 0.015, "tuck_r": 0.015,
        "sill_y": 0.195, "nose_tip_y": 0.66, "hood_front_y": 0.88, "cowl_y": 1.02,
        "belt_f_y": 1.00, "belt_r_y": 1.07,
        "deck_front_y": 1.08, "deck_tip_y": 1.05, "tail_bot_y": 0.30,
        "dash_to_axle": 0.34,
        "ws_len": 0.78, "roof_len": 1.46, "rw_len": 0.58,
        "tumblehome": 0.70, "roof_crown": 0.046,
        "plan_taper_f": 0.86, "plan_taper_r": 0.86,
        "nose_curve": 0.22, "tail_curve": 0.16,
        "flare_f": 0.028, "flare_r": 0.032, "waist_tuck": 0.014,
        "undercut": 0.062, "catwalk": 0.036,
        "arch_trap": 0.25,
        "cladding": True,
        "paint": (0.14, 0.34, 0.58), "leather": (0.12, 0.12, 0.14), "caliper": (0.16, 0.17, 0.19),
        "default_wheel": 2,
        "default_mods": {"headlamp": 7, "grille": 0, "bumper_f": 0, "bumper_r": 0, "taillamp": 1, "hood_mod": 0, "spoiler": 4, "mirror": 0},
    },

    # 3: Lucerna - E-Segment Modern Executive Sport Sedan (golden proportions)
    # Ratios: L/DW = 7.09, WB/DW = 4.20, H/DW = 2.06, L/W = 2.60, Belt/H = 0.65, Tumblehome = 0.70, Taper = 0.82
    {
        "slug": "lucerna",
        "name": "Lucerna",
        "desc": "E segment spor iş sedanı",
        "doors": 4,
        "body_style": "sedan",
        "L": 4.92, "W": 1.89, "H": 1.430,
        "WB": 2.92, "FOH": 0.92,
        "tyre_r_f": 0.347, "tyre_r_r": 0.347,
        "tyre_w_f": 0.245, "tyre_w_r": 0.255,
        "rim_r_f": 0.256,  "rim_r_r": 0.256,
        "arch_gap_f": 0.034, "arch_gap_r": 0.034,
        "tuck_f": 0.014, "tuck_r": 0.014,
        "sill_y": 0.150, "nose_tip_y": 0.55, "hood_front_y": 0.74, "cowl_y": 0.92,
        "belt_f_y": 0.91, "belt_r_y": 0.97,
        "deck_front_y": 0.99, "deck_tip_y": 0.95, "tail_bot_y": 0.25,
        "dash_to_axle": 0.42,               # authentic RWD longitudinal-engine sedan ratio!
        "ws_len": 0.84, "roof_len": 1.12, "rw_len": 0.86,
        "tumblehome": 0.70, "roof_crown": 0.048,
        "plan_taper_f": 0.82, "plan_taper_r": 0.83,
        "nose_curve": 0.24, "tail_curve": 0.18,
        "flare_f": 0.030, "flare_r": 0.036, "waist_tuck": 0.018,
        "undercut": 0.065, "catwalk": 0.038,
        "arch_trap": 0.0,
        "cladding": False,
        "paint": (0.18, 0.20, 0.23), "leather": (0.42, 0.22, 0.11), "caliper": (0.14, 0.15, 0.16),
        "default_wheel": 3,
        "default_mods": {"headlamp": 6, "grille": 0, "bumper_f": 2, "bumper_r": 2, "taillamp": 0, "hood_mod": 0, "spoiler": 0, "mirror": 0},
    },

    # 4: Solenne - F-Segment Luxury 4-Door Fastback / Gran Coupe
    # Sweeping coupe-like roofline into an integrated fastback tail, long RWD hood, wide muscular shoulders.
    # Ratios: L/DW = 7.15, WB/DW = 4.25, H/DW = 1.98, Belt/H = 0.65, Tumblehome = 0.69
    {
        "slug": "solenne",
        "name": "Solenne",
        "desc": "F segment lüks fastback GT",
        "doors": 4,
        "body_style": "fastback",
        "L": 5.08, "W": 1.93, "H": 1.405,
        "WB": 3.02, "FOH": 0.94,
        "tyre_r_f": 0.355, "tyre_r_r": 0.355,
        "tyre_w_f": 0.255, "tyre_w_r": 0.275,
        "rim_r_f": 0.266,  "rim_r_r": 0.266,
        "arch_gap_f": 0.030, "arch_gap_r": 0.030,
        "tuck_f": 0.013, "tuck_r": 0.013,
        "sill_y": 0.145, "nose_tip_y": 0.52, "hood_front_y": 0.72, "cowl_y": 0.90,
        "belt_f_y": 0.89, "belt_r_y": 0.96,
        "deck_front_y": 0.98, "deck_tip_y": 0.93, "tail_bot_y": 0.24,
        "dash_to_axle": 0.48,
        "ws_len": 0.86, "roof_len": 0.94, "rw_len": 1.12,
        "tumblehome": 0.69, "roof_crown": 0.046,
        "plan_taper_f": 0.82, "plan_taper_r": 0.84,
        "nose_curve": 0.26, "tail_curve": 0.20,
        "flare_f": 0.034, "flare_r": 0.044, "waist_tuck": 0.024,
        "undercut": 0.068, "catwalk": 0.042,
        "arch_trap": 0.0,
        "cladding": False,
        "paint": (0.06, 0.09, 0.18), "leather": (0.76, 0.70, 0.60), "caliper": (0.55, 0.42, 0.24),
        "default_wheel": 4,
        "default_mods": {"headlamp": 10, "grille": 0, "bumper_f": 2, "bumper_r": 2, "taillamp": 1, "hood_mod": 0, "spoiler": 1, "mirror": 0},
    },

    # 5: Sovrana - G-Segment Flagship Limousine Sedan
    # Formal prestige upright grille prow, long wheelbase, stately C-pillar and horizontal shoulder poise.
    # Ratios: L/DW = 7.26, WB/DW = 4.35, H/DW = 2.04, Belt/H = 0.65, Tumblehome = 0.72
    {
        "slug": "sovrana",
        "name": "Sovrana",
        "desc": "G segment amiral gemisi sedan",
        "doors": 4,
        "body_style": "sedan",
        "L": 5.30, "W": 1.95, "H": 1.490,
        "WB": 3.18, "FOH": 0.96,
        "tyre_r_f": 0.365, "tyre_r_r": 0.365,
        "tyre_w_f": 0.255, "tyre_w_r": 0.265,
        "rim_r_f": 0.270,  "rim_r_r": 0.270,
        "arch_gap_f": 0.036, "arch_gap_r": 0.036,
        "tuck_f": 0.015, "tuck_r": 0.015,
        "sill_y": 0.155, "nose_tip_y": 0.62, "hood_front_y": 0.84, "cowl_y": 0.97,
        "belt_f_y": 0.96, "belt_r_y": 1.00,
        "deck_front_y": 1.02, "deck_tip_y": 0.98, "tail_bot_y": 0.26,
        "dash_to_axle": 0.48,
        "ws_len": 0.82, "roof_len": 1.32, "rw_len": 0.82,
        "tumblehome": 0.72, "roof_crown": 0.046,
        "plan_taper_f": 0.85, "plan_taper_r": 0.86,
        "nose_curve": 0.20, "tail_curve": 0.16,
        "flare_f": 0.026, "flare_r": 0.030, "waist_tuck": 0.012,
        "undercut": 0.064, "catwalk": 0.038,
        "arch_trap": 0.0,
        "cladding": False,
        "paint": (0.04, 0.04, 0.05), "leather": (0.74, 0.68, 0.58), "caliper": (0.18, 0.18, 0.20),
        "default_wheel": 5,
        "default_mods": {"headlamp": 7, "grille": 2, "bumper_f": 2, "bumper_r": 2, "taillamp": 0, "hood_mod": 0, "spoiler": 0, "mirror": 0},
    },

    # 6: Rocca - Midsize Athletic SUV (Generic SUV ZYX0 golden proportions!)
    # Ratios: L/DW = 6.21, WB/DW = 3.75, H/DW = 2.24, Belt/H = 0.63, Tumblehome = 0.69, Taper = 0.86
    {
        "slug": "rocca",
        "name": "Rocca",
        "desc": "Orta boy atletik SUV",
        "doors": 4,
        "body_style": "suv",
        "L": 4.72, "W": 1.92, "H": 1.700,
        "WB": 2.85, "FOH": 0.91,
        "tyre_r_f": 0.380, "tyre_r_r": 0.380,
        "tyre_w_f": 0.255, "tyre_w_r": 0.255,
        "rim_r_f": 0.262,  "rim_r_r": 0.262,
        "arch_gap_f": 0.056, "arch_gap_r": 0.056,
        "tuck_f": 0.016, "tuck_r": 0.016,
        "sill_y": 0.220, "nose_tip_y": 0.74, "hood_front_y": 0.98, "cowl_y": 1.11,
        "belt_f_y": 1.08, "belt_r_y": 1.14,
        "deck_front_y": 1.15, "deck_tip_y": 1.12, "tail_bot_y": 0.34,
        "dash_to_axle": 0.38,
        "ws_len": 0.82, "roof_len": 1.62, "rw_len": 0.56,
        "tumblehome": 0.69, "roof_crown": 0.048,
        "plan_taper_f": 0.86, "plan_taper_r": 0.85,
        "nose_curve": 0.22, "tail_curve": 0.16,
        "flare_f": 0.032, "flare_r": 0.036, "waist_tuck": 0.014,
        "undercut": 0.064, "catwalk": 0.038,
        "arch_trap": 0.35,
        "cladding": True,
        "paint": (0.36, 0.33, 0.27), "leather": (0.10, 0.10, 0.11), "caliper": (0.72, 0.06, 0.04),
        "default_wheel": 6,
        "default_mods": {"headlamp": 8, "grille": 1, "bumper_f": 0, "bumper_r": 0, "taillamp": 0, "hood_mod": 0, "spoiler": 4, "mirror": 3},
    },

    # 7: Corteo - Rugged 4x4 Overland Off-Road SUV (4x4 Overland SUV golden proportions!)
    # Boxy-yet-chamfered off-road icon, upright windshield, trapezoidal fender flares, high clearance.
    # Ratios: L/DW = 5.90, WB/DW = 3.56, H/DW = 2.30, Belt/H = 0.62, Tumblehome = 0.77
    {
        "slug": "corteo",
        "name": "Corteo",
        "desc": "4x4 Overland arazi SUV",
        "doors": 4,
        "body_style": "offroad",
        "L": 4.78, "W": 1.94, "H": 1.865,
        "WB": 2.88, "FOH": 0.86,
        "tyre_r_f": 0.405, "tyre_r_r": 0.405,
        "tyre_w_f": 0.275, "tyre_w_r": 0.275,
        "rim_r_f": 0.242,  "rim_r_r": 0.242,   # meaty off-road tire sidewalls!
        "arch_gap_f": 0.082, "arch_gap_r": 0.082,
        "tuck_f": 0.014, "tuck_r": 0.014,
        "sill_y": 0.285, "nose_tip_y": 0.86, "hood_front_y": 1.10, "cowl_y": 1.18,
        "belt_f_y": 1.16, "belt_r_y": 1.18,
        "deck_front_y": 1.19, "deck_tip_y": 1.18, "tail_bot_y": 0.42,
        "dash_to_axle": 0.36,
        "ws_len": 0.52, "roof_len": 2.16, "rw_len": 0.26,   # upright rugged greenhouse!
        "tumblehome": 0.77, "roof_crown": 0.032,
        "plan_taper_f": 0.91, "plan_taper_r": 0.92,
        "nose_curve": 0.12, "tail_curve": 0.10,
        "flare_f": 0.046, "flare_r": 0.046, "waist_tuck": 0.006,
        "undercut": 0.052, "catwalk": 0.036,
        "arch_trap": 0.55,
        "cladding": True,
        "paint": (0.28, 0.32, 0.25), "leather": (0.34, 0.20, 0.11), "caliper": (0.14, 0.15, 0.16),
        "default_wheel": 7,
        "default_mods": {"headlamp": 0, "grille": 5, "bumper_f": 4, "bumper_r": 4, "taillamp": 5, "hood_mod": 4, "spoiler": 0, "mirror": 3},
    },

    # 8: Ruvera - Front-Engine Fastback / Muscle GT Coupe (sixties fastback golden proportions)
    # Long muscular hood (0.54m dash-to-axle), sweeping fastback glasshouse, powerful Coke-bottle rear haunches!
    # Ratios: L/DW = 6.90, WB/DW = 4.09, H/DW = 1.98, L/W = 2.48, Belt/H = 0.66, Tumblehome = 0.73
    {
        "slug": "strale",
        "name": "Ruvera",
        "desc": "Önden motorlu Fastback / Muscle GT",
        "doors": 2,
        "body_style": "fastback_gt",
        "L": 4.76, "W": 1.92, "H": 1.368,
        "WB": 2.82, "FOH": 0.94,
        "tyre_r_f": 0.345, "tyre_r_r": 0.350,
        "tyre_w_f": 0.255, "tyre_w_r": 0.285,
        "rim_r_f": 0.250,  "rim_r_r": 0.254,
        "arch_gap_f": 0.030, "arch_gap_r": 0.032,
        "tuck_f": 0.013, "tuck_r": 0.013,
        "sill_y": 0.140, "nose_tip_y": 0.54, "hood_front_y": 0.76, "cowl_y": 0.89,
        "belt_f_y": 0.88, "belt_r_y": 0.95,
        "deck_front_y": 0.97, "deck_tip_y": 0.93, "tail_bot_y": 0.25,
        "dash_to_axle": 0.54,               # iconic long-hood RWD Muscle / GT stance!
        "ws_len": 0.78, "roof_len": 0.74, "rw_len": 1.12,
        "tumblehome": 0.73, "roof_crown": 0.044,
        "plan_taper_f": 0.89, "plan_taper_r": 0.88,
        "nose_curve": 0.18, "tail_curve": 0.14,
        "flare_f": 0.036, "flare_r": 0.052, "waist_tuck": 0.028,
        "undercut": 0.066, "catwalk": 0.042,
        "arch_trap": 0.0,
        "cladding": False,
        "paint": (0.58, 0.04, 0.04), "leather": (0.07, 0.07, 0.08), "caliper": (0.76, 0.05, 0.04),
        "default_wheel": 8,
        "default_mods": {"headlamp": 1, "grille": 3, "bumper_f": 3, "bumper_r": 1, "taillamp": 2, "hood_mod": 2, "spoiler": 1, "mirror": 2},
    },
]
