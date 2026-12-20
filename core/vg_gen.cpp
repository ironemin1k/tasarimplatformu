// vg_gen.cpp - generate(), materials, flatten, exporters (.vmesh, .glb)
#include "vg_parts.h"
#include <cstdio>
#include <cstring>
#include <map>

namespace vg {

static float s2l(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

static Material mk(const char* n, float r, float g, float b, float metal, float rough, uint32_t flags = 0) {
    Material m{};
    m.name = n; m.base[0] = s2l(r); m.base[1] = s2l(g); m.base[2] = s2l(b);
    m.metallic = metal; m.roughness = rough; m.clearcoat = 0; m.clearcoatRoughness = 0.03f;
    m.flakes = 0; m.opacity = 1; m.emissive[0] = m.emissive[1] = m.emissive[2] = 0; m.emissiveStrength = 0; m.flags = flags;
    return m;
}

static std::vector<Material> makeMaterials(const Spec& s) {
    std::vector<Material> M(M_COUNT);
    auto paint = [&](int base, const char* name) {
        float r = s.get(base), g = s.get(base + 1), b = s.get(base + 2);
        Material m = mk(name, r, g, b, 0, 0.3f, MF_PAINT);
        switch (s.geti(P_PAINT_FINISH)) {
        case 0: m.metallic = 0.0f; m.roughness = 0.28f; m.clearcoat = 1; m.clearcoatRoughness = 0.025f; break;
        case 1: m.metallic = 0.65f; m.roughness = 0.34f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 0.6f; m.flags |= MF_FLAKES; break;
        case 2: m.metallic = 0.45f; m.roughness = 0.30f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 1.0f; m.flags |= MF_FLAKES; break;
        case 3: m.metallic = 0.25f; m.roughness = 0.58f; m.clearcoat = 0; break;
        default: m.metallic = 0.35f; m.roughness = 0.44f; m.clearcoat = 0.35f; m.clearcoatRoughness = 0.28f; break;
        }
        return m;
    };
    M[M_PAINT] = paint(P_PAINT_R, "paint");
    M[M_PAINT2] = paint(P_PAINT2_R, "paint2");
    M[M_TRIM_GLOSS] = mk("trim_gloss_black", 0.015f, 0.015f, 0.017f, 0, 0.12f); M[M_TRIM_GLOSS].clearcoat = 1;
    M[M_TRIM_MATTE] = mk("trim_matte_black", 0.035f, 0.035f, 0.038f, 0, 0.62f);
    M[M_CHROME] = mk("chrome", 0.93f, 0.93f, 0.94f, 1, 0.06f);
    float tint = s.get(P_GLASS_TINT);
    M[M_GLASS] = mk("glass", 0.10f, 0.12f, 0.13f, 0, 0.02f, MF_TRANSPARENT); M[M_GLASS].opacity = lerp(0.22f, 0.82f, tint);
    M[M_LENS_CLEAR] = mk("lens_clear", 0.9f, 0.9f, 0.92f, 0, 0.02f, MF_TRANSPARENT); M[M_LENS_CLEAR].opacity = 0.12f;
    M[M_LENS_RED] = mk("lens_red", 0.60f, 0.02f, 0.02f, 0, 0.04f, MF_TRANSPARENT); M[M_LENS_RED].opacity = 0.55f;
    M[M_LIGHT_HOUSING] = mk("light_housing", 0.08f, 0.08f, 0.09f, 0.9f, 0.25f);
    auto emit = [&](const char* n, float r, float g, float b, float er, float eg, float eb, uint32_t f) {
        Material m = mk(n, r, g, b, 0, 0.3f, MF_EMISSIVE | f);
        m.emissive[0] = er; m.emissive[1] = eg; m.emissive[2] = eb; m.emissiveStrength = 1; return m;
    };
    M[M_EMIT_HEAD] = emit("light_head", 0.8f, 0.8f, 0.8f, 1.0f, 0.97f, 0.92f, MF_LIGHT_HEAD);
    M[M_EMIT_DRL] = emit("light_drl", 0.75f, 0.76f, 0.78f, 0.95f, 0.97f, 1.0f, MF_LIGHT_DRL);
    M[M_EMIT_TAIL] = emit("light_tail", 0.35f, 0.02f, 0.02f, 1.0f, 0.02f, 0.01f, MF_LIGHT_TAIL);
    M[M_EMIT_BRAKE] = emit("light_brake", 0.30f, 0.02f, 0.02f, 1.0f, 0.03f, 0.01f, MF_LIGHT_BRAKE);
    M[M_EMIT_INDICATOR] = emit("light_indicator", 0.55f, 0.32f, 0.05f, 1.0f, 0.45f, 0.02f, MF_LIGHT_INDICATOR);
    M[M_TIRE] = mk("tire", 0.045f, 0.045f, 0.048f, 0, 0.82f);
    static const float rimC[6][3] = {{0.80f, 0.81f, 0.83f}, {0.24f, 0.25f, 0.27f}, {0.035f, 0.035f, 0.04f}, {0.52f, 0.38f, 0.22f}, {0.95f, 0.95f, 0.96f}, {0.22f, 0.23f, 0.25f}};
    int rf = s.geti(P_RIM_FINISH);
    M[M_RIM] = mk("rim", rimC[rf][0], rimC[rf][1], rimC[rf][2], rf == 2 ? 0.2f : 1.f, rf == 4 ? 0.05f : (rf == 2 ? 0.35f : 0.30f));
    if (rf == 2) M[M_RIM].clearcoat = 0.6f;
    M[M_RIM2] = mk("rim_polished", 0.86f, 0.87f, 0.88f, 1, 0.12f);
    M[M_BRAKE_DISC] = mk("brake_disc", 0.45f, 0.44f, 0.43f, 1, 0.42f);
    static const float calC[6][3] = {{0.35f, 0.36f, 0.38f}, {0.70f, 0.04f, 0.03f}, {0.95f, 0.70f, 0.05f}, {0.05f, 0.20f, 0.65f}, {0.03f, 0.03f, 0.035f}, {0.55f, 0.37f, 0.18f}};
    int cc = s.geti(P_CALIPER);
    M[M_CALIPER] = mk("caliper", calC[cc][0], calC[cc][1], calC[cc][2], 0, 0.3f); M[M_CALIPER].clearcoat = 1;
    static const float intC[5][3] = {{0.05f, 0.05f, 0.055f}, {0.42f, 0.22f, 0.11f}, {0.80f, 0.73f, 0.60f}, {0.42f, 0.04f, 0.04f}, {0.30f, 0.30f, 0.31f}};
    int ic = s.geti(P_INTERIOR);
    M[M_INT_MAIN] = mk("interior_leather", intC[ic][0], intC[ic][1], intC[ic][2], 0, 0.55f);
    M[M_INT_DARK] = mk("interior_dark", 0.04f, 0.04f, 0.045f, 0, 0.7f);
    M[M_INT_ACCENT] = mk("interior_accent", ic == 0 ? 0.45f : 0.06f, ic == 0 ? 0.05f : 0.06f, ic == 0 ? 0.04f : 0.065f, 0, 0.5f);
    M[M_UNDERBODY] = mk("underbody", 0.03f, 0.03f, 0.033f, 0, 0.85f);
    M[M_GAP] = mk("gap_shadow", 0.012f, 0.012f, 0.013f, 0, 0.9f);
    M[M_PLATE] = mk("license_plate", 0.88f, 0.88f, 0.86f, 0, 0.35f);
    M[M_CARBON] = mk("carbon", 0.035f, 0.036f, 0.04f, 0.2f, 0.32f); M[M_CARBON].clearcoat = 1;
    M[M_EXHAUST] = mk("exhaust_tip", 0.72f, 0.70f, 0.68f, 1, 0.22f);
    M[M_MIRROR_GLASS] = mk("mirror_glass", 0.9f, 0.9f, 0.92f, 1, 0.02f);
    return M;
}

size_t VehicleMesh::triangleCount() const {
    size_t t = 0;
    for (auto& p : parts) t += p.indices.size() / 3;
    for (auto& p : wheel) t += p.indices.size() / 3 * 4;
    return t;
}
size_t VehicleMesh::vertexCount() const {
    size_t t = 0;
    for (auto& p : parts) t += p.verts.size();
    for (auto& p : wheel) t += p.verts.size() * 4;
    return t;
}

VehicleMesh generate(const Spec& s, const GenOptions& opt) {
    VehicleMesh M;
    M.materials = makeMaterials(s);
    Layout L = computeLayout(s);
    int lod = std::max(0, std::min(3, opt.lod));
    Builder B;
    BodyInfo info;
    buildBody(B, s, L, lod, info);
    buildAttachments(B, s, L, info, lod, opt);
    B.finalize(M.parts);
    Builder W;
    buildWheel(W, s, L, lod);
    W.finalize(M.wheel);
    // instances (output frame: X = -y, Y = z, Z = x)
    float xs[2] = {L.xF, L.xR};
    for (int k = 0; k < 4; ++k) {
        bool front = k < 2, left = (k % 2) == 1;
        float y = left ? -L.yW : L.yW;
        M.wheels[k].pos[0] = -y; M.wheels[k].pos[1] = L.zW; M.wheels[k].pos[2] = xs[front ? 0 : 1];
        M.wheels[k].leftSide = left; M.wheels[k].front = front;
    }
    M.wheelRadius = L.Rw;
    for (int i = 0; i < 3; ++i) { M.bmin[i] = 1e9f; M.bmax[i] = -1e9f; }
    for (auto& p : M.parts)
        for (auto& v : p.verts)
            for (int i = 0; i < 3; ++i) { M.bmin[i] = std::min(M.bmin[i], v.pos[i]); M.bmax[i] = std::max(M.bmax[i], v.pos[i]); }
    return M;
}

Part flatten(const VehicleMesh& m, bool includeWheels) {
    std::vector<std::vector<uint32_t>> byMat(M_COUNT);
    Part out; out.name = "vehicle";
    auto add = [&](const Part& p, bool mirrorX, const float* off) {
        uint32_t base = uint32_t(out.verts.size());
        for (auto v : p.verts) {
            if (mirrorX) { v.pos[0] = -v.pos[0]; v.nrm[0] = -v.nrm[0]; }
            if (off) for (int i = 0; i < 3; ++i) v.pos[i] += off[i];
            out.verts.push_back(v);
        }
        for (auto& sm : p.submeshes)
            for (uint32_t i = 0; i < sm.indexCount; i += 3) {
                uint32_t a = p.indices[sm.firstIndex + i], b = p.indices[sm.firstIndex + i + 1], c = p.indices[sm.firstIndex + i + 2];
                if (mirrorX) std::swap(b, c);
                byMat[sm.material].push_back(base + a); byMat[sm.material].push_back(base + b); byMat[sm.material].push_back(base + c);
            }
    };
    for (auto& p : m.parts) add(p, false, nullptr);
    if (includeWheels)
        for (int k = 0; k < 4; ++k)
            for (auto& p : m.wheel) add(p, m.wheels[k].leftSide, m.wheels[k].pos);
    for (int mt = 0; mt < M_COUNT; ++mt) {
        if (byMat[mt].empty()) continue;
        Submesh sm; sm.material = mt; sm.firstIndex = uint32_t(out.indices.size()); sm.indexCount = uint32_t(byMat[mt].size());
        out.indices.insert(out.indices.end(), byMat[mt].begin(), byMat[mt].end());
        out.submeshes.push_back(sm);
    }
    return out;
}

// ------------------------------------------------------------------ tiny LZ (for .vmesh)
static void putU32(std::vector<uint8_t>& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }
static void putF32(std::vector<uint8_t>& b, float f) { uint32_t u; std::memcpy(&u, &f, 4); putU32(b, u); }
static void putVar(std::vector<uint8_t>& b, uint32_t v) { while (v >= 0x80) { b.push_back(uint8_t(v | 0x80)); v >>= 7; } b.push_back(uint8_t(v)); }

std::vector<uint8_t> lzCompress(const std::vector<uint8_t>& in) {
    std::vector<uint8_t> out;
    const size_t n = in.size();
    std::vector<int32_t> head(1 << 16, -1), prev(n, -1);
    size_t i = 0, lit = 0;
    auto flushLit = [&](size_t end) {
        size_t cnt = end - lit;
        while (cnt > 0) {
            size_t c = std::min<size_t>(cnt, 1u << 20);
            putVar(out, uint32_t(c << 1));   // literal run
            out.insert(out.end(), in.begin() + lit, in.begin() + lit + c);
            lit += c; cnt -= c;
        }
    };
    auto hash = [&](size_t p) { uint32_t v; std::memcpy(&v, &in[p], 4); return (v * 2654435761u) >> 16; };
    while (i + 4 <= n) {
        uint32_t h = hash(i);
        int32_t cand = head[h];
        size_t bestLen = 0, bestOff = 0;
        int chain = 32;
        while (cand >= 0 && chain-- > 0 && i - size_t(cand) < (1u << 20)) {
            size_t l = 0;
            while (i + l < n && in[cand + l] == in[i + l] && l < 65535) ++l;
            if (l > bestLen) { bestLen = l; bestOff = i - size_t(cand); }
            cand = prev[cand];
        }
        prev[i] = head[h]; head[h] = int32_t(i);
        if (bestLen >= 5) {
            flushLit(i);
            putVar(out, uint32_t(((bestLen - 5) << 1) | 1));
            putVar(out, uint32_t(bestOff));
            for (size_t k = 1; k < bestLen && i + k + 4 <= n; ++k) { uint32_t hh = hash(i + k); prev[i + k] = head[hh]; head[hh] = int32_t(i + k); }
            i += bestLen; lit = i;
        } else ++i;
    }
    flushLit(n);
    return out;
}

static uint16_t f2h(float f) {  // float -> half
    uint32_t x; std::memcpy(&x, &f, 4);
    uint32_t sign = (x >> 16) & 0x8000; int e = int((x >> 23) & 0xff) - 127 + 15; uint32_t m = x & 0x7fffff;
    if (e <= 0) return uint16_t(sign);
    if (e >= 31) return uint16_t(sign | 0x7c00);
    return uint16_t(sign | (e << 10) | (m >> 13));
}

std::vector<uint8_t> bakeVMesh(const VehicleMesh& m) {
    // raw stream
    std::vector<uint8_t> r;
    putU32(r, uint32_t(m.materials.size()));
    for (auto& mt : m.materials) {
        for (int i = 0; i < 3; ++i) putF32(r, mt.base[i]);
        putF32(r, mt.metallic); putF32(r, mt.roughness); putF32(r, mt.clearcoat); putF32(r, mt.clearcoatRoughness);
        putF32(r, mt.flakes); putF32(r, mt.opacity);
        for (int i = 0; i < 3; ++i) putF32(r, mt.emissive[i]);
        putU32(r, mt.flags);
    }
    auto writePart = [&](const Part& p) {
        r.push_back(uint8_t(p.name.size())); r.insert(r.end(), p.name.begin(), p.name.end());
        r.push_back(uint8_t(p.kind));
        for (int i = 0; i < 3; ++i) putF32(r, p.pivot[i]);
        for (int i = 0; i < 3; ++i) putF32(r, p.axis[i]);
        putF32(r, p.openAngle);
        float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
        for (auto& v : p.verts) for (int i = 0; i < 3; ++i) { mn[i] = std::min(mn[i], v.pos[i]); mx[i] = std::max(mx[i], v.pos[i]); }
        for (int i = 0; i < 3; ++i) { putF32(r, mn[i]); putF32(r, mx[i]); }
        putU32(r, uint32_t(p.verts.size()));
        // planar streams: pos (u16 x3), oct normal (i8 x2), uv (half x2)
        for (int c = 0; c < 3; ++c)
            for (auto& v : p.verts) {
                float t = (mx[c] > mn[c]) ? (v.pos[c] - mn[c]) / (mx[c] - mn[c]) : 0;
                uint16_t q = uint16_t(std::lround(clamp01(t) * 65535)); r.push_back(uint8_t(q)); r.push_back(uint8_t(q >> 8));
            }
        for (auto& v : p.verts) {
            float x = v.nrm[0], y = v.nrm[1], z = v.nrm[2];
            float l1 = std::fabs(x) + std::fabs(y) + std::fabs(z) + 1e-12f; x /= l1; y /= l1;
            if (z < 0) { float ox = (1 - std::fabs(y)) * (x >= 0 ? 1 : -1); float oy = (1 - std::fabs(x)) * (y >= 0 ? 1 : -1); x = ox; y = oy; }
            r.push_back(uint8_t(int8_t(std::lround(x * 127)))); r.push_back(uint8_t(int8_t(std::lround(y * 127))));
        }
        for (auto& v : p.verts) { uint16_t a = f2h(v.uv[0]), b = f2h(v.uv[1]); r.push_back(uint8_t(a)); r.push_back(uint8_t(a >> 8)); r.push_back(uint8_t(b)); r.push_back(uint8_t(b >> 8)); }
        putU32(r, uint32_t(p.submeshes.size()));
        for (auto& sm : p.submeshes) { putU32(r, uint32_t(sm.material)); putU32(r, sm.firstIndex); putU32(r, sm.indexCount); }
        putU32(r, uint32_t(p.indices.size()));
        uint32_t last = 0;  // zig-zag delta varints
        for (uint32_t idx : p.indices) { int32_t d = int32_t(idx) - int32_t(last); last = idx; putVar(r, uint32_t((d << 1) ^ (d >> 31))); }
    };
    putU32(r, uint32_t(m.parts.size()));
    for (auto& p : m.parts) writePart(p);
    putU32(r, uint32_t(m.wheel.size()));
    for (auto& p : m.wheel) writePart(p);
    for (int k = 0; k < 4; ++k) { for (int i = 0; i < 3; ++i) putF32(r, m.wheels[k].pos[i]); r.push_back(uint8_t(m.wheels[k].leftSide)); r.push_back(uint8_t(m.wheels[k].front)); }
    std::vector<uint8_t> z = lzCompress(r);
    std::vector<uint8_t> out = {'V', 'M', 'S', 'H', 1, 0, 0, 0};
    putU32(out, uint32_t(r.size()));
    out.insert(out.end(), z.begin(), z.end());
    return out;
}

// ------------------------------------------------------------------ glTF binary
std::vector<uint8_t> buildGLB(const VehicleMesh& m) {
    std::string js;
    std::vector<uint8_t> bin;
    auto align4 = [&]() { while (bin.size() % 4) bin.push_back(0); };
    std::vector<std::string> bufferViews, accessors, meshes, nodes, mats;
    char buf[1024];
    for (auto& mt : m.materials) {
        bool tr = mt.flags & MF_TRANSPARENT;
        std::snprintf(buf, sizeof(buf),
                      "{\"name\":\"%s\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.4f,%.4f,%.4f,%.3f],\"metallicFactor\":%.3f,\"roughnessFactor\":%.3f},"
                      "\"emissiveFactor\":[%.3f,%.3f,%.3f]%s,\"extensions\":{\"KHR_materials_clearcoat\":{\"clearcoatFactor\":%.3f,\"clearcoatRoughnessFactor\":%.3f}}}",
                      mt.name.c_str(), mt.base[0], mt.base[1], mt.base[2], tr ? mt.opacity : 1.f, mt.metallic, mt.roughness,
                      (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL)) ? mt.emissive[0] : 0.f, (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL)) ? mt.emissive[1] : 0.f,
                      (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL)) ? mt.emissive[2] : 0.f, tr ? ",\"alphaMode\":\"BLEND\"" : "", mt.clearcoat, mt.clearcoatRoughness);
        mats.push_back(buf);
    }
    auto addMesh = [&](const Part& p) -> int {
        align4();
        size_t vOff = bin.size();
        float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
        for (auto& v : p.verts) {
            for (int i = 0; i < 3; ++i) { mn[i] = std::min(mn[i], v.pos[i]); mx[i] = std::max(mx[i], v.pos[i]); }
            const uint8_t* b = reinterpret_cast<const uint8_t*>(&v);
            bin.insert(bin.end(), b, b + sizeof(Vertex));
        }
        int bvV = int(bufferViews.size());
        std::snprintf(buf, sizeof(buf), "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"byteStride\":32,\"target\":34962}", vOff, p.verts.size() * sizeof(Vertex));
        bufferViews.push_back(buf);
        int aP = int(accessors.size());
        std::snprintf(buf, sizeof(buf), "{\"bufferView\":%d,\"byteOffset\":0,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\",\"min\":[%f,%f,%f],\"max\":[%f,%f,%f]}", bvV, p.verts.size(), mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]);
        accessors.push_back(buf);
        std::snprintf(buf, sizeof(buf), "{\"bufferView\":%d,\"byteOffset\":12,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\"}", bvV, p.verts.size());
        accessors.push_back(buf);
        std::snprintf(buf, sizeof(buf), "{\"bufferView\":%d,\"byteOffset\":24,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC2\"}", bvV, p.verts.size());
        accessors.push_back(buf);
        align4();
        size_t iOff = bin.size();
        const uint8_t* ib = reinterpret_cast<const uint8_t*>(p.indices.data());
        bin.insert(bin.end(), ib, ib + p.indices.size() * 4);
        int bvI = int(bufferViews.size());
        std::snprintf(buf, sizeof(buf), "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34963}", iOff, p.indices.size() * 4);
        bufferViews.push_back(buf);
        std::string prims;
        for (auto& sm : p.submeshes) {
            int aI = int(accessors.size());
            std::snprintf(buf, sizeof(buf), "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":5125,\"count\":%u,\"type\":\"SCALAR\"}", bvI, sm.firstIndex * 4, sm.indexCount);
            accessors.push_back(buf);
            std::snprintf(buf, sizeof(buf), "%s{\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d},\"indices\":%d,\"material\":%d}", prims.empty() ? "" : ",", aP, aP + 1, aP + 2, aI, sm.material);
            prims += buf;
        }
        meshes.push_back("{\"name\":\"" + p.name + "\",\"primitives\":[" + prims + "]}");
        return int(meshes.size()) - 1;
    };
    for (auto& p : m.parts) {
        int mi = addMesh(p);
        std::snprintf(buf, sizeof(buf), "{\"name\":\"%s\",\"mesh\":%d,\"extras\":{\"kind\":%d,\"pivot\":[%f,%f,%f],\"axis\":[%f,%f,%f],\"openAngle\":%f}}",
                      p.name.c_str(), mi, p.kind, p.pivot[0], p.pivot[1], p.pivot[2], p.axis[0], p.axis[1], p.axis[2], p.openAngle);
        nodes.push_back(buf);
    }
    std::vector<int> wm;
    for (auto& p : m.wheel) wm.push_back(addMesh(p));
    static const char* wn[4] = {"wheel_FR", "wheel_FL", "wheel_RR", "wheel_RL"};
    for (int k = 0; k < 4; ++k)
        for (size_t j = 0; j < wm.size(); ++j) {
            std::snprintf(buf, sizeof(buf), "{\"name\":\"%s_%s\",\"mesh\":%d,\"translation\":[%f,%f,%f]%s}", wn[k], m.wheel[j].name.c_str(), wm[j],
                          m.wheels[k].pos[0], m.wheels[k].pos[1], m.wheels[k].pos[2], m.wheels[k].leftSide ? ",\"scale\":[-1,1,1]" : "");
            nodes.push_back(buf);
        }
    js = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Valtorre Arac Studyosu\"},\"extensionsUsed\":[\"KHR_materials_clearcoat\"],\"scene\":0,\"scenes\":[{\"nodes\":[";
    for (size_t i = 0; i < nodes.size(); ++i) js += (i ? "," : "") + std::to_string(i);
    js += "]}],\"nodes\":[";
    for (size_t i = 0; i < nodes.size(); ++i) js += (i ? "," : "") + nodes[i];
    js += "],\"meshes\":[";
    for (size_t i = 0; i < meshes.size(); ++i) js += (i ? "," : "") + meshes[i];
    js += "],\"materials\":[";
    for (size_t i = 0; i < mats.size(); ++i) js += (i ? "," : "") + mats[i];
    js += "],\"accessors\":[";
    for (size_t i = 0; i < accessors.size(); ++i) js += (i ? "," : "") + accessors[i];
    js += "],\"bufferViews\":[";
    for (size_t i = 0; i < bufferViews.size(); ++i) js += (i ? "," : "") + bufferViews[i];
    align4();
    js += "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]}";
    while (js.size() % 4) js += ' ';
    std::vector<uint8_t> out;
    auto w32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i))); };
    w32(0x46546C67); w32(2); w32(uint32_t(12 + 8 + js.size() + 8 + bin.size()));
    w32(uint32_t(js.size())); w32(0x4E4F534A); out.insert(out.end(), js.begin(), js.end());
    w32(uint32_t(bin.size())); w32(0x004E4942); out.insert(out.end(), bin.begin(), bin.end());
    return out;
}

bool writeGLB(const VehicleMesh& m, const char* path, std::string* err) {
    auto b = buildGLB(m);
    FILE* f = std::fopen(path, "wb");
    if (!f) { if (err) *err = "Dosya yazılamadı"; return false; }
    bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size();
    std::fclose(f);
    return ok;
}

// ------------------------------------------------------------------ .vmesh reader
static bool lzDecompress(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t expect) {
    out.clear(); out.reserve(expect);
    size_t i = 0;
    auto var = [&](uint32_t& v) { v = 0; int sh = 0; while (i < n) { uint8_t b = in[i++]; v |= uint32_t(b & 0x7f) << sh; if (!(b & 0x80)) return true; sh += 7; if (sh > 28) return false; } return false; };
    while (i < n) {
        uint32_t tok; if (!var(tok)) return false;
        if (tok & 1) {
            uint32_t len = (tok >> 1) + 5, off; if (!var(off)) return false;
            if (off == 0 || off > out.size()) return false;
            size_t st = out.size() - off;
            for (uint32_t k = 0; k < len; ++k) out.push_back(out[st + k]);
        } else {
            uint32_t len = tok >> 1;
            if (i + len > n) return false;
            out.insert(out.end(), in + i, in + i + len); i += len;
        }
    }
    return out.size() == expect;
}
static float h2f(uint16_t h) {
    uint32_t s = uint32_t(h & 0x8000) << 16, e = (h >> 10) & 0x1f, m = h & 0x3ff, f;
    if (e == 0) f = s; else if (e == 31) f = s | 0x7f800000 | (m << 13); else f = s | ((e - 15 + 127) << 23) | (m << 13);
    float r; std::memcpy(&r, &f, 4); return r;
}

bool loadVMesh(const uint8_t* data, size_t size, VehicleMesh& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (size < 12 || std::memcmp(data, "VMSH", 4) != 0) return fail("VMSH dosyası değil");
    uint32_t raw = data[8] | (data[9] << 8) | (data[10] << 16) | (uint32_t(data[11]) << 24);
    std::vector<uint8_t> r;
    if (!lzDecompress(data + 12, size - 12, r, raw)) return fail("Sıkıştırma bozuk");
    size_t i = 0;
    bool bad = false;
    auto u8 = [&]() -> uint8_t { if (i >= r.size()) { bad = true; return 0; } return r[i++]; };
    auto u32 = [&]() { uint32_t v = 0; for (int k = 0; k < 4; ++k) v |= uint32_t(u8()) << (8 * k); return v; };
    auto f32 = [&]() { uint32_t v = u32(); float f; std::memcpy(&f, &v, 4); return f; };
    auto var = [&]() { uint32_t v = 0; int sh = 0; for (;;) { uint8_t b = u8(); v |= uint32_t(b & 0x7f) << sh; if (!(b & 0x80) || bad) break; sh += 7; } return v; };
    VehicleMesh m;
    uint32_t nm = u32();
    for (uint32_t k = 0; k < nm && !bad; ++k) {
        Material mt{};
        for (int c = 0; c < 3; ++c) mt.base[c] = f32();
        mt.metallic = f32(); mt.roughness = f32(); mt.clearcoat = f32(); mt.clearcoatRoughness = f32();
        mt.flakes = f32(); mt.opacity = f32();
        for (int c = 0; c < 3; ++c) mt.emissive[c] = f32();
        mt.flags = u32(); mt.emissiveStrength = (mt.flags & MF_EMISSIVE) ? 1.f : 0.f;
        m.materials.push_back(mt);
    }
    auto readPart = [&](Part& p) {
        uint8_t nl = u8(); p.name.assign(reinterpret_cast<const char*>(&r[std::min(i, r.size())]), std::min<size_t>(nl, r.size() - std::min(i, r.size()))); i += nl;
        p.kind = u8();
        for (int c = 0; c < 3; ++c) p.pivot[c] = f32();
        for (int c = 0; c < 3; ++c) p.axis[c] = f32();
        p.openAngle = f32();
        float mn[3], mx[3];
        for (int c = 0; c < 3; ++c) { mn[c] = f32(); mx[c] = f32(); }
        uint32_t nv = u32();
        if (bad || nv > (1u << 26)) { bad = true; return; }
        p.verts.resize(nv);
        for (int c = 0; c < 3; ++c)
            for (uint32_t v = 0; v < nv; ++v) { uint16_t q = uint16_t(u8() | (u8() << 8)); p.verts[v].pos[c] = mn[c] + (mx[c] - mn[c]) * (q / 65535.f); }
        for (uint32_t v = 0; v < nv; ++v) {
            float x = int8_t(u8()) / 127.f, y = int8_t(u8()) / 127.f, z = 1 - std::fabs(x) - std::fabs(y);
            if (z < 0) { float ox = (1 - std::fabs(y)) * (x >= 0 ? 1 : -1), oy = (1 - std::fabs(x)) * (y >= 0 ? 1 : -1); x = ox; y = oy; }
            float l = std::sqrt(x * x + y * y + z * z) + 1e-12f;
            p.verts[v].nrm[0] = x / l; p.verts[v].nrm[1] = y / l; p.verts[v].nrm[2] = z / l;
        }
        for (uint32_t v = 0; v < nv; ++v) { uint16_t a = uint16_t(u8() | (u8() << 8)), b = uint16_t(u8() | (u8() << 8)); p.verts[v].uv[0] = h2f(a); p.verts[v].uv[1] = h2f(b); }
        uint32_t ns = u32();
        for (uint32_t k = 0; k < ns && !bad; ++k) { Submesh sm; sm.material = int(u32()); sm.firstIndex = u32(); sm.indexCount = u32(); p.submeshes.push_back(sm); }
        uint32_t ni = u32();
        if (bad || ni > (1u << 28)) { bad = true; return; }
        p.indices.resize(ni);
        int32_t last = 0;
        for (uint32_t k = 0; k < ni; ++k) { uint32_t zz = var(); int32_t d = int32_t(zz >> 1) ^ -int32_t(zz & 1); last += d; p.indices[k] = uint32_t(last); }
        for (uint32_t idx : p.indices) if (idx >= nv) { bad = true; break; }
    };
    uint32_t np = u32();
    for (uint32_t k = 0; k < np && !bad; ++k) { Part p; readPart(p); m.parts.push_back(std::move(p)); }
    uint32_t nw = u32();
    for (uint32_t k = 0; k < nw && !bad; ++k) { Part p; readPart(p); m.wheel.push_back(std::move(p)); }
    for (int k = 0; k < 4 && !bad; ++k) { for (int c = 0; c < 3; ++c) m.wheels[k].pos[c] = f32(); m.wheels[k].leftSide = u8() != 0; m.wheels[k].front = u8() != 0; }
    if (bad) return fail("Dosya kısa veya bozuk");
    for (int c = 0; c < 3; ++c) { m.bmin[c] = 1e9f; m.bmax[c] = -1e9f; }
    for (auto& p : m.parts) for (auto& v : p.verts) for (int c = 0; c < 3; ++c) { m.bmin[c] = std::min(m.bmin[c], v.pos[c]); m.bmax[c] = std::max(m.bmax[c], v.pos[c]); }
    out = std::move(m);
    return true;
}

} // namespace vg
