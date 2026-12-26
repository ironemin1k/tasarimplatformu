// vk_pages.cpp - reads the built-in pages (see vk_pages.h). The texts are in vk_pages_data.inc, written by tools/cizim_gom.py
// from tools/cizimler/*.txt. Besides the words of vk_drawing.cpp a page knows:
//   alt lamp|grille|front|rear|tail        what follows, up to the next alt, replaces that part in one more alternative
//   pick ID V V V ...                      chance picks one of these numbers for a random car (a number may stand twice)
//   vary ID D                              ... or moves the slider by up to D either way
//   colours NAME                           the paints that suit the car: modern sport classic work
#include "vk_pages.h"
#include "vk_form.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <sstream>

namespace vg {
namespace {
struct Source { const char* name; int cls; const char* text; };
const Source kSource[] = {
#include "vk_pages_data.inc"
};
constexpr int kPages = int(sizeof(kSource) / sizeof(kSource[0]));

struct Page {
    std::string base; std::vector<std::string> alt[PG_PARTS]; int form = 0;
    std::vector<PageChoice> choices; std::string colours = "modern";
};
const char* const kPart[PG_PARTS] = {"lamp", "grille", "front", "rear", "tail"};

int g_faults = 0;
void fault(int i, const std::string& what) { ++g_faults; std::fprintf(stderr, "%s: %s\n", kSource[i].name, what.c_str()); }
const Page& pageAt(int page) {
    static const std::vector<Page> P = [] {
        std::vector<Page> P(size_t(kPages) + 1);
        for (int i = 0; i < kPages; ++i) {
            Page& p = P[size_t(i) + 1]; std::string* to = &p.base; std::istringstream in(kSource[i].text); std::string row;
            while (std::getline(in, row)) {
                std::string clean = row; if (const size_t h = clean.find('#'); h != std::string::npos) clean.resize(h);
                std::istringstream w(clean); std::string k; if (!(w >> k)) continue;
                if (k == "alt") { std::string q; w >> q; for (int t = 0; t < PG_PARTS; ++t) if (q == kPart[t]) { p.alt[t].emplace_back(); to = &p.alt[t].back(); } continue; }
                if (k == "pick" || k == "vary") {
                    PageChoice c{0, {}, 0}; std::string id; w >> id; while (c.param < P_COUNT && id != paramInfo(c.param).id) ++c.param;
                    if (c.param == P_COUNT) { fault(i, "'" + id + "'?"); continue; }
                    if (k == "vary") w >> c.d; else for (int v; w >> v;) c.v.push_back(v);
                    p.choices.push_back(std::move(c)); continue;
                }
                if (k == "colours") { w >> p.colours; continue; }
                if (k == "form" && !p.form) { std::istringstream f(clean); f >> k >> p.form; }
                *to += clean + "\n";
            }
        }
        return P;
    }();
    return P[size_t(page > 0 && page <= kPages ? page : 0)];
}
std::shared_ptr<const Drawing> compose(int page, const int alt[PG_PARTS], int keep) {      // keep: bit per part, bit 7 the body's lines
    static std::mutex m; static std::map<uint64_t, std::shared_ptr<const Drawing>> cache;
    uint64_t key = uint64_t(page) << 32 | uint64_t(keep) << 20; for (int t = 0; t < PG_PARTS; ++t) key |= uint64_t(alt[t] & 7) << (3 * t);
    std::lock_guard<std::mutex> g(m);
    auto& at = cache[key];
    if (at) return at;
    const Page& p = pageAt(page); std::string text = p.base;
    for (int t = 0; t < PG_PARTS; ++t) if (alt[t] > 0 && size_t(alt[t]) <= p.alt[t].size()) text += p.alt[t][size_t(alt[t]) - 1];
    Spec s; std::string err;
    auto D = std::make_shared<Drawing>();
    if (readDrawing(text, s, &err)) *D = *s.drawing; else fault(page - 1, err);
    D->lamp = s.lamp;
    if (!(keep & 1)) { D->hasLampBox = D->hasLampBay = false; D->lampEdge = -1; D->lamp.clear(); }
    if (!(keep & 2)) D->hasGrille = D->hasGrilleBay = false;
    if (!(keep & 4)) D->hasFront = false;
    if (!(keep & 8)) D->hasRear = false;
    if (!(keep & 16)) D->hasTail = false;
    if (!(keep & 128)) { D->hasForm = false; D->extras.clear(); }
    D->mark = (D->mark ^ uint64_t(keep)) * 1099511628211ull; if (!D->mark) D->mark = 1;
    return at = D;
}
}  // namespace

int pageCount() { return kPages + 1; }
int pageFaults() { return g_faults; }
const char* const* pageNames() {
    static const std::vector<const char*> N = [] { std::vector<const char*> n{"Yok (tablolardan)"}; for (auto& s : kSource) n.push_back(s.name); return n; }();
    return N.data();
}
int pageParam(int part) { static const int p[PG_PARTS] = {P_HEADLAMP, P_GRILLE, P_BUMPER_F, P_BUMPER_R, P_TAILLAMP}; return p[part]; }
int pageAlternatives(int page, int part) { return page > 0 && page <= kPages ? 1 + int(pageAt(page).alt[part].size()) : 0; }
int pageClass(int page) { return page > 0 && page <= kPages ? kSource[page - 1].cls : -1; }
const std::vector<int>& pagesOfClass(int cls) {
    static const std::map<int, std::vector<int>> M = [] { std::map<int, std::vector<int>> m; for (int i = 0; i < kPages; ++i) m[kSource[i].cls].push_back(i + 1); return m; }();
    static const std::vector<int> none; auto it = M.find(cls); return it == M.end() ? none : it->second;
}
const std::vector<PageChoice>& pageChoices(int page) { return pageAt(page).choices; }
const std::string& pageColours(int page) { return pageAt(page).colours; }

const Drawing* drawn(const Spec& s) {
    if (s.drawing) return s.drawing.get();
    const int page = s.geti(P_PAGE); if (page <= 0 || page > kPages) return nullptr;
    int alt[PG_PARTS], keep = 0;
    const bool form = s.geti(P_FORM) == pageAt(page).form && s.geti(P_FORM_B) == 0;
    if (!form) return nullptr;      // another body was picked: what was drawn for this nose does not fit that one
    keep |= 128;
    for (int t = 0; t < PG_PARTS; ++t) { const int v = s.geti(pageParam(t)); alt[t] = std::max(0, ownPart(v)); if (ownPart(v) >= 0 || (t == PG_LAMP && !s.lamp.empty())) keep |= 1 << t; }
    return compose(page, alt, keep).get();
}
int activePage(const Spec& s) { return s.drawing || !drawn(s) ? 0 : s.geti(P_PAGE); }
const char* handPageText(int page);      // vk_hand.cpp
uint64_t drawnMark(const Spec& s) { if (s.geti(P_HAND) > 1) { uint64_t h = 14695981039346656037ull; for (const char* p = handPageText(s.geti(P_HAND) - 1); *p; ++p) h = (h ^ uint8_t(*p)) * 1099511628211ull; return h; } const Drawing* d = drawn(s); return d ? d->mark : 0; }
const std::vector<uint8_t>& carLamp(const Spec& s) {
    if (!s.lamp.empty() && ownPart(s.geti(P_HEADLAMP)) < 0) return s.lamp;
    const Drawing* d = s.drawing ? nullptr : drawn(s);
    return d && !d->lamp.empty() ? d->lamp : s.lamp;
}
bool pageSpec(int page, Spec& out) {
    if (page <= 0 || page > kPages) return false;
    const Page& p = pageAt(page);
    Spec s = out; std::string err;
    if (!readDrawing(p.base, s, &err)) { fault(page - 1, err); return false; }
    s.drawing = nullptr; s.lamp.clear();
    s.seti(P_PAGE, page); s.seti(P_FORM, p.form); s.seti(P_FORM_B, 0);
    for (int t = 0; t < PG_PARTS; ++t) s.seti(pageParam(t), 255);
    // full lock over a 50 mm bump: the turned tyre swings out past the arch, and needs this much air over it
    if (const float gap = formArchGap(s); gap > 0) s.set(P_RIDE, std::max(s.get(P_RIDE), 0.0425f - gap));
    std::snprintf(s.name, sizeof(s.name), "%s", kSource[page - 1].name);
    out = s;
    return true;
}
}  // namespace vg
