// vk_spec.cpp - recipe parameters, quantization, .vveh v3, colour palettes
#include "vehgen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace vg {

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static const char* E_FIN[] = {"Parlak", "Metalik", "İnci", "Mat", "Saten"};
static const char* E_RIMC[] = {"Fabrika", "Parlak siyah", "Gümüş", "Antrasit", "Bronz", "Beyaz", "Gövde rengi"};
static const char* E_CAL[] = {"Fabrika", "Kırmızı", "Sarı", "Turuncu", "Mavi", "Yeşil", "Siyah"};
static const char* E_BRIGHT[] = {"Krom", "Parlak siyah", "Saten siyah", "Füme krom", "Saten alüminyum"};
static const char* E_INT[] = {"Fabrika", "Siyah", "Konyak", "Bordo", "Krem", "Gri", "Lacivert"};

#define C(id, lab, grp, mn, mx, df, unit, tip) {id, lab, grp, mn, mx, df, 0, nullptr, unit, tip}
#define E(id, lab, grp, df, arr, tip) {id, lab, grp, 0, float(sizeof(arr) / sizeof(arr[0]) - 1), df, int(sizeof(arr) / sizeof(arr[0])), arr, "", tip}
#define K(id, lab, grp, tip) {id, lab, grp, 0, 255, 0, -1, nullptr, "", tip}
#define R(id, lab, grp, tip) {id, lab, grp, -1.f, 1.f, 0, 0, nullptr, "", tip}

// Ranges are what the authored bodies take without parts meeting; the
// assembler clamps further per body (wheel clearances).
static const ParamInfo kParams[P_COUNT] = {
    K("body", "Gövde", "Gövde", "Kütüphanedeki temel araç"),
    C("front_overhang", "Ön çıkıntı", "Oranlar", -0.15f, 0.15f, 0, "%", "Ön tekerlek önünde kalan kısmın boyu"),
    C("rear_overhang", "Arka çıkıntı", "Oranlar", -0.15f, 0.15f, 0, "%", "Arka tekerlek arkasında kalan kısmın boyu"),
    C("wheelbase", "Dingil mesafesi", "Oranlar", -0.08f, 0.08f, 0, "%", "Kabinin boyu, kapılar da uzar"),
    C("width", "Genişlik", "Oranlar", -0.05f, 0.06f, 0, "%", "Tekerlekler dahil tüm araç"),
    C("roof", "Tavan yüksekliği", "Oranlar", -0.08f, 0.10f, 0, "%", "Bel çizgisinin üstü: camlar ve tavan"),
    C("ride", "Yerden yükseklik", "Oranlar", -0.03f, 0.05f, 0, "m", "Gövde tekerleklere göre iner ya da kalkar"),
    K("wheel", "Jant", "Tekerlek", "Kütüphanedeki jant tasarımı"),
    C("rim_size", "Jant çapı", "Tekerlek", 0.0f, 0.10f, 0, "%", "Lastik dış çapı aynı kalır, yanak incelir"),
    C("track", "Tekerlek dışa açıklığı", "Tekerlek", 0.0f, 0.015f, 0, "m", "Çamurluk çizgisine kadar"),
    C("paint_r", "Boya R", "Renk", 0.f, 1.f, 0.55f, "", ""),
    C("paint_g", "Boya G", "Renk", 0.f, 1.f, 0.05f, "", ""),
    C("paint_b", "Boya B", "Renk", 0.f, 1.f, 0.04f, "", ""),
    E("finish", "Boya tipi", "Renk", 1, E_FIN, ""),
    E("rim_color", "Jant rengi", "Renk", 0, E_RIMC, ""),
    E("caliper", "Kaliper", "Renk", 0, E_CAL, ""),
    E("bright", "Krom süsler", "Renk", 0, E_BRIGHT, "Cam çıtaları, ızgara ve süs parçaları"),
    C("glass_tint", "Cam koyuluğu", "Renk", 0.f, 1.f, 0.f, "", ""),
    E("interior", "Döşeme", "Renk", 0, E_INT, ""),
    // region shaping: -1..1, 0 = the factory body. Travel per body comes from the field (vk_shape.cpp)
    R("nose_h", "Burun yüksekliği", "Burun", "Ön tamponla kaput ucu arasını indirir ya da kaldırır"),
    R("nose_w", "Burun genişliği", "Burun", "Ön tekerleğin önünü daraltır ya da genişletir"),
    R("nose_rake", "Burun eğimi", "Burun", "Burnun yüzünü öne ya da geriye yatırır"),
    R("hood_h", "Kaput yüksekliği", "Kaput", "Kaputun orta kısmı, çamurluk kenarları yerinde kalır"),
    R("hood_dome", "Kaput kubbesi", "Kaput", "Kaputun ortasında şişkinlik ya da çukur"),
    R("ws_rake", "Ön cam eğimi", "Ön cam ve tavan", "Ön cam ve A sütunu birlikte yatar ya da dikleşir"),
    R("rw_rake", "Arka cam eğimi", "Arka cam", "Arka cam ve C sütunu birlikte yatar ya da dikleşir"),
    R("roof_crown", "Tavan kavisi", "Ön cam ve tavan", "Tavanın ortası yükselir ya da düzleşir"),
    R("tumble", "Kabin daralması", "Ön cam ve tavan", "Camların içe doğru eğimi (yukarı doğru daralma)"),
    R("shoulder", "Omuz çizgisi", "Yanlar", "Bel çizgisinin altındaki omuz dışa çıkar ya da içe girer"),
    R("sculpt", "Kapı oyuğu", "Yanlar", "Kapıların ortasında içe doğru oyuk ya da şişkinlik"),
    R("sill", "Eşik yüksekliği", "Yanlar", "Kapı altındaki eşik kalkar ya da iner"),
    R("flare_f", "Ön çamurluk şişkinliği", "Ön çamurluk", "Ön teker kemeri etrafındaki gövde dışa çıkar"),
    R("flare_r", "Arka çamurluk şişkinliği", "Arka çamurluk", "Arka teker kemeri etrafındaki gövde dışa çıkar"),
    R("deck_h", "Bagaj yüksekliği", "Bagaj ve kuyruk", "Arka cam altındaki bagaj kapağı kalkar ya da iner"),
    R("tail_w", "Kuyruk genişliği", "Bagaj ve kuyruk", "Arka tekerleğin arkasını daraltır ya da genişletir"),
    R("tail_rake", "Kuyruk eğimi", "Bagaj ve kuyruk", "Arka yüzü geriye ya da öne yatırır"),
    R("tail_lift", "Kuyruk yüksekliği", "Bagaj ve kuyruk", "Arka tamponla bagaj ucunu kaldırır ya da indirir"),
    R("head_y", "Far yüksekliği", "Farlar", "Farlar ve çevresi yukarı ya da aşağı"),
    R("head_size", "Far boyu", "Farlar", "Farlar ve çevresi büyür ya da küçülür"),
    R("taill_y", "Stop yüksekliği", "Stoplar", "Stoplar ve çevresi yukarı ya da aşağı"),
    R("taill_size", "Stop boyu", "Stoplar", "Stoplar ve çevresi büyür ya da küçülür"),
};
#undef C
#undef E
#undef K
#undef R

const ParamInfo& paramInfo(int id) { return kParams[id]; }
int paramCount() { return P_COUNT; }

static bool centred(const ParamInfo& p) { return p.enumCount == 0 && p.minV == -p.maxV && p.defV == 0; }
static uint8_t quant(const ParamInfo& p, float v) {
    if (centred(p)) return uint8_t(std::lround(clampf(v / p.maxV, -1.f, 1.f) * 127.f + 128.f));   // 128 is exactly 0
    if (p.enumCount != 0) return uint8_t(clampf(std::round(v), 0.f, p.enumCount > 0 ? float(p.enumCount - 1) : 255.f));
    float n = clamp01((v - p.minV) / (p.maxV - p.minV));
    return uint8_t(std::lround(n * 255.f));
}

Spec::Spec() {
    for (int i = 0; i < P_COUNT; ++i) q[i] = quant(kParams[i], kParams[i].defV);
    std::memset(name, 0, sizeof(name));
    std::snprintf(name, sizeof(name), "Yeni araç");
}
float Spec::get(int id) const {
    const ParamInfo& p = kParams[id];
    if (p.enumCount != 0) return float(q[id]);
    if (centred(p)) return clampf((int(q[id]) - 128) / 127.f, -1.f, 1.f) * p.maxV;
    return p.minV + (p.maxV - p.minV) * (q[id] / 255.f);
}
int Spec::geti(int id) const { return int(q[id]); }
float Spec::norm(int id) const {
    const ParamInfo& p = kParams[id];
    if (p.enumCount != 0) return q[id] / 255.f;
    return clamp01((get(id) - p.minV) / (p.maxV - p.minV));
}
void Spec::set(int id, float v) { q[id] = quant(kParams[id], v); }
void Spec::seti(int id, int v) { q[id] = uint8_t(std::max(0, std::min(255, v))); }
void Spec::setNorm(int id, float n) {
    const ParamInfo& p = kParams[id];
    if (p.enumCount > 0) q[id] = uint8_t(clampf(std::round(n * (p.enumCount - 1)), 0, float(p.enumCount - 1)));
    else if (centred(p)) q[id] = quant(p, p.minV + (p.maxV - p.minV) * clamp01(n));
    else q[id] = uint8_t(std::lround(clamp01(n) * 255.f));
}

// ------------------------------------------------------------------ palettes (sRGB)
struct Pal { const char* name; float c[3]; };
static const Pal kRim[] = {{"Fabrika", {0, 0, 0}}, {"Parlak siyah", {0.03f, 0.03f, 0.035f}}, {"Gümüş", {0.78f, 0.79f, 0.80f}},
                           {"Antrasit", {0.22f, 0.23f, 0.24f}}, {"Bronz", {0.55f, 0.42f, 0.26f}}, {"Beyaz", {0.88f, 0.88f, 0.86f}},
                           {"Gövde rengi", {0, 0, 0}}};
static const Pal kCal[] = {{"Fabrika", {0, 0, 0}}, {"Kırmızı", {0.72f, 0.05f, 0.04f}}, {"Sarı", {0.95f, 0.72f, 0.05f}},
                           {"Turuncu", {0.95f, 0.38f, 0.05f}}, {"Mavi", {0.08f, 0.25f, 0.70f}}, {"Yeşil", {0.15f, 0.45f, 0.30f}},
                           {"Siyah", {0.03f, 0.03f, 0.035f}}};
static const Pal kInt[] = {{"Fabrika", {0, 0, 0}}, {"Siyah", {0.05f, 0.05f, 0.055f}}, {"Konyak", {0.42f, 0.22f, 0.11f}},
                           {"Bordo", {0.32f, 0.06f, 0.07f}}, {"Krem", {0.78f, 0.72f, 0.62f}}, {"Gri", {0.36f, 0.36f, 0.37f}},
                           {"Lacivert", {0.08f, 0.11f, 0.22f}}};
static const Pal* palette(int param, int* n) {
    switch (param) {
    case P_RIM_COLOR: *n = int(sizeof(kRim) / sizeof(kRim[0])); return kRim;
    case P_CALIPER: *n = int(sizeof(kCal) / sizeof(kCal[0])); return kCal;
    case P_INTERIOR: *n = int(sizeof(kInt) / sizeof(kInt[0])); return kInt;
    default: *n = 0; return nullptr;
    }
}
int paletteCount(int param) { int n; palette(param, &n); return n; }
const char* paletteName(int param, int i) { int n; const Pal* p = palette(param, &n); return (p && i >= 0 && i < n) ? p[i].name : ""; }
void paletteColor(int param, int i, float srgb[3]) {
    int n; const Pal* p = palette(param, &n);
    for (int k = 0; k < 3; ++k) srgb[k] = (p && i >= 0 && i < n) ? p[i].c[k] : 0;
}
int finishCount() { return int(sizeof(E_FIN) / sizeof(E_FIN[0])); }
const char* finishName(int i) { return (i >= 0 && i < finishCount()) ? E_FIN[i] : ""; }

// ------------------------------------------------------------------ .vveh
static uint16_t crc16(const uint8_t* d, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= uint16_t(d[i]) << 8;
        for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1);
    }
    return c;
}
static const uint8_t kVersion = 3;   // 3: region sliders (a v2 file opens with them at 0)

std::vector<uint8_t> saveSpec(const Spec& s) {
    std::vector<uint8_t> b = {'V', 'V', 'E', 'H', kVersion, uint8_t(P_COUNT)};
    b.insert(b.end(), s.q, s.q + P_COUNT);
    size_t nl = strnlen(s.name, sizeof(s.name) - 1);
    b.push_back(uint8_t(nl));
    b.insert(b.end(), s.name, s.name + nl);
    uint16_t c = crc16(b.data(), b.size());
    b.push_back(uint8_t(c & 0xFF));
    b.push_back(uint8_t(c >> 8));
    return b;
}
bool loadSpec(const uint8_t* d, size_t n, Spec& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (n < 9 || std::memcmp(d, "VVEH", 4) != 0) return fail("VVEH dosyası değil");
    uint16_t c = crc16(d, n - 2);
    if ((d[n - 2] | (d[n - 1] << 8)) != c) return fail("CRC hatası (dosya bozuk)");
    if (d[4] < 2) return fail("Bu dosya eski, formülle üretilen sürümden (v1); yeni kütüphaneyle açılamaz");
    if (d[4] > kVersion) return fail("Daha yeni bir sürümle kaydedilmiş");
    int cnt = d[5];
    if (size_t(6 + cnt + 1) > n - 2) return fail("Kısa dosya");
    Spec s;
    for (int i = 0; i < cnt && i < P_COUNT; ++i) {
        s.q[i] = d[6 + i];
        if (kParams[i].enumCount > 0 && s.q[i] >= kParams[i].enumCount) s.q[i] = uint8_t(kParams[i].enumCount - 1);
    }
    size_t nl = d[6 + cnt];
    if (6 + cnt + 1 + nl > n - 2) return fail("İsim alanı bozuk");
    std::memset(s.name, 0, sizeof(s.name));
    std::memcpy(s.name, d + 7 + cnt, std::min(nl, sizeof(s.name) - 1));
    out = s;
    return true;
}
bool saveSpecFile(const Spec& s, const char* path) {
    auto b = saveSpec(s);
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size();
    std::fclose(f);
    return ok;
}
bool loadSpecFile(const char* path, Spec& out, std::string* err) {
    FILE* f = std::fopen(path, "rb");
    if (!f) { if (err) *err = "Dosya açılamadı"; return false; }
    std::vector<uint8_t> b;
    uint8_t tmp[4096];
    size_t r;
    while ((r = std::fread(tmp, 1, sizeof(tmp), f)) > 0) b.insert(b.end(), tmp, tmp + r);
    std::fclose(f);
    return loadSpec(b.data(), b.size(), out, err);
}
std::string specToText(const Spec& s) {
    std::ostringstream o;
    o << "name=" << s.name << "\n";
    for (int i = 0; i < P_COUNT; ++i) {
        const ParamInfo& p = kParams[i];
        if (p.enumCount > 0) o << p.id << "=" << p.enumNames[s.geti(i)] << "\n";
        else if (p.enumCount < 0) o << p.id << "=" << s.geti(i) << "\n";
        else o << p.id << "=" << s.get(i) << "\n";
    }
    return o.str();
}

}  // namespace vg
