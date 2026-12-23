// kitbuild - builds the Valtorre part library (.vkit v3) from authored/generated glTF cars,
// standalone 3D wheel rims, and conformal bay-fitted modular parts (headlamps, grilles, bumpers,
// taillamps, hood scoops, spoilers, side mirrors).
//
//   kitbuild <generated_kit_src folder> <out.vkit>
#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf/cgltf.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include "smoothnormals.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#include "../core/vk_format.h"
#include "isect.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace vg;

// ------------------------------------------------------------------ minimal JSON reader (for .bays.json & manifest.json)
struct JVal {
    enum Type { J_NULL, J_NUM, J_STR, J_ARR, J_OBJ } type = J_NULL;
    double num = 0;
    std::string str;
    std::vector<JVal> arr;
    std::map<std::string, JVal> obj;
    const JVal& operator[](const char* k) const {
        static const JVal nil;
        auto it = obj.find(k);
        return it == obj.end() ? nil : it->second;
    }
    const JVal& at(size_t i) const {
        static const JVal nil;
        return i < arr.size() ? arr[i] : nil;
    }
    int asInt(int def = 0) const { return type == J_NUM ? int(std::lround(num)) : def; }
    float asFloat(float def = 0.f) const { return type == J_NUM ? float(num) : def; }
    std::string asStr(const char* def = "") const { return type == J_STR ? str : std::string(def); }
};

struct JParser {
    const char* s;
    size_t i = 0, n = 0;
    void ws() { while (i < n && std::isspace((unsigned char)s[i])) ++i; }
    std::string parseStr() {
        std::string r;
        if (i < n && s[i] == '"') ++i;
        while (i < n && s[i] != '"') {
            if (s[i] == '\\' && i + 1 < n) {
                ++i;
                char c = s[i++];
                if (c == 'n') r += '\n';
                else if (c == 't') r += '\t';
                else if (c == 'u' && i + 4 <= n) {   // \uXXXX (Python's json.dump), written as UTF-8
                    unsigned u = unsigned(std::strtoul(std::string(s + i, 4).c_str(), nullptr, 16));
                    i += 4;
                    if (u < 0x80) r += char(u);
                    else if (u < 0x800) { r += char(0xC0 | (u >> 6)); r += char(0x80 | (u & 63)); }
                    else { r += char(0xE0 | (u >> 12)); r += char(0x80 | ((u >> 6) & 63)); r += char(0x80 | (u & 63)); }
                }
                else r += c;
            } else r += s[i++];
        }
        if (i < n && s[i] == '"') ++i;
        return r;
    }
    JVal parse() {
        ws();
        JVal v;
        if (i >= n) return v;
        char c = s[i];
        if (c == '"') { v.type = JVal::J_STR; v.str = parseStr(); return v; }
        if (c == '[') {
            v.type = JVal::J_ARR; ++i; ws();
            while (i < n && s[i] != ']') {
                v.arr.push_back(parse()); ws();
                if (i < n && s[i] == ',') { ++i; ws(); }
            }
            if (i < n && s[i] == ']') ++i;
            return v;
        }
        if (c == '{') {
            v.type = JVal::J_OBJ; ++i; ws();
            while (i < n && s[i] != '}') {
                std::string k = parseStr(); ws();
                if (i < n && s[i] == ':') ++i;
                v.obj[k] = parse(); ws();
                if (i < n && s[i] == ',') { ++i; ws(); }
            }
            if (i < n && s[i] == '}') ++i;
            return v;
        }
        if (c == '-' || std::isdigit((unsigned char)c)) {
            v.type = JVal::J_NUM;
            char* end = nullptr;
            v.num = std::strtod(s + i, &end);
            if (end && end > s + i) i = size_t(end - s); else ++i;
            return v;
        }
        while (i < n && std::isalpha((unsigned char)s[i])) ++i;
        return v;
    }
};

static bool loadJsonFile(const std::string& path, JVal& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string txt;
    char buf[4096];
    size_t r;
    while ((r = std::fread(buf, 1, sizeof(buf), f)) > 0) txt.append(buf, r);
    std::fclose(f);
    JParser jp{txt.c_str(), 0, txt.size()};
    out = jp.parse();
    return out.type == JVal::J_OBJ;
}

static bool fileExists(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

// ------------------------------------------------------------------ helpers
struct V3 { float x, y, z; };
static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
static bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
static bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }
static float s2l(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
static float l2s(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f; }

// glTF (Blender export): +X forward, +Y up, left side -Z  ->  out: left +X, up +Y, forward +Z
static V3 toOut(V3 g) { return {-g.z, g.y, g.x}; }

struct Geo {
    std::vector<V3> pos, nrm;
    std::vector<uint32_t> idx;
    void append(const Geo& o) {
        uint32_t b = uint32_t(pos.size());
        pos.insert(pos.end(), o.pos.begin(), o.pos.end());
        nrm.insert(nrm.end(), o.nrm.begin(), o.nrm.end());
        for (uint32_t i : o.idx) idx.push_back(b + i);
    }
};
struct BPart {
    std::string name;
    int kind = PK_STATIC, category = KC_EXTERIOR;
    V3 pivot{0, 0, 0}, axis{0, 1, 0};
    float openAngle = 0;
    std::map<int, Geo> geo;
};

// ------------------------------------------------------------------ materials
static Material convertMaterial(const cgltf_material* gm, bool* isBrakeRotating = nullptr) {
    Material m{};
    m.name = gm && gm->name ? gm->name : "default";
    const std::string& n = m.name;
    float bc[4] = {0.5f, 0.5f, 0.5f, 1};
    float metal = 0, rough = 0.5f;
    if (gm && gm->has_pbr_metallic_roughness) {
        for (int i = 0; i < 4; ++i) bc[i] = gm->pbr_metallic_roughness.base_color_factor[i];
        metal = gm->pbr_metallic_roughness.metallic_factor;
        rough = gm->pbr_metallic_roughness.roughness_factor;
    }
    float texAlpha = 1;
    if (gm && gm->has_pbr_metallic_roughness && gm->pbr_metallic_roughness.base_color_texture.texture) {
        const cgltf_image* im = gm->pbr_metallic_roughness.base_color_texture.texture->image;
        if (im && im->buffer_view) {
            const uint8_t* data = (const uint8_t*)im->buffer_view->buffer->data + im->buffer_view->offset;
            int w, h, c;
            unsigned char* px = stbi_load_from_memory(data, int(im->buffer_view->size), &w, &h, &c, 4);
            if (px) {
                double acc[3] = {0, 0, 0}, aw = 0;
                for (int i = 0; i < w * h; ++i) {
                    double a = px[i * 4 + 3] / 255.0;
                    for (int k = 0; k < 3; ++k) acc[k] += s2l(px[i * 4 + k] / 255.f) * a;
                    aw += a;
                }
                for (int k = 0; k < 3; ++k) bc[k] *= aw > 0 ? float(acc[k] / aw) : 0.f;
                texAlpha = float(aw / std::max(1, w * h));
                stbi_image_free(px);
            }
        }
    }
    for (int i = 0; i < 3; ++i) m.base[i] = bc[i];
    m.metallic = metal; m.roughness = rough;
    m.clearcoat = gm && gm->has_clearcoat ? gm->clearcoat.clearcoat_factor : 0;
    m.clearcoatRoughness = gm && gm->has_clearcoat ? gm->clearcoat.clearcoat_roughness_factor : 0.03f;
    m.opacity = 1; m.flakes = 0; m.flags = 0; m.role = R_NONE;
    bool transmission = gm && gm->has_transmission && gm->transmission.transmission_factor > 0;
    bool blend = gm && gm->alpha_mode == cgltf_alpha_mode_blend;
    if (transmission || blend) {
        m.flags |= MF_TRANSPARENT;
        if (transmission) {
            for (int i = 0; i < 3; ++i) m.base[i] = bc[i] * 0.10f;
            m.opacity = std::max(0.22f, std::min(0.6f, bc[3] + 0.08f));
        } else m.opacity = std::max(0.12f, bc[3] * texAlpha);
        if (!transmission && texAlpha < 0.98f && texAlpha > 0.2f) {
            m.flags &= ~uint32_t(MF_TRANSPARENT); m.opacity = 1;
            for (int i = 0; i < 3; ++i) m.base[i] *= texAlpha;
            m.metallic *= texAlpha; m.roughness = std::max(m.roughness, 0.6f);
        }
    }
    // Explicit naming guarantee for Blender 5.0 EEVEE Next glass & clear/red lamp cover lenses
    if (starts(n, "Glass_") || starts(n, "Lens_")) {
        m.flags |= MF_TRANSPARENT;
        m.clearcoat = 1.0f; m.clearcoatRoughness = 0.01f; m.roughness = 0.03f;
        if (starts(n, "Glass_")) {
            m.opacity = has(n, "Windscreen") ? 0.30f : 0.36f;
        } else if (has(n, "Clear")) {
            m.opacity = 0.15f;
        } else {
            m.opacity = 0.34f;
        }
    }
    if (gm) for (int i = 0; i < 3; ++i) m.emissive[i] = gm->emissive_factor[i];
    float emi = gm ? std::max({gm->emissive_factor[0], gm->emissive_factor[1], gm->emissive_factor[2]}) : 0;
    if (gm && gm->has_emissive_strength) emi *= gm->emissive_strength.emissive_strength;

    auto lamp = [&](uint32_t f, float r, float g, float b) {
        m.flags |= f | MF_EMISSIVE; m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = b; m.emissiveStrength = 1;
    };
    if (starts(n, "Lamp_DRL") || has(n, "LED_DRL")) lamp(MF_LIGHT_DRL, 1.0f, 0.97f, 0.92f);
    else if (starts(n, "Lamp_Low") || starts(n, "Lamp_High") || starts(n, "Lamp_Fog")) lamp(MF_LIGHT_HEAD, 1.0f, 0.95f, 0.86f);
    else if (starts(n, "Lamp_Tail")) lamp(MF_LIGHT_TAIL, 1.0f, 0.03f, 0.015f);
    else if (starts(n, "Lamp_Brake")) lamp(MF_LIGHT_BRAKE, 1.0f, 0.02f, 0.01f);
    else if (starts(n, "Lamp_Turn")) lamp(MF_LIGHT_INDICATOR, 1.0f, 0.42f, 0.04f);
    else if (starts(n, "Lamp_Reverse")) lamp(MF_LIGHT_REVERSE, 1.0f, 1.0f, 1.0f);
    else if (starts(n, "Screen_") || emi > 0.01f) {
        m.flags |= MF_EMISSIVE | MF_SCREEN;
        if (emi <= 0.01f) { m.emissive[0] = 0.12f; m.emissive[1] = 0.36f; m.emissive[2] = 0.68f; }
        m.emissiveStrength = 1;
    }

    // Recolour roles
    if ((starts(n, "Paint") && !starts(n, "Paint2") && !has(n, "Perforated")) || has(n, "Door_Jamb_Paint")) {
        m.role = R_PAINT; m.flags |= MF_PAINT; m.clearcoat = 1.0f; m.clearcoatRoughness = 0.02f;
    }
    else if (starts(n, "BodyTrim")) m.role = R_BODY_TRIM;
    else if ((starts(n, "Rim_") && !has(n, "Barrel")) || starts(n, "Wheel_Gunmetal")) m.role = R_RIM;
    else if (has(n, "Rim_Barrel")) m.role = R_RIM_ACCENT;
    else if (starts(n, "Caliper")) m.role = R_CALIPER;
    else if (starts(n, "Chrome")) m.role = R_BRIGHT;
    else if ((m.flags & MF_TRANSPARENT) && starts(n, "Glass")) m.role = R_GLASS;
    else if (starts(n, "Leather") || starts(n, "Pelle") || starts(n, "Cuoio")) m.role = R_LEATHER;
    if (m.role == R_PAINT && m.metallic > 0.3f) { m.flakes = 0.6f; m.flags |= MF_FLAKES; }
    if (isBrakeRotating) *isBrakeRotating = (starts(n, "Brake_Disc") || starts(n, "Alu_Satin"));
    return m;
}

// ------------------------------------------------------------------ glTF reading
static cgltf_data* g_data = nullptr;
struct Loaded {
    cgltf_data* d = nullptr;
    std::vector<Material> mats;
    std::vector<bool> brakeRot;
    ~Loaded() { if (d) cgltf_free(d); }
};
static bool loadGLB(const std::string& path, Loaded& L) {
    cgltf_options o{};
    if (cgltf_parse_file(&o, path.c_str(), &L.d) != cgltf_result_success) return false;
    if (cgltf_load_buffers(&o, L.d, path.c_str()) != cgltf_result_success) return false;
    g_data = L.d;
    for (size_t i = 0; i < L.d->materials_count; ++i) { bool br; L.mats.push_back(convertMaterial(&L.d->materials[i], &br)); L.brakeRot.push_back(br); }
    return true;
}
static std::string nodeName(const cgltf_node* n) { return n && n->name ? n->name : ""; }

static void nodeGeo(const cgltf_node* nd, std::map<int, Geo>& out, const float* rel = nullptr,
                    const std::function<int(int)>& matFilter = nullptr) {
    float M[16]; cgltf_node_transform_world(nd, M);
    float A[9] = {M[0], M[1], M[2], M[4], M[5], M[6], M[8], M[9], M[10]};
    auto ax = [&](int r, int c) { return A[c * 3 + r]; };
    float det = ax(0, 0) * (ax(1, 1) * ax(2, 2) - ax(1, 2) * ax(2, 1)) - ax(0, 1) * (ax(1, 0) * ax(2, 2) - ax(1, 2) * ax(2, 0)) +
                ax(0, 2) * (ax(1, 0) * ax(2, 1) - ax(1, 1) * ax(2, 0));
    float C[3][3];
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3;
            C[r][c] = ax(r1, c1) * ax(r2, c2) - ax(r1, c2) * ax(r2, c1);
        }
    float sgn = det < 0 ? -1.f : 1.f;
    for (size_t p = 0; p < nd->mesh->primitives_count; ++p) {
        const cgltf_primitive* pr = &nd->mesh->primitives[p];
        if (pr->type != cgltf_primitive_type_triangles) continue;
        const cgltf_accessor *pa = nullptr, *na = nullptr;
        for (size_t k = 0; k < pr->attributes_count; ++k) {
            if (pr->attributes[k].type == cgltf_attribute_type_position) pa = pr->attributes[k].data;
            if (pr->attributes[k].type == cgltf_attribute_type_normal) na = pr->attributes[k].data;
        }
        if (!pa) continue;
        int mat = pr->material ? int(pr->material - g_data->materials) : 0;
        if (matFilter) { mat = matFilter(mat); if (mat < 0) continue; }
        Geo g;
        g.pos.resize(pa->count); g.nrm.resize(pa->count);
        for (size_t i = 0; i < pa->count; ++i) {
            float v[3]; cgltf_accessor_read_float(pa, i, v, 3);
            V3 w = {M[0] * v[0] + M[4] * v[1] + M[8] * v[2] + M[12], M[1] * v[0] + M[5] * v[1] + M[9] * v[2] + M[13],
                    M[2] * v[0] + M[6] * v[1] + M[10] * v[2] + M[14]};
            if (rel) w = {w.x - rel[0], w.y - rel[1], w.z - rel[2]};
            g.pos[i] = toOut(w);
            float n[3] = {0, 1, 0};
            if (na) cgltf_accessor_read_float(na, i, n, 3);
            V3 wn = {C[0][0] * n[0] + C[0][1] * n[1] + C[0][2] * n[2], C[1][0] * n[0] + C[1][1] * n[1] + C[1][2] * n[2],
                     C[2][0] * n[0] + C[2][1] * n[1] + C[2][2] * n[2]};
            wn = wn * sgn;
            float l = len(wn); if (l > 0) wn = wn * (1 / l);
            g.nrm[i] = toOut(wn);
        }
        size_t ic = pr->indices ? pr->indices->count : pa->count;
        for (size_t i = 0; i + 2 < ic; i += 3) {
            uint32_t a = pr->indices ? uint32_t(cgltf_accessor_read_index(pr->indices, i)) : uint32_t(i);
            uint32_t b = pr->indices ? uint32_t(cgltf_accessor_read_index(pr->indices, i + 1)) : uint32_t(i + 1);
            uint32_t c = pr->indices ? uint32_t(cgltf_accessor_read_index(pr->indices, i + 2)) : uint32_t(i + 2);
            if (det < 0) std::swap(b, c);
            g.idx.push_back(a); g.idx.push_back(b); g.idx.push_back(c);
        }
        out[mat].append(g);
    }
}

// ------------------------------------------------------------------ mesh encoding
struct EncodedStats { size_t tris[4] = {0, 0, 0, 0}; size_t bytes = 0; };
static EncodedStats g_stats;
static const std::vector<Material>* g_mats = nullptr;
static size_t g_splitCorners = 0;
static const float kCreaseGlass = 30.f, kCreaseOther = 45.f;
static const float kLodErr[4] = {0, 0.0006f, 0.0030f, 0.0110f};

// Exact normals of the generated body skins (bodies/<slug>.nrm, left half). A vertex of the skin takes the
// normal of the surface function instead of the mean of the triangles around it.
struct NormalField {
    std::vector<std::array<float, 6>> v;
    std::map<std::array<int, 3>, std::vector<uint32_t>> cell;
    size_t used = 0;
    static std::array<int, 3> key(float x, float y, float z) { return {int(std::floor(x * 500)), int(std::floor(y * 500)), int(std::floor(z * 500))}; }
    void load(const std::string& path) {
        v.clear(); cell.clear(); used = 0;
        FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return;
        std::array<float, 6> r;
        while (std::fread(r.data(), sizeof(float), 6, f) == 6) { cell[key(r[0], r[1], r[2])].push_back(uint32_t(v.size())); v.push_back(r); }
        std::fclose(f);
    }
    void apply(const V3& p, V3& n) {
        float s = p.x < 0 ? -1.f : 1.f, x = std::fabs(p.x), best = 1.5e-4f * 1.5e-4f; const std::array<float, 6>* hit = nullptr;
        auto k = key(x, p.y, p.z);
        for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) for (int c = -1; c <= 1; ++c) {
            auto it = cell.find({k[0] + a, k[1] + b, k[2] + c});
            if (it == cell.end()) continue;
            for (uint32_t i : it->second) {
                const auto& r = v[i]; float d = (r[0] - x) * (r[0] - x) + (r[1] - p.y) * (r[1] - p.y) + (r[2] - p.z) * (r[2] - p.z);
                if (d < best) { best = d; hit = &r; }
            }
        }
        if (!hit) return;
        V3 e = {(*hit)[3] * s, (*hit)[4], (*hit)[5]};
        if (e.x * n.x + e.y * n.y + e.z * n.z < 0.5f) return;   // another surface through the same point: a panel edge, the inner skin
        n = e; ++used;
    }
};
static NormalField* g_field = nullptr;
// Lamps and grilles are cut into the sheet at run time. A simplified sheet has needles and small folds there that
// cannot be cut cleanly, so levels 1 and 2 keep every vertex around the lamp and grille bays.
static std::vector<std::array<float, 6>> g_keep;

static void writeMesh(ByteWriter& w, const std::map<int, Geo>& geoIn, int category, const std::vector<int>& matRemap, float errScale = 1.0f) {
    std::vector<V3> pos, nrm;
    std::vector<std::pair<int, std::vector<uint32_t>>> groups;
    for (auto& kv : geoIn) {
        if (kv.second.idx.empty()) continue;
        uint32_t base = uint32_t(pos.size());
        pos.insert(pos.end(), kv.second.pos.begin(), kv.second.pos.end());
        nrm.insert(nrm.end(), kv.second.nrm.begin(), kv.second.nrm.end());
        std::vector<uint32_t> idx;
        for (uint32_t i : kv.second.idx) idx.push_back(base + i);
        groups.push_back({matRemap.empty() ? kv.first : matRemap[kv.first], idx});
    }
    if (pos.empty()) {
        w.u32(0);
        for (int i = 0; i < 6; ++i) w.f32(0.f);
        w.u32(0);
        w.u8(1);
        w.u32(0); w.u16(0); w.u32(0);
        return;
    }
    {
        std::vector<std::array<float, 3>> P(pos.size()), N(pos.size());
        for (size_t i = 0; i < pos.size(); ++i) { P[i] = {pos[i].x, pos[i].y, pos[i].z}; N[i] = {nrm[i].x, nrm[i].y, nrm[i].z}; }
        for (auto& g : groups) {
            bool glass = g_mats && g.first < int(g_mats->size()) && ((*g_mats)[g.first].role == R_GLASS || ((*g_mats)[g.first].flags & MF_TRANSPARENT));
            g_splitCorners += smoothnormals::run(P, N, g.second.data(), g.second.size(), [](uint32_t) {}, glass ? kCreaseGlass : kCreaseOther);
        }
        pos.resize(P.size()); nrm.resize(N.size());
        for (size_t i = 0; i < P.size(); ++i) { pos[i] = {P[i][0], P[i][1], P[i][2]}; nrm[i] = {N[i][0], N[i][1], N[i][2]}; }
        if (g_field) for (size_t i = 0; i < pos.size(); ++i) g_field->apply(pos[i], nrm[i]);
    }
    {
        std::vector<float> stream(pos.size() * 6);
        for (size_t i = 0; i < pos.size(); ++i) { stream[i * 6] = pos[i].x; stream[i * 6 + 1] = pos[i].y; stream[i * 6 + 2] = pos[i].z; stream[i * 6 + 3] = nrm[i].x; stream[i * 6 + 4] = nrm[i].y; stream[i * 6 + 5] = nrm[i].z; }
        std::vector<uint32_t> remap(pos.size());
        size_t nv = meshopt_generateVertexRemap(remap.data(), nullptr, pos.size(), stream.data(), pos.size(), sizeof(float) * 6);
        std::vector<V3> p2(nv), n2(nv);
        for (size_t i = 0; i < pos.size(); ++i) { p2[remap[i]] = pos[i]; n2[remap[i]] = nrm[i]; }
        for (auto& g : groups) for (auto& i : g.second) i = remap[i];
        pos.swap(p2); nrm.swap(n2);
    }
    int lodCount = 4;
    std::vector<std::vector<std::pair<int, std::vector<uint32_t>>>> lods(lodCount);
    lods[0] = groups;
    float bmin[3] = {1e9f, 1e9f, 1e9f}, bmax[3] = {-1e9f, -1e9f, -1e9f};
    for (auto& p : pos) { float c[3] = {p.x, p.y, p.z}; for (int i = 0; i < 3; ++i) { bmin[i] = std::min(bmin[i], c[i]); bmax[i] = std::max(bmax[i], c[i]); } }
    float diag = std::sqrt((bmax[0] - bmin[0]) * (bmax[0] - bmin[0]) + (bmax[1] - bmin[1]) * (bmax[1] - bmin[1]) + (bmax[2] - bmin[2]) * (bmax[2] - bmin[2]));
    std::vector<unsigned char> lock;
    if (!g_keep.empty()) {
        lock.assign(pos.size(), 0);
        for (size_t i = 0; i < pos.size(); ++i) for (auto& k : g_keep) {
            float x = std::fabs(pos[i].x);
            if (x > k[0] && x < k[1] && pos[i].y > k[2] && pos[i].y < k[3] && pos[i].z > k[4] && pos[i].z < k[5]) lock[i] = 1;
        }
    }
    for (int l = 1; l < lodCount; ++l) {
        for (auto& g : groups) {
            if (category == KC_INTERIOR && l >= 2) continue;
            if (category == KC_UNDERBODY && l >= 3) continue;
            if (diag < 0.04f && l >= 2) continue;
            std::vector<uint32_t> dst(g.second.size());
            float err = 0;
            unsigned opts = meshopt_SimplifyErrorAbsolute | (l < 3 ? meshopt_SimplifyLockBorder : 0);
            static const float nw[3] = {0.6f, 0.6f, 0.6f};
            size_t n = meshopt_simplifyWithAttributes(dst.data(), g.second.data(), g.second.size(), &pos[0].x, pos.size(), sizeof(V3),
                                                      &nrm[0].x, sizeof(V3), nw, 3, lock.empty() || l == 3 ? nullptr : lock.data(),
                                                      std::max<size_t>(3, g.second.size() / 60 / 3 * 3), kLodErr[l] * std::fabs(errScale) * (errScale < 0 && l <= 2 ? 0.f : 1.f), opts, &err);
            dst.resize(n);
            if (n) lods[l].push_back({g.first, dst});
        }
    }
    for (auto& L : lods) for (auto& g : L) meshopt_optimizeVertexCache(g.second.data(), g.second.data(), g.second.size(), pos.size());
    std::vector<uint32_t> all;
    for (auto& g : lods[0]) all.insert(all.end(), g.second.begin(), g.second.end());
    std::vector<uint32_t> remap(pos.size());
    size_t nv = meshopt_optimizeVertexFetchRemap(remap.data(), all.data(), all.size(), pos.size());
    std::vector<V3> p2(nv), n2(nv);
    for (size_t i = 0; i < pos.size(); ++i) if (remap[i] != ~0u) { p2[remap[i]] = pos[i]; n2[remap[i]] = nrm[i]; }
    for (auto& L : lods) for (auto& g : L) for (auto& i : g.second) i = remap[i];
    pos.swap(p2); nrm.swap(n2);
    float qmin[3], qext[3];
    for (int i = 0; i < 3; ++i) { qmin[i] = bmin[i]; qext[i] = std::max(1e-6f, bmax[i] - bmin[i]); }
    std::vector<QVertex> qv(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) {
        float c[3] = {pos[i].x, pos[i].y, pos[i].z}, n[3] = {nrm[i].x, nrm[i].y, nrm[i].z};
        for (int k = 0; k < 3; ++k) qv[i].p[k] = uint16_t(std::lround(std::max(0.f, std::min(1.f, (c[k] - qmin[k]) / qext[k])) * 65535.f));
        qv[i].pad = 0;
        octEncode(n, qv[i].n);
    }
    w.u32(uint32_t(qv.size()));
    for (int i = 0; i < 3; ++i) w.f32(qmin[i]);
    for (int i = 0; i < 3; ++i) w.f32(qext[i]);
    std::vector<uint8_t> vb(meshopt_encodeVertexBufferBound(qv.size(), sizeof(QVertex)));
    vb.resize(meshopt_encodeVertexBuffer(vb.data(), vb.size(), qv.data(), qv.size(), sizeof(QVertex)));
    w.bytes(vb);
    g_stats.bytes += vb.size();
    w.u8(uint8_t(lodCount));
    for (int l = 0; l < lodCount; ++l) {
        std::vector<uint32_t> ib;
        std::vector<Submesh> subs;
        for (auto& g : lods[l]) {
            Submesh s; s.material = g.first; s.firstIndex = uint32_t(ib.size()); s.indexCount = uint32_t(g.second.size());
            ib.insert(ib.end(), g.second.begin(), g.second.end());
            subs.push_back(s);
        }
        g_stats.tris[l] += ib.size() / 3;
        w.u32(uint32_t(ib.size()));
        w.u16(uint16_t(subs.size()));
        for (auto& s : subs) { w.u16(uint16_t(s.material)); w.u32(s.firstIndex); w.u32(s.indexCount); }
        std::vector<uint8_t> eb(meshopt_encodeIndexBufferBound(ib.size(), qv.size()));
        eb.resize(ib.empty() ? 0 : meshopt_encodeIndexBuffer(eb.data(), eb.size(), ib.data(), ib.size()));
        w.bytes(eb);
        g_stats.bytes += eb.size();
    }
}

static void writePart(ByteWriter& w, const BPart& p, const std::vector<int>& matRemap, float errScale = 1.0f) {
    w.str(p.name); w.u8(uint8_t(p.kind)); w.u8(uint8_t(p.category));
    w.f32(p.pivot.x); w.f32(p.pivot.y); w.f32(p.pivot.z);
    w.f32(p.axis.x); w.f32(p.axis.y); w.f32(p.axis.z);
    w.f32(p.openAngle);
    writeMesh(w, p.geo, p.category, matRemap, errScale);
}

// ------------------------------------------------------------------ classification
static const char* kInteriorPrefixes[] = {
    "Cabin", "Parcel_Shelf", "Boot_Wall", "Dash", "Cluster", "Center_Screen", "Console", "Seat_", "Steering_", "Pedal",
    "Armrest", "Binnacle", "Bulkhead", "Cup_", "Door_Release", "Driver_Pod", "Footrest", "Gear_", "Glovebox", "HVAC",
    "Interior_Mirror", "Mat_Footwell", "Mode_", "Reading_Lamp", "Roof_Console", "Roof_SOS", "Screen_", "Stack", "Start_",
    "Sun_Visor", "Toe_Board", "Vent_Round", "Carpet", "Airbag", "Shift_Paddle", "Stalk", "Wheel_Airbag", "Wheel_Badge",
    "Wheel_Button", "Wheel_Emblem", "Wheel_Icon", "Wheel_Pod", "Wheel_Rim", "Wheel_Roller", "Wheel_ShiftLED", "Wheel_Spoke",
    "Wheel_Stitch", "Headliner", nullptr};
static const char* kUnderPrefixes[] = {"Underbody", "Susp_", "Subframe", "Halfshaft", "Gearbox", "Undertray", "Exhaust_System",
                                       "Radiator", nullptr};
static int categoryOf(const std::string& n, const std::vector<std::string>& ancestors) {
    for (auto& a : ancestors) if (a == "Steering_Pivot" || a == "Cabin") return KC_INTERIOR;
    for (int i = 0; kInteriorPrefixes[i]; ++i) if (starts(n, kInteriorPrefixes[i])) return KC_INTERIOR;
    for (int i = 0; kUnderPrefixes[i]; ++i) if (starts(n, kUnderPrefixes[i])) return KC_UNDERBODY;
    return KC_EXTERIOR;
}

// ------------------------------------------------------------------ body definitions
struct BodyDef { const char* slug; const char* legacyFile; const char* name; const char* desc; };
static const BodyDef kBodies[] = {
    {"sferza",  "blender/valtorre_sferza_konsept.glb",   "Sferza",  "Orta motorlu süper GT"},
    {"gemma",   "filo/a_gemma/valtorre_gemma.glb",       "Gemma",   "Kompakt spor hatchback"},
    {"ondina",  "filo/b_ondina/valtorre_ondina.glb",     "Ondina",  "Kompakt crossover SUV"},
    {"lucerna", "filo/e_lucerna/valtorre_lucerna.glb",   "Lucerna", "E segment spor iş sedanı"},
    {"solenne", "filo/f_solenne/valtorre_solenne.glb",   "Solenne", "F segment lüks fastback GT"},
    {"sovrana", "filo/g_sovrana/valtorre_sovrana.glb",   "Sovrana", "G segment amiral gemisi sedan"},
    {"rocca",   "filo/j_rocca/valtorre_rocca.glb",       "Rocca",   "Orta boy atletik SUV"},
    {"corteo",  "filo/m_corteo/valtorre_corteo.glb",     "Corteo",  "4x4 Overland arazi SUV"},
    {"strale",  "filo/s_strale/valtorre_strale.glb",     "Ruvera",  "Önden motorlu Fastback / Muscle GT"},
};
static const int kBodyCount = int(sizeof(kBodies) / sizeof(kBodies[0]));

// ------------------------------------------------------------------ interior out of the wheels
struct WheelEnv { V3 hub; float r, halfW; };
static bool insideEnv(const std::vector<WheelEnv>& env, V3 p, float grow) {
    for (auto& e : env) {
        V3 q = p - e.hub;
        if (std::fabs(q.x) < e.halfW + grow && std::sqrt(q.y * q.y + q.z * q.z) < e.r + grow) return true;
    }
    return false;
}
static size_t carveWheels(Geo& g, const std::vector<WheelEnv>& env) {
    for (int pass = 0; pass < 12; ++pass) {
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> mid;
        auto midOf = [&](uint32_t a, uint32_t b) -> uint32_t {
            if (a > b) std::swap(a, b);
            auto it = mid.find({a, b});
            if (it != mid.end()) return it->second;
            V3 pa = g.pos[a], pb = g.pos[b], e = pb - pa;
            uint32_t r = ~0u;
            if (dot(e, e) > 0.02f * 0.02f) {
                bool near = false;
                for (int k = 0; k <= 8 && !near; ++k) near = insideEnv(env, pa + e * (k / 8.f), 0.03f + 0.5f * std::sqrt(dot(e, e)) / 8.f);
                if (near) {
                    r = uint32_t(g.pos.size());
                    g.pos.push_back(pa + e * 0.5f);
                    V3 n = g.nrm[a] + g.nrm[b]; float l = std::sqrt(dot(n, n));
                    g.nrm.push_back(l > 1e-9f ? n * (1.f / l) : g.nrm[a]);
                }
            }
            mid[{a, b}] = r;
            return r;
        };
        std::vector<uint32_t> out;
        size_t nv = g.pos.size();
        for (size_t i = 0; i + 2 < g.idx.size(); i += 3) {
            uint32_t v[3] = {g.idx[i], g.idx[i + 1], g.idx[i + 2]};
            uint32_t m[3] = {midOf(v[0], v[1]), midOf(v[1], v[2]), midOf(v[2], v[0])};
            int n = (m[0] != ~0u) + (m[1] != ~0u) + (m[2] != ~0u);
            auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { out.push_back(a); out.push_back(b); out.push_back(c); };
            if (n == 0) { tri(v[0], v[1], v[2]); continue; }
            if (n == 3) { tri(v[0], m[0], m[2]); tri(m[0], v[1], m[1]); tri(m[2], m[1], v[2]); tri(m[0], m[1], m[2]); continue; }
            int r = 0;
            if (n == 1) { while (m[r] == ~0u) ++r; }
            else { while (!(m[r] != ~0u && m[(r + 1) % 3] != ~0u)) ++r; }
            uint32_t a = v[r], b = v[(r + 1) % 3], c = v[(r + 2) % 3], mab = m[r], mbc = m[(r + 1) % 3];
            if (n == 1) { tri(a, mab, c); tri(mab, b, c); }
            else { tri(mab, b, mbc); tri(a, mab, mbc); tri(a, mbc, c); }
        }
        g.idx.swap(out);
        if (g.pos.size() == nv) break;
    }
    std::vector<uint32_t> keep;
    size_t dropped = 0;
    for (size_t i = 0; i + 2 < g.idx.size(); i += 3) {
        V3 c = (g.pos[g.idx[i]] + g.pos[g.idx[i + 1]] + g.pos[g.idx[i + 2]]) * (1.f / 3.f);
        if (insideEnv(env, c, 0.f)) { ++dropped; continue; }
        keep.insert(keep.end(), {g.idx[i], g.idx[i + 1], g.idx[i + 2]});
    }
    g.idx.swap(keep);
    return dropped;
}

// ------------------------------------------------------------------ layer separation safety net
struct LayerStats { size_t pieces = 0, moved = 0, welded = 0; };
static LayerStats separateLayers(std::map<std::string, BPart>& parts) {
    LayerStats st;
    const float kClose = 0.0005f, kMove = 0.001f, kCell = 0.03f;
    struct K { long long x, y, z; bool operator==(const K& o) const { return x == o.x && y == o.y && z == o.z; } };
    struct KH { size_t operator()(const K& k) const { return size_t(k.x * 73856093LL ^ k.y * 19349663LL ^ k.z * 83492791LL); } };
    auto key = [](V3 p) { return K{std::llround(p.x * 1e5), std::llround(p.y * 1e5), std::llround(p.z * 1e5)}; };
    std::vector<Geo*> geos;
    for (auto& kv : parts) for (auto& g : kv.second.geo) if (!g.second.idx.empty()) geos.push_back(&g.second);
    std::unordered_map<K, uint64_t, KH> owners;
    for (size_t gi = 0; gi < geos.size(); ++gi) for (auto& v : geos[gi]->pos) owners[key(v)] |= 1ull << (gi % 64);
    struct TR { uint32_t g, i; };
    std::unordered_map<K, std::vector<TR>, KH> grid;
    auto cellOf = [&](float x) { return (long long)std::floor(x / kCell); };
    for (size_t gi = 0; gi < geos.size(); ++gi) {
        Geo& g = *geos[gi];
        for (uint32_t i = 0; i + 2 < g.idx.size(); i += 3) {
            V3 a = g.pos[g.idx[i]], b = g.pos[g.idx[i + 1]], c = g.pos[g.idx[i + 2]];
            long long x0 = cellOf(std::min({a.x, b.x, c.x}) - kClose), x1 = cellOf(std::max({a.x, b.x, c.x}) + kClose);
            long long y0 = cellOf(std::min({a.y, b.y, c.y}) - kClose), y1 = cellOf(std::max({a.y, b.y, c.y}) + kClose);
            long long z0 = cellOf(std::min({a.z, b.z, c.z}) - kClose), z1 = cellOf(std::max({a.z, b.z, c.z}) + kClose);
            if ((x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1) > 4096) continue;
            for (long long x = x0; x <= x1; ++x) for (long long y = y0; y <= y1; ++y) for (long long z = z0; z <= z1; ++z) grid[{x, y, z}].push_back({uint32_t(gi), i});
        }
    }
    auto triN = [](const Geo& g, uint32_t i) {
        V3 a = g.pos[g.idx[i]], b = g.pos[g.idx[i + 1]], c = g.pos[g.idx[i + 2]];
        V3 e1 = b - a, e2 = c - a;
        V3 n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
        float l = std::sqrt(dot(n, n));
        return l > 1e-12f ? n * (1.f / l) : V3{0, 0, 0};
    };
    auto inside = [](V3 p, V3 a, V3 b, V3 c, V3 n) {
        V3 v[3] = {a, b, c};
        for (int e = 0; e < 3; ++e) {
            V3 ed = v[(e + 1) % 3] - v[e], q = p - v[e];
            V3 cr{ed.y * q.z - ed.z * q.y, ed.z * q.x - ed.x * q.z, ed.x * q.y - ed.y * q.x};
            if (dot(cr, n) < 0) return false;
        }
        return true;
    };
    for (size_t gi = 0; gi < geos.size(); ++gi) {
        Geo& g = *geos[gi];
        std::vector<uint32_t> par(g.pos.size()); for (uint32_t i = 0; i < par.size(); ++i) par[i] = i;
        std::function<uint32_t(uint32_t)> find = [&](uint32_t x) { while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; } return x; };
        std::unordered_map<K, uint32_t, KH> firstAt;
        for (uint32_t i = 0; i < g.pos.size(); ++i) { auto it = firstAt.emplace(key(g.pos[i]), i).first; par[find(i)] = find(it->second); }
        for (uint32_t i = 0; i + 2 < g.idx.size(); i += 3) { par[find(g.idx[i + 1])] = find(g.idx[i]); par[find(g.idx[i + 2])] = find(g.idx[i]); }
        std::map<uint32_t, int> votes;
        for (uint32_t i = 0; i + 2 < g.idx.size(); i += 3) {
            V3 a = g.pos[g.idx[i]], b = g.pos[g.idx[i + 1]], c = g.pos[g.idx[i + 2]], n = triN(g, i);
            if (dot(n, n) == 0) continue;
            V3 pts[4] = {(a + b + c) * (1.f / 3.f), a * 0.6f + b * 0.2f + c * 0.2f, a * 0.2f + b * 0.6f + c * 0.2f, a * 0.2f + b * 0.2f + c * 0.6f};
            for (V3 p : pts) {
                auto it = grid.find({cellOf(p.x), cellOf(p.y), cellOf(p.z)});
                if (it == grid.end()) continue;
                for (const TR& t : it->second) {
                    if (t.g == gi) continue;
                    const Geo& o = *geos[t.g];
                    V3 on = triN(o, t.i);
                    if (std::fabs(dot(on, n)) < 0.95f) continue;
                    V3 oa = o.pos[o.idx[t.i]];
                    float d = dot(p - oa, on);
                    if (std::fabs(d) > kClose) continue;
                    if (!inside(p, oa, o.pos[o.idx[t.i + 1]], o.pos[o.idx[t.i + 2]], on)) continue;
                    float side = d * (dot(on, n) > 0 ? 1.f : -1.f);
                    votes[find(g.idx[i])] += side >= 0 ? 1 : -1;
                    break;
                }
            }
        }
        if (votes.empty()) continue;
        std::map<uint32_t, std::vector<uint32_t>> corners;
        for (uint32_t i = 0; i < g.pos.size(); ++i) { uint32_t r = find(i); if (votes.count(r)) corners[r].push_back(i); }
        for (auto& kv : votes) {
            ++st.pieces;
            auto shared = [&](uint32_t i) { return (owners[key(g.pos[i])] & ~(1ull << (gi % 64))) != 0; };
            bool welded = false;
            for (uint32_t i : corners[kv.first]) if (shared(i)) { welded = true; break; }
            float dir = kv.second >= 0 ? 1.f : -1.f;
            if (welded) { ++st.welded; continue; }
            for (uint32_t i : corners[kv.first]) g.pos[i] = g.pos[i] + g.nrm[i] * (dir * kMove);
            ++st.moved;
        }
    }
    return st;
}

struct WheelDef { std::string name; std::vector<Material> mats; std::map<int, Geo> rim; float radius, zmin, zmax; };
static std::vector<WheelDef> g_wheels;
static bool g_hasStandaloneWheels = false;

static float radialMax(const std::map<int, Geo>& g, float* xmin = nullptr, float* xmax = nullptr) {
    float r = 0, a = 1e9f, b = -1e9f;
    for (auto& kv : g) for (auto& p : kv.second.pos) { r = std::max(r, std::sqrt(p.y * p.y + p.z * p.z)); a = std::min(a, p.x); b = std::max(b, p.x); }
    if (xmin) *xmin = a;
    if (xmax) *xmax = b;
    return r;
}

static std::vector<int> compactMaterials(const std::vector<std::map<int, Geo>*>& geos, const std::vector<Material>& all, std::vector<Material>& out) {
    std::vector<int> remap(all.size(), -1);
    for (auto* g : geos) for (auto& kv : *g) if (!kv.second.idx.empty() && remap[kv.first] < 0) { remap[kv.first] = int(out.size()); out.push_back(all[kv.first]); }
    return remap;
}

static void parseBayJson(const JVal& jb, BayPatch bays[BAY_COUNT]) {
    static const char* kBayNames[BAY_COUNT] = {
        "BAY_HEADLAMP", "BAY_GRILLE", "BAY_BUMPER_F", "BAY_BUMPER_R",
        "BAY_TAILLAMP", "BAY_TAILBAR", "BAY_HOOD", "BAY_SPOILER_DECK",
        "BAY_SPOILER_ROOF", "BAY_MIRROR"
    };
    const JVal& bmap = jb["bays"];
    for (int id = 0; id < BAY_COUNT; ++id) {
        const JVal& e = bmap[kBayNames[id]];
        if (e.type != JVal::J_OBJ || e["valid"].asInt(0) == 0) continue;
        BayPatch& bp = bays[id];
        bp.valid = 1;
        bp.hostKind = uint8_t(e["host_kind"].asInt(0));
        const JVal& pos = e["pos"];
        const JVal& nrm = e["nrm"];
        for (int iv = 0; iv < kBayGrid; ++iv)
            for (int iu = 0; iu < kBayGrid; ++iu)
                for (int c = 0; c < 3; ++c) {
                    bp.pos[iv][iu][c] = pos.at(iv).at(iu).at(c).asFloat(0.f);
                    bp.nrm[iv][iu][c] = nrm.at(iv).at(iu).at(c).asFloat(c == 2 ? 1.f : 0.f);
                }
    }
}

static bool buildBody(const std::string& root, int bi, std::vector<uint8_t>& blob, std::string& log) {
    const BodyDef& def = kBodies[bi];
    std::string genGlb = root + "/bodies/" + def.slug + ".glb";
    std::string genBay = root + "/bodies/" + def.slug + ".bays.json";
    NormalField field; field.load(root + "/bodies/" + def.slug + ".nrm");
    struct UseField { UseField(NormalField* f) { g_field = f; } ~UseField() { g_field = nullptr; } } useField(field.v.empty() ? nullptr : &field);
    bool isGenerated = fileExists(genGlb);
    std::string glbPath = isGenerated ? genGlb : (root + "/" + def.legacyFile);

    Loaded L;
    if (!loadGLB(glbPath, L)) { log += std::string("cannot read ") + glbPath + "\n"; return false; }

    BayPatch bays[BAY_COUNT] = {};
    JVal bayJson;
    bool hasBayJson = isGenerated && loadJsonFile(genBay, bayJson);
    if (hasBayJson) parseBayJson(bayJson, bays);
    std::string bodyName = hasBayJson ? bayJson["name"].asStr(def.name) : std::string(def.name);
    std::string bodyDesc = hasBayJson ? bayJson["desc"].asStr(def.desc) : std::string(def.desc);

    cgltf_data* d = L.d;
    std::map<std::string, BPart> parts;
    std::vector<Socket> sockets;
    V3 hubs[4] = {};
    std::map<int, Geo> tyre[2], brakeRot[2], brakeFix[2], rim[2];
    std::map<std::string, std::map<int, Geo>> seatGeo;
    float floorY = 1e9f;

    for (size_t ni = 0; ni < d->nodes_count; ++ni) {
        cgltf_node* nd = &d->nodes[ni];
        std::string nm = nodeName(nd);
        std::vector<std::string> anc;
        for (cgltf_node* p = nd->parent; p; p = p->parent) anc.push_back(nodeName(p));
        float M[16]; cgltf_node_transform_world(nd, M);
        if (starts(nm, "SKT_")) { V3 p = toOut({M[12], M[13], M[14]}); sockets.push_back({nm, {p.x, p.y, p.z}}); continue; }
        static const char* wn[4] = {"WFL", "WFR", "WRL", "WRR"};
        for (int k = 0; k < 4; ++k) if (nm == wn[k]) { V3 p = toOut({M[12], M[13], M[14]}); hubs[k] = p; }
        if (!nd->mesh) continue;
        std::string wparent = anc.empty() ? "" : anc[0];
        int wk = -1;
        for (int k = 0; k < 4; ++k) if (wparent == wn[k]) wk = k;
        if (wk >= 0) {
            if (wk != 0 && wk != 2) continue;
            int axle = wk == 0 ? 0 : 1;
            float hw[16]; cgltf_node_transform_world(nd->parent, hw);
            float rel[3] = {hw[12], hw[13], hw[14]};
            if (has(nm, "_Tyre")) nodeGeo(nd, tyre[axle], rel);
            else if (has(nm, "_Rim")) nodeGeo(nd, rim[axle], rel);
            else if (has(nm, "_Brake")) {
                nodeGeo(nd, brakeRot[axle], rel, [&](int m) { return L.brakeRot[m] ? m : -1; });
                nodeGeo(nd, brakeFix[axle], rel, [&](int m) { return L.brakeRot[m] ? -1 : m; });
            }
            continue;
        }
        std::string key = "Body";
        int kind = PK_STATIC;
        const cgltf_node* pivot = nullptr;
        for (cgltf_node* p = nd->parent; p; p = p->parent) {
            std::string pn = nodeName(p);
            if ((starts(pn, "Pivot_") || starts(pn, "Hinge_")) && !has(pn, "Wiper") && !has(pn, "Wing") && !has(pn, "_Rot") && !has(pn, "Slide")) { pivot = p; break; }
        }
        int cat = categoryOf(nm, anc);
        if (pivot) {
            std::string pn = nodeName(pivot);
            key = pn.substr(pn.find('_') + 1);
            if (has(key, "Door")) kind = PK_DOOR;
            else if (has(key, "Hood") || has(key, "Frunk")) kind = PK_HOOD;
            else kind = PK_TRUNK;
            cat = KC_EXTERIOR;
        } else if (cat == KC_INTERIOR) key = "Interior";
        else if (cat == KC_UNDERBODY) key = "Underbody";
        BPart& bp = parts[key];
        if (bp.name.empty()) {
            bp.name = key; bp.kind = kind; bp.category = cat;
            if (pivot) {
                float P[16]; cgltf_node_transform_world(pivot, P);
                bp.pivot = toOut({P[12], P[13], P[14]});
                V3 ax;
                if (starts(nodeName(pivot), "Hinge_")) ax = toOut({P[4], P[5], P[6]});
                else ax = kind == PK_DOOR ? toOut({0, 1, 0}) : toOut({0, 0, 1});
                float l = len(ax); bp.axis = ax * (1 / std::max(1e-6f, l));
                if (kind == PK_DOOR && std::fabs(bp.axis.y) < 0.6f) bp.axis = {0, 1, 0};
                if (kind != PK_DOOR && std::fabs(bp.axis.x) < 0.6f) bp.axis = {1, 0, 0};
            }
        }
        if (starts(nm, "Seat_")) { nodeGeo(nd, seatGeo[key]); continue; }
        if (nm == "Cabin_Floor") { std::map<int, Geo> g; nodeGeo(nd, g); for (auto& kv : g) for (auto& p : kv.second.pos) floorY = std::min(floorY, p.y); }
        nodeGeo(nd, bp.geo);
    }

    // Clamp seats to cabin floor
    for (auto& sk : seatGeo) {
        for (auto& kv : sk.second) {
            std::vector<char> cut(kv.second.pos.size(), 0);
            if (floorY < 1e8f) for (size_t i = 0; i < kv.second.pos.size(); ++i) { V3& p = kv.second.pos[i]; if (p.y < floorY) { p.y = floorY; cut[i] = 1; } }
            std::vector<uint32_t> keep;
            for (size_t i = 0; i + 2 < kv.second.idx.size(); i += 3) {
                uint32_t a = kv.second.idx[i], b = kv.second.idx[i + 1], c = kv.second.idx[i + 2];
                bool flat = std::fabs(kv.second.pos[a].y - floorY) < 0.0015f && std::fabs(kv.second.pos[b].y - floorY) < 0.0015f && std::fabs(kv.second.pos[c].y - floorY) < 0.0015f;
                if (flat && (cut[a] || cut[b] || cut[c])) continue;
                keep.insert(keep.end(), {a, b, c});
            }
            kv.second.idx.swap(keep);
            parts[sk.first].geo[kv.first].append(kv.second);
        }
    }
    // Ensure caliper recolour material
    {
        std::map<int, int> calIdx;
        for (int a = 0; a < 2; ++a) {
            std::map<int, Geo> nf;
            for (auto& kv : brakeFix[a]) {
                const std::string& mn = L.mats[kv.first].name;
                if (has(mn, "Caliper") || has(mn, "Plastic_Black_Satin")) {
                    if (!calIdx.count(kv.first)) {
                        Material c = L.mats[kv.first]; c.name = "Caliper_" + c.name; c.role = R_CALIPER;
                        calIdx[kv.first] = int(L.mats.size()); L.mats.push_back(c); L.brakeRot.push_back(false);
                    }
                    nf[calIdx[kv.first]].append(kv.second);
                } else nf[kv.first].append(kv.second);
            }
            brakeFix[a].swap(nf);
        }
    }
    // Open angles
    for (auto& kv : parts) {
        BPart& p = kv.second;
        if (p.kind == PK_STATIC) continue;
        float target = p.kind == PK_DOOR ? 65.f : (p.kind == PK_HOOD ? 52.f : 58.f);
        V3 c{0, 0, 0}; size_t n = 0;
        for (auto& g : p.geo) for (auto& v : g.second.pos) { c = c + v; ++n; }
        c = c * (1.f / std::max<size_t>(1, n));
        auto rotated = [&](float ang) {
            V3 a = p.axis, v = c - p.pivot;
            float cs = std::cos(ang), sn = std::sin(ang);
            V3 cr = {a.y * v.z - a.z * v.y, a.z * v.x - a.x * v.z, a.x * v.y - a.y * v.x};
            float dt = a.x * v.x + a.y * v.y + a.z * v.z;
            return p.pivot + v * cs + cr * sn + a * (dt * (1 - cs));
        };
        float ang = target * 3.14159265f / 180.f;
        V3 r1 = rotated(ang), r2 = rotated(-ang);
        float s1 = p.kind == PK_DOOR ? (std::fabs(r1.x) - std::fabs(c.x)) : (r1.y - c.y);
        float s2 = p.kind == PK_DOOR ? (std::fabs(r2.x) - std::fabs(c.x)) : (r2.y - c.y);
        p.openAngle = s1 >= s2 ? ang : -ang;
    }

    std::vector<Material> mats;
    std::vector<std::map<int, Geo>*> all;
    for (auto& kv : parts) all.push_back(&kv.second.geo);
    for (int a = 0; a < 2; ++a) { all.push_back(&tyre[a]); all.push_back(&brakeRot[a]); all.push_back(&brakeFix[a]); }
    std::vector<int> remap = compactMaterials(all, L.mats, mats);

    auto mirrorX = [](std::map<int, Geo>& g) {
        for (auto& kv : g) {
            for (auto& p : kv.second.pos) p.x = -p.x;
            for (auto& n : kv.second.nrm) n.x = -n.x;
            for (size_t i = 0; i + 2 < kv.second.idx.size(); i += 3) std::swap(kv.second.idx[i + 1], kv.second.idx[i + 2]);
        }
    };
    float tyreR[2], tyreW[2], rimR[2], rimX0[2], rimX1[2];
    for (int a = 0; a < 2; ++a) {
        mirrorX(tyre[a]); mirrorX(brakeRot[a]); mirrorX(brakeFix[a]); mirrorX(rim[a]);
        float x0, x1;
        tyreR[a] = radialMax(tyre[a], &x0, &x1); tyreW[a] = x1 - x0;
        rimR[a] = radialMax(rim[a], &rimX0[a], &rimX1[a]);
    }
    if (!g_hasStandaloneWheels) {
        WheelDef wd; wd.name = bodyName;
        std::vector<std::map<int, Geo>*> g = {&rim[0]};
        std::vector<int> rm = compactMaterials(g, L.mats, wd.mats);
        for (auto& kv : rim[0]) if (rm[kv.first] >= 0) wd.rim[rm[kv.first]] = kv.second;
        wd.radius = rimR[0]; wd.zmin = rimX0[0]; wd.zmax = rimX1[0];
        g_wheels.push_back(wd);
    }

    // Carve cabin carpets out of wheel envelopes
    {
        std::vector<WheelEnv> env;
        for (int k = 0; k < 4; ++k) env.push_back({hubs[k], tyreR[k / 2] + 0.03f, 0.5f * tyreW[k / 2] + 0.03f});
        for (auto& kv : parts) {
            if (kv.second.category != KC_INTERIOR) continue;
            for (auto& g : kv.second.geo) {
                const std::string& mn = L.mats[g.first].name;
                if (mn.find("Carpet") == std::string::npos && mn.find("Floor") == std::string::npos) continue;
                bool any = false;
                for (auto& v : g.second.pos) if (insideEnv(env, v, 0.5f)) { any = true; break; }
                if (any) carveWheels(g.second, env);
            }
        }
    }
    {
        LayerStats ls = separateLayers(parts);
        std::printf("  %s: ust uste binen katman %zu, ayrilan %zu, kaynakli %zu\n", bodyName.c_str(), ls.pieces, ls.moved, ls.welded);
    }

    // Anchors & landmarks
    float anchors[A_COUNT] = {};
    float bmin[3] = {1e9f, 1e9f, 1e9f}, bmax[3] = {-1e9f, -1e9f, -1e9f};
    for (auto& kv : parts) {
        if (kv.second.category != KC_EXTERIOR) continue;
        for (auto& g : kv.second.geo) for (auto& v : g.second.pos) {
            float c[3] = {v.x, v.y, v.z};
            for (int i = 0; i < 3; ++i) { bmin[i] = std::min(bmin[i], c[i]); bmax[i] = std::max(bmax[i], c[i]); }
        }
    }
    std::vector<float> glassY;
    for (auto& kv : parts) for (auto& g : kv.second.geo) {
        if (!(mats[remap[g.first]].role == R_GLASS)) continue;
        for (size_t i = 0; i < g.second.pos.size(); ++i)
            if (std::fabs(g.second.nrm[i].x) > 0.55f && std::fabs(g.second.pos[i].x) > 0.35f) glassY.push_back(g.second.pos[i].y);
    }
    std::sort(glassY.begin(), glassY.end());
    float belt = std::max(glassY.size() > 20 ? glassY[glassY.size() / 50] : 0.f, bmin[1] + 0.58f * (bmax[1] - bmin[1]));
    anchors[A_BELT_Y] = belt;
    anchors[A_ROOF_Y] = bmax[1];
    anchors[A_NOSE_Z] = bmax[2];
    anchors[A_TAIL_Z] = bmin[2];
    anchors[A_HALF_W] = std::max(std::fabs(bmin[0]), std::fabs(bmax[0]));

    float ground = 1e9f;
    for (int a = 0; a < 2; ++a) {
        V3 hub = hubs[a == 0 ? 1 : 3];   // right side
        float r = tyreR[a], w = tyreW[a];
        float archHalf = r, gapTop = 1, gapOut = -1, gapIn = 1;
        for (auto& kv : parts) {
            if (kv.second.kind != PK_STATIC) continue;
            for (auto& g : kv.second.geo) for (auto& v : g.second.pos) {
                V3 q = v - hub;
                float rad = std::sqrt(q.y * q.y + q.z * q.z);
                if (kv.second.category == KC_EXTERIOR && rad < r + 0.25f && q.y > -r && std::fabs(q.x) < w)
                    archHalf = std::max(archHalf, std::fabs(q.z) * (rad < r + 0.14f ? 1.f : 0.f));
                if (std::fabs(q.x) < w * 0.5f && rad >= r - 0.002f && q.y > 0) gapTop = std::min(gapTop, rad - r);
                if (kv.second.category == KC_EXTERIOR && q.y > 0 && rad > r && rad < r + 0.14f && std::fabs(q.z) < r * 0.55f)
                    gapOut = std::max(gapOut, (-q.x) - w * 0.5f);
                if (rad < r && q.x > w * 0.5f) gapIn = std::min(gapIn, q.x - w * 0.5f);
            }
        }
        anchors[a == 0 ? A_ARCH_F : A_ARCH_R] = std::min(archHalf + 0.03f, r * 1.6f);
        anchors[a == 0 ? A_GAP_TOP_F : A_GAP_TOP_R] = gapTop;
        anchors[a == 0 ? A_GAP_OUT_F : A_GAP_OUT_R] = gapOut;
        anchors[a == 0 ? A_GAP_IN_F : A_GAP_IN_R] = gapIn;
    }
    for (auto& kv : parts) for (auto& g : kv.second.geo) for (auto& v : g.second.pos) {
        bool nearWheel = false;
        for (int k = 0; k < 4; ++k) { V3 q = v - hubs[k]; if (std::sqrt(q.y * q.y + q.z * q.z) < tyreR[k / 2] + 0.02f && std::fabs(q.x) < 0.35f) nearWheel = true; }
        if (!nearWheel) ground = std::min(ground, v.y);
    }
    anchors[A_GROUND] = ground;

    {
        float zMid = 0.5f * (hubs[0].z + hubs[2].z);
        std::vector<V3> ws, rw;
        V3 lampF{0, 0, 0}, lampR{0, 0, 0}; double nF = 0, nR = 0;
        for (auto& kv : parts) {
            if (kv.second.category != KC_EXTERIOR) continue;
            for (auto& g : kv.second.geo) {
                const Material& m = mats[remap[g.first]];
                bool glass = m.role == R_GLASS;
                bool head = (m.flags & (MF_LIGHT_HEAD | MF_LIGHT_DRL)) != 0, tail = (m.flags & (MF_LIGHT_TAIL | MF_LIGHT_BRAKE)) != 0;
                for (size_t i = 0; i < g.second.pos.size(); ++i) {
                    V3 p = g.second.pos[i], n = g.second.nrm[i];
                    if (glass && p.y > belt - 0.06f && std::fabs(p.x) < 0.45f) {
                        if (n.z > 0.25f && p.z > zMid) ws.push_back(p);
                        if (n.z < -0.08f && n.y > -0.2f && p.z < zMid - 0.15f) rw.push_back(p);
                    }
                    if (p.x > 0.05f) {
                        if (head && p.z > zMid) { lampF = lampF + p; nF += 1; }
                        if (tail && p.z < zMid) { lampR = lampR + p; nR += 1; }
                    }
                }
            }
        }
        auto quant = [](std::vector<float> v, float q) { if (v.empty()) return 0.f; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, size_t(q * v.size()))]; };
        auto ys = [](const std::vector<V3>& v) { std::vector<float> o; for (auto& p : v) o.push_back(p.y); return o; };
        float wsBY = ws.empty() ? belt : quant(ys(ws), 0.02f), wsTY = ws.empty() ? bmax[1] - 0.05f : quant(ys(ws), 0.98f);
        float rwBY = rw.empty() ? belt : quant(ys(rw), 0.02f), rwTY = rw.empty() ? bmax[1] - 0.05f : quant(ys(rw), 0.98f);
        float wsBZ = hubs[0].z - 0.2f, wsTZ = zMid + 0.3f, rwBZ = hubs[2].z + 0.2f, rwTZ = zMid - 0.3f;
        { std::vector<float> a, b; for (auto& p : ws) { if (p.y < wsBY + 0.04f) a.push_back(p.z); if (p.y > wsTY - 0.04f) b.push_back(p.z); }
          if (!a.empty()) wsBZ = quant(a, 0.9f); if (!b.empty()) wsTZ = quant(b, 0.1f); }
        { std::vector<float> a, b; for (auto& p : rw) { if (p.y < rwBY + 0.04f) a.push_back(p.z); if (p.y > rwTY - 0.04f) b.push_back(p.z); }
          if (!a.empty()) rwBZ = quant(a, 0.1f); if (!b.empty()) rwTZ = quant(b, 0.9f); }

        const int NB = 200; float z0p = bmin[2], dzp = (bmax[2] - bmin[2]) / NB;
        std::vector<float> top(NB, -1e9f);
        for (auto& kv : parts) {
            if (kv.second.category != KC_EXTERIOR) continue;
            for (auto& g : kv.second.geo) {
                if (mats[remap[g.first]].role == R_GLASS) continue;
                for (auto& p : g.second.pos) {
                    if (std::fabs(p.x) > 0.3f) continue;
                    int k = std::max(0, std::min(NB - 1, int((p.z - z0p) / dzp)));
                    top[k] = std::max(top[k], p.y);
                }
            }
        }
        for (int i = 1; i < NB; ++i) if (top[i] < -1e8f) top[i] = top[i - 1];
        for (int i = NB - 2; i >= 0; --i) if (top[i] < -1e8f) top[i] = top[i + 1];
        auto topAt = [&](float z) { int k = std::max(0, std::min(NB - 1, int((z - z0p) / dzp))); return top[k]; };
        if (rw.size() < 40) {
            float roofY = bmax[1];
            int k = std::max(0, std::min(NB - 1, int((0.5f * (wsTZ + zMid) - z0p) / dzp)));
            while (k > 0 && top[k] < roofY - 0.04f - 0.25f * (roofY - belt)) --k;
            while (k > 0 && top[k] > roofY - 0.04f - 0.25f * (roofY - belt)) --k;
            rwTZ = z0p + dzp * (k + 1);
            while (k > 0 && top[k] > belt + 0.06f) --k;
            rwBZ = z0p + dzp * k; rwBY = std::max(belt, top[k]);
        }
        anchors[A_WS_BOT_Z] = wsBZ; anchors[A_WS_BOT_Y] = wsBY; anchors[A_WS_TOP_Z] = wsTZ; anchors[A_WS_TOP_Y] = wsTY;
        anchors[A_RW_TOP_Z] = rwTZ; anchors[A_RW_BOT_Z] = rwBZ; anchors[A_RW_BOT_Y] = rwBY;

        float hood = -1e9f, deck = -1e9f;
        for (float z = wsBZ + 0.10f; z < std::min(bmax[2] - 0.08f, wsBZ + 0.65f); z += dzp) hood = std::max(hood, topAt(z));
        for (float z = std::max(bmin[2] + 0.04f, rwBZ - 0.45f); z < rwBZ - 0.04f; z += dzp) deck = std::max(deck, topAt(z));
        anchors[A_HOOD_Y] = hood > -1e8f ? std::min(hood, wsBY + 0.03f) : wsBY - 0.03f;
        anchors[A_DECK_Y] = deck > -1e8f ? std::min(deck, rwBY + 0.04f) : rwBY - 0.03f;

        if (bays[BAY_HEADLAMP].valid) {
            const float* c = bays[BAY_HEADLAMP].pos[2][2];
            anchors[A_LAMP_F_X] = c[0]; anchors[A_LAMP_F_Y] = c[1]; anchors[A_LAMP_F_Z] = c[2];
        } else if (nF > 0) {
            lampF = lampF * float(1 / nF);
            anchors[A_LAMP_F_X] = lampF.x; anchors[A_LAMP_F_Y] = lampF.y; anchors[A_LAMP_F_Z] = lampF.z;
        }
        if (bays[BAY_TAILLAMP].valid) {
            const float* c = bays[BAY_TAILLAMP].pos[2][2];
            anchors[A_LAMP_R_X] = c[0]; anchors[A_LAMP_R_Y] = c[1]; anchors[A_LAMP_R_Z] = c[2];
        } else if (nR > 0) {
            lampR = lampR * float(1 / nR);
            anchors[A_LAMP_R_X] = lampR.x; anchors[A_LAMP_R_Y] = lampR.y; anchors[A_LAMP_R_Z] = lampR.z;
        }
    }

    // Tested ride height clearance against tyres (full v4 range: down to 45 mm, up to 75 mm)
    {
        auto touching = [&](float dy) {
            isect::Soup soup;
            int tyreObj[2];
            for (int a = 0; a < 2; ++a) {
                tyreObj[a] = soup.addObject(a ? "tyreR" : "tyreF");
                V3 hub = hubs[a == 0 ? 1 : 3];
                for (auto& kv : tyre[a]) {
                    const Geo& g = kv.second;
                    for (size_t i = 0; i + 2 < g.idx.size(); i += 3) {
                        isect::Tri t; t.obj = tyreObj[a];
                        for (int k = 0; k < 3; ++k) { V3 p = g.pos[g.idx[i + k]]; t.v[k] = {p.x + hub.x, p.y + hub.y, p.z + hub.z}; }
                        soup.tris.push_back(t);
                    }
                }
            }
            for (auto& kv : parts) {
                if (kv.second.kind != PK_STATIC) continue;
                for (auto& gk : kv.second.geo) {
                    int ob = soup.addObject(kv.first + "/" + std::to_string(gk.first));
                    const Geo& g = gk.second;
                    for (size_t i = 0; i + 2 < g.idx.size(); i += 3) {
                        isect::Tri t; t.obj = ob;
                        bool nearWheel = false;
                        for (int k = 0; k < 3; ++k) {
                            V3 p = g.pos[g.idx[i + k]];
                            t.v[k] = {p.x, p.y + dy, p.z};
                            for (int a = 0; a < 2; ++a) {
                                V3 q = V3{p.x, p.y + dy, p.z} - hubs[a == 0 ? 1 : 3];
                                if (std::fabs(q.x) < 0.35f && std::sqrt(q.y * q.y + q.z * q.z) < tyreR[a] + 0.08f) nearWheel = true;
                            }
                        }
                        if (nearWheel) soup.tris.push_back(t);
                    }
                }
            }
            auto r = isect::count(soup, 0.03f, 0.0005f, false);
            std::set<std::string> objs;
            for (auto& h : r.hits) {
                int a = h.a, b = h.b;
                if (a == tyreObj[0] || a == tyreObj[1]) objs.insert(soup.names[b] + soup.names[a]);
                else if (b == tyreObj[0] || b == tyreObj[1]) objs.insert(soup.names[a] + soup.names[b]);
            }
            return objs;
        };
        auto base = touching(0);
        auto isNew = [&](float dy) { for (auto& o : touching(dy)) if (!base.count(o)) return true; return false; };
        float up = 0, down = 0;
        for (float d = 0.005f; d <= 0.0751f; d += 0.005f) { if (isNew(d)) break; up = d; }
        for (float d = 0.005f; d <= 0.0451f; d += 0.005f) { if (isNew(-d) || ground - d < 0.03f) break; down = d; }
        float gapTop = std::min(anchors[A_GAP_TOP_F], anchors[A_GAP_TOP_R]);
        if (gapTop > 0.006f) down = std::min(down, gapTop - 0.006f);
        anchors[A_RIDE_UP] = up; anchors[A_RIDE_DOWN] = down;
    }

    // ---- Factory recipe (paint, matched wheel, and matched modular parts!)
    Spec fs;
    fs.seti(P_BODY, bi);
    if (hasBayJson) {
        fs.seti(P_WHEEL, bayJson["default_wheel"].asInt(bi));
        const JVal& dm = bayJson["default_mods"];
        fs.seti(P_HEADLAMP, dm["headlamp"].asInt(0));
        fs.seti(P_GRILLE,   dm["grille"].asInt(0));
        fs.seti(P_BUMPER_F, dm["bumper_f"].asInt(0));
        fs.seti(P_BUMPER_R, dm["bumper_r"].asInt(0));
        fs.seti(P_TAILLAMP, dm["taillamp"].asInt(0));
        fs.seti(P_HOOD_MOD, dm["hood_mod"].asInt(0));
        fs.seti(P_SPOILER,  dm["spoiler"].asInt(0));
        fs.seti(P_MIRROR,   dm["mirror"].asInt(0));
    } else {
        fs.seti(P_WHEEL, int(g_wheels.size() - 1));
    }
    for (auto& m : mats) if (m.role == R_PAINT) {
        fs.set(P_PAINT_R, l2s(m.base[0])); fs.set(P_PAINT_G, l2s(m.base[1])); fs.set(P_PAINT_B, l2s(m.base[2]));
        fs.seti(P_FINISH, m.metallic > 0.6f ? 1 : (m.metallic > 0.3f ? 2 : (m.roughness > 0.45f ? 3 : 0)));
        break;
    }
    std::snprintf(fs.name, sizeof(fs.name), "Valtorre %s", bodyName.c_str());
    const uint8_t* fac = fs.q;

    // ---- Write v3 body blob
    ByteWriter w;
    w.str(bodyName); w.str(bodyDesc);
    w.u8(uint8_t(A_COUNT));
    for (float a : anchors) w.f32(a);
    for (int k = 0; k < 4; ++k) { w.f32(hubs[k].x); w.f32(hubs[k].y); w.f32(hubs[k].z); }
    w.f32(tyreR[0]); w.f32(tyreR[1]); w.f32(tyreW[0]); w.f32(tyreW[1]);
    w.f32(rimR[0]); w.f32(rimR[1]); w.f32(rimX0[0]); w.f32(rimX1[0]); w.f32(rimX0[1]); w.f32(rimX1[1]);
    w.u8(uint8_t(P_COUNT));
    for (int p = 0; p < P_COUNT; ++p) w.u8(fac[p]);
    w.u8(uint8_t(BAY_COUNT));
    for (int i = 0; i < BAY_COUNT; ++i) writeBayPatch(w, bays[i]);

    w.u16(uint16_t(mats.size()));
    for (auto& m : mats) writeMaterial(w, m);
    w.u16(uint16_t(sockets.size()));
    for (auto& s : sockets) { w.str(s.name); for (float f : s.pos) w.f32(f); }

    std::vector<BPart> wparts;
    for (int a = 0; a < 2; ++a) {
        BPart t; t.name = a ? "TyreRear" : "TyreFront"; t.kind = PK_WHEEL_ROT; t.category = 3 + a; t.geo = tyre[a];
        for (auto& kv : brakeRot[a]) t.geo[kv.first].append(kv.second);
        BPart f; f.name = a ? "CaliperRear" : "CaliperFront"; f.kind = PK_WHEEL_FIXED; f.category = 3 + a; f.geo = brakeFix[a];
        wparts.push_back(t); wparts.push_back(f);
    }
    w.u16(uint16_t(parts.size() + wparts.size()));
    size_t tris0 = g_stats.tris[0];
    g_mats = &mats;
    g_keep.clear();
    for (int id : {int(BAY_HEADLAMP), int(BAY_GRILLE)}) if (bays[id].valid) {
        std::array<float, 6> k{1e9f, -1e9f, 1e9f, -1e9f, 1e9f, -1e9f};
        for (int v = 0; v < kBayGrid; ++v) for (int u = 0; u < kBayGrid; ++u) for (int c = 0; c < 3; ++c) {
            float q = bays[id].pos[v][u][c]; if (c == 0) q = std::fabs(q);
            k[2 * c] = std::min(k[2 * c], q); k[2 * c + 1] = std::max(k[2 * c + 1], q);
        }
        k[0] -= 0.06f; k[1] += 0.06f; k[2] -= 0.06f; k[3] += 0.06f; k[4] -= 0.05f; k[5] += 0.05f;
        g_keep.push_back(k);
    }
    for (auto& kv : parts) writePart(w, kv.second, remap);
    g_keep.clear();
    for (auto& p : wparts) writePart(w, p, remap);
    blob = w.b;

    char buf[512];
    std::snprintf(buf, sizeof(buf), "%-8s parts %2zu mats %2zu LOD0 tris %7zu  belt %.2f roof %.2f gapTop %.3f/%.3f out %.3f/%.3f ground %.3f ride -%.3f/+%.3f tyreR %.3f/%.3f\n",
                  bodyName.c_str(), parts.size(), mats.size(), g_stats.tris[0] - tris0, anchors[A_BELT_Y], anchors[A_ROOF_Y],
                  anchors[A_GAP_TOP_F], anchors[A_GAP_TOP_R], anchors[A_GAP_OUT_F], anchors[A_GAP_OUT_R],
                  anchors[A_GROUND], anchors[A_RIDE_DOWN], anchors[A_RIDE_UP], tyreR[0], tyreR[1]);
    log += buf;
    return true;
}

static bool loadStandaloneWheels(const std::string& root, const JVal& manifest) {
    const JVal& warr = manifest["wheels"];
    if (warr.type != JVal::J_ARR || warr.arr.empty()) return false;
    for (const JVal& we : warr.arr) {
        std::string wpath = root + "/" + we["file"].asStr();
        Loaded L;
        if (!loadGLB(wpath, L)) { std::printf("cannot load wheel %s\n", wpath.c_str()); return false; }
        std::map<int, Geo> g;
        for (size_t i = 0; i < L.d->nodes_count; ++i) {
            cgltf_node* nd = &L.d->nodes[i];
            if (!nd->mesh) continue;
            float M[16]; cgltf_node_transform_world(nd, M);
            float rel[3] = {M[12], M[13], M[14]};
            nodeGeo(nd, g, rel);
        }
        // Mirror left-side authored rim to right-side template
        for (auto& kv : g) {
            for (auto& p : kv.second.pos) p.x = -p.x;
            for (auto& n : kv.second.nrm) n.x = -n.x;
            for (size_t k = 0; k + 2 < kv.second.idx.size(); k += 3) std::swap(kv.second.idx[k + 1], kv.second.idx[k + 2]);
        }
        WheelDef wd;
        wd.name = we["name"].asStr("Rim");
        std::vector<std::map<int, Geo>*> gg = {&g};
        std::vector<int> rm = compactMaterials(gg, L.mats, wd.mats);
        for (auto& kv : g) if (rm[kv.first] >= 0) wd.rim[rm[kv.first]] = kv.second;
        wd.radius = radialMax(wd.rim, &wd.zmin, &wd.zmax);
        g_wheels.push_back(wd);
    }
    g_hasStandaloneWheels = true;
    return true;
}

static bool buildModules(const std::string& root, const JVal& manifest, std::vector<std::vector<uint8_t>> modBlobs[MS_COUNT]) {
    const JVal& marr = manifest["mods"];
    if (marr.type != JVal::J_ARR) return true;
    static const char* kSlotPartNames[MS_COUNT] = {
        "Headlamp", "Grille", "Bumper_F", "Bumper_R", "Taillamp", "Hood_Mod", "Spoiler", "Mirror"
    };
    for (const JVal& me : marr.arr) {
        int slot = me["slot"].asInt(-1);
        if (slot < 0 || slot >= MS_COUNT) continue;
        uint8_t flags = uint8_t(me["flags"].asInt(0));
        std::string name = me["name"].asStr("Mod");
        std::string mpath = root + "/mods/" + me["file"].asStr();

        ByteWriter w;
        w.str(name);
        w.u8(uint8_t(slot));
        w.u8(flags);
        w.f32(1.0f); w.f32(1.0f); w.f32(0.03f);

        if (flags & MODF_EMPTY) {
            w.u16(0);
            w.u16(0);
            modBlobs[slot].push_back(std::move(w.b));
            continue;
        }

        Loaded L;
        if (!loadGLB(mpath, L)) { std::printf("cannot load module %s\n", mpath.c_str()); return false; }
        std::map<int, Geo> g;
        for (size_t i = 0; i < L.d->nodes_count; ++i) {
            cgltf_node* nd = &L.d->nodes[i];
            if (nd->mesh) nodeGeo(nd, g);
        }
        std::vector<Material> mats;
        std::vector<std::map<int, Geo>*> gg = {&g};
        std::vector<int> rm = compactMaterials(gg, L.mats, mats);
        BPart bp;
        bp.name = kSlotPartNames[slot];
        bp.kind = PK_STATIC;
        bp.category = KC_EXTERIOR;
        for (auto& kv : g) if (rm[kv.first] >= 0) bp.geo[rm[kv.first]] = kv.second;

        w.u16(uint16_t(mats.size()));
        for (auto& m : mats) writeMaterial(w, m);
        if (bp.geo.empty()) {
            w.u16(0);
        } else {
            w.u16(1);
            g_mats = &mats;
            writePart(w, bp, {}, -0.55f);   // modules are bent onto the body later: levels 1 and 2 keep every vertex that matters
        }
        modBlobs[slot].push_back(std::move(w.b));
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("kitbuild <source folder> <out.vkit>\n"); return 1; }
    std::string root = argv[1];
    JVal manifest;
    bool hasManifest = loadJsonFile(root + "/manifest.json", manifest);
    if (hasManifest) loadStandaloneWheels(root, manifest);

    std::vector<std::vector<uint8_t>> bodyBlobs, wheelBlobs, modBlobs[MS_COUNT];
    std::string log;
    for (int b = 0; b < kBodyCount; ++b) {
        std::vector<uint8_t> blob;
        if (!buildBody(root, b, blob, log)) { std::printf("%s", log.c_str()); return 1; }
        bodyBlobs.push_back(std::move(blob));
        std::printf("%s", log.c_str()); log.clear(); std::fflush(stdout);
    }
    for (auto& wd : g_wheels) {
        ByteWriter w;
        w.str(wd.name); w.f32(wd.radius); w.f32(wd.zmin); w.f32(wd.zmax);
        w.u16(uint16_t(wd.mats.size()));
        for (auto& m : wd.mats) writeMaterial(w, m);
        w.u16(1);
        BPart p; p.name = "Rim"; p.kind = PK_WHEEL_ROT; p.category = 3; p.geo = wd.rim;
        g_mats = &wd.mats;
        writePart(w, p, {});
        wheelBlobs.push_back(std::move(w.b));
    }
    if (hasManifest && !buildModules(root, manifest, modBlobs)) return 1;

    // .vkit v3 container
    ByteWriter out;
    out.u8('V'); out.u8('K'); out.u8('I'); out.u8('T');
    out.u8(3);                    // version 3
    out.u8(uint8_t(MS_COUNT));    // modular slot count
    out.u8(0); out.u8(0);
    out.u32(uint32_t(bodyBlobs.size()));
    out.u32(uint32_t(wheelBlobs.size()));
    size_t totalMods = 0;
    for (int s = 0; s < MS_COUNT; ++s) {
        out.u16(uint16_t(modBlobs[s].size()));
        totalMods += modBlobs[s].size();
    }

    std::vector<const std::vector<uint8_t>*> rawList;
    for (auto& b : bodyBlobs) rawList.push_back(&b);
    for (auto& b : wheelBlobs) rawList.push_back(&b);
    for (int s = 0; s < MS_COUNT; ++s) for (auto& b : modBlobs[s]) rawList.push_back(&b);

    std::vector<std::vector<uint8_t>> z;
    z.reserve(rawList.size());
    size_t rawBytes = 0;
    for (auto* b : rawList) { rawBytes += b->size(); z.push_back(lzCompress(*b)); }

    size_t off = out.b.size() + z.size() * 12;
    for (size_t k = 0; k < z.size(); ++k) {
        out.u32(uint32_t(off));
        out.u32(uint32_t(z[k].size()));
        out.u32(uint32_t(rawList[k]->size()));
        off += z[k].size();
    }
    for (auto& zz : z) out.b.insert(out.b.end(), zz.begin(), zz.end());

    FILE* f = std::fopen(argv[2], "wb");
    if (!f) return 1;
    std::fwrite(out.b.data(), 1, out.b.size(), f);
    std::fclose(f);

    std::printf("normals: %zu corners split\n", g_splitCorners);
    std::printf("bodies %zu | wheels %zu | mods %zu | tris LOD0 %zu LOD1 %zu LOD2 %zu LOD3 %zu | raw %.2f MB -> kit %.2f MB\n",
                bodyBlobs.size(), wheelBlobs.size(), totalMods,
                g_stats.tris[0], g_stats.tris[1], g_stats.tris[2], g_stats.tris[3],
                rawBytes / 1048576.0, out.b.size() / 1048576.0);
    return 0;
}
