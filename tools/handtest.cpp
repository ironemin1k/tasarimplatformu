// handtest.cpp - checks of a car drawn by hand (P_HAND): every level of detail closes, faces outwards and stays in its budget,
// the recipe finds the car again, colours reach it, every light and socket is there, the wheels have room.
//
//   handtest valtorre.vkit [--presets DIR] [--room] [--only NAME]
#include "../core/vehgen.h"
#include "../core/vk_damage.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "vk_hand.h"
#include <set>
#include <string>
using namespace vg;
int main(int argc, char** argv) {
    std::string err; auto kit = loadKitFile(argc > 1 ? argv[1] : "valtorre.vkit", &err); if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    int bad = 0; auto fail = [&](const std::string& w) { std::printf("  HATA %s\n", w.c_str()); ++bad; };
    for (int h = 1; h < handCount(); ++h) {
        Spec s; if (!handSpec(h, s)) { fail("tarif yok"); continue; }
        bool skip = false; for (int a = 2; a + 1 < argc; ++a) { if (!std::strcmp(argv[a], "--only") && std::strcmp(argv[a + 1], s.name)) skip = true; if (!std::strcmp(argv[a], "--presets")) { std::string n = s.name; for (char& q : n) q = char(std::tolower((unsigned char)q)); saveSpecFile(s, (std::string(argv[a + 1]) + "/" + n + ".vveh").c_str()); } } if (skip) continue;
        { const auto b = saveSpec(s); Spec t; if (!loadSpec(b.data(), b.size(), t) || t.geti(P_HAND) != h || std::strcmp(t.name, s.name)) fail("tarif geri okunmadı"); std::printf("%s: tarif %zu bayt\n", s.name, b.size()); }
        if (const std::string note = handNotes(h); !note.empty()) fail("sayfa: " + note);
        static const size_t most[4] = {1640000, 690000, 275000, 136000}; size_t last = 0;      // with arms, springs and shafts behind the wheels
        for (int lod = 0; lod < 4; ++lod) {
            GenOptions o; o.lod = lod; o.runtimeBody = true; const VehicleMesh m = assemble(*kit, s, o); const std::string L = "LOD" + std::to_string(lod) + " "; const size_t n = m.triangleCount();
            std::printf("  LOD%d %7zu üçgen, %zu parça, %.2f x %.2f x %.2f m\n", lod, n, m.parts.size(), m.bmax[2] - m.bmin[2], m.bmax[0] - m.bmin[0], m.bmax[1]);
            // things every car has: one that a slip of the pen loses shows up in no other test
            if (lod == 0) for (const char* need : {"Dash_Mirror", "Glass_Windscreen", "Tail_Light", "Lamp_DRL", "Tyre_Rubber"}) { bool have = false; for (auto* list : {&m.parts, &m.wheel}) for (auto& p : *list) for (auto& q : p.submeshes) have = have || (q.indexCount && m.materials[size_t(q.material)].name == need); if (!have) fail(L + "eksik: " + need); }
            if (n > most[lod] || n < 20000 || (last && n >= last)) fail(L + "üçgen sayısı"); last = n;
            size_t lost = 0, turned = 0, all = 0, broken = 0, thin = 0; std::set<int> used;
            for (auto* list : {&m.parts, &m.wheel, &m.wheelRear}) for (auto& p : *list) {
                if (p.indices.size() % 3) ++broken; uint32_t sum = 0; for (auto& q : p.submeshes) { sum += q.indexCount; used.insert(q.material); if (q.material < 0 || q.material >= int(m.materials.size())) ++broken; } if (sum != p.indices.size()) ++broken;
                for (auto& v : p.verts) { const float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]); if (!(l > .98f && l < 1.02f) || !std::isfinite(v.pos[0] + v.pos[1] + v.pos[2])) ++lost; }
                size_t here = 0, tn = 0; for (size_t i = 0; i + 2 < p.indices.size(); i += 3) { const Vertex &a = p.verts[p.indices[i]], &b = p.verts[p.indices[i + 1]], &c = p.verts[p.indices[i + 2]]; double u[3], w[3], q[3]; for (int k = 0; k < 3; ++k) { u[k] = b.pos[k] - a.pos[k]; w[k] = c.pos[k] - a.pos[k]; } q[0] = u[1] * w[2] - u[2] * w[1]; q[1] = u[2] * w[0] - u[0] * w[2]; q[2] = u[0] * w[1] - u[1] * w[0]; const double l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); ++all; if (l < 1e-11) { ++thin; continue; } double d = 0; for (int k = 0; k < 3; ++k) d += q[k] / l * (a.nrm[k] + b.nrm[k] + c.nrm[k]); ++here; if (d < 0) { ++turned; ++tn; } }
                if (here && tn > here / 50 && tn > 20) { std::printf("    %s: %zu / %zu yüz normaline ters\n", p.name.c_str(), tn, here); if (lod < 2) ++bad; }
            }
            if (broken || lost) fail(L + "bozuk dizi ya da normal: " + std::to_string(broken) + " / " + std::to_string(lost)); if (turned > all / 200) fail(L + "ters yüz " + std::to_string(turned)); if (thin > all / 50) fail(L + "alansız üçgen " + std::to_string(thin));
            const bool open = std::none_of(used.begin(), used.end(), [&](int i) { return m.materials[size_t(i)].name.rfind("Headliner", 0) == 0; });      // no roof: no side glass either
            for (const char* w : {"Paint_Body", "Glass_Windscreen", "Glass_Side", "Tyre_Rubber", "Brake_Disc", "Lamp_DRL", "Lamp_Low", "Lamp_Turn_Front", "Tail_Light", "Tail_Brake", "Tail_Turn", "Tail_Reverse", "Mirror_Pane"}) { if (open && std::string(w) == "Glass_Side") continue; bool ok = false; for (int i : used) ok = ok || m.materials[size_t(i)].name == w || (std::string(w) == "Brake_Disc" && m.materials[size_t(i)].name == "Brake_Disc_Ceramic"); if (!ok) fail(L + w + " yok"); }
            { bool seat = false, pipe = false; for (int i : used) { const std::string& w = m.materials[size_t(i)].name; seat = seat || w.find("Leather") != std::string::npos || w.find("Seat") != std::string::npos; } for (auto& p : m.parts) pipe = pipe || p.name == "Exhaust"; if (!seat) fail(L + "koltuk malzemesi yok"); if (!pipe) std::printf("    egzozsuz\n"); if (!pipe) for (auto& k : m.sockets) if (k.name.rfind("SKT_Exhaust", 0) == 0) fail(L + "egzoz yok ama yeri var"); }
            for (const char* w : {"SKT_COM", "SKT_Camera_Driver", "SKT_Camera_Hood", "SKT_Light_Headlamp_L", "SKT_Light_Headlamp_R", "SKT_Light_Taillamp_L", "SKT_Light_Taillamp_R"}) { bool ok = false; for (auto& k : m.sockets) ok = ok || k.name == w; if (!ok) fail(L + w + " yok"); }
            for (auto& k : m.sockets) if (k.name.rfind("SKT_Exhaust", 0) == 0 || k.name.rfind("SKT_Light", 0) == 0) for (int q = 0; q < 3; ++q) if (!(k.pos[q] > m.bmin[q] - .05f && k.pos[q] < m.bmax[q] + .05f)) { fail(L + k.name + " arabanın dışında"); break; }
            if (lod == 1) { const auto a = bakeVMesh(m), b = bakeVMesh(assemble(*kit, s, o)); if (a != b) fail("iki yapım aynı değil"); Spec t = s; t.set(P_PAINT_R, .9f); const auto c = assemble(*kit, t, o); bool ch = false; for (size_t i = 0; i < c.materials.size(); ++i) ch = ch || (c.materials[i].role == R_PAINT && c.materials[i].base[0] != m.materials[i].base[0]); if (!ch) fail("boya değişmiyor"); }
            for (int a = 2; a < argc; ++a) if (lod == 1 && !std::strcmp(argv[a], "--room")) for (int w : {0, 2}) for (int deg : {0, -30, 30}) { if (w == 2 && deg) continue; VehicleMesh q = m; std::printf("    teker %d, %d derece: %.0f mm", w, deg, 1000 * wheelBumpLimit(q, w, deg * .0174533f)); for (size_t k = 0; k < m.parts.size(); ++k) { VehicleMesh one = m; one.parts = {m.parts[k]}; const float l = wheelBumpLimit(one, w, deg * .0174533f); if (l < .062f) { std::printf("  %s %.0f", m.parts[k].name.c_str(), 1000 * l); 
                    std::vector<uint32_t> I = one.parts[0].indices; while (I.size() > 3) { const size_t h2 = I.size() / 6 * 3; one.parts[0].indices.assign(I.begin(), I.begin() + long(h2)); one.parts[0].submeshes = {{0, 0, uint32_t(h2)}}; if (wheelBumpLimit(one, w, deg * .0174533f) <= l + 1e-6f) I.resize(h2); else I.erase(I.begin(), I.begin() + long(h2)); } const float* p = m.parts[k].verts[I[0]].pos; std::printf(" (%.3f %.3f %.3f)", p[0], p[1], p[2]); } } std::printf("\n"); }
        }
    }
    std::printf(bad ? "%d hata\n" : "tamam\n", bad); return bad ? 1 : 0;
}
