// vk_io.cpp - flatten, .vmesh (baked mesh), .glb writer, tiny LZ
#include "vehgen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <array>
#include <mutex>
#include "vk_detail.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

namespace vg {

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

size_t VehicleMesh::triangleCount() const {
    size_t t = 0;
    for (auto& p : parts) t += p.indices.size() / 3;
    for (auto& p : wheel) t += p.indices.size() / 3 * 2;
    for (auto& p : wheelRear) t += p.indices.size() / 3 * 2;
    return t;
}
size_t VehicleMesh::vertexCount() const {
    size_t t = 0;
    for (auto& p : parts) t += p.verts.size();
    for (auto& p : wheel) t += p.verts.size() * 2;
    for (auto& p : wheelRear) t += p.verts.size() * 2;
    return t;
}

Part flatten(const VehicleMesh& m, bool includeWheels) {
    Part out; out.name = "vehicle";
    // Count once and write into final material spans. Avoid per-material scratch
    // index buffers and their copies on the streaming path.
    auto visit = [&](auto fn) {
        for (const auto& p : m.parts) fn(p, false, nullptr);
        if (includeWheels)
            for (const auto& w : m.wheels)
                for (const auto& p : (w.front || m.wheelRear.empty()) ? m.wheel : m.wheelRear)
                    fn(p, w.leftSide, w.pos);
    };
    size_t vertices = 0;
    std::vector<uint32_t> cursor(m.materials.size());
    visit([&](const Part& p, bool, const float*) {
        vertices += p.verts.size();
        for (const auto& sm : p.submeshes) cursor[sm.material] += sm.indexCount;
    });
    uint32_t total = 0;
    for (size_t mt = 0; mt < cursor.size(); ++mt) {
        const uint32_t count = cursor[mt];
        if (count) out.submeshes.push_back({int(mt), total, count});
        cursor[mt] = total;
        total += count;
    }
    out.verts.reserve(vertices);
    out.indices.resize(total);
    visit([&](const Part& p, bool mirrorX, const float* off) {
        const uint32_t base = uint32_t(out.verts.size());
        if (!off) out.verts.insert(out.verts.end(), p.verts.begin(), p.verts.end());
        else for (auto v : p.verts) {
            if (mirrorX) { v.pos[0] = -v.pos[0]; v.nrm[0] = -v.nrm[0]; }
            for (int i = 0; i < 3; ++i) v.pos[i] += off[i];
            out.verts.push_back(v);
        }
        for (const auto& sm : p.submeshes) {
            auto& pos = cursor[sm.material];
            for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                out.indices[pos++] = base + p.indices[i];
                out.indices[pos++] = base + p.indices[i + (mirrorX ? 2 : 1)];
                out.indices[pos++] = base + p.indices[i + (mirrorX ? 1 : 2)];
            }
        }
    });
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
        putF32(r, mt.emissiveStrength);
        putU32(r, mt.flags);
        putU32(r, uint32_t(mt.role));
        r.push_back(uint8_t(mt.name.size())); r.insert(r.end(), mt.name.begin(), mt.name.end());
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
        for (uint32_t idx : p.indices) { int32_t d = int32_t(idx) - int32_t(last); last = idx; putVar(r, (uint32_t(d) << 1) ^ uint32_t(-(d < 0))); }
    };
    putU32(r, uint32_t(m.parts.size()));
    for (auto& p : m.parts) writePart(p);
    putU32(r, uint32_t(m.wheel.size()));
    for (auto& p : m.wheel) writePart(p);
    putU32(r, uint32_t(m.wheelRear.size()));
    for (auto& p : m.wheelRear) writePart(p);
    for (int k = 0; k < 4; ++k) { for (int i = 0; i < 3; ++i) putF32(r, m.wheels[k].pos[i]); r.push_back(uint8_t(m.wheels[k].leftSide)); r.push_back(uint8_t(m.wheels[k].front)); }
    putF32(r, m.wheelRadius); putF32(r, m.wheelRadiusRear);
    putU32(r, uint32_t(m.sockets.size()));
    for (auto& s : m.sockets) { r.push_back(uint8_t(s.name.size())); r.insert(r.end(), s.name.begin(), s.name.end()); for (int i = 0; i < 3; ++i) putF32(r, s.pos[i]); }
    // Optional trailer inside the compressed payload. Existing v2 readers
    // stop after the sockets. Older files have no mass and retain the fallback.
    if (m.curbMassKg > 0 && std::isfinite(m.curbMassKg)) {
        r.insert(r.end(), {'M','A','S','S'});
        putF32(r, m.curbMassKg);
    }
    // Keep MASS first when present. Older v2 readers stop there (or at the sockets).
    if (m.electric || !m.screens.empty() || !m.links.empty()) {
        r.insert(r.end(), {'R','I','G','1'});
        r.push_back(uint8_t(m.electric));
        auto name = [&](const std::string& s) {
            putVar(r, uint32_t(s.size()));
            r.insert(r.end(), s.begin(), s.end());
        };
        auto floats = [&](const auto& values) { for (float f : values) putF32(r, f); };
        putU32(r, uint32_t(m.screens.size()));
        for (const Screen& s : m.screens) {
            name(s.name);
            floats(s.centre); floats(s.right); floats(s.up); floats(s.size);
        }
        putU32(r, uint32_t(m.links.size()));
        for (const Link& l : m.links) {
            name(l.part);
            r.push_back(uint8_t(l.wheel));
            r.push_back(uint8_t(l.wheel2 + 1));  // 0 means no second wheel
            r.push_back(uint8_t(l.stretch | (l.steers << 1)));
            floats(l.a); floats(l.b);
            putF32(r, l.ka); putF32(r, l.kb);
            floats(l.about);
        }
    }
    std::vector<uint8_t> z = lzCompress(r);
    std::vector<uint8_t> out = {'V', 'M', 'S', 'H', 2, 0, 0, 0};
    putU32(out, uint32_t(r.size()));
    out.insert(out.end(), z.begin(), z.end());
    return out;
}

// ------------------------------------------------------------------ glTF binary
// PNG in memory for the pictures inside a .glb (encoder: third_party/stb_image_write, MIT)
static std::vector<uint8_t> pngBytes(const std::vector<uint8_t>& rgb, int n) {
    std::vector<uint8_t> out;
    stbi_write_png_to_func([](void* c, void* d, int k) { auto& o = *static_cast<std::vector<uint8_t>*>(c); o.insert(o.end(), static_cast<uint8_t*>(d), static_cast<uint8_t*>(d) + k); }, &out, n, n, 3, rgb.data(), n * 3);
    return out;
}

// the pictures of a pattern, compressed once: normal map, occlusion / roughness / metal, and for a scan the colour (empty otherwise).
// Computed patterns go out as they are; scans in half size, as JPEG, so that a car does not carry a library.
constexpr float kToneMax = 1.4f;      // the colour picture holds factor / kToneMax, the material's colour is multiplied by it in turn
struct DetailPictures { std::vector<uint8_t> v[3]; const char* mime = "image/png"; };
static const DetailPictures& detailPictures(int k) {
    static DetailPictures pic[DK_COUNT]; static std::once_flag once[DK_COUNT];
    std::call_once(once[k], [&] {
        const DetailTexture& t = detailTexture(k);
        const int f = t.toneSize ? 2 : 1, n = t.size / f;
        std::vector<uint8_t> nm(size_t(n) * size_t(n) * 3), orm(nm.size());
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            int s[4] = {0, 0, 0, 0};
            for (int b = 0; b < f; ++b) for (int a = 0; a < f; ++a) for (int c = 0; c < 4; ++c) s[c] += t.px[4 * (size_t(y * f + b) * size_t(t.size) + size_t(x * f + a)) + size_t(c)];
            uint8_t q[4]; for (int c = 0; c < 4; ++c) q[c] = uint8_t((s[c] + f * f / 2) / (f * f));
            const size_t i = size_t(y) * size_t(n) + size_t(x);
            const float u = q[0] / 127.5f - 1, v = q[1] / 127.5f - 1, z = std::sqrt(std::max(0.f, 1 - u * u - v * v));
            nm[3 * i] = q[0]; nm[3 * i + 1] = q[1]; nm[3 * i + 2] = uint8_t(std::lround(127.5f * (z + 1)));
            orm[3 * i] = q[3]; orm[3 * i + 1] = q[2]; orm[3 * i + 2] = 255;
        }
        if (!t.toneSize) { pic[k].v[0] = pngBytes(nm, t.size); pic[k].v[1] = pngBytes(orm, t.size); return; }
        auto jpg = [](const std::vector<uint8_t>& rgb, int m) {
            std::vector<uint8_t> out;
            stbi_write_jpg_to_func([](void* c, void* d, int len) { auto& o = *static_cast<std::vector<uint8_t>*>(c); o.insert(o.end(), static_cast<uint8_t*>(d), static_cast<uint8_t*>(d) + len); }, &out, m, m, 3, rgb.data(), 91);
            return out;
        };
        const int m = t.toneSize / 2;
        std::vector<uint8_t> col(size_t(m) * size_t(m) * 3);
        for (int y = 0; y < m; ++y) for (int x = 0; x < m; ++x) for (int c = 0; c < 3; ++c) {
            float s = 0;
            for (int b = 0; b < 2; ++b) for (int a = 0; a < 2; ++a) { const float q = t.tone[4 * (size_t(2 * y + b) * size_t(t.toneSize) + size_t(2 * x + a)) + size_t(c)] / 255.f; s += 0.5f * q * q; }
            const float l = std::min(1.f, s / kToneMax);
            col[3 * (size_t(y) * size_t(m) + size_t(x)) + size_t(c)] = uint8_t(std::lround(255.f * (l <= 0.0031308f ? 12.92f * l : 1.055f * std::pow(l, 1 / 2.4f) - 0.055f)));
        }
        pic[k].mime = "image/jpeg"; pic[k].v[0] = jpg(nm, n); pic[k].v[1] = jpg(orm, n); pic[k].v[2] = jpg(col, m);
    });
    return pic[k];
}

std::vector<uint8_t> buildGLB(const VehicleMesh& src) {
    VehicleMesh m = src;
    applyDetailUVs(m);
    std::string js;
    std::vector<uint8_t> bin;
    auto align4 = [&]() { while (bin.size() % 4) bin.push_back(0); };
    std::vector<std::string> bufferViews, accessors, meshes, nodes, mats;
    char buf[1400];
    // two or three pictures per used pattern: normal map, occlusion / roughness / metal, colour
    std::vector<std::string> images; int texOf[DK_COUNT]; std::fill(texOf, texOf + DK_COUNT, -1);
    for (auto& mt : m.materials) {
        int k = detailKind(mt);
        if (k == DK_NONE || texOf[k] >= 0) continue;
        texOf[k] = int(images.size());
        const DetailPictures& pic = detailPictures(k);
        for (const std::vector<uint8_t>& v : pic.v) {
            if (v.empty()) continue;
            align4();
            std::snprintf(buf, sizeof(buf), "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", bin.size(), v.size());
            bin.insert(bin.end(), v.begin(), v.end());
            images.push_back("{\"bufferView\":" + std::to_string(bufferViews.size()) + ",\"mimeType\":\"" + pic.mime + "\"}");
            bufferViews.push_back(buf);
        }
    }
    for (auto& mt : m.materials) {
        bool tr = mt.flags & MF_TRANSPARENT;
        char mr[128] = "", nt[160] = ""; float full = 1;
        if (int t = texOf[detailKind(mt)] + 1) {
            int w = std::snprintf(mr, sizeof(mr), ",\"metallicRoughnessTexture\":{\"index\":%d}", t);
            if (!detailPictures(detailKind(mt)).v[2].empty()) { std::snprintf(mr + w, sizeof(mr) - size_t(w), ",\"baseColorTexture\":{\"index\":%d}", t + 1); full = kToneMax; }
            std::snprintf(nt, sizeof(nt), ",\"normalTexture\":{\"index\":%d},\"occlusionTexture\":{\"index\":%d}", t - 1, t);
        }
        std::snprintf(buf, sizeof(buf),
                      "{\"name\":\"%s\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.4f,%.4f,%.4f,%.3f],\"metallicFactor\":%.3f,\"roughnessFactor\":%.3f%s}%s,"
                      "\"emissiveFactor\":[%.3f,%.3f,%.3f]%s,\"extensions\":{\"KHR_materials_clearcoat\":{\"clearcoatFactor\":%.3f,\"clearcoatRoughnessFactor\":%.3f}}}",
                      mt.name.c_str(), std::min(1.f, mt.base[0] * full), std::min(1.f, mt.base[1] * full), std::min(1.f, mt.base[2] * full), tr ? mt.opacity : 1.f, mt.metallic, mt.roughness, mr, nt,
                      (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL | MF_SCREEN)) ? mt.emissive[0] : 0.f, (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL | MF_SCREEN)) ? mt.emissive[1] : 0.f,
                      (mt.flags & (MF_LIGHT_DRL | MF_LIGHT_TAIL | MF_SCREEN)) ? mt.emissive[2] : 0.f, tr ? ",\"alphaMode\":\"BLEND\"" : "", mt.clearcoat, mt.clearcoatRoughness);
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
    std::vector<int> wmF, wmR;
    for (auto& p : m.wheel) wmF.push_back(addMesh(p));
    for (auto& p : m.wheelRear) wmR.push_back(addMesh(p));
    for (int k = 0; k < 4; ++k) {
        const WheelInstance& w = m.wheels[k];
        bool useF = w.front || m.wheelRear.empty();
        const auto& wm = useF ? wmF : wmR;
        const auto& wp = useF ? m.wheel : m.wheelRear;
        const char* wn = w.front ? (w.leftSide ? "wheel_FL" : "wheel_FR") : (w.leftSide ? "wheel_RL" : "wheel_RR");
        for (size_t j = 0; j < wm.size(); ++j) {
            std::snprintf(buf, sizeof(buf), "{\"name\":\"%s_%s\",\"mesh\":%d,\"translation\":[%f,%f,%f]%s}", wn, wp[j].name.c_str(), wm[j],
                          w.pos[0], w.pos[1], w.pos[2], w.leftSide ? ",\"scale\":[-1,1,1]" : "");
            nodes.push_back(buf);
        }
    }
    for (auto& s : m.sockets) {
        std::snprintf(buf, sizeof(buf), "{\"name\":\"%s\",\"translation\":[%f,%f,%f]}", s.name.c_str(), s.pos[0], s.pos[1], s.pos[2]);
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
    if (!images.empty()) {
        js += "],\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}],\"images\":[";
        for (size_t i = 0; i < images.size(); ++i) js += (i ? "," : "") + images[i];
        js += "],\"textures\":[";
        for (size_t i = 0; i < images.size(); ++i) js += (i ? "," : "") + ("{\"sampler\":0,\"source\":" + std::to_string(i) + "}");
    }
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
bool lzDecompress(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t expect) {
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
    if (data[4] != 2) return fail("Eski .vmesh sürümü");
    uint32_t raw = data[8] | (data[9] << 8) | (data[10] << 16) | (uint32_t(data[11]) << 24);
    std::vector<uint8_t> r;
    if (!lzDecompress(data + 12, size - 12, r, raw)) return fail("Sıkıştırma bozuk");
    size_t i = 0;
    bool bad = false;
    auto u8 = [&]() -> uint8_t { if (i >= r.size()) { bad = true; return 0; } return r[i++]; };
    auto u16 = [&]() { uint16_t low = u8(); return uint16_t(low | (u8() << 8)); };
    auto u32 = [&]() { uint32_t v = 0; for (int k = 0; k < 4; ++k) v |= uint32_t(u8()) << (8 * k); return v; };
    auto f32 = [&]() { uint32_t v = u32(); float f; std::memcpy(&f, &v, 4); return f; };
    auto var = [&]() { uint32_t v = 0; int sh = 0; for (;;) { uint8_t b = u8(); if (sh == 28 && b > 15) { bad = true; break; } v |= uint32_t(b & 0x7f) << sh; if (!(b & 0x80) || bad) break; sh += 7; } return v; };
    VehicleMesh m;
    uint32_t nm = u32();
    for (uint32_t k = 0; k < nm && !bad; ++k) {
        Material mt{};
        for (int c = 0; c < 3; ++c) mt.base[c] = f32();
        mt.metallic = f32(); mt.roughness = f32(); mt.clearcoat = f32(); mt.clearcoatRoughness = f32();
        mt.flakes = f32(); mt.opacity = f32();
        for (int c = 0; c < 3; ++c) mt.emissive[c] = f32();
        mt.emissiveStrength = f32();
        mt.flags = u32(); mt.role = int(u32());
        uint8_t nl = u8();
        if (i + nl > r.size()) { bad = true; break; }
        mt.name.assign(reinterpret_cast<const char*>(&r[i]), nl); i += nl;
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
            for (uint32_t v = 0; v < nv; ++v) { uint16_t q = u16(); p.verts[v].pos[c] = mn[c] + (mx[c] - mn[c]) * (q / 65535.f); }
        for (uint32_t v = 0; v < nv; ++v) {
            float x = int8_t(u8()) / 127.f, y = int8_t(u8()) / 127.f, z = 1 - std::fabs(x) - std::fabs(y);
            if (z < 0) { float ox = (1 - std::fabs(y)) * (x >= 0 ? 1 : -1), oy = (1 - std::fabs(x)) * (y >= 0 ? 1 : -1); x = ox; y = oy; }
            float l = std::sqrt(x * x + y * y + z * z) + 1e-12f;
            p.verts[v].nrm[0] = x / l; p.verts[v].nrm[1] = y / l; p.verts[v].nrm[2] = z / l;
        }
        for (uint32_t v = 0; v < nv; ++v) { uint16_t a = u16(), b = u16(); p.verts[v].uv[0] = h2f(a); p.verts[v].uv[1] = h2f(b); }
        uint32_t ns = u32();
        for (uint32_t k = 0; k < ns && !bad; ++k) { Submesh sm; sm.material = int(u32()); sm.firstIndex = u32(); sm.indexCount = u32(); p.submeshes.push_back(sm); }
        uint32_t ni = u32();
        if (bad || ni > (1u << 28)) { bad = true; return; }
        for (const auto& sm : p.submeshes)
            if (unsigned(sm.material) >= nm || sm.firstIndex > ni || sm.indexCount > ni - sm.firstIndex || sm.indexCount % 3) {
                bad = true; return;
            }
        p.indices.resize(ni);
        uint32_t last = 0;
        for (uint32_t k = 0; k < ni; ++k) { uint32_t zz = var(); last += (zz >> 1) ^ (0u - (zz & 1)); p.indices[k] = last; }
        for (uint32_t idx : p.indices) if (idx >= nv) { bad = true; break; }
    };
    uint32_t np = u32();
    for (uint32_t k = 0; k < np && !bad; ++k) { Part p; readPart(p); m.parts.push_back(std::move(p)); }
    uint32_t nw = u32();
    for (uint32_t k = 0; k < nw && !bad; ++k) { Part p; readPart(p); m.wheel.push_back(std::move(p)); }
    uint32_t nr = u32();
    for (uint32_t k = 0; k < nr && !bad; ++k) { Part p; readPart(p); m.wheelRear.push_back(std::move(p)); }
    for (int k = 0; k < 4 && !bad; ++k) { for (int c = 0; c < 3; ++c) m.wheels[k].pos[c] = f32(); m.wheels[k].leftSide = u8() != 0; m.wheels[k].front = u8() != 0; }
    m.wheelRadius = f32(); m.wheelRadiusRear = f32();
    uint32_t ns = u32();
    for (uint32_t k = 0; k < ns && !bad && k < 4096; ++k) {
        Socket s; uint8_t nl = u8();
        if (i + nl > r.size()) { bad = true; break; }
        s.name.assign(reinterpret_cast<const char*>(&r[i]), nl); i += nl;
        for (int c = 0; c < 3; ++c) s.pos[c] = f32();
        m.sockets.push_back(s);
    }
    if (!bad && i + 4 <= r.size() && std::memcmp(r.data()+i, "MASS", 4) == 0) {
        i += 4;
        m.curbMassKg = f32();
        if (!(m.curbMassKg > 0) || !std::isfinite(m.curbMassKg)) bad = true;
    }
    if (!bad && i + 4 <= r.size() && std::memcmp(r.data()+i, "RIG1", 4) == 0) {
        i += 4;
        const uint8_t electric = u8();
        if (electric > 1) bad = true;
        m.electric = electric != 0;
        auto name = [&](std::string& s) {
            const uint32_t n = var();
            if (bad || n > r.size() - i) { bad = true; return; }
            s.assign(reinterpret_cast<const char*>(r.data() + i), n);
            i += n;
        };
        auto number = [&]() {
            const float f = f32();
            if (!std::isfinite(f)) bad = true;
            return f;
        };
        auto floats = [&](auto& values) { for (float& f : values) f = number(); };
        const uint32_t screens = u32();
        for (uint32_t k = 0; k < screens && !bad; ++k) {
            Screen s;
            name(s.name);
            floats(s.centre); floats(s.right); floats(s.up); floats(s.size);
            m.screens.push_back(std::move(s));
        }
        const uint32_t links = u32();
        for (uint32_t k = 0; k < links && !bad; ++k) {
            Link l;
            name(l.part);
            l.wheel = u8();
            l.wheel2 = int(u8()) - 1;
            const uint8_t flags = u8();
            // Rig::pose indexes four wheels directly with these values.
            if (l.wheel >= 4 || l.wheel2 >= 4 || flags > 3) { bad = true; break; }
            l.stretch = (flags & 1) != 0;
            l.steers = (flags & 2) != 0;
            floats(l.a); floats(l.b);
            l.ka = number(); l.kb = number();
            floats(l.about);
            m.links.push_back(std::move(l));
        }
    }
    if (bad) return fail("Dosya kısa veya bozuk");
    for (int c = 0; c < 3; ++c) { m.bmin[c] = 1e9f; m.bmax[c] = -1e9f; }
    for (auto& p : m.parts) for (auto& v : p.verts) for (int c = 0; c < 3; ++c) { m.bmin[c] = std::min(m.bmin[c], v.pos[c]); m.bmax[c] = std::max(m.bmax[c], v.pos[c]); }
    m.bmin[1] = std::min(m.bmin[1], 0.f);
    out = std::move(m);
    return true;
}

} // namespace vg
