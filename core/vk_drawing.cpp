// vk_drawing.cpp - reads a car drawn as text (see vk_drawing.h). One statement a line, words separated by blanks, # starts a
// comment. Points are written x,y. Every statement:
//   set ID VALUE ...                       numbers of the recipe by their id (vk_spec.cpp); a choice takes its number
//   form N                                 starts from the lines of a form of the table (vk_form.cpp); then
//   f NAME VALUE ...                       measures of the body lines (struct Form)
//   style NAME                             sedan fastback muscle supercar hatch suv offroad rear wagon van pickup
//   curve shoulder|valley|plan|nose|tail x,y ...
//   grille none
//   grille HALFWIDTH HEIGHT Y PATTERN FRAME FRAMEWIDTH PITCH BAR bright|dark DEPTH      metres; Y: height of its middle
//   mouth RADIUS x,y ...                   an opening of the grille, -1..1, counter-clockwise; o N RADIUS: an oval
//   front|rear BAND LIP DARKY DARKX BEVEL BEVELDEPTH     begins the drawing of a bumper; band 0 cover, 1 separate bar, -1 as the style
//   plate Y / seam Y                       height of its number plate; of the seam above its cover (metres)
//   hole ZONE PATTERN FRAME MAT RADIUS FRAMEWIDTH PITCH BAR bright|dark DEPTH x,y ...   zone: mid side (shares) midm sidem (metres)
//   round ZONE PATTERN FRAME MAT FRAMEWIDTH bright|dark DEPTH X Y RADIUS
//   strip Y H T MAT PHI
//   relief ZONE RADIUS DEPTH WALL RUN FROM LEN MAT END x,y ...
//   lamp FAMILY FINISH LED TINT FRIT DEPTH SWEEP CURVE   begins the headlamp; family by its id (vk_lamp.cpp)
//   lshape ID VALUE ...  /  lline x,y ...  shape of the family, or a free outline (family serbest), metres
//   lbezel smooth|steps|fine|upright       how its inner mask is moulded
//   lgroup TYPE FUNC LAYOUT COUNT ROWS STYLE POD START END OFFSET SIZE ANGLE INSET
//   lampat X Y W H TILT                    where it sits in the front view, metres and degrees
//   lampedge GAP                           ... moved up or down until its outline is this far below the bonnet's edge (metres)
//   lampbay U0 U1 V0 V1  /  grillebay HALF V0 V1         stretch of the face that may be cut open for them
//   tail IN WRAP H Y TRIM LENS [across] [tall] [roundw W]  begins the tail lamp; IN share of the half width, Y height of its middle
//   unit LENS TRAY x,y,r ...  /  disc LENS TRAY x y r
//   bar|loop|pipe|ring|dot|block|fin ...   lights of the unit: bar MAT W x,y ..  ring MAT x y r w  dot MAT x y r  block MAT x0 x1 y0 y1
//   badge NAME / letters WORDS / aerial fin|rod|none / tyre plain|white|letters|line|gravel      the maker's mark, the name on the tail, the aerial (vk_trim.cpp)
//   add WORD ...                           parts bolted on (vk_extras.cpp); clear parts|grille|front|rear|tail forgets what came before
#include "vk_drawing.h"
#include "vk_form.h"
#include "vk_openings.h"
#include "vk_lamp.h"
#include <cstring>
#include <map>
#include <sstream>

namespace vg {
namespace {
using Words = std::vector<std::string>;
const std::map<std::string, double Form::*>& measures() {
    static const std::map<std::string, double Form::*> m = {
#define M(x) {#x, &Form::x}
        M(L), M(W), M(H), M(WB), M(FOH), M(rf), M(rr), M(wf), M(wr), M(rimf), M(rimr), M(gap), M(sill), M(chin), M(tailBot), M(cowl), M(hdr), M(rhdr), M(blb),
        M(wsBow), M(bkBow), M(roofArc), M(peak), M(kHdr), M(kRhdr), M(kRail), M(rail), M(tumble), M(roofCrown), M(wallCurv), M(cowlInset), M(deckInset), M(taperF), M(taperR), M(wsWrap), M(bkWrap),
        M(noseTop), M(noseChin), M(noseFace), M(noseBow), M(prow), M(prowW), M(noseEdge), M(tailTop), M(tailChin), M(tailFace), M(tailBow), M(hoodCrown), M(deckCrown), M(bulge), M(undercut),
        M(shoulderR), M(waist), M(flareF), M(flareR), M(archWf), M(archWr), M(trap), M(lip), M(blister), M(line), M(swage), M(crease), M(cPillar), M(dloLean), M(ledge), M(trackF), M(trackR), M(tailShelf), M(tailCove), M(hoodRun)
#undef M
    };
    return m;
}
int word(const std::map<std::string, int>& m, const std::string& w, const char* what) {
    auto it = m.find(w);
    if (it != m.end()) return it->second;
    try { size_t n = 0; const int v = std::stoi(w, &n); if (n == w.size()) return v; } catch (...) {}
    throw std::runtime_error(std::string(what) + " '" + w + "'?");
}
const std::map<std::string, int> kStyle = {{"sedan", 0}, {"fastback", 1}, {"muscle", 2}, {"supercar", 3}, {"hatch", 4}, {"suv", 5}, {"offroad", 6}, {"rear", 7}, {"wagon", 8}, {"van", 9}, {"pickup", 10}};
const std::map<std::string, int> kPattern = {{"horiz", op::PT_HORIZ}, {"vert", op::PT_VERT}, {"hex", op::PT_HEX}, {"diamond", op::PT_DIAMOND}, {"dots", op::PT_DOTS}, {"vbars", op::PT_VBARS}, {"cross", op::PT_CROSS}, {"wings", op::PT_WINGS},
    {"none", op::PT_NONE}, {"fins", op::PT_FINS}, {"pipe", op::PT_PIPE}, {"fog", op::PT_FOG}, {"reflector", op::PT_REFLECTOR}, {"blades", op::PT_BLADES}, {"grid", op::PT_GRID}};
const std::map<std::string, int> kFrame = {{"bright", op::FR_BRIGHT}, {"gloss", op::FR_GLOSS}, {"satin", op::FR_SATIN}, {"light", op::FR_LIGHT}, {"paint", op::FR_PAINT}};
const std::map<std::string, int> kMat = {{"frame", op::G_FRAME}, {"mesh", op::G_BLACK}, {"liner", op::G_LINER}, {"paint", op::G_PAINT}, {"light", op::G_LIGHT}, {"trim", op::G_TRIM}, {"chrome", op::G_CHROME}, {"steel", op::G_STEEL}, {"red", op::G_RED}, {"none", -1}};
const std::map<std::string, int> kZone = {{"mid", 0}, {"side", 1}, {"midm", 2}, {"sidem", 3}};
const std::map<std::string, int> kLip = {{"none", 0}, {"thin", 1}, {"split", 2}, {"skid", 3}, {"rubber", 4}};
const std::map<std::string, int> kRun = {{"no", 0}, {"out", 1}, {"in", 2}, {"up", 3}, {"down", 4}};
const std::map<std::string, int> kFunc = {{"drl", LFN_DRL}, {"low", LFN_KISA}, {"high", LFN_UZUN}, {"both", LFN_KISA_UZUN}, {"turn", LFN_SINYAL}, {"dark", LFN_YOK}};
const std::map<std::string, int> kLayout = {{"line", LL_SIRA}, {"edge", LL_KENAR}, {"one", LL_TEK}};
const std::map<std::string, int> kPart = {{"projector", LP_PROJEKTOR}, {"bowl", LP_CANAK}, {"cell", LP_HUCRE}, {"matrix", LP_MATRIS}, {"led", LP_LED_NOKTA}, {"crystal", LP_KRISTAL}, {"chip", LP_CIP}, {"blade", LP_BICAK}, {"strip", LP_SERIT}, {"fin", LP_KANAT}, {"ring", LP_HALKA}};
const std::map<std::string, int> kBezel = {{"smooth", LBZ_DUZ}, {"steps", LBZ_BASAMAK}, {"fine", LBZ_INCE}, {"upright", LBZ_DIKEY}};
const std::map<std::string, int> kFinish = {{"gunmetal", 0}, {"black", 1}, {"darkchrome", 2}, {"titan", 3}, {"carbon", 4}, {"bronze", 5}, {"white", 6}, {"body", 7}};
const std::map<std::string, int> kLed = {{"cold", 0}, {"neutral", 1}, {"warm", 2}};
const std::map<std::string, int> kTint = {{"clear", 0}, {"smoke", 1}, {"dark", 2}};
const std::map<std::string, int> kTail = {{"red", 0}, {"clear", 1}, {"smoke", 2}, {"frame", 3}, {"tray", 4}, {"chrome", 5}, {"light", 6}, {"brake", 7}, {"reflect", 8}, {"amber", 9}, {"white", 10}};
const std::map<std::string, int> kExtra = {{"pod", DrawnExtra::Pod}, {"bezel", DrawnExtra::Bezel}, {"trace", DrawnExtra::Trace}, {"patch", DrawnExtra::Patch}, {"louvres", DrawnExtra::Louvres}, {"scoop", DrawnExtra::Scoop}, {"wing", DrawnExtra::Wing},
    {"flaps", DrawnExtra::Flaps}, {"guard", DrawnExtra::Guard}, {"exhaust", DrawnExtra::Exhaust}, {"fin", DrawnExtra::Fin}, {"canard", DrawnExtra::Canard}, {"strakes", DrawnExtra::Strakes}, {"skirt", DrawnExtra::Skirt}, {"load", DrawnExtra::Load},
    {"snorkel", DrawnExtra::Snorkel}, {"hooks", DrawnExtra::Hooks}};

double num(const std::string& w) {
    size_t n = 0; double v = 0;
    try { v = std::stod(w, &n); } catch (...) { n = 0; }
    if (!n || n != w.size()) throw std::runtime_error("number '" + w + "'?");
    return v;
}
std::vector<double> tuple(const std::string& w) { std::vector<double> o; std::istringstream s(w); std::string p; while (std::getline(s, p, ',')) o.push_back(num(p)); return o; }
struct Line {
    const Words& w; size_t i = 1;
    bool more() const { return i < w.size(); }
    const std::string& next() { if (!more()) throw std::runtime_error("something is missing at the end"); return w[i++]; }
    double n() { return num(next()); }
    float f() { return float(n()); }
    std::vector<Point2> points() { std::vector<Point2> o; while (more()) { auto t = tuple(next()); if (t.size() != 2) throw std::runtime_error("x,y"); o.push_back({float(t[0]), float(t[1])}); } return o; }
};
bool bright(const std::string& w) { if (w == "bright") return true; if (w == "dark") return false; throw std::runtime_error("bright or dark, not '" + w + "'"); }
std::vector<Point2> ccw(std::vector<Point2> c) {
    double a = 0; for (size_t i = 0; i < c.size(); ++i) { const auto &p = c[i], &q = c[(i + 1) % c.size()]; a += p[0] * q[1] - q[0] * p[1]; }
    if (a < 0) std::reverse(c.begin(), c.end());
    return c;
}
}  // namespace

bool readDrawing(const std::string& text, Spec& out, std::string* err) {
    auto D = std::make_shared<Drawing>();
    D->text = text;
    D->mark = 1469598103934665603ull;
    for (unsigned char c : text) D->mark = (D->mark ^ c) * 1099511628211ull;
    if (!D->mark) D->mark = 1;
    D->form.name = "Çizilmiş"; D->grille.name = D->front.name = D->rear.name = D->tail.name = "Çizilmiş";
    FasciaDesign* end = nullptr; LampSpec lamp; bool hasLamp = false;
    std::istringstream in(text); std::string row; int at = 0;
    try {
        while (std::getline(in, row)) {
            ++at;
            if (const size_t h = row.find('#'); h != std::string::npos) row.resize(h);
            Words w; { std::istringstream s(row); std::string x; while (s >> x) w.push_back(x); }
            if (w.empty()) continue;
            Line l{w}; const std::string& k = w[0];
            if (k == "set") while (l.more()) {
                const std::string& id = l.next(); int p = 0; while (p < P_COUNT && id != paramInfo(p).id) ++p;
                if (p == P_COUNT) throw std::runtime_error("no number is called '" + id + "'");
                const double v = l.n(); if (paramInfo(p).enumCount != 0) out.seti(p, int(v)); else out.set(p, float(v));
            }
            else if (k == "f") while (l.more()) {
                const std::string& id = l.next(); auto it = measures().find(id);
                if (it == measures().end()) throw std::runtime_error("no measure is called '" + id + "'");
                D->form.*it->second = l.n(); D->hasForm = true;
            }
            else if (k == "style") { const int s = word(kStyle, l.next(), "style"); D->form.style = gen::BodyStyle(s); out.seti(P_STYLE, s + 1); }
            else if (k == "form") { D->form = formAt(int(l.n())); D->hasForm = true; out.seti(P_STYLE, int(D->form.style) + 1); }
            else if (k == "keep") continue;      // for the reader of the pages: the recipe's own numbers stay below this drawing
            else if (k == "cladding") D->form.cladding = true;
            else if (k == "blind") D->form.blind = true;
            else if (k == "curve") {
                const std::string n = l.next(); Curve2 c; for (auto& q : l.points()) c.push_back({q[0], q[1]});
                for (size_t i = 1; i < c.size(); ++i) if (c[i][0] <= c[i - 1][0]) throw std::runtime_error("the points of a curve run upwards");
                if (c.size() < 2) throw std::runtime_error("a curve needs two points");
                (n == "shoulder" ? D->form.shoulder : n == "valley" ? D->form.valley : n == "plan" ? D->form.plan : n == "nose" ? D->form.nose : n == "tail" ? D->form.tail : throw std::runtime_error("curve '" + n + "'?")) = c;
            }
            else if (k == "grille") {
                D->hasGrille = true; auto& g = D->grille; g.o.clear(); g.metres = true;
                if (l.next() == "none") continue;
                g.w = float(num(w[1])); g.h = l.f(); g.y = l.f(); g.pattern = word(kPattern, l.next(), "pattern"); g.frame = word(kFrame, l.next(), "frame"); g.frameW = l.f(); g.pitch = l.f(); g.bar = l.f(); g.patBright = bright(l.next()); g.depth = l.f();
            }
            else if (k == "mouth") { const float r = l.f(); D->grille.o.push_back({ccw(l.points()), r}); }
            else if (k == "o") { const int n = int(l.n()); D->grille.o.push_back({op::oval(n), l.f()}); }
            else if (k == "front" || k == "rear") {
                end = k == "front" ? &D->front : &D->rear; (k == "front" ? D->hasFront : D->hasRear) = true; end->holes.clear(); end->strips.clear(); end->relief.clear();
                end->band = int(l.n()); end->lip = word(kLip, l.next(), "lip"); end->darkY = l.f(); end->darkX = l.f(); end->bevel = l.f(); end->bevelDepth = l.f();
            }
            else if (k == "seam" || k == "plate" || k == "hole" || k == "round" || k == "strip" || k == "relief") {
                if (!end) throw std::runtime_error("front or rear comes first");
                if (k == "plate") end->plateY = l.f();
                else if (k == "seam") end->seam = l.f();
                else if (k == "hole") {
                    FasciaHole h; h.zone = word(kZone, l.next(), "zone"); h.pattern = word(kPattern, l.next(), "pattern"); h.frame = word(kFrame, l.next(), "frame"); h.mat = word(kMat, l.next(), "material"); h.r = l.f(); h.frameW = l.f(); h.pitch = l.f(); h.bar = l.f();
                    h.bright = bright(l.next()); h.depth = l.f(); h.c = ccw(l.points()); if (h.c.size() < 3) throw std::runtime_error("an opening needs three points"); end->holes.push_back(h);
                }
                else if (k == "round") {
                    FasciaHole h; h.zone = word(kZone, l.next(), "zone"); h.pattern = word(kPattern, l.next(), "pattern"); h.frame = word(kFrame, l.next(), "frame"); h.mat = word(kMat, l.next(), "material"); h.r = -1; h.frameW = l.f(); h.pitch = 0.02f; h.bar = 0.004f;
                    h.bright = bright(l.next()); h.depth = l.f(); const float x = l.f(), y = l.f(), r = l.f(); h.c = {{x, y}, {r, 0}}; end->holes.push_back(h);
                }
                else if (k == "strip") { FasciaStrip s; s.y = l.f(); s.h = l.f(); s.t = l.f(); s.mat = word(kMat, l.next(), "material"); s.phi = l.f(); end->strips.push_back(s); }
                else { FasciaRelief r; r.zone = word(kZone, l.next(), "zone"); r.r = l.f(); r.depth = l.f(); r.wall = l.f(); r.run = word(kRun, l.next(), "run"); r.from = l.f(); r.len = l.f(); r.mat = word(kMat, l.next(), "material"); r.end = l.f(); r.c = ccw(l.points()); end->relief.push_back(r); }
            }
            else if (k == "lamp") {
                hasLamp = true; const std::string fam = l.next(); int f = 0; while (f < LF_COUNT && fam != lampFamilyId(f)) ++f;
                if (f == LF_COUNT) throw std::runtime_error("lamp family '" + fam + "'?");
                lamp = LampSpec(); lampDefaultShape(lamp, f); lamp.family = f; lamp.points.clear(); lamp.groups.clear();
                lamp.finish = word(kFinish, l.next(), "finish"); lamp.led = word(kLed, l.next(), "led"); lamp.tint = word(kTint, l.next(), "tint"); lamp.frit = l.f(); lamp.depth = l.f(); lamp.sweep = l.f(); lamp.vcurv = l.f();
            }
            else if (k == "lshape") while (l.more()) {
                const std::string id = l.next(); int p = 0; while (p < LS_COUNT && id != lampParamInfo(p).id) ++p;
                if (p == LS_COUNT) throw std::runtime_error("lamp shape '" + id + "'?"); lamp.shape[p] = l.f();
            }
            else if (k == "lbezel") lamp.bezel = word(kBezel, l.next(), "bezel");
            else if (k == "lline") lamp.points.push_back(ccw(l.points()));
            else if (k == "lgroup") {
                LampGroup g; g.type = word(kPart, l.next(), "part"); g.func = word(kFunc, l.next(), "function"); g.layout = word(kLayout, l.next(), "layout"); g.count = int(l.n()); g.rows = int(l.n()); g.style = int(l.n()); g.pod = int(l.n());
                g.start = l.f(); g.end = l.f(); g.offset = l.f(); g.size = l.f(); g.angle = l.f(); g.inset = l.f(); lamp.groups.push_back(g);
            }
            else if (k == "lampedge") D->lampEdge = l.f();
            else if (k == "lampat") { D->hasLampBox = true; for (float& v : D->lampBox) v = l.f(); }
            else if (k == "lampbay") { D->hasLampBay = true; for (float& v : D->lampBay) v = l.f(); }
            else if (k == "grillebay") { D->hasGrilleBay = true; for (float& v : D->grilleBay) v = l.f(); }
            else if (k == "tail") {
                D->hasTail = true; auto& t = D->tail; t.u.clear(); t.in = l.n(); t.wrap = l.n(); t.h = l.n(); t.y = l.n(); t.at = 0.6; t.trim = int(l.n()); t.lensLook = int(l.n());
                while (l.more()) { const auto& q = l.next(); if (q == "across") t.across = true; else if (q == "tall") t.tall = true; else if (q == "roundw") t.roundW = l.n(); else throw std::runtime_error("'" + q + "'?"); }
            }
            else if (k == "unit") { TailUnit u; u.lens = word(kTail, l.next(), "lens"); u.tray = word(kTail, l.next(), "tray"); while (l.more()) { auto t = tuple(l.next()); if (t.size() != 3) throw std::runtime_error("x,y,r"); u.o.push_back({t[0], t[1], t[2]}); } D->tail.u.push_back(u); }
            else if (k == "disc") { TailUnit u; u.round = true; u.lens = word(kTail, l.next(), "lens"); u.tray = word(kTail, l.next(), "tray"); const double x = l.n(), y = l.n(); u.o.push_back({x, y, l.n()}); D->tail.u.push_back(u); }
            else if (k == "bar" || k == "loop" || k == "pipe" || k == "ploop" || k == "ring" || k == "dot" || k == "block" || k == "fin") {
                if (D->tail.u.empty()) throw std::runtime_error("unit comes first");
                TailElement e; e.w = e.w2 = 0; e.mat = word(kTail, l.next(), "light");
                if (k == "block") { const double x0 = l.n(), x1 = l.n(), y0 = l.n(), y1 = l.n(); e.kind = 1; e.w = 0.006; e.p = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; }
                else if (k == "dot" || k == "ring") { const double x = l.n(), y = l.n(); e.p = {{x, y}}; e.kind = k == "dot" ? 2 : 3; e.w = l.n(); if (k == "ring") e.w2 = l.n(); }
                else { e.kind = k == "fin" ? 5 : k[0] == 'p' ? 4 : 0; e.closed = k == "loop" || k == "ploop"; e.w = l.n(); if (k == "fin") e.w2 = l.n(); for (auto& q : l.points()) e.p.push_back({q[0], q[1]}); }
                D->tail.u.back().el.push_back(e);
            }
            else if (k == "badge") D->badge = l.next();
            else if (k == "letters") { D->letters.clear(); while (l.more()) D->letters += (D->letters.empty() ? "" : " ") + l.next(); }
            else if (k == "tyre") { static const std::map<std::string, int> t = {{"plain", 0}, {"white", 1}, {"letters", 2}, {"line", 3}, {"gravel", 4}}; D->tyre = word(t, l.next(), "tyre"); }
            else if (k == "aerial") { const auto& q = l.next(); D->aerial = q == "rod" ? 1 : q == "none" ? 2 : 0; }
            else if (k == "base") l.next();      // the page this one builds on: the reader of the pages has put it in front
            else if (k == "clear") { const auto& q = l.next(); if (q == "parts") D->extras.clear(); else if (q == "grille") D->hasGrille = false; else if (q == "front") D->hasFront = false; else if (q == "rear") D->hasRear = false; else if (q == "tail") D->hasTail = false; else throw std::runtime_error("clear what?"); }
            else if (k == "add") { DrawnExtra e; e.kind = word(kExtra, l.next(), "part"); while (l.more()) { const auto& q = l.next(); if (std::isalpha((unsigned char)q[0])) e.words.push_back(q); else if (q.find(',') != std::string::npos) { const auto t = tuple(q); if (t.size() != 2) throw std::runtime_error("u,v"); e.p.push_back({float(t[0]), float(t[1])}); } else e.v.push_back(float(num(q))); } D->extras.push_back(e); }
            else throw std::runtime_error("what is '" + k + "'?");
        }
        at = 0;
        if (D->hasForm) {
            const Form& f = D->form;
            if (f.shoulder.size() < 2 || f.plan.size() < 2) throw std::runtime_error("body lines need a shoulder and a plan curve");
            if (!(f.L > f.WB + f.FOH) || !(f.hdr > f.cowl) || !(f.rhdr > f.hdr) || !(f.blb >= f.rhdr)) throw std::runtime_error("the body's measures do not follow each other");
        }
        if (hasLamp) { out.lamp = saveLamp(lamp); out.seti(P_HEADLAMP, 255); }
    } catch (const std::exception& e) {
        if (err) *err = (at ? "line " + std::to_string(at) + ": " : std::string()) + e.what();
        return false;
    }
    out.drawing = D;
    return true;
}

}  // namespace vg
