// vg_spec.cpp - parameter table, quantization, .vveh serialization, presets
#include "vehgen.h"
#include "vg_math.h"
#include <cstdio>
#include <cstring>
#include <sstream>

namespace vg {

static const char* E_DOORS[] = {"2 kapı", "4 kapı"};
static const char* E_ROOF[] = {"Gövde rengi", "Cam tavan", "Siyah tavan"};
static const char* E_HEAD[] = {"İnce LED", "Bumerang", "Çift yuvarlak", "Dikdörtgen", "Retro yuvarlak", "Gizli şerit"};
static const char* E_GRILLE[] = {"Kapalı (elektrikli)", "Petek", "Yatay çıta", "Kalkan", "Dikey çıta", "Elmas"};
static const char* E_SPLIT[] = {"Yok", "İnce dudak", "Karbon splitter"};
static const char* E_TAIL[] = {"Tam genişlik şerit", "Ayrık L", "Çift yuvarlak", "Dikey blok", "İnce çizgi"};
static const char* E_EXH[] = {"Gizli", "İki yanda tek", "Dörtlü", "Ortada", "Tek tarafta çift"};
static const char* E_SPOIL[] = {"Yok", "Dudak", "Ördek kuyruk", "Kanat"};
static const char* E_MIRROR[] = {"Klasik", "Aero", "Kamera"};
static const char* E_HANDLE[] = {"Gömme", "Çekme", "Krom çubuk"};
static const char* E_HVENT[] = {"Yok", "Çift", "Orta"};
static const char* E_RIM[] = {"5 kol", "Çok kollu", "Y kol", "Ağ", "Türbin", "Aero disk", "Derin çanak"};
static const char* E_RIMF[] = {"Gümüş", "Grafit", "Siyah", "Bronz", "Krom", "Elmas kesim"};
static const char* E_CAL[] = {"Gri", "Kırmızı", "Sarı", "Mavi", "Siyah", "Bronz"};
static const char* E_FIN[] = {"Düz", "Metalik", "İnci", "Mat", "Saten"};
static const char* E_TWO[] = {"Tek renk", "Tavan", "Alt gövde", "Kaput + tavan"};
static const char* E_TRIM[] = {"Parlak siyah", "Mat siyah", "Krom", "Gövde rengi"};
static const char* E_INT[] = {"Siyah", "Taba", "Krem", "Kırmızı", "Gri"};

#define C(id, lab, grp, mn, mx, df, unit, tip) {id, lab, grp, mn, mx, df, 0, nullptr, unit, tip}
#define E(id, lab, grp, df, arr, tip) {id, lab, grp, 0, float(sizeof(arr) / sizeof(arr[0]) - 1), df, int(sizeof(arr) / sizeof(arr[0])), arr, "", tip}

static const ParamInfo kParams[P_COUNT] = {
    C("length", "Uzunluk", "Ölçüler", 3.40f, 5.40f, 4.55f, "m", "Tampondan tampona"),
    C("width", "Genişlik", "Ölçüler", 1.60f, 2.10f, 1.86f, "m", "Aynalar hariç"),
    C("height", "Yükseklik", "Ölçüler", 1.05f, 1.95f, 1.42f, "m", "Yerden tavana"),
    C("wheelbase", "Dingil mesafesi", "Ölçüler", 0.52f, 0.70f, 0.60f, "×L", "Uzunluğa oranı"),
    C("axle_shift", "Ön çıkıntı payı", "Ölçüler", 0.30f, 0.70f, 0.48f, "", "Çıkıntının ne kadarı önde"),
    C("clearance", "Yerden yükseklik", "Ölçüler", 0.07f, 0.30f, 0.13f, "m", ""),
    C("track", "İz genişliği", "Ölçüler", 0.80f, 0.95f, 0.86f, "×W", "Tekerleklerin dışa açıklığı"),

    C("hood_len", "Kaput uzunluğu", "Siluet", 0.16f, 0.45f, 0.30f, "×L", ""),
    C("nose_h", "Burun yüksekliği", "Siluet", 0.30f, 0.98f, 0.66f, "", "Bel çizgisine göre"),
    C("ws_angle", "Ön cam eğimi", "Siluet", 18.f, 65.f, 30.f, "°", "Yataydan açı"),
    C("roof_len", "Tavan uzunluğu", "Siluet", 0.08f, 0.45f, 0.24f, "×L", ""),
    C("roof_drop", "Tavan düşüşü", "Siluet", 0.0f, 0.15f, 0.03f, "m", "Arkaya doğru alçalma"),
    C("rw_angle", "Arka cam eğimi", "Siluet", 12.f, 88.f, 28.f, "°", "Küçük = fastback, büyük = SUV"),
    C("deck_len", "Bagaj uzunluğu", "Siluet", 0.0f, 0.25f, 0.11f, "×L", ""),
    C("deck_h", "Bagaj yüksekliği", "Siluet", -0.04f, 0.20f, 0.05f, "m", "Bel çizgisinin üstü"),
    C("belt", "Bel çizgisi", "Siluet", 0.45f, 0.82f, 0.64f, "×H", "Camların alt hizası"),
    C("belt_rise", "Bel yükselişi", "Siluet", -0.05f, 0.14f, 0.03f, "m", "Kama etkisi"),
    C("nose_round", "Burun yuvarlaklığı", "Siluet", 0.10f, 0.70f, 0.34f, "m", ""),
    C("nose_shape", "Ön köşe sertliği", "Siluet", 2.0f, 8.0f, 3.6f, "", "Büyük = kutu gibi"),
    C("tail_round", "Kuyruk yuvarlaklığı", "Siluet", 0.08f, 0.60f, 0.24f, "m", ""),
    C("tail_shape", "Arka köşe sertliği", "Siluet", 2.0f, 8.0f, 4.0f, "", ""),

    C("side_box", "Yan kutuluk", "Gövde", 2.0f, 6.0f, 3.2f, "", ""),
    C("tumble", "Kabin daralması", "Gövde", 0.0f, 0.35f, 0.14f, "", "Camların içe yatışı"),
    C("roof_box", "Tavan kutuluğu", "Gövde", 2.0f, 6.0f, 3.0f, "", ""),
    C("shoulder", "Omuz", "Gövde", 0.0f, 0.10f, 0.035f, "m", ""),
    C("flare", "Çamurluk şişkinliği", "Gövde", 0.0f, 0.10f, 0.03f, "m", ""),
    C("waist", "Bel inceltme", "Gövde", 0.0f, 0.06f, 0.015f, "m", "Tekerlekler arası"),
    C("crease", "Yan çizgi derinliği", "Gövde", 0.0f, 0.02f, 0.006f, "m", ""),
    C("crease_h", "Yan çizgi yüksekliği", "Gövde", 0.20f, 0.95f, 0.72f, "", ""),
    C("rocker", "Marşpiyel girintisi", "Gövde", 0.0f, 0.04f, 0.015f, "m", ""),
    C("hood_bulge", "Kaput kabarıklığı", "Gövde", 0.0f, 0.05f, 0.0f, "m", ""),
    E("doors", "Kapı sayısı", "Gövde", 1, E_DOORS, ""),
    C("pillar_c", "C sütunu kalınlığı", "Gövde", 0.05f, 0.45f, 0.16f, "m", ""),
    E("roof_type", "Tavan", "Gövde", 0, E_ROOF, ""),

    E("head_style", "Far tipi", "Ön", 0, E_HEAD, ""),
    C("head_size", "Far boyu", "Ön", 0.f, 1.f, 0.5f, "", ""),
    C("head_slant", "Far eğimi", "Ön", 0.f, 1.f, 0.5f, "", ""),
    E("grille_style", "Izgara", "Ön", 1, E_GRILLE, ""),
    C("grille_size", "Izgara boyu", "Ön", 0.f, 1.f, 0.5f, "", ""),
    C("intake", "Alt hava girişleri", "Ön", 0.f, 1.f, 0.4f, "", ""),
    E("splitter", "Ön dudak", "Ön", 0, E_SPLIT, ""),

    E("tail_style", "Stop tipi", "Arka", 0, E_TAIL, ""),
    C("tail_size", "Stop boyu", "Arka", 0.f, 1.f, 0.5f, "", ""),
    E("exhaust", "Egzoz", "Arka", 1, E_EXH, ""),
    C("diffuser", "Difüzör", "Arka", 0.f, 1.f, 0.3f, "", ""),
    E("spoiler", "Rüzgarlık", "Arka", 0, E_SPOIL, ""),

    E("mirror", "Ayna", "Detay", 0, E_MIRROR, ""),
    E("handle", "Kapı kolu", "Detay", 0, E_HANDLE, ""),
    C("side_vent", "Yan hava kanalı", "Detay", 0.f, 1.f, 0.f, "", ""),
    E("hood_vent", "Kaput menfezi", "Detay", 0, E_HVENT, ""),
    C("chrome", "Krom süs", "Detay", 0.f, 1.f, 0.2f, "", "Cam çerçevesi ve şeritler"),
    C("cladding", "Plastik kaplama", "Detay", 0.f, 1.f, 0.f, "", "SUV tipi çamurluk kaplaması"),

    C("rim_in", "Jant çapı", "Tekerlek", 15.f, 23.f, 18.f, "\"", ""),
    C("tire_w", "Lastik genişliği", "Tekerlek", 0.175f, 0.345f, 0.245f, "m", ""),
    C("tire_aspect", "Lastik yanak oranı", "Tekerlek", 0.25f, 0.65f, 0.40f, "", ""),
    E("rim_style", "Jant tasarımı", "Tekerlek", 0, E_RIM, ""),
    C("spokes", "Kol sayısı", "Tekerlek", 5.f, 10.f, 5.f, "", ""),
    E("rim_finish", "Jant rengi", "Tekerlek", 0, E_RIMF, ""),
    E("caliper", "Kaliper rengi", "Tekerlek", 0, E_CAL, ""),
    C("brake_size", "Fren diski", "Tekerlek", 0.f, 1.f, 0.5f, "", ""),

    C("paint_r", "Boya R", "Renk", 0.f, 1.f, 0.55f, "", ""),
    C("paint_g", "Boya G", "Renk", 0.f, 1.f, 0.05f, "", ""),
    C("paint_b", "Boya B", "Renk", 0.f, 1.f, 0.04f, "", ""),
    E("paint_finish", "Boya tipi", "Renk", 1, E_FIN, ""),
    C("paint2_r", "İkinci renk R", "Renk", 0.f, 1.f, 0.05f, "", ""),
    C("paint2_g", "İkinci renk G", "Renk", 0.f, 1.f, 0.05f, "", ""),
    C("paint2_b", "İkinci renk B", "Renk", 0.f, 1.f, 0.06f, "", ""),
    E("two_tone", "İki renk", "Renk", 0, E_TWO, ""),
    E("trim", "Süs rengi", "Renk", 0, E_TRIM, ""),
    C("glass_tint", "Cam koyuluğu", "Renk", 0.f, 1.f, 0.35f, "", ""),
    E("interior", "Döşeme", "Renk", 0, E_INT, ""),
};
#undef C
#undef E

const ParamInfo& paramInfo(int id) { return kParams[id]; }
int paramCount() { return P_COUNT; }

static uint8_t quant(const ParamInfo& p, float v) {
    if (p.enumCount > 0) return uint8_t(clampf(std::round(v), 0.f, float(p.enumCount - 1)));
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
    if (p.enumCount > 0) return float(q[id]);
    return p.minV + (p.maxV - p.minV) * (q[id] / 255.f);
}
int Spec::geti(int id) const { return int(q[id]); }
void Spec::set(int id, float v) { q[id] = quant(kParams[id], v); }
void Spec::setNorm(int id, float n) {
    const ParamInfo& p = kParams[id];
    if (p.enumCount > 0) q[id] = uint8_t(clampf(std::round(n * (p.enumCount - 1)), 0, float(p.enumCount - 1)));
    else q[id] = uint8_t(std::lround(clamp01(n) * 255.f));
}

// ------------------------------------------------------------------ .vveh
static uint16_t crc16(const uint8_t* d, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= uint16_t(d[i]) << 8;
        for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1);
    }
    return c;
}
static const uint8_t kVersion = 1;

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
    if (d[4] > kVersion) return fail("Daha yeni bir sürümle kaydedilmiş");
    int cnt = d[5];
    if (size_t(6 + cnt + 1) > n - 2) return fail("Kısa dosya");
    Spec s;  // defaults fill params added after this file was written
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
        if (p.enumCount) o << p.id << "=" << p.enumNames[s.geti(i)] << "\n";
        else o << p.id << "=" << s.get(i) << "\n";
    }
    return o.str();
}

// ------------------------------------------------------------------ presets
struct PresetDef { const char* name; const char* desc; std::vector<std::pair<int, float>> v; };

static const std::vector<PresetDef>& presets() {
    static const std::vector<PresetDef> P = {
        {"Valtorre Sferza", "Orta motorlu süper otomobil",
         {{P_LENGTH, 4.59f}, {P_WIDTH, 1.99f}, {P_HEIGHT, 1.17f}, {P_WHEELBASE, 0.585f}, {P_AXLE_SHIFT, 0.42f},
          {P_CLEARANCE, 0.10f}, {P_TRACK, 0.86f}, {P_HOOD_LEN, 0.27f}, {P_NOSE_H, 0.45f}, {P_WS_ANGLE, 22.f},
          {P_ROOF_LEN, 0.12f}, {P_ROOF_DROP, 0.02f}, {P_RW_ANGLE, 15.f}, {P_DECK_LEN, 0.10f}, {P_DECK_H, 0.03f},
          {P_BELT, 0.68f}, {P_BELT_RISE, 0.05f}, {P_NOSE_ROUND, 0.40f}, {P_NOSE_SHAPE, 3.0f}, {P_TAIL_ROUND, 0.20f},
          {P_TAIL_SHAPE, 5.0f}, {P_SIDE_BOX, 2.8f}, {P_TUMBLE, 0.26f}, {P_ROOF_BOX, 2.6f}, {P_SHOULDER, 0.05f},
          {P_FLARE, 0.07f}, {P_WAIST, 0.04f}, {P_CREASE, 0.004f}, {P_CREASE_H, 0.55f}, {P_ROCKER, 0.03f},
          {P_DOORS, 0}, {P_PILLAR_C, 0.32f}, {P_HEAD_STYLE, 0}, {P_HEAD_SIZE, 0.35f}, {P_HEAD_SLANT, 0.8f},
          {P_GRILLE_STYLE, 1}, {P_GRILLE_SIZE, 0.35f}, {P_INTAKE, 0.95f}, {P_SPLITTER, 2}, {P_TAIL_STYLE, 0},
          {P_TAIL_SIZE, 0.35f}, {P_EXHAUST, 3}, {P_DIFFUSER, 1.0f}, {P_SPOILER, 2}, {P_MIRROR, 1}, {P_HANDLE, 0},
          {P_SIDE_VENT, 1.0f}, {P_HOOD_VENT, 1}, {P_CHROME, 0.0f}, {P_RIM_IN, 20.f}, {P_TIRE_W, 0.305f},
          {P_TIRE_ASPECT, 0.30f}, {P_RIM_STYLE, 2}, {P_SPOKES, 5}, {P_RIM_FINISH, 1}, {P_CALIPER, 2},
          {P_BRAKE_SIZE, 1.0f}, {P_PAINT_R, 0.60f}, {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.025f}, {P_PAINT_FINISH, 1},
          {P_TRIM, 0}, {P_GLASS_TINT, 0.6f}, {P_INTERIOR, 0}, {P_ROOF_TYPE, 2}}},
        {"Valtorre Gemma", "A segment şehir otomobili",
         {{P_LENGTH, 3.70f}, {P_WIDTH, 1.70f}, {P_HEIGHT, 1.58f}, {P_WHEELBASE, 0.66f}, {P_AXLE_SHIFT, 0.52f},
          {P_CLEARANCE, 0.16f}, {P_HOOD_LEN, 0.20f}, {P_NOSE_H, 0.80f}, {P_WS_ANGLE, 34.f}, {P_ROOF_LEN, 0.36f},
          {P_ROOF_DROP, 0.02f}, {P_RW_ANGLE, 72.f}, {P_DECK_LEN, 0.0f}, {P_DECK_H, 0.0f}, {P_BELT, 0.60f},
          {P_BELT_RISE, 0.03f}, {P_NOSE_ROUND, 0.30f}, {P_NOSE_SHAPE, 3.2f}, {P_TAIL_ROUND, 0.16f},
          {P_TAIL_SHAPE, 5.5f}, {P_SIDE_BOX, 3.8f}, {P_TUMBLE, 0.10f}, {P_ROOF_BOX, 3.6f}, {P_FLARE, 0.025f},
          {P_DOORS, 1}, {P_PILLAR_C, 0.20f}, {P_HEAD_STYLE, 4}, {P_HEAD_SIZE, 0.55f}, {P_GRILLE_STYLE, 0},
          {P_INTAKE, 0.3f}, {P_TAIL_STYLE, 3}, {P_EXHAUST, 0}, {P_DIFFUSER, 0.0f}, {P_RIM_IN, 16.f},
          {P_TIRE_W, 0.195f}, {P_TIRE_ASPECT, 0.55f}, {P_RIM_STYLE, 5}, {P_RIM_FINISH, 0}, {P_CLADDING, 0.6f},
          {P_PAINT_R, 0.62f}, {P_PAINT_G, 0.70f}, {P_PAINT_B, 0.55f}, {P_PAINT_FINISH, 0}, {P_TWO_TONE, 1},
          {P_PAINT2_R, 0.95f}, {P_PAINT2_G, 0.95f}, {P_PAINT2_B, 0.93f}, {P_TRIM, 1}, {P_INTERIOR, 2}}},
        {"Valtorre Ondina", "B segment SUV",
         {{P_LENGTH, 4.25f}, {P_WIDTH, 1.80f}, {P_HEIGHT, 1.58f}, {P_WHEELBASE, 0.61f}, {P_CLEARANCE, 0.19f},
          {P_HOOD_LEN, 0.25f}, {P_NOSE_H, 0.86f}, {P_WS_ANGLE, 30.f}, {P_ROOF_LEN, 0.30f}, {P_ROOF_DROP, 0.05f},
          {P_RW_ANGLE, 58.f}, {P_DECK_LEN, 0.02f}, {P_BELT, 0.62f}, {P_BELT_RISE, 0.06f}, {P_NOSE_ROUND, 0.32f},
          {P_NOSE_SHAPE, 4.0f}, {P_TAIL_ROUND, 0.18f}, {P_TAIL_SHAPE, 5.0f}, {P_SIDE_BOX, 3.4f}, {P_FLARE, 0.04f},
          {P_CREASE, 0.010f}, {P_CREASE_H, 0.80f}, {P_DOORS, 1}, {P_PILLAR_C, 0.24f}, {P_ROOF_TYPE, 2},
          {P_HEAD_STYLE, 1}, {P_HEAD_SIZE, 0.4f}, {P_GRILLE_STYLE, 1}, {P_GRILLE_SIZE, 0.6f}, {P_TAIL_STYLE, 1},
          {P_CLADDING, 1.0f}, {P_RIM_IN, 18.f}, {P_TIRE_W, 0.225f}, {P_TIRE_ASPECT, 0.50f}, {P_RIM_STYLE, 2},
          {P_RIM_FINISH, 5}, {P_PAINT_R, 0.12f}, {P_PAINT_G, 0.32f}, {P_PAINT_B, 0.42f}, {P_PAINT_FINISH, 1},
          {P_TRIM, 0}, {P_INTERIOR, 4}}},
        {"Valtorre Lucerna", "E segment iş sedanı",
         {{P_LENGTH, 4.95f}, {P_WIDTH, 1.87f}, {P_HEIGHT, 1.45f}, {P_WHEELBASE, 0.59f}, {P_AXLE_SHIFT, 0.46f},
          {P_CLEARANCE, 0.13f}, {P_HOOD_LEN, 0.29f}, {P_NOSE_H, 0.68f}, {P_WS_ANGLE, 27.f}, {P_ROOF_LEN, 0.22f},
          {P_ROOF_DROP, 0.03f}, {P_RW_ANGLE, 24.f}, {P_DECK_LEN, 0.10f}, {P_DECK_H, 0.06f}, {P_BELT, 0.63f},
          {P_BELT_RISE, 0.02f}, {P_NOSE_ROUND, 0.34f}, {P_NOSE_SHAPE, 3.8f}, {P_TAIL_ROUND, 0.22f},
          {P_TAIL_SHAPE, 4.2f}, {P_SIDE_BOX, 3.0f}, {P_TUMBLE, 0.15f}, {P_DOORS, 1}, {P_PILLAR_C, 0.18f},
          {P_HEAD_STYLE, 0}, {P_HEAD_SIZE, 0.45f}, {P_GRILLE_STYLE, 2}, {P_GRILLE_SIZE, 0.7f}, {P_TAIL_STYLE, 0},
          {P_CHROME, 0.8f}, {P_RIM_IN, 19.f}, {P_TIRE_W, 0.245f}, {P_TIRE_ASPECT, 0.40f}, {P_RIM_STYLE, 1},
          {P_SPOKES, 10}, {P_RIM_FINISH, 0}, {P_PAINT_R, 0.04f}, {P_PAINT_G, 0.05f}, {P_PAINT_B, 0.07f},
          {P_PAINT_FINISH, 2}, {P_TRIM, 2}, {P_INTERIOR, 1}}},
        {"Valtorre Solenne", "F segment lüks sedan",
         {{P_LENGTH, 5.25f}, {P_WIDTH, 1.92f}, {P_HEIGHT, 1.48f}, {P_WHEELBASE, 0.60f}, {P_CLEARANCE, 0.13f},
          {P_HOOD_LEN, 0.31f}, {P_NOSE_H, 0.75f}, {P_WS_ANGLE, 28.f}, {P_ROOF_LEN, 0.24f}, {P_RW_ANGLE, 25.f},
          {P_DECK_LEN, 0.11f}, {P_DECK_H, 0.07f}, {P_BELT, 0.64f}, {P_BELT_RISE, 0.01f}, {P_NOSE_ROUND, 0.30f},
          {P_NOSE_SHAPE, 4.5f}, {P_TAIL_SHAPE, 5.0f}, {P_SIDE_BOX, 3.4f}, {P_TUMBLE, 0.12f}, {P_DOORS, 1},
          {P_PILLAR_C, 0.22f}, {P_HEAD_STYLE, 3}, {P_HEAD_SIZE, 0.45f}, {P_HEAD_SLANT, 0.2f}, {P_GRILLE_STYLE, 4},
          {P_GRILLE_SIZE, 0.85f}, {P_TAIL_STYLE, 0}, {P_CHROME, 1.0f}, {P_RIM_IN, 20.f}, {P_TIRE_ASPECT, 0.40f},
          {P_RIM_STYLE, 1}, {P_SPOKES, 7}, {P_RIM_FINISH, 4}, {P_PAINT_R, 0.36f}, {P_PAINT_G, 0.37f},
          {P_PAINT_B, 0.38f}, {P_PAINT_FINISH, 1}, {P_TRIM, 2}, {P_INTERIOR, 2}}},
        {"Valtorre Sovrana", "G segment amiral gemisi, iki renk",
         {{P_LENGTH, 5.35f}, {P_WIDTH, 1.97f}, {P_HEIGHT, 1.50f}, {P_WHEELBASE, 0.61f}, {P_HOOD_LEN, 0.33f},
          {P_NOSE_H, 0.82f}, {P_WS_ANGLE, 29.f}, {P_ROOF_LEN, 0.24f}, {P_RW_ANGLE, 26.f}, {P_DECK_LEN, 0.11f},
          {P_DECK_H, 0.08f}, {P_BELT, 0.65f}, {P_BELT_RISE, 0.0f}, {P_NOSE_ROUND, 0.26f}, {P_NOSE_SHAPE, 5.5f},
          {P_TAIL_SHAPE, 5.0f}, {P_SIDE_BOX, 3.6f}, {P_DOORS, 1}, {P_PILLAR_C, 0.26f}, {P_HEAD_STYLE, 5},
          {P_HEAD_SIZE, 0.35f}, {P_GRILLE_STYLE, 5}, {P_GRILLE_SIZE, 1.0f}, {P_TAIL_STYLE, 4}, {P_CHROME, 1.0f},
          {P_RIM_IN, 21.f}, {P_TIRE_ASPECT, 0.40f}, {P_RIM_STYLE, 5}, {P_RIM_FINISH, 4}, {P_TWO_TONE, 2},
          {P_PAINT_R, 0.80f}, {P_PAINT_G, 0.78f}, {P_PAINT_B, 0.74f}, {P_PAINT2_R, 0.10f}, {P_PAINT2_G, 0.11f},
          {P_PAINT2_B, 0.13f}, {P_PAINT_FINISH, 2}, {P_TRIM, 2}, {P_INTERIOR, 1}}},
        {"Valtorre Rocca", "Orta boy SUV",
         {{P_LENGTH, 4.75f}, {P_WIDTH, 1.92f}, {P_HEIGHT, 1.72f}, {P_WHEELBASE, 0.60f}, {P_CLEARANCE, 0.21f},
          {P_HOOD_LEN, 0.27f}, {P_NOSE_H, 0.90f}, {P_WS_ANGLE, 32.f}, {P_ROOF_LEN, 0.34f}, {P_ROOF_DROP, 0.03f},
          {P_RW_ANGLE, 66.f}, {P_DECK_LEN, 0.01f}, {P_BELT, 0.62f}, {P_BELT_RISE, 0.03f}, {P_NOSE_ROUND, 0.30f},
          {P_NOSE_SHAPE, 5.0f}, {P_TAIL_ROUND, 0.16f}, {P_TAIL_SHAPE, 6.0f}, {P_SIDE_BOX, 4.2f},
          {P_ROOF_BOX, 4.0f}, {P_FLARE, 0.03f}, {P_DOORS, 1}, {P_PILLAR_C, 0.22f}, {P_HEAD_STYLE, 3},
          {P_GRILLE_STYLE, 2}, {P_GRILLE_SIZE, 0.8f}, {P_TAIL_STYLE, 3}, {P_CLADDING, 0.8f}, {P_RIM_IN, 20.f},
          {P_TIRE_W, 0.255f}, {P_TIRE_ASPECT, 0.50f}, {P_RIM_STYLE, 0}, {P_RIM_FINISH, 1}, {P_PAINT_R, 0.20f},
          {P_PAINT_G, 0.24f}, {P_PAINT_B, 0.18f}, {P_PAINT_FINISH, 4}, {P_TRIM, 1}, {P_INTERIOR, 1}}},
        {"Valtorre Corteo", "Lüks MPV",
         {{P_LENGTH, 5.10f}, {P_WIDTH, 1.95f}, {P_HEIGHT, 1.85f}, {P_WHEELBASE, 0.62f}, {P_CLEARANCE, 0.16f},
          {P_HOOD_LEN, 0.18f}, {P_NOSE_H, 0.85f}, {P_WS_ANGLE, 36.f}, {P_ROOF_LEN, 0.50f}, {P_ROOF_DROP, 0.0f},
          {P_RW_ANGLE, 80.f}, {P_DECK_LEN, 0.0f}, {P_BELT, 0.52f}, {P_BELT_RISE, 0.0f}, {P_NOSE_ROUND, 0.36f},
          {P_NOSE_SHAPE, 4.0f}, {P_TAIL_ROUND, 0.14f}, {P_TAIL_SHAPE, 6.5f}, {P_SIDE_BOX, 5.0f},
          {P_ROOF_BOX, 5.0f}, {P_TUMBLE, 0.06f}, {P_DOORS, 1}, {P_PILLAR_C, 0.14f}, {P_HEAD_STYLE, 3},
          {P_HEAD_SIZE, 0.6f}, {P_GRILLE_STYLE, 4}, {P_GRILLE_SIZE, 0.9f}, {P_TAIL_STYLE, 3}, {P_CHROME, 0.9f},
          {P_RIM_IN, 19.f}, {P_TIRE_ASPECT, 0.50f}, {P_RIM_STYLE, 1}, {P_SPOKES, 8}, {P_PAINT_R, 0.03f},
          {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.035f}, {P_PAINT_FINISH, 1}, {P_TRIM, 2}, {P_INTERIOR, 2}}},
        {"Valtorre Strale", "Önden motorlu GT",
         {{P_LENGTH, 4.75f}, {P_WIDTH, 1.98f}, {P_HEIGHT, 1.29f}, {P_WHEELBASE, 0.59f}, {P_AXLE_SHIFT, 0.40f},
          {P_CLEARANCE, 0.11f}, {P_HOOD_LEN, 0.40f}, {P_NOSE_H, 0.50f}, {P_WS_ANGLE, 24.f}, {P_ROOF_LEN, 0.13f},
          {P_ROOF_DROP, 0.04f}, {P_RW_ANGLE, 17.f}, {P_DECK_LEN, 0.06f}, {P_DECK_H, 0.02f}, {P_BELT, 0.66f},
          {P_BELT_RISE, 0.06f}, {P_NOSE_ROUND, 0.38f}, {P_NOSE_SHAPE, 2.8f}, {P_TAIL_ROUND, 0.22f},
          {P_TAIL_SHAPE, 4.0f}, {P_SIDE_BOX, 2.6f}, {P_TUMBLE, 0.24f}, {P_ROOF_BOX, 2.4f}, {P_SHOULDER, 0.06f},
          {P_FLARE, 0.06f}, {P_WAIST, 0.03f}, {P_CREASE_H, 0.5f}, {P_HOOD_BULGE, 0.02f}, {P_DOORS, 0},
          {P_PILLAR_C, 0.30f}, {P_HEAD_STYLE, 1}, {P_HEAD_SIZE, 0.4f}, {P_HEAD_SLANT, 0.9f}, {P_GRILLE_STYLE, 2},
          {P_GRILLE_SIZE, 0.6f}, {P_INTAKE, 0.7f}, {P_SPLITTER, 1}, {P_TAIL_STYLE, 0}, {P_TAIL_SIZE, 0.3f},
          {P_EXHAUST, 2}, {P_DIFFUSER, 0.8f}, {P_SPOILER, 1}, {P_MIRROR, 1}, {P_SIDE_VENT, 0.6f},
          {P_HOOD_VENT, 2}, {P_CHROME, 0.0f}, {P_RIM_IN, 21.f}, {P_TIRE_W, 0.295f}, {P_TIRE_ASPECT, 0.30f},
          {P_RIM_STYLE, 3}, {P_SPOKES, 10}, {P_RIM_FINISH, 2}, {P_CALIPER, 1}, {P_BRAKE_SIZE, 0.9f},
          {P_PAINT_R, 0.06f}, {P_PAINT_G, 0.20f}, {P_PAINT_B, 0.13f}, {P_PAINT_FINISH, 1}, {P_TRIM, 0},
          {P_GLASS_TINT, 0.55f}, {P_INTERIOR, 1}}},
    };
    return P;
}
int presetCount() { return int(presets().size()); }
const char* presetName(int i) { return presets()[i].name; }
const char* presetDesc(int i) { return presets()[i].desc; }
Spec preset(int i) {
    Spec s;
    for (auto& kv : presets()[i].v) s.set(kv.first, kv.second);
    std::memset(s.name, 0, sizeof(s.name));
    std::snprintf(s.name, sizeof(s.name), "%s", presets()[i].name);
    return s;
}

} // namespace vg
