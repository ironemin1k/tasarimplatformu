// vk_form.cpp - drawn body forms, see vk_form.h.
// Lengthwise measures `s` run from the front axle to the rear in metres (the nose is negative), heights from the ground.
#include "vk_form.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace vg {
namespace {
using gen::Archetype; using gen::BodyStyle; using gen::Design;
using P = std::vector<std::array<double, 2>>;
constexpr double kPi = 3.14159265358979323846;

struct Form {
    const char* name; BodyStyle style;
    double L, W, H, WB, FOH;
    double rf, rr, wf, wr, rimf = 0.70, rimr = 0.70;      // tyre radii and widths, rim radius as a share of the tyre's
    double gap = 0.030, sill = 0.14, chin = 0.17, tailBot = 0.26;
    P shoulder;                                           // height of the shoulder line
    P valley = {{-3, 0}, {1, 0}, {6, 0}};                         // the middle of bonnet and deck lies this much below it
    P plan;                                               // half width without flares, relative to the widest
    double cowl, hdr, rhdr, blb;                          // foot and head of windscreen and rear screen
    double wsBow = 0.012, bkBow = 0.010, roofArc = 0.030, peak = 0.10, kHdr = 0.11, kRhdr = 0.20, kRail = 0.060, rail = 0.030;
    double tumble = 24, roofCrown = 0.040, wallCurv = 0.7, cowlInset = 0.12, deckInset = 0.10, taperF = 0.05, taperR = 0.05, wsWrap = 0.10, bkWrap = 0.07;
    P nose = {{0, 0.06}, {0.3, 0}, {1, 0.12}};            // stand-back of the front face over its height
    double noseTop = 0.05, noseChin = 0.05, noseFace = 0.60, noseBow = 0.10, prow = 0.0, prowW = 0.8, noseEdge = 0.85;
    P tail = {{0, 0.05}, {0.4, 0}, {1, 0.05}};
    double tailTop = 0.05, tailChin = 0.05, tailFace = 0.74, tailBow = 0.07;
    double hoodCrown = 0.035, deckCrown = 0.024, bulge = 0.022, undercut = 0.055, shoulderR = 0.040, waist = 0.012;
    double flareF = 0.025, flareR = 0.035, archWf = 0.20, archWr = 0.24, trap = 0, lip = 0.004, blister = 0.18;
    double line = 0.4, swage = 0.3, crease = 0.15, cPillar = 0.16, dloLean = 0.3, ledge = 0.014;
    double trackF = -1, trackR = -1;                      // published track of the real cars the form is drawn after (m); -1: the style's tuck
    double tailShelf = -1, tailCove = -1;                 // the tail's lamp band set in under the deck's lip, its middle deeper still (m); -1: as the style has it
    bool cladding = false;
};

std::vector<Form> makeForms() {
    std::vector<Form> F(FORM_COUNT);
    F[0].name = "Yok (stile göre)";
    auto def = [&](int i, const char* n, BodyStyle st, const std::function<void(Form&)>& fn) { F[size_t(i)].name = n; F[size_t(i)].style = st; fn(F[size_t(i)]); };

    def(1, "Kama süper spor", BodyStyle::supercar, [](Form& f) {
        f.trackF = 1.668; f.trackR = 1.620;      // published
        f.L = 4.459; f.W = 1.8477; f.H = 1.2043; f.WB = 2.620; f.FOH = 1.000;
        f.rf = 0.336; f.rr = 0.350; f.wf = 0.245; f.wr = 0.305; f.rimf = 0.76; f.rimr = 0.75; f.gap = 0.026; f.sill = 0.115; f.chin = 0.13; f.tailBot = 0.30;
        f.shoulder = {{-1.00, 0.500}, {-0.72, 0.640}, {-0.40, 0.752}, {-0.05, 0.812}, {0.35, 0.818}, {0.95, 0.815}, {1.65, 0.850}, {2.25, 0.915}, {2.70, 0.935}, {3.10, 0.925}, {3.46, 0.905}};
        f.valley = {{-1.0, 0.006}, {-0.5, 0.040}, {0.0, 0.048}, {0.5, 0.020}, {1.6, 0.0}, {2.6, 0.030}, {3.46, 0.020}};
        f.plan = {{-0.60, 0.075}, {0.0, 0.030}, {0.55, 0.035}, {1.20, 0.040}, {1.80, 0.015}, {2.62, 0.0}, {3.2, 0.030}};
        f.cowl = 0.16; f.hdr = 1.18; f.rhdr = 1.62; f.blb = 2.98; f.wsBow = 0.022; f.bkBow = 0.020; f.roofArc = 0.040; f.peak = 0.05; f.kRhdr = 0.24; f.kHdr = 0.13;
        f.tumble = 31; f.taperF = 0.10; f.taperR = 0.13; f.cowlInset = 0.13; f.deckInset = 0.16; f.kRail = 0.05;
        f.nose = {{0, 0.075}, {0.16, 0.012}, {0.30, 0.0}, {0.45, 0.022}, {0.70, 0.120}, {1, 0.300}};
        f.noseTop = 0.020; f.noseChin = 0.030; f.noseFace = 0.64; f.noseBow = 0.150; f.prow = 0.0; f.noseEdge = 0.9;
        f.tail = {{0, 0.120}, {0.35, 0.045}, {0.62, 0.012}, {0.86, 0.0}, {1, 0.004}}; f.tailTop = 0.016; f.tailFace = 0.86; f.tailBow = 0.060; f.tailChin = 0.03;
        f.hoodCrown = 0.022; f.deckCrown = 0.018; f.bulge = 0.020; f.undercut = 0.060; f.shoulderR = 0.030; f.flareF = 0.032; f.flareR = 0.050; f.archWf = 0.16; f.archWr = 0.22;
        f.line = 0.9; f.swage = 0.7; f.crease = 0.22; f.cPillar = 0.34; f.dloLean = -0.5;
    });
    def(2, "Büyük GT", BodyStyle::fastback_gt, [](Form& f) {
        f.L = 4.739; f.W = 1.8643; f.H = 1.3050; f.WB = 2.805; f.FOH = 0.870;
        f.rf = 0.354; f.rr = 0.357; f.wf = 0.255; f.wr = 0.295; f.rimf = 0.735; f.rimr = 0.735; f.gap = 0.028; f.sill = 0.13; f.chin = 0.14; f.tailBot = 0.27;
        f.shoulder = {{-0.87, 0.640}, {-0.55, 0.780}, {-0.20, 0.872}, {0.15, 0.905}, {0.70, 0.905}, {1.35, 0.898}, {2.05, 0.930}, {2.70, 0.985}, {3.10, 0.975}, {3.50, 0.940}, {3.87, 0.905}};
        f.valley = {{-0.87, 0.0}, {-0.35, 0.022}, {0.1, 0.030}, {0.8, 0.010}, {1.6, 0.0}, {2.7, 0.040}, {3.4, 0.025}, {3.87, 0.010}};
        f.plan = {{-0.50, 0.070}, {0.0, 0.028}, {0.55, 0.030}, {1.30, 0.042}, {2.0, 0.022}, {2.75, 0.0}, {3.25, 0.040}};
        f.cowl = 0.680; f.hdr = 1.440; f.rhdr = 2.230; f.blb = 3.400; f.wsBow = 0.022; f.bkBow = 0.027; f.roofArc = 0.049; f.peak = 0.090; f.kRhdr = 0.310; f.kHdr = 0.155;
        f.tumble = 28; f.taperF = 0.06; f.taperR = 0.13; f.deckInset = 0.13; f.kRail = 0.065;
        f.nose = {{0, 0.085}, {0.18, 0.020}, {0.36, 0.0}, {0.60, 0.030}, {0.82, 0.095}, {1, 0.180}};
        f.noseTop = 0.045; f.noseFace = 0.58; f.noseBow = 0.120; f.noseEdge = 0.80;
        f.tail = {{0, 0.080}, {0.30, 0.020}, {0.55, 0.030}, {0.80, 0.015}, {1, 0.0}}; f.tailTop = 0.022; f.tailFace = 0.72; f.tailBow = 0.095;
        f.hoodCrown = 0.036; f.bulge = 0.026; f.undercut = 0.066; f.shoulderR = 0.044; f.flareF = 0.030; f.flareR = 0.052; f.archWf = 0.22; f.archWr = 0.34;
        f.line = 0.35; f.swage = 0.55; f.crease = 0.12; f.cPillar = 0.26; f.dloLean = 0.55;
    });
    def(3, "Spor sedan", BodyStyle::sedan, [](Form& f) {
        f.trackF = 1.550; f.trackR = 1.589;      // published
        f.L = 4.643; f.W = 1.8122; f.H = 1.4186; f.WB = 2.820; f.FOH = 0.825;
        f.rf = 0.334; f.rr = 0.334; f.wf = 0.225; f.wr = 0.255; f.rimf = 0.725; f.rimr = 0.725; f.gap = 0.030; f.sill = 0.155; f.chin = 0.17; f.tailBot = 0.30;
        f.shoulder = {{-0.825, 0.690}, {-0.52, 0.808}, {-0.18, 0.892}, {0.20, 0.930}, {0.80, 0.940}, {1.50, 0.948}, {2.20, 0.978}, {2.80, 1.015}, {3.25, 1.022}, {3.60, 1.012}, {3.82, 1.000}};
        f.valley = {{-0.8, 0.0}, {-0.3, 0.012}, {0.3, 0.010}, {0.9, 0.0}, {2.6, 0.0}, {3.2, 0.006}, {3.82, 0.0}};
        f.plan = {{-0.45, 0.062}, {0.0, 0.022}, {0.55, 0.022}, {1.40, 0.018}, {2.2, 0.008}, {2.80, 0.0}, {3.25, 0.030}};
        f.cowl = 0.390; f.hdr = 1.180; f.rhdr = 2.360; f.blb = 3.160; f.wsBow = 0.022; f.bkBow = 0.018; f.roofArc = 0.052; f.peak = 0.100; f.kRhdr = 0.240; f.kHdr = 0.160;
        f.tumble = 25; f.taperF = 0.045; f.taperR = 0.075; f.deckInset = 0.12;
        f.nose = {{0, 0.075}, {0.2, 0.015}, {0.36, 0.0}, {0.6, 0.022}, {0.82, 0.070}, {1, 0.150}};
        f.noseTop = 0.045; f.noseFace = 0.60; f.noseBow = 0.125; f.prow = 0.026; f.prowW = 0.55; f.noseEdge = 0.85;
        f.tail = {{0, 0.070}, {0.30, 0.012}, {0.46, 0.028}, {0.78, 0.014}, {1, 0.0}}; f.tailTop = 0.020; f.tailFace = 0.74; f.tailBow = 0.085;
        f.hoodCrown = 0.040; f.bulge = 0.024; f.undercut = 0.058; f.shoulderR = 0.036; f.flareF = 0.022; f.flareR = 0.032; f.archWf = 0.16; f.archWr = 0.24;
        f.line = 0.65; f.swage = 0.60; f.crease = 0.18; f.cPillar = 0.265; f.dloLean = 0.34;
    });
    def(4, "Uzun burunlu klasik", BodyStyle::fastback_gt, [](Form& f) {
        f.trackF = 1.270; f.trackR = 1.270;      // published
        f.tailShelf = 0.014; f.tailCove = 0.000;
        f.L = 4.453; f.W = 1.6575; f.H = 1.2426; f.WB = 2.438; f.FOH = 0.920;
        f.rf = 0.326; f.rr = 0.326; f.wf = 0.170; f.wr = 0.170; f.rimf = 0.62; f.rimr = 0.62; f.gap = 0.036; f.sill = 0.19; f.chin = 0.27; f.tailBot = 0.34;
        f.shoulder = {{-0.92, 0.560}, {-0.62, 0.690}, {-0.28, 0.785}, {0.05, 0.822}, {0.45, 0.820}, {1.00, 0.800}, {1.55, 0.808}, {2.05, 0.850}, {2.45, 0.868}, {2.85, 0.825}, {3.20, 0.740}, {3.53, 0.640}};
        f.valley = {{-0.92, 0.0}, {-0.4, 0.010}, {0.0, 0.006}, {0.5, -0.020}, {1.0, -0.010}, {1.8, 0.0}, {2.6, 0.030}, {3.2, 0.0}, {3.53, 0.0}};
        f.plan = {{-0.50, 0.130}, {-0.1, 0.055}, {0.40, 0.015}, {1.10, 0.0}, {1.8, 0.0}, {2.35, 0.018}, {2.90, 0.090}};
        f.cowl = 0.98; f.hdr = 1.40; f.rhdr = 1.72; f.blb = 3.12; f.wsBow = 0.008; f.bkBow = 0.045; f.roofArc = 0.055; f.peak = 0.06; f.kRhdr = 0.40; f.kHdr = 0.09;
        f.tumble = 25; f.taperF = 0.05; f.taperR = 0.15; f.deckInset = 0.13; f.roofCrown = 0.050; f.kRail = 0.075;
        f.nose = {{0, 0.110}, {0.22, 0.040}, {0.48, 0.0}, {0.70, 0.030}, {0.88, 0.090}, {1, 0.150}};
        f.noseTop = 0.070; f.noseChin = 0.07; f.noseFace = 0.44; f.noseBow = 0.170; f.noseEdge = 0.10;
        f.tail = {{0, 0.110}, {0.3, 0.025}, {0.55, 0.0}, {0.8, 0.025}, {1, 0.070}}; f.tailTop = 0.050; f.tailFace = 0.50; f.tailBow = 0.120; f.tailChin = 0.06;
        f.hoodCrown = 0.066; f.deckCrown = 0.050; f.bulge = 0.052; f.undercut = 0.070; f.shoulderR = 0.050; f.waist = 0; f.flareF = 0.006; f.flareR = 0.012; f.archWf = 0.16; f.archWr = 0.24; f.lip = 0.002;
        f.line = 0; f.swage = 0; f.crease = 0; f.cPillar = 0.16; f.dloLean = 0.65;
    });
    def(5, "İtalyan GT", BodyStyle::fastback_gt, [](Form& f) {
        f.trackF = 1.585; f.trackR = 1.560;      // published
        f.L = 4.881; f.W = 1.8465; f.H = 1.3655; f.WB = 2.942; f.FOH = 0.905;
        f.rf = 0.352; f.rr = 0.357; f.wf = 0.245; f.wr = 0.285; f.rimf = 0.72; f.rimr = 0.72; f.gap = 0.028; f.sill = 0.135; f.chin = 0.15; f.tailBot = 0.28;
        f.shoulder = {{-0.905, 0.630}, {-0.60, 0.790}, {-0.25, 0.905}, {0.08, 0.945}, {0.60, 0.925}, {1.25, 0.905}, {2.00, 0.940}, {2.75, 1.030}, {3.15, 1.020}, {3.60, 0.965}, {3.976, 0.920}};
        f.valley = {{-0.9, 0.0}, {-0.4, 0.045}, {0.05, 0.060}, {0.7, 0.018}, {1.6, 0.0}, {2.8, 0.050}, {3.5, 0.020}, {3.976, 0.008}};
        f.plan = {{-0.52, 0.080}, {0.0, 0.026}, {0.6, 0.032}, {1.4, 0.048}, {2.1, 0.026}, {2.85, 0.0}, {3.40, 0.045}};
        f.cowl = 0.680; f.hdr = 1.430; f.rhdr = 2.280; f.blb = 3.400; f.wsBow = 0.020; f.bkBow = 0.024; f.roofArc = 0.052; f.peak = 0.090; f.kRhdr = 0.310; f.kHdr = 0.155;
        f.tumble = 27; f.taperF = 0.055; f.taperR = 0.11; f.deckInset = 0.14;
        f.nose = {{0, 0.090}, {0.2, 0.022}, {0.42, 0.0}, {0.62, 0.025}, {0.84, 0.095}, {1, 0.190}};
        f.noseTop = 0.055; f.noseFace = 0.52; f.noseBow = 0.150; f.prow = 0.020; f.prowW = 0.6; f.noseEdge = 0.70;
        f.tail = {{0, 0.080}, {0.32, 0.015}, {0.55, 0.020}, {0.8, 0.012}, {1, 0.008}}; f.tailTop = 0.030; f.tailFace = 0.66; f.tailBow = 0.105;
        f.hoodCrown = 0.044; f.bulge = 0.030; f.undercut = 0.066; f.shoulderR = 0.050; f.flareF = 0.032; f.flareR = 0.048; f.archWf = 0.24; f.archWr = 0.36;
        f.line = 0.15; f.swage = 0.35; f.crease = 0.08; f.cPillar = 0.18; f.dloLean = 0.75;
    });
    def(6, "Klasik muscle", BodyStyle::fastback_gt, [](Form& f) {
        f.trackF = 1.516; f.trackR = 1.504;      // published
        f.tailShelf = 0.042; f.tailCove = 0.000;
        f.L = 5.283; f.W = 1.9212; f.H = 1.3380; f.WB = 2.972; f.FOH = 0.980;
        f.rf = 0.340; f.rr = 0.350; f.wf = 0.215; f.wr = 0.245; f.rimf = 0.60; f.rimr = 0.60; f.gap = 0.040; f.sill = 0.20; f.chin = 0.27; f.tailBot = 0.34;
        f.shoulder = {{-0.98, 0.830}, {-0.55, 0.868}, {-0.10, 0.888}, {0.45, 0.898}, {1.10, 0.888}, {1.70, 0.888}, {2.25, 0.930}, {2.80, 0.985}, {3.30, 0.980}, {3.85, 0.945}, {4.303, 0.905}};
        f.valley = {{-0.98, 0.0}, {-0.4, 0.012}, {0.6, 0.012}, {1.2, 0.0}, {2.4, 0.010}, {3.0, 0.045}, {3.7, 0.030}, {4.303, 0.010}};
        f.plan = {{-0.55, 0.026}, {0.0, 0.010}, {0.7, 0.020}, {1.50, 0.040}, {2.2, 0.018}, {2.90, 0.0}, {3.50, 0.018}, {3.9, 0.030}};
        f.cowl = 0.710; f.hdr = 1.360; f.rhdr = 2.310; f.blb = 3.390; f.wsBow = 0.014; f.bkBow = 0.009; f.roofArc = 0.045; f.peak = 0.090; f.kRhdr = 0.230; f.kHdr = 0.115;
        f.tumble = 28; f.taperF = 0.03; f.taperR = 0.06; f.deckInset = 0.11; f.kRail = 0.055;
        f.nose = {{0, 0.110}, {0.22, 0.045}, {0.42, 0.028}, {0.7, 0.012}, {1, 0.0}};
        f.noseTop = 0.022; f.noseFace = 0.90; f.noseBow = 0.022; f.noseEdge = 1.0;
        f.tail = {{0, 0.110}, {0.35, 0.030}, {0.60, 0.012}, {1, 0.0}}; f.tailTop = 0.020; f.tailFace = 0.92; f.tailBow = 0.030;
        f.hoodCrown = 0.030; f.deckCrown = 0.018; f.bulge = 0.040; f.undercut = 0.066; f.shoulderR = 0.032; f.waist = 0.010; f.flareF = 0.008; f.flareR = 0.016; f.archWf = 0.12; f.archWr = 0.26; f.lip = 0.004;
        f.line = 0.55; f.swage = 0; f.crease = 0.16; f.cPillar = 0.62; f.dloLean = 0.85;
    });
    def(7, "Ralli sedanı", BodyStyle::sedan, [](Form& f) {
        f.L = 4.595; f.W = 1.7248; f.H = 1.4552; f.WB = 2.650; f.FOH = 0.905;
        f.rf = 0.326; f.rr = 0.326; f.wf = 0.245; f.wr = 0.245; f.rimf = 0.74; f.rimr = 0.74; f.gap = 0.032; f.sill = 0.16; f.chin = 0.17; f.tailBot = 0.31;
        f.shoulder = {{-0.905, 0.755}, {-0.55, 0.862}, {-0.20, 0.925}, {0.20, 0.955}, {0.80, 0.975}, {1.50, 0.990}, {2.20, 1.022}, {2.75, 1.055}, {3.20, 1.062}, {3.69, 1.050}};
        f.plan = {{-0.50, 0.055}, {0.0, 0.020}, {0.5, 0.022}, {1.3, 0.020}, {2.0, 0.010}, {2.65, 0.0}, {3.10, 0.022}};
        f.cowl = 0.270; f.hdr = 1.060; f.rhdr = 2.210; f.blb = 2.970; f.wsBow = 0.018; f.bkBow = 0.012; f.roofArc = 0.045; f.peak = 0.080; f.kRhdr = 0.180; f.kHdr = 0.145;
        f.tumble = 22; f.taperF = 0.04; f.taperR = 0.05; f.deckInset = 0.10;
        f.nose = {{0, 0.060}, {0.18, 0.006}, {0.34, 0.0}, {0.5, 0.022}, {0.8, 0.060}, {1, 0.130}};
        f.noseTop = 0.036; f.noseFace = 0.70; f.noseBow = 0.095; f.noseEdge = 0.95;
        f.tail = {{0, 0.060}, {0.30, 0.0}, {0.44, 0.026}, {0.8, 0.018}, {1, 0.006}}; f.tailTop = 0.024; f.tailFace = 0.80; f.tailBow = 0.060;
        f.hoodCrown = 0.036; f.bulge = 0.020; f.undercut = 0.050; f.shoulderR = 0.030; f.flareF = 0.046; f.flareR = 0.044; f.archWf = 0.095; f.archWr = 0.11; f.lip = 0.006; f.blister = 0.42;
        f.line = 0.80; f.swage = 0.55; f.crease = 0.20; f.cPillar = 0.210; f.dloLean = 0.26;
    });
    def(8, "Hafif coupé", BodyStyle::fastback_gt, [](Form& f) {
        f.trackF = 1.460; f.trackR = 1.460;      // published
        f.L = 4.285; f.W = 1.7168; f.H = 1.2662; f.WB = 2.425; f.FOH = 0.905;
        f.rf = 0.316; f.rr = 0.320; f.wf = 0.225; f.wr = 0.245; f.rimf = 0.69; f.rimr = 0.69; f.gap = 0.028; f.sill = 0.15; f.chin = 0.16; f.tailBot = 0.29;
        f.shoulder = {{-0.905, 0.505}, {-0.62, 0.655}, {-0.30, 0.770}, {0.02, 0.812}, {0.45, 0.798}, {1.05, 0.795}, {1.70, 0.840}, {2.30, 0.918}, {2.65, 0.920}, {3.05, 0.895}, {3.38, 0.865}};
        f.valley = {{-0.9, 0.0}, {-0.35, 0.040}, {0.05, 0.055}, {0.5, 0.012}, {1.4, 0.0}, {2.4, 0.045}, {3.0, 0.020}, {3.38, 0.0}};
        f.plan = {{-0.50, 0.090}, {0.0, 0.020}, {0.5, 0.032}, {1.2, 0.048}, {1.8, 0.024}, {2.40, 0.0}, {2.86, 0.050}};
        f.cowl = 0.480; f.hdr = 1.180; f.rhdr = 1.870; f.blb = 2.960; f.wsBow = 0.020; f.bkBow = 0.030; f.roofArc = 0.052; f.peak = 0.090; f.kRhdr = 0.310; f.kHdr = 0.145; f.roofCrown = 0.050;
        f.tumble = 28; f.taperF = 0.06; f.taperR = 0.11; f.deckInset = 0.13; f.kRail = 0.075;
        f.nose = {{0, 0.080}, {0.22, 0.015}, {0.45, 0.0}, {0.65, 0.030}, {0.85, 0.120}, {1, 0.230}};
        f.noseTop = 0.045; f.noseChin = 0.05; f.noseFace = 0.50; f.noseBow = 0.160; f.noseEdge = 0.35;
        f.tail = {{0, 0.080}, {0.32, 0.012}, {0.55, 0.0}, {0.8, 0.018}, {1, 0.040}}; f.tailTop = 0.040; f.tailFace = 0.62; f.tailBow = 0.110;
        f.hoodCrown = 0.046; f.deckCrown = 0.034; f.bulge = 0.040; f.undercut = 0.062; f.shoulderR = 0.050; f.flareF = 0.022; f.flareR = 0.034; f.archWf = 0.22; f.archWr = 0.32; f.lip = 0.002;
        f.line = 0; f.swage = 0.12; f.crease = 0.03; f.cPillar = 0.22; f.dloLean = 0.55;
    });
    def(9, "Köşeli wagon", BodyStyle::wagon, [](Form& f) {
        f.trackF = 1.430; f.trackR = 1.360;      // published
        f.L = 4.785; f.W = 1.6948; f.H = 1.4474; f.WB = 2.640; f.FOH = 0.930;
        f.rf = 0.318; f.rr = 0.318; f.wf = 0.190; f.wr = 0.190; f.rimf = 0.60; f.rimr = 0.60; f.gap = 0.040; f.sill = 0.20; f.chin = 0.27; f.tailBot = 0.33;
        f.shoulder = {{-0.93, 0.800}, {-0.50, 0.838}, {0.0, 0.866}, {0.55, 0.888}, {1.30, 0.900}, {2.20, 0.908}, {3.00, 0.912}, {3.86, 0.912}};
        f.plan = {{-0.55, 0.018}, {0.0, 0.006}, {0.6, 0.0}, {1.8, 0.0}, {2.65, 0.004}, {3.25, 0.012}};
        f.cowl = 0.52; f.hdr = 1.08; f.rhdr = 3.36; f.blb = 3.74; f.wsBow = 0.008; f.bkBow = 0.004; f.roofArc = 0.016; f.peak = 0; f.kHdr = 0.070; f.kRhdr = 0.075; f.kRail = 0.038;
        f.tumble = 20; f.roofCrown = 0.026; f.wallCurv = 0.35; f.taperF = 0.02; f.taperR = 0.015; f.cowlInset = 0.08; f.deckInset = 0.055; f.wsWrap = 0.05; f.bkWrap = 0.035; f.rail = 0.036;
        f.nose = {{0, 0.040}, {0.28, 0.0}, {0.36, 0.014}, {0.46, 0.034}, {0.8, 0.040}, {1, 0.056}};
        f.noseTop = 0.022; f.noseChin = 0.03; f.noseFace = 0.90; f.noseBow = 0.028; f.noseEdge = 1.0;
        f.tail = {{0, 0.040}, {0.28, 0.0}, {0.36, 0.016}, {0.46, 0.036}, {1, 0.050}}; f.tailTop = 0.020; f.tailFace = 0.93; f.tailBow = 0.018;
        f.hoodCrown = 0.026; f.deckCrown = 0.014; f.bulge = 0.018; f.undercut = 0.045; f.shoulderR = 0.028; f.waist = 0; f.flareF = 0.006; f.flareR = 0.006; f.archWf = 0.07; f.archWr = 0.07; f.lip = 0.006; f.trap = 0.10;
        f.line = 0.45; f.swage = 0.20; f.crease = 0.14; f.cPillar = 0.110; f.dloLean = 0.16;
    });
    def(10, "Köşeli arazi", BodyStyle::offroad, [](Form& f) {
        f.L = 4.631; f.W = 1.7794; f.H = 2.0231; f.WB = 2.794; f.FOH = 0.720;
        f.rf = 0.402; f.rr = 0.402; f.wf = 0.235; f.wr = 0.235; f.rimf = 0.52; f.rimr = 0.52; f.gap = 0.080; f.sill = 0.42; f.chin = 0.50; f.tailBot = 0.52;
        f.shoulder = {{-0.72, 1.135}, {-0.3, 1.150}, {0.2, 1.165}, {0.8, 1.175}, {1.8, 1.180}, {2.8, 1.180}, {3.72, 1.180}};
        f.plan = {{-0.60, 0.012}, {0.0, 0.004}, {0.8, 0.0}, {2.2, 0.0}, {3.3, 0.004}};
        f.cowl = 0.400; f.hdr = 0.820; f.rhdr = 3.520; f.blb = 3.760; f.wsBow = 0.012; f.bkBow = 0.006; f.roofArc = 0.026; f.peak = 0.080; f.kRhdr = 0.085; f.kHdr = 0.095; f.kRail = 0.064;
        f.tumble = 9; f.roofCrown = 0.030; f.wallCurv = 0.05; f.taperF = 0.004; f.taperR = 0.004; f.cowlInset = 0.045; f.deckInset = 0.045; f.wsWrap = 0.012; f.bkWrap = 0.012; f.rail = 0.055;
        f.nose = {{0, 0.030}, {0.2, 0.0}, {1, 0.0}}; f.noseTop = 0.018; f.noseChin = 0.02; f.noseFace = 0.94; f.noseBow = 0.012; f.noseEdge = 1.0;
        f.tail = {{0, 0.012}, {0.2, 0.0}, {1, 0.0}}; f.tailTop = 0.018; f.tailChin = 0.015; f.tailFace = 0.95; f.tailBow = 0.010;
        f.hoodCrown = 0.022; f.deckCrown = 0.012; f.bulge = 0.008; f.undercut = 0.036; f.shoulderR = 0.026; f.waist = 0; f.flareF = 0.010; f.flareR = 0.010; f.archWf = 0.05; f.archWr = 0.05; f.lip = 0; f.trap = 0.75;
        f.line = 0.30; f.swage = 0.20; f.crease = 0.10; f.cPillar = 0.175; f.dloLean = 0.16; f.ledge = 0.017; f.cladding = true;
    });
    def(11, "Kısa arazi", BodyStyle::offroad, [](Form& f) {
        f.L = 3.881; f.W = 1.7879; f.H = 1.7901; f.WB = 2.424; f.FOH = 0.680;
        f.rf = 0.405; f.rr = 0.405; f.wf = 0.255; f.wr = 0.255; f.rimf = 0.54; f.rimr = 0.54; f.gap = 0.088; f.sill = 0.43; f.chin = 0.52; f.tailBot = 0.52;
        f.shoulder = {{-0.68, 1.080}, {-0.3, 1.105}, {0.2, 1.125}, {0.7, 1.140}, {1.6, 1.150}, {2.4, 1.150}, {3.25, 1.150}};
        f.plan = {{-0.60, 0.085}, {0.0, 0.055}, {0.55, 0.018}, {0.95, 0.0}, {1.8, 0.0}, {2.9, 0.006}};
        f.cowl = 0.450; f.hdr = 0.810; f.rhdr = 2.870; f.blb = 3.100; f.wsBow = 0.010; f.bkBow = 0.004; f.roofArc = 0.022; f.peak = 0.060; f.kRhdr = 0.080; f.kHdr = 0.082; f.kRail = 0.054;
        f.tumble = 11; f.roofCrown = 0.026; f.wallCurv = 0.05; f.taperF = 0.004; f.taperR = 0.006; f.cowlInset = 0.045; f.deckInset = 0.05; f.wsWrap = 0.012; f.bkWrap = 0.015; f.rail = 0.050;
        f.nose = {{0, 0.040}, {0.25, 0.0}, {0.6, 0.010}, {1, 0.045}}; f.noseTop = 0.026; f.noseChin = 0.02; f.noseFace = 0.90; f.noseBow = 0.030; f.noseEdge = 1.0;
        f.tail = {{0, 0.012}, {0.2, 0.0}, {1, 0.012}}; f.tailTop = 0.022; f.tailChin = 0.015; f.tailFace = 0.93; f.tailBow = 0.014;
        f.hoodCrown = 0.034; f.deckCrown = 0.012; f.bulge = 0.012; f.undercut = 0.036; f.shoulderR = 0.034; f.waist = 0; f.flareF = 0.060; f.flareR = 0.060; f.archWf = 0.05; f.archWr = 0.05; f.lip = 0; f.trap = 0.85; f.blister = 0.9;
        f.line = 0.15; f.swage = 0.20; f.crease = 0.06; f.cPillar = 0.145; f.dloLean = 0.16; f.ledge = 0.017; f.cladding = true;
    });
    def(12, "Modern spor coupé", BodyStyle::fastback_gt, [](Form& f) {
        f.trackF = 1.600; f.trackR = 1.565;      // published
        f.tailShelf = 0.042; f.tailCove = 0.024;
        f.L = 4.493; f.W = 1.7964; f.H = 1.2764; f.WB = 2.710; f.FOH = 0.930;
        f.rf = 0.334; f.rr = 0.347; f.wf = 0.245; f.wr = 0.285; f.rimf = 0.735; f.rimr = 0.745; f.gap = 0.027; f.sill = 0.125; f.chin = 0.13; f.tailBot = 0.30;
        f.shoulder = {{-0.93, 0.535}, {-0.64, 0.690}, {-0.30, 0.820}, {0.02, 0.872}, {0.50, 0.866}, {1.15, 0.858}, {1.90, 0.895}, {2.55, 0.972}, {2.95, 0.975}, {3.30, 0.955}, {3.563, 0.938}};
        f.valley = {{-0.9, 0.0}, {-0.4, 0.050}, {0.0, 0.068}, {0.55, 0.022}, {1.5, 0.0}, {2.6, 0.055}, {3.2, 0.030}, {3.563, 0.012}};
        f.plan = {{-0.52, 0.080}, {0.0, 0.026}, {0.5, 0.040}, {1.3, 0.050}, {2.0, 0.024}, {2.70, 0.0}, {3.16, 0.024}};
        f.cowl = 0.610; f.hdr = 1.360; f.rhdr = 2.050; f.blb = 3.150; f.wsBow = 0.019; f.bkBow = 0.022; f.roofArc = 0.052; f.peak = 0.080; f.kRhdr = 0.290; f.kHdr = 0.140;
        f.tumble = 29; f.taperF = 0.06; f.taperR = 0.13; f.deckInset = 0.15; f.kRail = 0.055;
        f.nose = {{0, 0.080}, {0.18, 0.012}, {0.32, 0.0}, {0.50, 0.024}, {0.74, 0.120}, {1, 0.280}};
        f.noseTop = 0.026; f.noseChin = 0.035; f.noseFace = 0.56; f.noseBow = 0.160; f.noseEdge = 0.85;
        f.tail = {{0, 0.110}, {0.34, 0.040}, {0.58, 0.016}, {0.84, 0.0}, {1, 0.004}}; f.tailTop = 0.016; f.tailFace = 0.84; f.tailBow = 0.070;
        f.hoodCrown = 0.030; f.deckCrown = 0.020; f.bulge = 0.022; f.undercut = 0.066; f.shoulderR = 0.030; f.flareF = 0.036; f.flareR = 0.054; f.archWf = 0.17; f.archWr = 0.26;
        f.line = 1.0; f.swage = 0.85; f.crease = 0.24; f.cPillar = 0.34; f.dloLean = -0.35;
    });
    // ---- the other classes
    def(13, "Minibüs", BodyStyle::van, [](Form& f) {
        f.L = 4.904; f.W = 1.8877; f.H = 1.9412; f.WB = 3.000; f.FOH = 0.905;
        f.rf = 0.346; f.rr = 0.346; f.wf = 0.225; f.wr = 0.225; f.rimf = 0.63; f.rimr = 0.63; f.gap = 0.040; f.sill = 0.20; f.chin = 0.20; f.tailBot = 0.30;
        f.shoulder = {{-0.905, 0.900}, {-0.66, 0.985}, {-0.36, 1.055}, {0.0, 1.090}, {0.6, 1.105}, {1.5, 1.110}, {2.6, 1.110}, {3.999, 1.110}};
        f.plan = {{-0.50, 0.050}, {-0.1, 0.018}, {0.4, 0.004}, {1.2, 0.0}, {2.6, 0.0}, {3.4, 0.012}};
        f.cowl = -0.220; f.hdr = 0.640; f.rhdr = 3.620; f.blb = 3.860; f.wsBow = 0.034; f.bkBow = 0.010; f.roofArc = 0.038; f.peak = 0.120; f.kRhdr = 0.120; f.kHdr = 0.190; f.kRail = 0.080;
        f.tumble = 11.5; f.roofCrown = 0.045; f.wallCurv = 0.12; f.taperF = 0.03; f.taperR = 0.012; f.cowlInset = 0.060; f.deckInset = 0.040; f.wsWrap = 0.12; f.bkWrap = 0.035; f.rail = 0.070;
        f.nose = {{0, 0.045}, {0.2, 0.0}, {0.36, 0.0}, {0.52, 0.022}, {0.8, 0.070}, {1, 0.150}};
        f.noseTop = 0.040; f.noseChin = 0.04; f.noseFace = 0.62; f.noseBow = 0.130; f.noseEdge = 0.85;
        f.tail = {{0, 0.030}, {0.22, 0.0}, {0.32, 0.012}, {1, 0.030}}; f.tailTop = 0.024; f.tailFace = 0.90; f.tailBow = 0.032; f.tailChin = 0.03;
        f.hoodCrown = 0.040; f.deckCrown = 0.012; f.bulge = 0.018; f.undercut = 0.045; f.shoulderR = 0.036; f.waist = 0; f.flareF = 0.014; f.flareR = 0.012; f.archWf = 0.10; f.archWr = 0.09; f.lip = 0.004;
        f.line = 0.55; f.swage = 0.30; f.crease = 0.14; f.cPillar = 0.155; f.dloLean = 0.16;
    });
    def(14, "Spor hatchback", BodyStyle::hatch, [](Form& f) {
        f.L = 4.284; f.W = 1.7469; f.H = 1.4352; f.WB = 2.636; f.FOH = 0.870;
        f.rf = 0.326; f.rr = 0.326; f.wf = 0.225; f.wr = 0.225; f.rimf = 0.725; f.rimr = 0.725; f.gap = 0.029; f.sill = 0.155; f.chin = 0.165; f.tailBot = 0.29;
        f.shoulder = {{-0.87, 0.735}, {-0.55, 0.845}, {-0.20, 0.912}, {0.2, 0.942}, {0.8, 0.952}, {1.5, 0.965}, {2.2, 0.995}, {2.8, 1.010}, {3.414, 1.005}};
        f.plan = {{-0.48, 0.056}, {0.0, 0.018}, {0.5, 0.016}, {1.3, 0.012}, {2.0, 0.006}, {2.60, 0.0}, {3.02, 0.020}};
        f.cowl = 0.120; f.hdr = 0.940; f.rhdr = 2.875; f.blb = 3.285; f.wsBow = 0.025; f.bkBow = 0.016; f.roofArc = 0.052; f.peak = 0.120; f.kRhdr = 0.150; f.kHdr = 0.190;
        f.tumble = 21; f.taperF = 0.04; f.taperR = 0.04; f.deckInset = 0.080; f.cowlInset = 0.11;
        f.nose = {{0, 0.070}, {0.2, 0.008}, {0.34, 0.0}, {0.52, 0.018}, {0.8, 0.055}, {1, 0.130}};
        f.noseTop = 0.036; f.noseFace = 0.66; f.noseBow = 0.110; f.noseEdge = 0.92;
        f.tail = {{0, 0.060}, {0.28, 0.0}, {0.42, 0.022}, {1, 0.030}}; f.tailTop = 0.022; f.tailFace = 0.78; f.tailBow = 0.055;
        f.hoodCrown = 0.036; f.bulge = 0.022; f.undercut = 0.055; f.shoulderR = 0.034; f.flareF = 0.024; f.flareR = 0.028; f.archWf = 0.13; f.archWr = 0.17;
        f.line = 0.85; f.swage = 0.55; f.crease = 0.22; f.cPillar = 0.285; f.dloLean = 0.34;
    });
    def(15, "Crossover SUV", BodyStyle::suv, [](Form& f) {
        f.L = 4.630; f.W = 1.8306; f.H = 1.6202; f.WB = 2.780; f.FOH = 0.880;
        f.rf = 0.370; f.rr = 0.370; f.wf = 0.245; f.wr = 0.245; f.rimf = 0.69; f.rimr = 0.69; f.gap = 0.042; f.sill = 0.24; f.chin = 0.23; f.tailBot = 0.37;
        f.shoulder = {{-0.88, 0.900}, {-0.55, 1.000}, {-0.2, 1.058}, {0.25, 1.085}, {0.9, 1.092}, {1.7, 1.105}, {2.4, 1.135}, {3.0, 1.140}, {3.75, 1.130}};
        f.plan = {{-0.48, 0.050}, {0.0, 0.015}, {0.6, 0.014}, {1.4, 0.012}, {2.2, 0.005}, {2.78, 0.0}, {3.3, 0.022}};
        f.cowl = 0.270; f.hdr = 1.060; f.rhdr = 3.255; f.blb = 3.620; f.wsBow = 0.022; f.bkBow = 0.013; f.roofArc = 0.046; f.peak = 0.125; f.kRhdr = 0.160; f.kHdr = 0.170;
        f.tumble = 20; f.taperF = 0.03; f.taperR = 0.035; f.cowlInset = 0.09; f.deckInset = 0.075; f.rail = 0.042;
        f.nose = {{0, 0.080}, {0.2, 0.010}, {0.36, 0.0}, {0.55, 0.014}, {0.84, 0.040}, {1, 0.095}};
        f.noseTop = 0.036; f.noseFace = 0.70; f.noseBow = 0.095; f.noseEdge = 0.95;
        f.tail = {{0, 0.070}, {0.28, 0.0}, {0.42, 0.024}, {1, 0.034}}; f.tailTop = 0.024; f.tailFace = 0.80; f.tailBow = 0.050;
        f.hoodCrown = 0.036; f.bulge = 0.022; f.undercut = 0.050; f.shoulderR = 0.036; f.flareF = 0.028; f.flareR = 0.032; f.archWf = 0.13; f.archWr = 0.17; f.trap = 0.20;
        f.line = 0.80; f.swage = 0.60; f.crease = 0.20; f.cPillar = 0.235; f.dloLean = 0.23; f.cladding = true;
    });
    def(16, "Pikap", BodyStyle::pickup, [](Form& f) {
        f.L = 5.360; f.W = 1.8437; f.H = 1.8138; f.WB = 3.220; f.FOH = 0.905;
        f.rf = 0.388; f.rr = 0.388; f.wf = 0.265; f.wr = 0.265; f.rimf = 0.60; f.rimr = 0.60; f.gap = 0.066; f.sill = 0.36; f.chin = 0.34; f.tailBot = 0.48;
        f.shoulder = {{-0.905, 1.050}, {-0.5, 1.120}, {0.0, 1.158}, {0.6, 1.175}, {1.6, 1.180}, {2.4, 1.200}, {3.3, 1.205}, {4.455, 1.200}};
        f.plan = {{-0.42, 0.030}, {0.0, 0.010}, {0.8, 0.006}, {2.0, 0.0}, {3.9, 0.006}};
        f.cowl = 0.350; f.hdr = 1.030; f.rhdr = 2.680; f.blb = 2.800; f.wsBow = 0.020; f.bkBow = 0.004; f.roofArc = 0.030; f.peak = 0.050; f.kRhdr = 0.090; f.kHdr = 0.135; f.kRail = 0.055;
        f.tumble = 15; f.taperF = 0.012; f.taperR = 0.010; f.cowlInset = 0.06; f.deckInset = 0.070; f.rail = 0.042; f.wsWrap = 0.06; f.bkWrap = 0.03;
        f.nose = {{0, 0.070}, {0.2, 0.004}, {0.36, 0.0}, {0.5, 0.020}, {0.84, 0.034}, {1, 0.070}};
        f.noseTop = 0.034; f.noseFace = 0.78; f.noseBow = 0.070; f.noseEdge = 1.0;
        f.tail = {{0, 0.012}, {0.2, 0.0}, {1, 0.006}}; f.tailTop = 0.018; f.tailChin = 0.02; f.tailFace = 0.92; f.tailBow = 0.012;
        f.hoodCrown = 0.036; f.deckCrown = 0.004; f.bulge = 0.014; f.undercut = 0.045; f.shoulderR = 0.034; f.waist = 0; f.flareF = 0.030; f.flareR = 0.026; f.archWf = 0.09; f.archWr = 0.09; f.trap = 0.35;
        f.line = 0.55; f.swage = 0.30; f.crease = 0.14; f.cPillar = 0.155; f.dloLean = 0.08; f.ledge = 0.017; f.cladding = true;
    });
    def(17, "Arkadan motorlu spor", BodyStyle::rear_engine, [](Form& f) {
        f.L = 4.519; f.W = 1.8062; f.H = 1.3399; f.WB = 2.450; f.FOH = 1.010;
        f.rf = 0.340; f.rr = 0.356; f.wf = 0.245; f.wr = 0.305; f.rimf = 0.745; f.rimr = 0.75; f.gap = 0.027; f.sill = 0.135; f.chin = 0.14; f.tailBot = 0.30;
        f.shoulder = {{-1.01, 0.560}, {-0.76, 0.705}, {-0.42, 0.815}, {-0.05, 0.868}, {0.40, 0.868}, {1.0, 0.862}, {1.65, 0.885}, {2.25, 0.930}, {2.65, 0.915}, {3.05, 0.845}, {3.509, 0.720}};
        f.valley = {{-1.0, 0.0}, {-0.55, 0.050}, {-0.1, 0.078}, {0.35, 0.040}, {1.0, 0.0}, {2.4, 0.030}, {2.9, 0.010}, {3.5, 0.0}};
        f.plan = {{-0.60, 0.090}, {-0.1, 0.040}, {0.4, 0.042}, {1.1, 0.044}, {1.75, 0.018}, {2.45, 0.0}, {2.95, 0.040}};
        f.cowl = 0.50; f.hdr = 1.16; f.rhdr = 1.72; f.blb = 2.94; f.wsBow = 0.014; f.bkBow = 0.045; f.roofArc = 0.060; f.kRhdr = 0.40; f.kHdr = 0.13; f.roofCrown = 0.050; f.kRail = 0.075;
        f.tumble = 27; f.taperF = 0.045; f.taperR = 0.13; f.deckInset = 0.13;
        f.nose = {{0, 0.080}, {0.2, 0.015}, {0.42, 0.0}, {0.62, 0.025}, {0.84, 0.110}, {1, 0.220}};
        f.noseTop = 0.045; f.noseFace = 0.52; f.noseBow = 0.160; f.noseEdge = 0.35;
        f.tail = {{0, 0.090}, {0.34, 0.012}, {0.56, 0.0}, {0.8, 0.030}, {1, 0.090}}; f.tailTop = 0.045; f.tailFace = 0.66; f.tailBow = 0.110;
        f.hoodCrown = 0.040; f.deckCrown = 0.036; f.bulge = 0.034; f.undercut = 0.066; f.shoulderR = 0.050; f.flareF = 0.022; f.flareR = 0.046; f.archWf = 0.24; f.archWr = 0.36; f.lip = 0.002;
        f.line = 0; f.swage = 0.20; f.crease = 0.04; f.cPillar = 0.18; f.dloLean = 0.60;
    });
    def(18, "Fastback sedan", BodyStyle::fastback, [](Form& f) {
        f.L = 4.860; f.W = 1.8230; f.H = 1.3886; f.WB = 2.900; f.FOH = 0.860;
        f.rf = 0.346; f.rr = 0.346; f.wf = 0.245; f.wr = 0.265; f.rimf = 0.735; f.rimr = 0.735; f.gap = 0.029; f.sill = 0.15; f.chin = 0.16; f.tailBot = 0.29;
        f.shoulder = {{-0.86, 0.690}, {-0.55, 0.812}, {-0.2, 0.895}, {0.2, 0.930}, {0.9, 0.932}, {1.6, 0.940}, {2.3, 0.975}, {2.9, 1.010}, {3.4, 0.995}, {4.0, 0.955}};
        f.valley = {{-0.8, 0.0}, {-0.3, 0.014}, {0.4, 0.010}, {1.0, 0.0}, {2.9, 0.030}, {3.5, 0.015}, {4.0, 0.004}};
        f.plan = {{-0.48, 0.062}, {0.0, 0.020}, {0.6, 0.020}, {1.4, 0.020}, {2.2, 0.010}, {2.90, 0.0}, {3.38, 0.034}};
        f.cowl = 0.400; f.hdr = 1.180; f.rhdr = 2.420; f.blb = 3.520; f.wsBow = 0.024; f.bkBow = 0.026; f.roofArc = 0.056; f.peak = 0.090; f.kRhdr = 0.300; f.kHdr = 0.170;
        f.tumble = 26; f.taperF = 0.045; f.taperR = 0.10; f.deckInset = 0.13;
        f.nose = {{0, 0.070}, {0.2, 0.012}, {0.36, 0.0}, {0.6, 0.022}, {0.82, 0.066}, {1, 0.145}};
        f.noseTop = 0.040; f.noseFace = 0.64; f.noseBow = 0.115; f.noseEdge = 0.88;
        f.tail = {{0, 0.075}, {0.30, 0.012}, {0.48, 0.028}, {0.8, 0.012}, {1, 0.0}}; f.tailTop = 0.020; f.tailFace = 0.74; f.tailBow = 0.080;
        f.hoodCrown = 0.036; f.bulge = 0.024; f.undercut = 0.058; f.shoulderR = 0.036; f.flareF = 0.024; f.flareR = 0.038; f.archWf = 0.16; f.archWr = 0.26;
        f.line = 0.80; f.swage = 0.50; f.crease = 0.20; f.cPillar = 0.320; f.dloLean = 0.45;
    });
    def(19, "Doksanlar sedanı", BodyStyle::sedan, [](Form& f) {
        f.L = 4.433; f.W = 1.6736; f.H = 1.3688; f.WB = 2.700; f.FOH = 0.755;
        f.rf = 0.312; f.rr = 0.312; f.wf = 0.215; f.wr = 0.225; f.rimf = 0.67; f.rimr = 0.67; f.gap = 0.032; f.sill = 0.16; f.chin = 0.19; f.tailBot = 0.29;
        f.shoulder = {{-0.755, 0.690}, {-0.42, 0.770}, {-0.05, 0.830}, {0.45, 0.865}, {1.1, 0.880}, {1.8, 0.895}, {2.5, 0.925}, {3.1, 0.935}, {3.678, 0.925}};
        f.plan = {{-0.38, 0.032}, {0.0, 0.012}, {0.6, 0.008}, {1.6, 0.004}, {2.70, 0.0}, {3.10, 0.014}};
        f.cowl = 0.370; f.hdr = 1.060; f.rhdr = 2.230; f.blb = 2.940; f.wsBow = 0.015; f.bkBow = 0.012; f.roofArc = 0.038; f.peak = 0.060; f.kRhdr = 0.160; f.kHdr = 0.120; f.kRail = 0.045;
        f.tumble = 25; f.taperF = 0.03; f.taperR = 0.045; f.deckInset = 0.10; f.roofCrown = 0.034; f.wallCurv = 0.5;
        f.nose = {{0, 0.045}, {0.22, 0.0}, {0.36, 0.004}, {0.5, 0.030}, {0.84, 0.060}, {1, 0.095}};
        f.noseTop = 0.026; f.noseFace = 0.80; f.noseBow = 0.055; f.noseEdge = 1.0;
        f.tail = {{0, 0.045}, {0.26, 0.0}, {0.42, 0.026}, {1, 0.030}}; f.tailTop = 0.022; f.tailFace = 0.84; f.tailBow = 0.040;
        f.hoodCrown = 0.030; f.bulge = 0.020; f.undercut = 0.048; f.shoulderR = 0.030; f.flareF = 0.012; f.flareR = 0.012; f.archWf = 0.08; f.archWr = 0.09; f.lip = 0.006;
        f.line = 0.70; f.swage = 0.10; f.crease = 0.20; f.cPillar = 0.220; f.dloLean = 0.29;
    });
    def(20, "Modern muscle", BodyStyle::fastback_gt, [](Form& f) {
        f.tailShelf = 0.040; f.tailCove = 0.006;
        f.L = 4.788; f.W = 1.8551; f.H = 1.3804; f.WB = 2.720; f.FOH = 0.935;
        f.rf = 0.348; f.rr = 0.350; f.wf = 0.255; f.wr = 0.285; f.rimf = 0.70; f.rimr = 0.70; f.gap = 0.032; f.sill = 0.15; f.chin = 0.17; f.tailBot = 0.31;
        f.shoulder = {{-0.935, 0.770}, {-0.58, 0.872}, {-0.2, 0.935}, {0.2, 0.958}, {0.9, 0.955}, {1.6, 0.955}, {2.2, 0.995}, {2.72, 1.045}, {3.2, 1.040}, {3.853, 1.010}};
        f.valley = {{-0.9, 0.0}, {-0.4, 0.014}, {0.4, 0.016}, {1.0, 0.0}, {2.7, 0.045}, {3.3, 0.030}, {3.853, 0.010}};
        f.plan = {{-0.55, 0.050}, {0.0, 0.016}, {0.6, 0.026}, {1.4, 0.040}, {2.0, 0.020}, {2.72, 0.0}, {3.3, 0.018}};
        f.cowl = 0.590; f.hdr = 1.330; f.rhdr = 2.150; f.blb = 3.170; f.wsBow = 0.016; f.bkBow = 0.018; f.roofArc = 0.050; f.peak = 0.090; f.kRhdr = 0.260; f.kHdr = 0.145;
        f.tumble = 27; f.taperF = 0.04; f.taperR = 0.09; f.deckInset = 0.13;
        f.nose = {{0, 0.070}, {0.2, 0.010}, {0.36, 0.006}, {0.60, 0.014}, {0.76, 0.0}, {0.90, 0.020}, {1, 0.070}};
        f.noseTop = 0.030; f.noseFace = 0.74; f.noseBow = 0.080; f.noseEdge = 1.0;
        f.tail = {{0, 0.075}, {0.32, 0.012}, {0.5, 0.030}, {0.8, 0.014}, {1, 0.0}}; f.tailTop = 0.020; f.tailFace = 0.84; f.tailBow = 0.050;
        f.hoodCrown = 0.036; f.bulge = 0.024; f.undercut = 0.060; f.shoulderR = 0.032; f.flareF = 0.026; f.flareR = 0.040; f.archWf = 0.15; f.archWr = 0.26;
        f.line = 0.90; f.swage = 0.60; f.crease = 0.22; f.cPillar = 0.40; f.dloLean = 0.40;
    });
    def(21, "Doksanlar spor coupé", BodyStyle::fastback_gt, [](Form& f) {
        f.tailShelf = 0.030; f.tailCove = 0.016;
        f.L = 4.514; f.W = 1.7669; f.H = 1.3129; f.WB = 2.550; f.FOH = 0.955;
        f.rf = 0.322; f.rr = 0.326; f.wf = 0.235; f.wr = 0.255; f.rimf = 0.68; f.rimr = 0.68; f.gap = 0.028; f.sill = 0.15; f.chin = 0.17; f.tailBot = 0.30;
        f.shoulder = {{-0.955, 0.580}, {-0.65, 0.710}, {-0.3, 0.810}, {0.05, 0.850}, {0.55, 0.850}, {1.2, 0.850}, {1.85, 0.892}, {2.45, 0.955}, {2.85, 0.965}, {3.25, 0.950}, {3.559, 0.930}};
        f.valley = {{-0.9, 0.0}, {-0.35, 0.026}, {0.1, 0.032}, {0.6, 0.008}, {1.5, 0.0}, {2.5, 0.045}, {3.1, 0.020}, {3.559, 0.004}};
        f.plan = {{-0.55, 0.080}, {0.0, 0.020}, {0.5, 0.026}, {1.25, 0.040}, {1.9, 0.020}, {2.52, 0.0}, {3.0, 0.046}};
        f.cowl = 0.510; f.hdr = 1.220; f.rhdr = 1.980; f.blb = 3.020; f.wsBow = 0.018; f.bkBow = 0.030; f.roofArc = 0.052; f.peak = 0.090; f.kRhdr = 0.325; f.kHdr = 0.140; f.roofCrown = 0.050; f.kRail = 0.075;
        f.tumble = 27; f.taperF = 0.055; f.taperR = 0.11; f.deckInset = 0.13;
        f.nose = {{0, 0.080}, {0.22, 0.015}, {0.42, 0.0}, {0.64, 0.030}, {0.85, 0.110}, {1, 0.205}};
        f.noseTop = 0.045; f.noseFace = 0.54; f.noseBow = 0.145; f.noseEdge = 0.40;
        f.tail = {{0, 0.080}, {0.32, 0.012}, {0.55, 0.0}, {0.8, 0.014}, {1, 0.030}}; f.tailTop = 0.036; f.tailFace = 0.64; f.tailBow = 0.110;
        f.hoodCrown = 0.042; f.deckCrown = 0.032; f.bulge = 0.036; f.undercut = 0.060; f.shoulderR = 0.048; f.flareF = 0.022; f.flareR = 0.034; f.archWf = 0.22; f.archWr = 0.32; f.lip = 0.002;
        f.line = 0; f.swage = 0.25; f.crease = 0.04; f.cPillar = 0.24; f.dloLean = 0.50;
    });
    def(22, "Akışkan hiper spor", BodyStyle::supercar, [](Form& f) {
        f.tailShelf = 0.044; f.tailCove = 0.024;
        f.L = 4.588; f.W = 1.9192; f.H = 1.2131; f.WB = 2.670; f.FOH = 1.060;
        f.rf = 0.340; f.rr = 0.356; f.wf = 0.245; f.wr = 0.325; f.rimf = 0.755; f.rimr = 0.755; f.gap = 0.026; f.sill = 0.115; f.chin = 0.12; f.tailBot = 0.31;
        f.shoulder = {{-1.06, 0.470}, {-0.78, 0.630}, {-0.42, 0.780}, {-0.02, 0.850}, {0.40, 0.820}, {0.95, 0.785}, {1.6, 0.830}, {2.25, 0.945}, {2.68, 0.975}, {3.10, 0.930}, {3.528, 0.865}};
        f.valley = {{-1.0, 0.0}, {-0.5, 0.080}, {0.0, 0.115}, {0.45, 0.050}, {1.4, 0.0}, {2.6, 0.070}, {3.2, 0.030}, {3.528, 0.006}};
        f.plan = {{-0.64, 0.110}, {0.0, 0.032}, {0.5, 0.050}, {1.2, 0.070}, {1.8, 0.030}, {2.65, 0.0}, {3.2, 0.050}};
        f.cowl = 0.12; f.hdr = 1.10; f.rhdr = 1.56; f.blb = 3.02; f.wsBow = 0.032; f.bkBow = 0.030; f.roofArc = 0.055; f.kRhdr = 0.34; f.kHdr = 0.16; f.roofCrown = 0.050; f.kRail = 0.08;
        f.tumble = 32; f.taperF = 0.11; f.taperR = 0.16; f.deckInset = 0.17;
        f.nose = {{0, 0.090}, {0.18, 0.020}, {0.36, 0.0}, {0.56, 0.040}, {0.78, 0.150}, {1, 0.310}};
        f.noseTop = 0.030; f.noseChin = 0.030; f.noseFace = 0.54; f.noseBow = 0.180; f.noseEdge = 0.6;
        f.tail = {{0, 0.120}, {0.35, 0.040}, {0.60, 0.006}, {0.82, 0.0}, {1, 0.020}}; f.tailTop = 0.022; f.tailFace = 0.76; f.tailBow = 0.090;
        f.hoodCrown = 0.030; f.deckCrown = 0.024; f.bulge = 0.034; f.undercut = 0.066; f.shoulderR = 0.046; f.flareF = 0.032; f.flareR = 0.054; f.archWf = 0.24; f.archWr = 0.36;
        f.line = 0.10; f.swage = 0.60; f.crease = 0.06; f.cPillar = 0.40; f.dloLean = 0.3;
    });
    return F;
}
const std::vector<Form>& forms() { static const std::vector<Form> F = makeForms(); return F; }

double at(const P& p, double x) {
    if (x <= p.front()[0]) return p.front()[1];
    for (size_t i = 1; i < p.size(); ++i) if (x <= p[i][0]) return p[i - 1][1] + (p[i][1] - p[i - 1][1]) * (x - p[i - 1][0]) / (p[i][0] - p[i - 1][0]);
    return p.back()[1];
}
double soft01(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
}  // namespace

int formCount() { return FORM_COUNT; }
const char* const* formNames() {
    static const std::vector<const char*> n = [] { std::vector<const char*> v; for (auto& f : forms()) v.push_back(f.name); return v; }();
    return n.data();
}
int formStyle(int i) { return i > 0 && i < FORM_COUNT ? int(forms()[size_t(i)].style) + 1 : 0; }

namespace {
// Two forms in one: every curve is compared at the same share of front overhang, wheelbase and rear overhang.
Form mixed(const Form& a, const Form& b, double t) {
    if (t <= 0) return a;
    Form f = a; auto k = [&](double x, double y) { return x + (y - x) * t; };
    static double Form::* const num[] = {&Form::L, &Form::W, &Form::H, &Form::WB, &Form::FOH, &Form::rf, &Form::rr, &Form::wf, &Form::wr, &Form::rimf, &Form::rimr, &Form::gap, &Form::sill, &Form::chin, &Form::tailBot,
        &Form::wsBow, &Form::bkBow, &Form::roofArc, &Form::peak, &Form::kHdr, &Form::kRhdr, &Form::kRail, &Form::rail, &Form::tumble, &Form::roofCrown, &Form::wallCurv, &Form::cowlInset, &Form::deckInset, &Form::taperF, &Form::taperR, &Form::wsWrap, &Form::bkWrap,
        &Form::noseTop, &Form::noseChin, &Form::noseFace, &Form::noseBow, &Form::prow, &Form::prowW, &Form::noseEdge, &Form::tailTop, &Form::tailChin, &Form::tailFace, &Form::tailBow, &Form::hoodCrown, &Form::deckCrown, &Form::bulge, &Form::undercut, &Form::shoulderR, &Form::waist,
        &Form::flareF, &Form::flareR, &Form::archWf, &Form::archWr, &Form::trap, &Form::lip, &Form::blister, &Form::line, &Form::swage, &Form::crease, &Form::cPillar, &Form::dloLean, &Form::ledge, &Form::tailShelf, &Form::tailCove};
    for (auto m : num) f.*m = k(a.*m, b.*m);
    for (auto m : {&Form::trackF, &Form::trackR}) f.*m = a.*m > 0 && b.*m > 0 ? k(a.*m, b.*m) : -1;      // a track only where both forms have one
    auto real = [](const Form& q, double u) { return u < 0 ? u * q.FOH : u < 1 ? u * q.WB : q.WB + (u - 1) * (q.L - q.WB - q.FOH); };      // -1 nose, 0 and 1 axles, 2 tail
    auto share = [](const Form& q, double s) { return s < 0 ? s / q.FOH : s < q.WB ? s / q.WB : 1 + (s - q.WB) / (q.L - q.WB - q.FOH); };
    for (auto m : {&Form::cowl, &Form::hdr, &Form::rhdr, &Form::blb}) f.*m = real(f, k(share(a, a.*m), share(b, b.*m)));
    auto along = [&](const P& p, const P& q) {
        std::vector<double> px, py, qx, qy; for (auto& v : p) { px.push_back(v[0]); py.push_back(v[1]); } for (auto& v : q) { qx.push_back(v[0]); qy.push_back(v[1]); }
        const gen::Pchip A(px, py), B(qx, qy); P o;
        for (int i = 0; i <= 36; ++i) { const double u = -1.0 + 3.0 * i / 36; auto in = [](const std::vector<double>& x, double v) { return std::max(x.front(), std::min(x.back(), v)); }; o.push_back({real(f, u), k(A(in(px, real(a, u))), B(in(qx, real(b, u))))}); }
        return o;
    };
    f.shoulder = along(a.shoulder, b.shoulder); f.valley = along(a.valley, b.valley); f.plan = along(a.plan, b.plan);
    auto face = [&](const P& p, const P& q) { P o; for (int i = 0; i <= 20; ++i) { const double y = i / 20.0; o.push_back({y, k(at(p, y), at(q, y))}); } return o; };
    f.nose = face(a.nose, b.nose); f.tail = face(a.tail, b.tail);
    return f;
}
Form formOf(const Spec& s) {
    const Form& a = forms()[size_t(s.geti(P_FORM))]; const int b = s.geti(P_FORM_B);
    return b > 0 && b < FORM_COUNT && b != s.geti(P_FORM) ? mixed(a, forms()[size_t(b)], s.get(P_FORM_MIX)) : a;
}
Archetype archetypeOf(const Form& f, int* donor) {
    int D = 0; Archetype a = gen::style_template(f.style, &D);
    a.name = f.name;
    a.L = f.L; a.W = f.W; a.H = f.H; a.WB = f.WB; a.FOH = f.FOH;
    a.tyre_r_f = f.rf; a.tyre_r_r = f.rr; a.tyre_w_f = f.wf; a.tyre_w_r = f.wr; a.rim_r_f = f.rf * f.rimf; a.rim_r_r = f.rr * f.rimr;
    a.arch_gap_f = a.arch_gap_r = f.gap; a.sill_y = f.sill; a.tail_bot_y = f.tailBot;
    const double belt = at(f.shoulder, 0.5 * (f.cowl + f.hdr)) + f.ledge;
    a.belt_f_y = a.cowl_y = belt; a.belt_r_y = at(f.shoulder, std::min(f.blb, f.WB)) + f.ledge;
    a.hood_front_y = f.shoulder.front()[1]; a.nose_tip_y = a.hood_front_y;
    a.deck_front_y = at(f.shoulder, f.blb); a.deck_tip_y = f.shoulder.back()[1];
    a.dash_to_axle = f.cowl; a.ws_len = f.hdr - f.cowl; a.roof_len = f.rhdr - f.hdr; a.rw_len = f.blb - f.rhdr;
    a.roof_crown = f.roofCrown; a.flare_f = f.flareF; a.flare_r = f.flareR; a.waist_tuck = f.waist; a.undercut = f.undercut; a.catwalk = f.shoulderR;
    a.arch_trap = f.trap; a.cladding = f.cladding;
    a.nose_curve = f.noseBow / 0.55; a.tail_curve = f.tailBow / 0.40;
    if (donor) *donor = D;
    return a;
}
}  // namespace
Archetype formArchetype(const Spec& s, int* donor) { return archetypeOf(formOf(s), donor); }

float formArchGap(const Spec& s) {
    const int a = s.geti(P_FORM), b = s.geti(P_FORM_B);
    if (a <= 0 || a >= FORM_COUNT) return 0;
    const double gap = forms()[size_t(a)].gap;
    return float(b > 0 && b < FORM_COUNT ? gap + (forms()[size_t(b)].gap - gap) * s.get(P_FORM_MIX) : gap);
}

void applyForm(Design& d, const Archetype& cfg, const Spec& sp) {
    const Form f = formOf(sp); const Archetype base = archetypeOf(f, nullptr);
    auto g = [&](int p) { return double(sp.get(p)); };
    d.form = true;
    // ---- lengthwise: the three stretches between nose, axles and tail follow their own sliders
    const double kf = d.FOH / f.FOH, kw = d.WB / f.WB, kr = d.ROH / (f.L - f.WB - f.FOH);
    auto Z = [&](double s) { return d.zF - (s < 0 ? s * kf : s < f.WB ? s * kw : d.WB + (s - f.WB) * kr); };
    // ---- heights: what the sliders did to the archetype, spread over the car
    const double dNose = cfg.hood_front_y - base.hood_front_y, dBeltF = cfg.belt_f_y - base.belt_f_y, dBeltR = cfg.belt_r_y - base.belt_r_y, dTail = cfg.deck_tip_y - base.deck_tip_y;
    auto dy = [&](double s) {
        const double n = soft01((0.35 - s) / (0.35 + f.FOH)), t = soft01((s - f.WB + 0.35) / (f.L - f.FOH - f.WB + 0.35)), m = soft01(s / f.WB);
        const double mid = dBeltF + (dBeltR - dBeltF) * m;
        return mid + (dNose - dBeltF) * n + (dTail - dBeltR) * t;
    };
    const double sEnd = f.L - f.FOH;
    std::vector<double> zs, ys;
    auto lay = [&](const P& p, double k, bool heights) {
        zs.clear(); ys.clear();
        std::vector<double> s; for (auto& q : p) s.push_back(q[0]);
        for (size_t i = p.size(); i-- > 0;) { zs.push_back(Z(p[i][0])); ys.push_back(k * p[i][1] + (heights ? dy(p[i][0]) : 0.0)); }
    };
    lay(f.shoulder, 1.0, true);
    d.f_shoulder.build(zs, ys, 0.085, 480);
    lay(f.valley, 1.0, false);
    { const double kF = 1.0 + 0.9 * g(P_FENDER_F), kR = 1.0 + 0.9 * g(P_FENDER_R);
      for (size_t i = 0; i < zs.size(); ++i) { const double s = d.zF - zs[i], t = soft01(s / d.WB); ys[i] = ys[i] * (kF + (kR - kF) * t) + (0.035 * g(P_FENDER_F) * std::exp(-s * s / 0.16) + 0.030 * g(P_FENDER_R) * std::exp(-(s - d.WB) * (s - d.WB) / 0.18)); } }
    d.f_valley.build(zs, ys, 0.10, 480);
    {   // the shoulder keeps clear of both wheel openings whatever the sliders did
        const double q = 2.0 + 1.4 * d.arch_trap;
        for (int a = 0; a < 2; ++a) {
            const double zh = a ? d.zR : d.zF, r = a ? d.rr : d.rf, R = a ? d.Rar : d.Raf; double lack = 0;
            for (int k = -20; k <= 20; ++k) {
                const double u = k / 20.0, arch = r + R * std::pow(std::max(0.0, 1 - std::pow(std::fabs(u), q)), 1 / q);
                // The liner also passes under the low centre of a scalloped bonnet.
                const double z = zh + u * R;
                const double crown = std::max(0.052, d.bumpTravel(a) - (R-r) + 0.032);
                lack = std::max(lack, arch + crown + std::max(0.0, d.f_valley.at(z) - 0.015) - d.f_shoulder.at(z));
            }
            if (lack > 0) for (size_t i = 0; i < d.f_shoulder.v.size(); ++i) { const double u = (d.f_shoulder.x0 + d.f_shoulder.step * double(i) - zh) / 0.62; d.f_shoulder.v[i] += 1.12 * lack * std::exp(-u * u * u * u); }
        }
    }
    {   // a nose needs a face for lamps and bumper: the nose slider cannot press it flat
        const double lack = f.chin + 0.5 * (d.y_sill - base.sill_y) + 0.30 - d.f_shoulder.at(d.z_nose);
        if (lack > 0) for (size_t i = 0; i < d.f_shoulder.v.size(); ++i) d.f_shoulder.v[i] += lack * soft01((d.f_shoulder.x0 + d.f_shoulder.step * double(i) - d.zF + 0.35) / (d.FOH + 0.35));
    }
    {
        P p = f.plan; for (auto& q : p) q[1] = d.w_base - q[1] * (q[0] < 0 ? 1.0 - 0.8 * g(P_NOSE_W) + 0.7 * g(P_PLAN_TAPER) : q[0] > f.WB ? 1.0 - 0.8 * g(P_TAIL_W) + 0.7 * g(P_PLAN_TAPER) : 1.0 + 0.8 * g(P_SCULPT));
        lay(p, 1.0, false); d.f_plan.build(zs, ys, 0.11, 480);
    }
    // ---- glasshouse
    const double dash = cfg.dash_to_axle - base.dash_to_axle, wsk = cfg.ws_len / base.ws_len, rwk = cfg.rw_len / base.rw_len;
    d.z_cowl = Z(f.cowl) - dash;
    d.z_blb = std::max(d.z_tail + 0.06, Z(f.blb) + 0.10 * g(P_DECK_LEN));
    if (d.open_bed) {
        // Resolve placed the cut using the generic pickup. Keep it behind
        // the actual rear screen, including wheelbase and deck edits.
        d.z_split = d.z_blb - 0.075;
        d.z_bed = d.z_split - 0.045;
    }
    const double ws = Z(f.cowl) - Z(f.hdr), rw = Z(f.rhdr) - Z(f.blb), up = 1.0 + 0.0 * ws;
    d.z_hdr = d.z_cowl - ws * wsk * up;
    d.z_rhdr = d.z_blb + rw * rwk;
    {   // The roof keeps the length the form gives it, within a sixth or so: windscreen, pillar and deck sliders that
        // add up the same way, or a second form mixed in, used to leave a little bubble of a cabin on a long body (or
        // a roof that ran on past the car's middle), which reads as a cartoon.
        const double ref = (Z(f.hdr) - Z(f.rhdr)), lo = 0.84 * ref, hi = 1.22 * ref, have = d.z_hdr - d.z_rhdr;
        if (ref > 0.3 && (have < lo || have > hi)) {
            const double want = std::max(lo, std::min(hi, have)), dd = 0.5 * (want - have);
            d.z_hdr += dd; d.z_rhdr = std::max(d.z_blb + 0.02, d.z_rhdr - dd);
        }
    }
    if (d.z_hdr - d.z_rhdr < 0.26) { const double m = 0.5 * (d.z_hdr + d.z_rhdr); d.z_hdr = m + 0.13; d.z_rhdr = m - 0.13; }
    d.roof_len = d.z_hdr - d.z_rhdr;
    d.H_roof = d.H;
    d.hood_crown = f.hoodCrown * (1.0 - 0.3 * std::max(0.0, g(P_BOX)) + 0.25 * std::max(0.0, -g(P_BOX))); d.deck_crown = f.deckCrown;
    d.hood_dome = std::max(0.0, 0.006 + 0.014 * g(P_HOOD_DOME));
    d.d_ledge = f.ledge;
    const auto skin = [&](double z, double crown) { return d.f_shoulder.at(z) + crown - d.f_valley.at(z); };
    d.y_cowl = skin(d.z_cowl, d.hood_crown) - 0.028;
    d.y_blb = skin(d.z_blb, d.deck_crown) + (d.is_hatch ? 0.004 : 0.0);
    d.ws_rake = std::atan2(d.z_cowl - d.z_hdr, std::max(0.10, d.H - d.y_cowl)) * 180 / kPi;
    d.bl_rake = std::max(1.5, std::atan2(d.z_rhdr - d.z_blb, std::max(0.10, d.H - d.y_blb)) * 180 / kPi);
    d.y_belt_f = d.f_shoulder.at(0.5 * (d.z_cowl + d.z_hdr)) + d.d_ledge; d.y_belt_r = d.f_shoulder.at(std::max(d.z_blb, d.zR)) + d.d_ledge;
    d.y_tt = d.f_shoulder.at(d.z_rc); d.y_hf = d.f_shoulder.at(d.z_nose);
    d.y_chin = f.chin + 0.5 * (d.y_sill - base.sill_y);
    const double box = g(P_BOX), round = 1.0 - 0.45 * std::max(0.0, box) + 0.35 * std::max(0.0, -box);
    d.ws_bow = f.wsBow; d.bk_bow = f.bkBow; d.roof_arc = f.roofArc * (1.0 + 0.7 * g(P_ROOF_CROWN)); d.roof_peak = f.peak;
    d.k_hdr = f.kHdr * round; d.k_rhdr = std::max(0.05, std::min(f.kRhdr * round, 0.60 * d.roof_len)); d.k_rail = f.kRail * round; d.rail = f.rail;
    if (f.style == BodyStyle::van || f.style == BodyStyle::offroad || d.open_bed)
        d.rail = std::max(d.rail, std::clamp(0.135 * (d.H - d.y_belt_f), 0.068, 0.115));
    d.tumble = std::max(3.0, f.tumble + 7.0 * g(P_TUMBLE)); d.roof_crown = std::max(0.012, f.roofCrown * round + 0.012 * g(P_ROOF_CROWN)); d.wall_curv = f.wallCurv;
    d.cowl_inset = f.cowlInset; d.deck_inset = f.deckInset; d.gh_taper_f = f.taperF; d.gh_taper_r = f.taperR; d.ws_wrap = f.wsWrap; d.bk_wrap = f.bkWrap;
    // ---- nose and tail
    auto face = [&](gen::FormCurve& c, const P& p, double lean, double chin) {
        std::vector<double> x, y; for (auto& q : p) { x.push_back(q[0]); const double lo = std::max(0.0, 1 - q[0] / 0.35), hi = q[0]; y.push_back(std::max(0.0, q[1] + lean * hi * hi + chin * lo * lo)); }
        c.build(x, y, 0.035, 200);
    };
    face(d.f_nose, f.nose, 0.10 * g(P_NOSE_RAKE), 0.05 * g(P_CHIN)); face(d.f_tail, f.tail, 0.07 * g(P_TAIL_RAKE), 0.04 * g(P_CHIN));
    d.r_top_f = f.noseTop * round; d.r_chin = f.noseChin; d.front_face = std::min(0.95, f.noseFace + 0.12 * std::max(0.0, box) - 0.10 * std::max(0.0, -box));
    d.bow_f = std::max(0.010, f.noseBow * (1.0 - 0.4 * std::max(0.0, box)) + 0.07 * g(P_NOSE_CURVE)); d.prow = f.prow; d.prow_w = f.prowW;
    d.nose_edge = std::max(0.0, std::min(1.0, f.noseEdge + 0.5 * g(P_NOSE_EDGE)));
    d.r_top_r = f.tailTop * round; d.r_val = f.tailChin; d.rear_face = f.tailFace; d.bow_r = std::max(0.008, f.tailBow + (d.gate_rear ? 0.03 : 0.06) * g(P_TAIL_CURVE));
    switch (sp.geti(P_NOSE_FORM)) {       // a nose of another build on the same car
        case 1: d.prow = 0.050; d.prow_w = 0.56; break;
        case 2: for (size_t i = 0; i < d.f_nose.v.size(); ++i) { const double t = double(i) / double(d.f_nose.v.size() - 1); d.f_nose.v[i] = 0.10 * (1 - t) * (1 - t) + 0.02 * t * t * t; } d.nose_edge = 1; d.r_top_f = 0.026; break;
        case 3: d.front_face = std::min(d.front_face, 0.50); d.bow_f = std::max(d.bow_f, 0.17); d.prow = 0.020; d.prow_w = 0.95; break;
        case 4: d.front_face = std::max(d.front_face, 0.82); d.bow_f = std::min(d.bow_f, 0.045); break;
        case 5: d.front_face = std::min(d.front_face, 0.48); d.bow_f = std::max(d.bow_f, 0.15); d.r_top_f = std::max(d.r_top_f, 0.075); break;
        default: break;
    }
    // ---- flanks
    d.blister = std::max(0.0, std::min(1.0, f.blister - 0.4 * g(P_ARCH_SPREAD)));
    d.side_bulge = f.bulge * (1.0 - 0.5 * std::max(0.0, box)); d.undercut = f.undercut; d.r_top = std::max(0.018, f.shoulderR * round + 0.010 * g(P_SHOULDER));
    d.arch_wf = std::max(0.045, f.archWf * (1.0 + 0.6 * g(P_ARCH_SPREAD))); d.arch_wr = std::max(0.045, f.archWr * (1.0 + 0.6 * g(P_ARCH_SPREAD)));
    d.arch_lip = std::max(0.0, f.lip + 0.0045 * g(P_ARCH_LIP));
    d.flare_f = std::max(0.0, f.flareF + 0.025 * g(P_FLARE_F)); d.flare_r = std::max(0.0, f.flareR + 0.030 * g(P_FLARE_R));
    d.line = std::max(0.0, f.line + 0.8 * g(P_CREASE)); d.swage = std::max(0.0, f.swage + 0.8 * g(P_SWAGE)); d.crease = std::max(0.0, f.crease * (1.0 + 0.8 * g(P_CREASE)));
    d.c_pillar = std::max(0.02, f.cPillar + 0.16 * g(P_CPILLAR)); d.dlo_lean = f.dloLean + 0.7 * g(P_DLO_KICK);
    d.fender_f = d.fender_r = 0;
    d.ledge_end = d.is_hatch && !d.gate_rear ? d.zR - 0.05 : -1e9;
    d.track_f = f.trackF > 0 ? f.trackF * d.W / f.W : 0; d.track_r = f.trackR > 0 ? f.trackR * d.W / f.W : 0;
    {   // the worked tail: what the style's own cars have, unless the form says otherwise; the bumper face slider works it harder or softer
        double sh = 0.026, cv = 0.014;
        switch (f.style) {
            case BodyStyle::supercar: sh = 0.040; cv = 0.022; break;
            case BodyStyle::fastback_gt: sh = 0.034; cv = 0.020; break;
            case BodyStyle::fastback: sh = 0.030; cv = 0.016; break;
            case BodyStyle::rear_engine: sh = 0.032; cv = 0.016; break;
            case BodyStyle::hatch: sh = 0.020; cv = 0.010; break;
            case BodyStyle::suv: sh = 0.018; cv = 0.008; break;
            case BodyStyle::wagon: case BodyStyle::van: case BodyStyle::pickup: sh = 0.010; cv = 0.0; break;
            case BodyStyle::offroad: sh = 0.006; cv = 0.0; break;
            default: break;
        }
        if (f.tailShelf >= 0) sh = f.tailShelf;
        if (f.tailCove >= 0) cv = f.tailCove;
        const double k = 0.6 + 0.6 * std::max(0.0, std::min(1.0, d.face));
        d.tail_shelf = sh * k; d.tail_cove = cv * k;
    }
}
}  // namespace vg
