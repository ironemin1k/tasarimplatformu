// kitbuild - builds the Valtorre part library (.vkit) from the authored glTF cars.
//
//   kitbuild <araba_tasarim folder> <out.vkit>
//
// Every node of a car is sorted into a part (body shell + trim, doors, hood,
// trunk, interior, underbody, tyre/brake), meshes are simplified into 4 LODs
// with meshoptimizer, quantized (16 bit positions, 16 bit octahedral normals),
// encoded with meshoptimizer's vertex/index codecs and LZ-compressed.
// Rims become a shared wheel library usable on every body.
#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf/cgltf.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include "smoothnormals.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#include "../core/vk_format.h"
#include "isect.h"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>

using namespace vg;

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

// geometry of one material inside one part, in output coordinates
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
    std::map<int, Geo> geo;   // material -> geometry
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
    // textured materials (stitching, screens, grille mesh): the preview and the kit have no
    // textures, so bake the texture's average (alpha weighted) colour into the factor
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
                if (getenv("KB_TEX")) std::printf("tex %s %dx%d avg %.3f %.3f %.3f alpha %.2f\n", m.name.c_str(), w, h, bc[0], bc[1], bc[2], texAlpha);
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
            // glTF base colour of glass is its transmission tint, not a reflectance:
            // the preview shades glass as a thin dark layer
            for (int i = 0; i < 3; ++i) m.base[i] = bc[i] * 0.10f;
            m.opacity = std::max(0.22f, std::min(0.6f, bc[3] + 0.08f));
        } else m.opacity = std::max(0.12f, bc[3] * texAlpha);
        // perforated grille meshes read as a dark panel; keep them opaque so no hole shows
        if (!transmission && texAlpha < 0.98f && texAlpha > 0.2f) {
            m.flags &= ~uint32_t(MF_TRANSPARENT); m.opacity = 1;
            for (int i = 0; i < 3; ++i) m.base[i] *= texAlpha;
            m.metallic *= texAlpha; m.roughness = std::max(m.roughness, 0.6f);
        }
    }
    if (gm) for (int i = 0; i < 3; ++i) m.emissive[i] = gm->emissive_factor[i];
    float emi = gm ? std::max({gm->emissive_factor[0], gm->emissive_factor[1], gm->emissive_factor[2]}) : 0;
    if (gm && gm->has_emissive_strength) emi *= gm->emissive_strength.emissive_strength;
    // lights: emission is switched by the renderer / game, colour from the lamp type
    auto lamp = [&](uint32_t f, float r, float g, float b) {
        m.flags |= f | MF_EMISSIVE; m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = b; m.emissiveStrength = 1;
    };
    if (starts(n, "Lamp_DRL") || has(n, "LED_DRL")) lamp(MF_LIGHT_DRL, 1.0f, 0.97f, 0.92f);
    else if (starts(n, "Lamp_Low") || starts(n, "Lamp_High") || starts(n, "Lamp_Fog")) lamp(MF_LIGHT_HEAD, 1.0f, 0.95f, 0.86f);
    else if (starts(n, "Lamp_Tail")) lamp(MF_LIGHT_TAIL, 1.0f, 0.03f, 0.015f);
    else if (starts(n, "Lamp_Brake")) lamp(MF_LIGHT_BRAKE, 1.0f, 0.02f, 0.01f);
    else if (starts(n, "Lamp_Turn")) lamp(MF_LIGHT_INDICATOR, 1.0f, 0.42f, 0.04f);
    else if (starts(n, "Lamp_Reverse")) lamp(MF_LIGHT_REVERSE, 1.0f, 1.0f, 1.0f);
    else if (emi > 0.01f) { m.flags |= MF_EMISSIVE | MF_SCREEN; m.emissiveStrength = 1; }
    // recolour roles
    if ((starts(n, "Paint") && !starts(n, "Paint2") && !has(n, "Perforated")) || has(n, "Door_Jamb_Paint")) { m.role = R_PAINT; m.flags |= MF_PAINT; }
    else if (starts(n, "Rim_") || starts(n, "Wheel_Gunmetal")) m.role = R_RIM;
    else if (starts(n, "Caliper")) m.role = R_CALIPER;
    else if (starts(n, "Chrome")) m.role = R_BRIGHT;
    else if ((m.flags & MF_TRANSPARENT) && starts(n, "Glass")) m.role = R_GLASS;
    else if (starts(n, "Leather") || starts(n, "Pelle") || starts(n, "Cuoio")) m.role = R_LEATHER;
    if (m.role == R_PAINT && m.metallic > 0.3f) { m.flakes = 0.6f; m.flags |= MF_FLAKES; }
    if (isBrakeRotating) *isBrakeRotating = (n == "Brake_Disc" || n == "Alu_Satin");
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

// world transform of node, applied to a point/normal, converted to output axes;
// `local` relative to `origin` node if given (in glTF world space)
static void nodeGeo(const cgltf_node* nd, std::map<int, Geo>& out, const float* rel = nullptr,
                    const std::function<int(int)>& matFilter = nullptr) {
    float M[16]; cgltf_node_transform_world(nd, M);
    if (rel) for (int i = 0; i < 16; ++i) M[i] = M[i];   // rel only subtracts translation below
    float A[9] = {M[0], M[1], M[2], M[4], M[5], M[6], M[8], M[9], M[10]};   // column major 3x3
    auto ax = [&](int r, int c) { return A[c * 3 + r]; };
    float det = ax(0, 0) * (ax(1, 1) * ax(2, 2) - ax(1, 2) * ax(2, 1)) - ax(0, 1) * (ax(1, 0) * ax(2, 2) - ax(1, 2) * ax(2, 0)) +
                ax(0, 2) * (ax(1, 0) * ax(2, 1) - ax(1, 1) * ax(2, 0));
    // cofactor matrix (= det * inverse transpose)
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

// material table of the part being written (normals use the material role)
static const std::vector<Material>* g_mats = nullptr;
static size_t g_splitCorners = 0;
// crease angles for the recomputed normals: glass panes stay smooth across, their rim and
// the two faces of a thick pane stay apart; other materials keep designed soft edges up to 45
static const float kCreaseGlass = 30.f, kCreaseOther = 45.f;

// error targets (metres) for LOD1..3
static const float kLodErr[4] = {0, 0.0006f, 0.0030f, 0.0110f};

static void writeMesh(ByteWriter& w, const std::map<int, Geo>& geoIn, int category, const std::vector<int>& matRemap) {
    // merge into one vertex buffer, keep per material index ranges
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
    // normals: the authored ones share rim vertices between a face and the thin wall next to
    // it (thick glass, rolled panel edges), so they lean towards the wall and the reflections
    // show the large triangles as teeth. Recompute them from the faces with a crease angle.
    {
        std::vector<std::array<float, 3>> P(pos.size()), N(pos.size());
        for (size_t i = 0; i < pos.size(); ++i) { P[i] = {pos[i].x, pos[i].y, pos[i].z}; N[i] = {nrm[i].x, nrm[i].y, nrm[i].z}; }
        for (auto& g : groups) {
            bool glass = g_mats && g.first < int(g_mats->size()) && (*g_mats)[g.first].role == R_GLASS;
            g_splitCorners += smoothnormals::run(P, N, g.second.data(), g.second.size(), [](uint32_t) {}, glass ? kCreaseGlass : kCreaseOther);
        }
        pos.resize(P.size()); nrm.resize(N.size());
        for (size_t i = 0; i < P.size(); ++i) { pos[i] = {P[i][0], P[i][1], P[i][2]}; nrm[i] = {N[i][0], N[i][1], N[i][2]}; }
    }
    // weld exact duplicates (same position+normal) to help simplification and compression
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
    // LODs
    int lodCount = 4;
    std::vector<std::vector<std::pair<int, std::vector<uint32_t>>>> lods(lodCount);
    lods[0] = groups;
    float bmin[3] = {1e9f, 1e9f, 1e9f}, bmax[3] = {-1e9f, -1e9f, -1e9f};
    for (auto& p : pos) { float c[3] = {p.x, p.y, p.z}; for (int i = 0; i < 3; ++i) { bmin[i] = std::min(bmin[i], c[i]); bmax[i] = std::max(bmax[i], c[i]); } }
    float diag = std::sqrt((bmax[0] - bmin[0]) * (bmax[0] - bmin[0]) + (bmax[1] - bmin[1]) * (bmax[1] - bmin[1]) + (bmax[2] - bmin[2]) * (bmax[2] - bmin[2]));
    for (int l = 1; l < lodCount; ++l) {
        for (auto& g : groups) {
            // interior: only LOD0-1; underbody: LOD0-2; tiny details vanish at distance
            if (category == KC_INTERIOR && l >= 2) continue;
            if (category == KC_UNDERBODY && l >= 3) continue;
            if (diag < 0.04f && l >= 2) continue;
            std::vector<uint32_t> dst(g.second.size());
            float err = 0;
            unsigned opts = meshopt_SimplifyErrorAbsolute | (l < 3 ? meshopt_SimplifyLockBorder : 0);
            // normals as attributes: no collapses across creases (keeps shading of panels intact)
            static const float nw[3] = {0.6f, 0.6f, 0.6f};
            size_t n = meshopt_simplifyWithAttributes(dst.data(), g.second.data(), g.second.size(), &pos[0].x, pos.size(), sizeof(V3),
                                                      &nrm[0].x, sizeof(V3), nw, 3, nullptr,
                                                      std::max<size_t>(3, g.second.size() / 60 / 3 * 3), kLodErr[l], opts, &err);
            dst.resize(n);
            if (n) lods[l].push_back({g.first, dst});
        }
    }
    // vertex cache per group, then fetch order from LOD0
    for (auto& L : lods) for (auto& g : L) meshopt_optimizeVertexCache(g.second.data(), g.second.data(), g.second.size(), pos.size());
    std::vector<uint32_t> all;
    for (auto& g : lods[0]) all.insert(all.end(), g.second.begin(), g.second.end());
    std::vector<uint32_t> remap(pos.size());
    size_t nv = meshopt_optimizeVertexFetchRemap(remap.data(), all.data(), all.size(), pos.size());
    std::vector<V3> p2(nv), n2(nv);
    for (size_t i = 0; i < pos.size(); ++i) if (remap[i] != ~0u) { p2[remap[i]] = pos[i]; n2[remap[i]] = nrm[i]; }
    for (auto& L : lods) for (auto& g : L) for (auto& i : g.second) i = remap[i];
    pos.swap(p2); nrm.swap(n2);
    // quantize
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

static void writePart(ByteWriter& w, const BPart& p, const std::vector<int>& matRemap) {
    w.str(p.name); w.u8(uint8_t(p.kind)); w.u8(uint8_t(p.category));
    w.f32(p.pivot.x); w.f32(p.pivot.y); w.f32(p.pivot.z);
    w.f32(p.axis.x); w.f32(p.axis.y); w.f32(p.axis.z);
    w.f32(p.openAngle);
    writeMesh(w, p.geo, p.category, matRemap);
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

// ------------------------------------------------------------------ body
struct BodyDef { const char* file; const char* name; const char* desc; };
static const BodyDef kBodies[] = {
    {"blender/valtorre_sferza_konsept.glb", "Sferza", "Orta motorlu süper GT"},
    {"filo/a_gemma/valtorre_gemma.glb", "Gemma", "A segment şehir otomobili"},
    {"filo/b_ondina/valtorre_ondina.glb", "Ondina", "B segment SUV"},
    {"filo/e_lucerna/valtorre_lucerna.glb", "Lucerna", "E segment iş sedanı"},
    {"filo/f_solenne/valtorre_solenne.glb", "Solenne", "F segment lüks sedan"},
    {"filo/g_sovrana/valtorre_sovrana.glb", "Sovrana", "G segment amiral gemisi"},
    {"filo/j_rocca/valtorre_rocca.glb", "Rocca", "Orta boy SUV"},
    {"filo/m_corteo/valtorre_corteo.glb", "Corteo", "Lüks MPV"},
    {"filo/s_strale/valtorre_strale.glb", "Strale", "Önden motorlu GT"},
};
static const int kBodyCount = int(sizeof(kBodies) / sizeof(kBodies[0]));


// ------------------------------------------------------------------ interior out of the wheels
// Some cabin floors (carpets) of the fleet models reach into the rear wheels; the body hides it
// at the factory shape, but any proportion change moves the rigid wheel against them. The
// interior is cut back to outside a cylinder around each tyre: edges near the cylinder are
// split until short (decision by position only, so the mesh stays closed), then triangles whose
// centre lies inside are dropped.
struct WheelEnv { V3 hub; float r, halfW; };
static bool insideEnv(const std::vector<WheelEnv>& env, V3 p, float grow) {
    for (auto& e : env) {
        V3 q = p - e.hub;
        if (std::fabs(q.x) < e.halfW + grow && std::sqrt(q.y * q.y + q.z * q.z) < e.r + grow) return true;
    }
    return false;
}
static size_t carveWheels(Geo& g, const std::vector<WheelEnv>& env) {
    size_t before = g.idx.size() / 3;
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
    (void)before;
    return dropped;
}


// ------------------------------------------------------------------ layers of the source models
// Some trims and decals of the Blender models lie on another surface at less than half a
// millimetre (number plate bands, door recess inserts, chrome on paint, dashboard trims). A depth
// buffer cannot keep such layers apart at a distance: they flicker (z-fighting). Every connected
// piece of one material that overlaps another surface this closely is moved as a whole 1 mm
// further to the side it already lies on, along its own normals, so its shape stays exactly the
// same. Only pieces that share no corner with any other material move; a piece welded to its
// neighbours would open a crack (those are counted and left alone).
struct LayerStats { size_t pieces = 0, moved = 0, welded = 0; };
static LayerStats separateLayers(std::map<std::string, BPart>& parts) {
    LayerStats st;
    const float kClose = 0.0005f, kMove = 0.001f, kCell = 0.03f;
    struct K { long long x, y, z; bool operator==(const K& o) const { return x == o.x && y == o.y && z == o.z; } };
    struct KH { size_t operator()(const K& k) const { return size_t(k.x * 73856093LL ^ k.y * 19349663LL ^ k.z * 83492791LL); } };
    auto key = [](V3 p) { return K{std::llround(p.x * 1e5), std::llround(p.y * 1e5), std::llround(p.z * 1e5)}; };
    std::vector<Geo*> geos;
    for (auto& kv : parts) for (auto& g : kv.second.geo) if (!g.second.idx.empty()) geos.push_back(&g.second);
    // which geos use each corner position
    std::unordered_map<K, uint64_t, KH> owners;   // bit set of geo ids (first 64; more share a bucket)
    for (size_t gi = 0; gi < geos.size(); ++gi) for (auto& v : geos[gi]->pos) owners[key(v)] |= 1ull << (gi % 64);
    // triangle grid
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
        // connected pieces by shared indices
        std::vector<uint32_t> par(g.pos.size()); for (uint32_t i = 0; i < par.size(); ++i) par[i] = i;
        std::function<uint32_t(uint32_t)> find = [&](uint32_t x) { while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; } return x; };
        // also join corners at the same position (normal seams split corners within a material)
        std::unordered_map<K, uint32_t, KH> firstAt;
        for (uint32_t i = 0; i < g.pos.size(); ++i) { auto it = firstAt.emplace(key(g.pos[i]), i).first; par[find(i)] = find(it->second); }
        for (uint32_t i = 0; i + 2 < g.idx.size(); i += 3) { par[find(g.idx[i + 1])] = find(g.idx[i]); par[find(g.idx[i + 2])] = find(g.idx[i]); }
        std::map<uint32_t, int> votes;   // piece root -> +front / -back samples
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
                    // side relative to our own normal: >0 we lie in front of the other surface
                    float side = d * (dot(on, n) > 0 ? 1.f : -1.f);
                    votes[find(g.idx[i])] += side >= 0 ? 1 : -1;
                    break;
                }
            }
        }
        if (votes.empty()) continue;
        // corners of each piece; a piece is welded if any corner is shared with another geo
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

static float radialMax(const std::map<int, Geo>& g, float* xmin = nullptr, float* xmax = nullptr) {
    float r = 0, a = 1e9f, b = -1e9f;
    for (auto& kv : g) for (auto& p : kv.second.pos) { r = std::max(r, std::sqrt(p.y * p.y + p.z * p.z)); a = std::min(a, p.x); b = std::max(b, p.x); }
    if (xmin) *xmin = a;
    if (xmax) *xmax = b;
    return r;
}

// keep only the materials used by `geo`, renumbered; returns remap (old->new) and the new table
static std::vector<int> compactMaterials(const std::vector<std::map<int, Geo>*>& geos, const std::vector<Material>& all, std::vector<Material>& out) {
    std::vector<int> remap(all.size(), -1);
    for (auto* g : geos) for (auto& kv : *g) if (!kv.second.idx.empty() && remap[kv.first] < 0) { remap[kv.first] = int(out.size()); out.push_back(all[kv.first]); }
    return remap;
}


static bool buildBody(const std::string& root, int bi, std::vector<uint8_t>& blob, std::string& log) {
    const BodyDef& def = kBodies[bi];
    Loaded L;
    if (!loadGLB(root + "/" + def.file, L)) { log += std::string("cannot read ") + def.file + "\n"; return false; }
    cgltf_data* d = L.d;
    std::map<std::string, BPart> parts;
    std::vector<Socket> sockets;
    V3 hubs[4] = {};                 // FL FR RL RR (output coords)
    std::map<int, Geo> tyre[2], brakeRot[2], brakeFix[2], rim[2];   // front/rear, from the left wheels, hub-relative
    std::vector<std::string> sideGlass;
    std::map<std::string, std::map<int, Geo>> seatGeo;   // part key -> geometry
    float floorY = 1e9f;
    // ---- walk nodes
    for (size_t ni = 0; ni < d->nodes_count; ++ni) {
        cgltf_node* nd = &d->nodes[ni];
        std::string nm = nodeName(nd);
        std::vector<std::string> anc;
        for (cgltf_node* p = nd->parent; p; p = p->parent) anc.push_back(nodeName(p));
        float M[16]; cgltf_node_transform_world(nd, M);
        if (starts(nm, "SKT_")) { V3 p = toOut({M[12], M[13], M[14]}); sockets.push_back({nm, {p.x, p.y, p.z}}); continue; }
        // wheel hubs
        static const char* wn[4] = {"WFL", "WFR", "WRL", "WRR"};
        for (int k = 0; k < 4; ++k) if (nm == wn[k]) { V3 p = toOut({M[12], M[13], M[14]}); hubs[k] = p; }
        if (!nd->mesh) continue;
        // wheel children
        std::string wparent = anc.empty() ? "" : anc[0];
        int wk = -1;
        for (int k = 0; k < 4; ++k) if (wparent == wn[k]) wk = k;
        if (wk >= 0) {
            if (wk != 0 && wk != 2) continue;   // use left wheels; mirrored to the right-side template later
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
        // which part: nearest hinge/pivot ancestor
        std::string key = "Body", pivotNode;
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
            else kind = PK_TRUNK;   // Trunk_Lid, Tailgate, Engine_Cover
            cat = KC_EXTERIOR;      // door cards etc. travel with the door
        } else if (cat == KC_INTERIOR) key = "Interior";
        else if (cat == KC_UNDERBODY) key = "Underbody";
        BPart& bp = parts[key];
        if (bp.name.empty()) {
            bp.name = key; bp.kind = kind; bp.category = cat;
            if (pivot) {
                float P[16]; cgltf_node_transform_world(pivot, P);
                bp.pivot = toOut({P[12], P[13], P[14]});
                V3 ax;
                if (starts(nodeName(pivot), "Hinge_")) ax = toOut({P[4], P[5], P[6]});            // local +Y of the hinge
                else ax = kind == PK_DOOR ? toOut({0, 1, 0}) : toOut({0, 0, 1});
                float l = len(ax); bp.axis = ax * (1 / l);
                if (kind == PK_DOOR && std::fabs(bp.axis.y) < 0.6f) bp.axis = {0, 1, 0};
                if (kind != PK_DOOR && std::fabs(bp.axis.x) < 0.6f) bp.axis = {1, 0, 0};
            }
        }
        if (starts(nm, "Glass_Side") || starts(nm, "Glass_Door")) if (!has(nm, "Trim")) sideGlass.push_back(nm);
        if (starts(nm, "Seat_")) { nodeGeo(nd, seatGeo[key]); continue; }   // placed after the floor height is known
        if (nm == "Cabin_Floor") { std::map<int, Geo> g; nodeGeo(nd, g); for (auto& kv : g) for (auto& p : kv.second.pos) floorY = std::min(floorY, p.y); }
        nodeGeo(nd, bp.geo);
    }
    // seats: some authored seat bases reach down through the cabin floor to the ground;
    // cut them off at the floor so nothing shows under the car
    {
        int clamped = 0;
        for (auto& sk : seatGeo) {
            for (auto& kv : sk.second) {
                std::vector<char> cut(kv.second.pos.size(), 0);
                if (floorY < 1e8f) for (size_t i = 0; i < kv.second.pos.size(); ++i) { V3& p = kv.second.pos[i]; if (p.y < floorY) { p.y = floorY; cut[i] = 1; ++clamped; } }
                // faces flattened entirely onto the floor would lie in the floor's own plane and
                // flicker through it: dropped (the floor covers them)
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
        if (clamped) { char b2[128]; std::snprintf(b2, sizeof(b2), "      seats cut at the cabin floor (y %.3f): %d vertices\n", floorY, clamped); log += b2; }
    }
    // calipers get their own material so the recipe can colour them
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
    // open angles: choose the sign that moves the part away from the body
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
        float s1, s2;
        if (p.kind == PK_DOOR) { s1 = std::fabs(r1.x) - std::fabs(c.x); s2 = std::fabs(r2.x) - std::fabs(c.x); }
        else { s1 = r1.y - c.y; s2 = r2.y - c.y; }
        p.openAngle = s1 >= s2 ? ang : -ang;
    }
    // ---- materials used by the body (+ tyre/brake), compacted
    std::vector<Material> mats;
    std::vector<std::map<int, Geo>*> all;
    for (auto& kv : parts) all.push_back(&kv.second.geo);
    for (int a = 0; a < 2; ++a) { all.push_back(&tyre[a]); all.push_back(&brakeRot[a]); all.push_back(&brakeFix[a]); }
    std::vector<int> remap = compactMaterials(all, L.mats, mats);
    // ---- wheel template: mirror the left wheel to the right side (out: x -> -x)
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
    // own rim -> wheel library entry (front rim; scaled to each body later)
    {
        WheelDef wd; wd.name = def.name;
        std::vector<std::map<int, Geo>*> g = {&rim[0]};
        std::vector<int> rm = compactMaterials(g, L.mats, wd.mats);
        for (auto& kv : rim[0]) if (rm[kv.first] >= 0) wd.rim[rm[kv.first]] = kv.second;
        wd.radius = rimR[0]; wd.zmin = rimX0[0]; wd.zmax = rimX1[0];
        g_wheels.push_back(wd);
    }
    // ---- cabin parts cut back out of the wheels (see carveWheels)
    {
        std::vector<WheelEnv> env;
        for (int k = 0; k < 4; ++k) env.push_back({hubs[k], tyreR[k / 2] + 0.03f, 0.5f * tyreW[k / 2] + 0.03f});
        size_t dropped = 0, total = 0;
        for (auto& kv : parts) {
            if (kv.second.category != KC_INTERIOR) continue;
            for (auto& g : kv.second.geo) {
                // only the floor coverings: seats and trims near the arches are visible through
                // the windows and are left whole
                const std::string& mn = L.mats[g.first].name;
                if (mn.find("Carpet") == std::string::npos && mn.find("Floor") == std::string::npos) continue;
                bool any = false;
                for (auto& v : g.second.pos) if (insideEnv(env, v, 0.5f)) { any = true; break; }
                if (!any) continue;
                total += g.second.idx.size() / 3;
                size_t d = carveWheels(g.second, env);
                dropped += d;
                if (d) std::printf("    %s / %s: %zu\n", kv.first.c_str(), L.mats[g.first].name.c_str(), d);
            }
        }
        if (dropped) std::printf("  %s: ic mekandan tekerlek icine giren %zu ucgen kesildi (%zu ucgenlik malzemelerde)\n", def.name, dropped, total);
    }
    // ---- layers of the source model (see separateLayers)
    {
        LayerStats ls = separateLayers(parts);
        std::printf("  %s: ust uste binen katman parcalari %zu, 1 mm ayrilan %zu, kaynakli (dokunulmadi) %zu\n", def.name, ls.pieces, ls.moved, ls.welded);
    }
    // ---- anchors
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
        // side glass only: normals pointing sideways, above the wheels
        for (size_t i = 0; i < g.second.pos.size(); ++i)
            if (std::fabs(g.second.nrm[i].x) > 0.7f && std::fabs(g.second.pos[i].x) > 0.4f) glassY.push_back(g.second.pos[i].y);
    }
    std::sort(glassY.begin(), glassY.end());
    float belt = std::max(glassY.size() > 20 ? glassY[glassY.size() / 50] : 0.f, bmin[1] + 0.62f * (bmax[1] - bmin[1]));
    anchors[A_BELT_Y] = belt;
    anchors[A_ROOF_Y] = bmax[1];
    anchors[A_NOSE_Z] = bmax[2];
    anchors[A_TAIL_Z] = bmin[2];
    anchors[A_HALF_W] = std::max(std::fabs(bmin[0]), std::fabs(bmax[0]));
    // wheel zones and clearances (measured against the right-side wheels, body is symmetric)
    float ground = 1e9f;
    for (int a = 0; a < 2; ++a) {
        V3 hub = hubs[a == 0 ? 1 : 3];   // right side
        float r = tyreR[a], w = tyreW[a];
        float archHalf = r, gapTop = 1, gapOut = -1, gapIn = 1;
        for (auto& kv : parts) {
            if (kv.second.kind != PK_STATIC) continue;
            for (auto& g : kv.second.geo) for (auto& v : g.second.pos) {
                V3 q = v - hub;                       // right side: outward is -x
                float rad = std::sqrt(q.y * q.y + q.z * q.z);
                if (kv.second.category == KC_EXTERIOR && rad < r + 0.25f && q.y > -r && std::fabs(q.x) < w)
                    archHalf = std::max(archHalf, std::fabs(q.z) * (rad < r + 0.12f ? 1.f : 0.f));
                // space above the tread
                if (std::fabs(q.x) < w * 0.5f && rad >= r - 0.002f && q.y > 0) gapTop = std::min(gapTop, rad - r);
                // fender line: body above the tyre that is outboard of the tyre's outer face
                if (kv.second.category == KC_EXTERIOR && q.y > 0 && rad > r && rad < r + 0.10f && std::fabs(q.z) < r * 0.5f)
                    gapOut = std::max(gapOut, (-q.x) - w * 0.5f);
                // inner side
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
        for (int k = 0; k < 4; ++k) { V3 q = v - hubs[k]; if (std::sqrt(q.y * q.y + q.z * q.z) < tyreR[k / 2] + 0.02f && std::fabs(q.x) < 0.3f) nearWheel = true; }
        if (!nearWheel) ground = std::min(ground, v.y);
    }
    anchors[A_GROUND] = ground;
    // ---- landmarks for the region field: windscreen, rear window, hood, deck, lamps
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
                        if (n.z > 0.35f && p.z > zMid) ws.push_back(p);
                        if (n.z < -0.08f && n.y > -0.2f && p.z < zMid - 0.2f) rw.push_back(p);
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
        // centre-line top profile of the exterior (glass excluded): hood, deck, and the rear
        // "window" of cars that have none (mid-engine covers)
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
        auto topAt = [&](float z) { int k = std::max(0, std::min(NB - 1, int((z - z0p) / dzp))); return top[k]; };
        if (rw.size() < 60) {
            // roof ends where the profile falls 4 cm below the roof; the window base where it reaches the belt
            float roofY = bmax[1];
            int k = std::max(0, std::min(NB - 1, int((0.5f * (wsTZ + zMid) - z0p) / dzp)));
            // empty bins (gaps at the centre line) are filled from the bin behind them
            for (int i = 1; i < NB; ++i) if (top[i] < -1e8f) top[i] = top[i - 1];
            for (int i = NB - 2; i >= 0; --i) if (top[i] < -1e8f) top[i] = top[i + 1];
            while (k > 0 && top[k] < roofY - 0.04f - 0.25f * (roofY - belt)) --k;   // reach the roof first
            while (k > 0 && top[k] > roofY - 0.04f - 0.25f * (roofY - belt)) --k;
            rwTZ = z0p + dzp * (k + 1);
            while (k > 0 && top[k] > belt + 0.06f) --k;
            rwBZ = z0p + dzp * k; rwBY = std::max(belt, top[k]);
            char b3[160]; std::snprintf(b3, sizeof(b3), "      no rear glass at the centre line: rear window from the roof profile\n"); log += b3;
        }
        anchors[A_WS_BOT_Z] = wsBZ; anchors[A_WS_BOT_Y] = wsBY; anchors[A_WS_TOP_Z] = wsTZ; anchors[A_WS_TOP_Y] = wsTY;
        anchors[A_RW_TOP_Z] = rwTZ; anchors[A_RW_BOT_Z] = rwBZ; anchors[A_RW_BOT_Y] = rwBY;
        // hood and deck: highest paint near the centre line ahead of the windscreen / behind the rear window
        float hood = -1e9f, deck = -1e9f;
        for (float z = wsBZ + 0.10f; z < wsBZ + 0.55f; z += dzp) hood = std::max(hood, topAt(z));
        for (float z = rwBZ - 0.45f; z < rwBZ - 0.08f; z += dzp) deck = std::max(deck, topAt(z));
        anchors[A_HOOD_Y] = hood > -1e8f ? std::min(hood, wsBY) : wsBY - 0.05f;
        anchors[A_DECK_Y] = deck > -1e8f ? std::min(deck, rwBY) : rwBY - 0.05f;
        if (nF > 0) { lampF = lampF * float(1 / nF); anchors[A_LAMP_F_X] = lampF.x; anchors[A_LAMP_F_Y] = lampF.y; anchors[A_LAMP_F_Z] = lampF.z; }
        if (nR > 0) { lampR = lampR * float(1 / nR); anchors[A_LAMP_R_X] = lampR.x; anchors[A_LAMP_R_Y] = lampR.y; anchors[A_LAMP_R_Z] = lampR.z; }
        char b2[400];
        std::snprintf(b2, sizeof(b2), "      landmarks: ws bot z%.3f y%.3f top z%.3f y%.3f | rw top z%.3f bot z%.3f y%.3f | hood %.3f deck %.3f | lamp F (%.2f %.2f %.2f) R (%.2f %.2f %.2f)\n",
                      wsBZ, wsBY, wsTZ, wsTY, rwTZ, rwBZ, rwBY, anchors[A_HOOD_Y], anchors[A_DECK_Y], lampF.x, lampF.y, lampF.z, lampR.x, lampR.y, lampR.z);
        log += b2;
    }
    // ride height range: move the body against the right-side tyres in 5 mm steps and stop
    // at the first step where a tyre touches a body part it did not touch before
    {
        auto touching = [&](float dy) {
            isect::Soup soup;
            std::set<std::pair<int, int>> pairsSeen;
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
                                if (std::fabs(q.x) < 0.3f && std::sqrt(q.y * q.y + q.z * q.z) < tyreR[a] + 0.06f) nearWheel = true;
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
        for (float d = 0.005f; d <= 0.0501f; d += 0.005f) { if (isNew(d)) break; up = d; }
        for (float d = 0.005f; d <= 0.0301f; d += 0.005f) { if (isNew(-d) || ground - d < 0.03f) break; down = d; }
        float gapTop = std::min(anchors[A_GAP_TOP_F], anchors[A_GAP_TOP_R]);
        if (gapTop > 0.004f) down = std::min(down, gapTop - 0.004f);
        anchors[A_RIDE_UP] = up; anchors[A_RIDE_DOWN] = down;
    }
    // ---- factory recipe
    Spec fs;
    fs.seti(P_BODY, bi);
    fs.seti(P_WHEEL, int(g_wheels.size() - 1));
    for (auto& m : mats) if (m.role == R_PAINT) {
        fs.set(P_PAINT_R, l2s(m.base[0])); fs.set(P_PAINT_G, l2s(m.base[1])); fs.set(P_PAINT_B, l2s(m.base[2]));
        fs.seti(P_FINISH, m.metallic > 0.6f ? 1 : (m.metallic > 0.3f ? 2 : (m.roughness > 0.45f ? 3 : 0)));
        break;
    }
    std::snprintf(fs.name, sizeof(fs.name), "Valtorre %s", def.name);
    const uint8_t* fac = fs.q;
    // ---- write
    ByteWriter w;
    w.str(def.name); w.str(def.desc);
    w.u8(uint8_t(A_COUNT));
    for (float a : anchors) w.f32(a);
    for (int k = 0; k < 4; ++k) { w.f32(hubs[k].x); w.f32(hubs[k].y); w.f32(hubs[k].z); }
    w.f32(tyreR[0]); w.f32(tyreR[1]); w.f32(tyreW[0]); w.f32(tyreW[1]);
    w.f32(rimR[0]); w.f32(rimR[1]); w.f32(rimX0[0]); w.f32(rimX1[0]); w.f32(rimX0[1]); w.f32(rimX1[1]);
    w.u8(uint8_t(P_COUNT));
    for (int p = 0; p < P_COUNT; ++p) w.u8(fac[p]);
    w.u16(uint16_t(mats.size()));
    for (auto& m : mats) writeMaterial(w, m);
    w.u16(uint16_t(sockets.size()));
    for (auto& s : sockets) { w.str(s.name); for (float f : s.pos) w.f32(f); }
    // parts: body parts + wheel parts (category 3 = front tyre/brake, 4 = rear)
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
    for (auto& kv : parts) writePart(w, kv.second, remap);
    for (auto& p : wparts) writePart(w, p, remap);
    blob = w.b;
    char buf[512];
    std::snprintf(buf, sizeof(buf), "%-8s parts %2zu mats %2zu LOD0 tris %7zu  belt %.2f roof %.2f arch %.2f/%.2f gapTop %.3f/%.3f out %.3f/%.3f in %.3f/%.3f ground %.3f ride -%.3f/+%.3f tyreR %.3f/%.3f rimR %.3f\n",
                  def.name, parts.size(), mats.size(), g_stats.tris[0] - tris0, anchors[A_BELT_Y], anchors[A_ROOF_Y], anchors[A_ARCH_F], anchors[A_ARCH_R],
                  anchors[A_GAP_TOP_F], anchors[A_GAP_TOP_R], anchors[A_GAP_OUT_F], anchors[A_GAP_OUT_R], anchors[A_GAP_IN_F], anchors[A_GAP_IN_R],
                  anchors[A_GROUND], anchors[A_RIDE_DOWN], anchors[A_RIDE_UP], tyreR[0], tyreR[1], rimR[0]);
    log += buf;
    for (auto& kv : parts) if (kv.second.kind != PK_STATIC) {
        std::snprintf(buf, sizeof(buf), "      %-12s kind %d pivot %.2f %.2f %.2f axis %.2f %.2f %.2f open %.0f\n", kv.first.c_str(), kv.second.kind,
                      kv.second.pivot.x, kv.second.pivot.y, kv.second.pivot.z, kv.second.axis.x, kv.second.axis.y, kv.second.axis.z, kv.second.openAngle * 57.3f);
        log += buf;
    }
    return true;
}

static void addModWheels(const std::string& root) {
    Loaded L;
    if (!loadGLB(root + "/filo/e_lucerna/valtorre_lucerna_modlar.glb", L)) return;
    static const struct { const char* node; const char* name; } mods[] = {
        {"Mod_Wheel_Aero_21in", "Aero"}, {"Mod_Wheel_Forged_21in", "Forged"}, {"Mod_Wheel_Mesh_21in", "Mesh"}};
    for (auto& md : mods)
        for (size_t i = 0; i < L.d->nodes_count; ++i) {
            cgltf_node* nd = &L.d->nodes[i];
            if (nodeName(nd) != md.node || !nd->mesh) continue;
            float M[16]; cgltf_node_transform_world(nd, M);
            float rel[3] = {M[12], M[13], M[14]};
            std::map<int, Geo> g;
            nodeGeo(nd, g, rel);
            for (auto& kv : g) {   // left -> right side template
                for (auto& p : kv.second.pos) p.x = -p.x;
                for (auto& n : kv.second.nrm) n.x = -n.x;
                for (size_t k = 0; k + 2 < kv.second.idx.size(); k += 3) std::swap(kv.second.idx[k + 1], kv.second.idx[k + 2]);
            }
            WheelDef wd; wd.name = md.name;
            std::vector<std::map<int, Geo>*> gg = {&g};
            std::vector<int> rm = compactMaterials(gg, L.mats, wd.mats);
            for (auto& kv : g) if (rm[kv.first] >= 0) wd.rim[rm[kv.first]] = kv.second;
            wd.radius = radialMax(wd.rim, &wd.zmin, &wd.zmax);
            g_wheels.push_back(wd);
        }
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("kitbuild <araba_tasarim folder> <out.vkit>\n"); return 1; }
    std::string root = argv[1];
    std::vector<std::vector<uint8_t>> bodyBlobs, wheelBlobs;
    std::string log;
    for (int b = 0; b < kBodyCount; ++b) {
        std::vector<uint8_t> blob;
        if (!buildBody(root, b, blob, log)) { std::printf("%s", log.c_str()); return 1; }
        bodyBlobs.push_back(blob);
        std::printf("%s", log.c_str()); log.clear(); std::fflush(stdout);
    }
    addModWheels(root);
    for (auto& wd : g_wheels) {
        ByteWriter w;
        w.str(wd.name); w.f32(wd.radius); w.f32(wd.zmin); w.f32(wd.zmax);
        w.u16(uint16_t(wd.mats.size()));
        for (auto& m : wd.mats) writeMaterial(w, m);
        w.u16(1);
        BPart p; p.name = "Rim"; p.kind = PK_WHEEL_ROT; p.category = 3; p.geo = wd.rim;
        g_mats = &wd.mats;
        writePart(w, p, {});
        wheelBlobs.push_back(w.b);
    }
    // container
    ByteWriter out;
    out.u8('V'); out.u8('K'); out.u8('I'); out.u8('T'); out.u8(2); out.u8(0); out.u8(0); out.u8(0);
    out.u32(uint32_t(bodyBlobs.size())); out.u32(uint32_t(wheelBlobs.size()));
    std::vector<std::vector<uint8_t>> z;
    for (auto* set : {&bodyBlobs, &wheelBlobs}) for (auto& b : *set) z.push_back(lzCompress(b));
    size_t off = out.b.size() + z.size() * 12;
    size_t k = 0;
    for (auto* set : {&bodyBlobs, &wheelBlobs})
        for (auto& b : *set) { out.u32(uint32_t(off)); out.u32(uint32_t(z[k].size())); out.u32(uint32_t(b.size())); off += z[k].size(); ++k; }
    for (auto& zz : z) out.b.insert(out.b.end(), zz.begin(), zz.end());
    FILE* f = std::fopen(argv[2], "wb");
    if (!f) return 1;
    std::fwrite(out.b.data(), 1, out.b.size(), f);
    std::fclose(f);
    size_t raw = 0; for (auto* set : {&bodyBlobs, &wheelBlobs}) for (auto& b : *set) raw += b.size();
    std::printf("normals: %zu corners got their own vertex\n", g_splitCorners);
    std::printf("wheels %zu | tris LOD0 %zu LOD1 %zu LOD2 %zu LOD3 %zu | meshopt %.2f MB -> kit %.2f MB\n", g_wheels.size(), g_stats.tris[0],
                g_stats.tris[1], g_stats.tris[2], g_stats.tris[3], raw / 1048576.0, out.b.size() / 1048576.0);
    return 0;
}
