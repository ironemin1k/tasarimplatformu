// Original editor randomizer for reproducing old failures only.
struct Swatch { const char* name; float r, g, b; };
static const Swatch kPaints[] = {
    {"Rosso Corsa", 0.62f, 0.03f, 0.03f}, {"Rosso Scuro", 0.32f, 0.02f, 0.03f}, {"Arancio", 0.92f, 0.33f, 0.04f}, {"Giallo", 0.96f, 0.74f, 0.05f},
    {"Verde Toscana", 0.08f, 0.20f, 0.13f}, {"Verde Salvia", 0.55f, 0.62f, 0.50f}, {"Blu Notte", 0.03f, 0.06f, 0.16f}, {"Azzurro", 0.20f, 0.45f, 0.75f},
    {"Bianco Perla", 0.92f, 0.92f, 0.90f}, {"Argento", 0.66f, 0.67f, 0.68f}, {"Grigio Titanio", 0.30f, 0.31f, 0.32f}, {"Nero", 0.02f, 0.02f, 0.025f},
    {"Bronzo", 0.42f, 0.27f, 0.13f}, {"Sabbia", 0.70f, 0.62f, 0.48f}, {"Viola", 0.25f, 0.08f, 0.28f}, {"Menta", 0.45f, 0.75f, 0.68f}};

static Spec legacyRandom(const Kit& kit, unsigned& state) {

    auto rnd = [&]() { state = state * 1664525u + 1013904223u; return (state >> 8) / float(1 << 24); };
    Spec s = factorySpec(kit, int(rnd() * kitBodyCount(kit)) % kitBodyCount(kit));
    if (kitWheelCount(kit) > 0) s.seti(P_WHEEL, int(rnd() * kitWheelCount(kit)) % kitWheelCount(kit));
    for (int slot = 0; slot < MS_COUNT; ++slot) {
        int mc = kitModCount(kit, slot);
        if (mc > 0) s.seti(modSlotParam(slot), int(rnd() * mc) % mc);
    }
    if (rnd() < 0.5f) { LampSpec rl = randomLamp(uint32_t(rnd() * 100000)); s.lamp = saveLamp(rl); s.seti(P_HEADLAMP, kitModCount(kit, MS_HEADLAMP)); }
    for (int p : {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE}) s.setNorm(p, 0.32f + 0.36f * rnd());
    for (int p : {P_DASH_AXLE, P_ROOFLINE, P_RAKE, P_PLAN_TAPER, P_HEAD_SIZE, P_GRILLE_W, P_GRILLE_H}) s.setNorm(p, 0.28f + 0.44f * rnd());
    s.setNorm(P_WHEEL_SIZE, 0.25f + rnd() * 0.55f);
    for (int p : {P_RIM_COLOR, P_CALIPER, P_BRIGHT, P_BODY_TRIM}) s.setNorm(p, rnd());
    const Swatch& sw = kPaints[int(rnd() * 16) % 16];
    s.set(P_PAINT_R, sw.r); s.set(P_PAINT_G, sw.g); s.set(P_PAINT_B, sw.b);
    s.seti(P_FINISH, int(rnd() * finishCount()) % finishCount());
    std::snprintf(s.name, sizeof(s.name), "Valtorre Özel %03d", int(rnd() * 999));
    return s;
}
