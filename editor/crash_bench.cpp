#include "crash_bench.h"
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace vg;

std::string crashPieceName(const std::string& n) {
    static const struct { const char *part, *name; } T[] = {{"Bumper_F", "ön tampon"}, {"Bumper_R", "arka tampon"}, {"Bumper_Beam", "tampon demiri"}, {"Hood", "motor kaputu"}, {"Engine_Cover", "motor kapağı"}, {"Trunk_Lid", "bagaj kapağı"}, {"Tailgate", "bagaj kapağı"}, {"Trunk_Spoiler", "bagaj kanadı"}, {"Trunk_Spare", "yedek teker"}, {"Trunk_Taillamp", "bagaj stop lambası"}, {"Fender_L", "sol ön çamurluk"}, {"Fender_R", "sağ ön çamurluk"}, {"Fender_Vent_L", "sol çamurluk ızgarası"}, {"Fender_Vent_R", "sağ çamurluk ızgarası"}, {"Door_F_L", "sol ön kapı"}, {"Door_F_R", "sağ ön kapı"}, {"Door_R_L", "sol arka kapı"}, {"Door_R_R", "sağ arka kapı"}, {"Headlamp_L", "sol far"}, {"Headlamp_R", "sağ far"}, {"Headlamp", "far"}, {"Lamp_Front", "ön lamba"}, {"Lamp_Rear", "arka lamba"}, {"Taillamp_L", "sol stop lambası"}, {"Taillamp_R", "sağ stop lambası"}, {"Taillamp_Gate_L", "sol iç stop lambası"}, {"Taillamp_Gate_R", "sağ iç stop lambası"}, {"Taillamp", "stop lambası"}, {"Grille", "ızgara"}, {"Mirror_L", "sol ayna"}, {"Mirror_R", "sağ ayna"}, {"Wheel_F_L", "sol ön teker"}, {"Wheel_F_R", "sağ ön teker"}, {"Wheel_R_L", "sol arka teker"}, {"Wheel_R_R", "sağ arka teker"}, {"Quarter_Intake_L", "sol hava girişi"}, {"Quarter_Intake_R", "sağ hava girişi"}, {"Sill_L", "sol marşpiyel"}, {"Sill_R", "sağ marşpiyel"}, {"Exhaust", "egzoz ucu"}, {"Plate_F", "ön plaka"}, {"Plate_R", "arka plaka"}, {"Splitter", "ön dudak"}, {"Bill", "kaput dudağı"}, {"Skid", "alt koruma"}, {"Tow_Hook", "çeki kancası"}, {"Mudflap", "paçalık"}, {"Roof_Rail", "tavan rayı"}, {"Bed_Rail", "kasa rayı"}, {"Tail_", "arka ızgara"}, {"Badge_F", "ön amblem"}, {"Badge_R", "arka yazı"}, {"Trunk_Spine", "bagaj çıtası"}, {"Spine", "orta çıta"}, {"Wiper", "silecek"}};
    for (auto& t : T) if (n == t.part) return t.name;
    const std::string side = n.size() > 2 && n[n.size() - 2] == '_' ? (n.back() == 'L' ? "sol " : n.back() == 'R' ? "sağ " : "") : "";      // Lamp_Front_2_L
    for (auto& t : T) if (n.rfind(t.part, 0) == 0) return (std::string(t.name).rfind("sol", 0) == 0 || std::string(t.name).rfind("sağ", 0) == 0 ? "" : side) + t.name;
    return n;
}

CrashBench::~CrashBench() { join(); }
void CrashBench::join() { if (th.joinable()) th.join(); working = false; }
void CrashBench::clear() { join(); std::lock_guard<std::mutex> g(m); stage = taken = 0; on = falling = false; lines.clear(); car.reset(); play = WreckPlay(); }

void CrashBench::hit(std::shared_ptr<Kit> kit, const Spec& s, const VehicleMesh& shown, int lod) {
    if (working) return; join(); const std::vector<uint8_t> id = saveSpec(s); if (!model || id != modelOf) { GenOptions g; g.runtimeBody = true; g.lod = 1; model = CrashModel::build(lod == 1 ? shown : assemble(*kit, s, g)); modelOf = id; car = CrashCar(model); on = false; } if (!on || !add) { car.reset(); play = WreckPlay(); if (vary && used) number = number % 9999 + 1; used = true; car.seed = uint32_t(number); } stage = taken = 0; working = true;
    auto copy = std::make_shared<const VehicleMesh>(shown); th = std::thread(&CrashBench::run, this, std::move(copy), lod, crashTest(*model->crush, kind, kmh, angle, place));
}

void CrashBench::run(std::shared_ptr<const VehicleMesh> mesh, int lod, Impact h) {
    auto ev = car.hit(h); std::vector<std::string> out; char b[200];
    std::snprintf(b, sizeof(b), "En derin ezik %.0f cm, en çok %.0f g, emilen enerji %.0f kJ", car.last.depth * 100, car.last.peakG, car.last.energy * .001f); out.push_back(b);
    auto list = [&](const char* head, auto take) { std::string l; for (size_t k = 1; k < car.pieces.size(); ++k) if (take(k)) l += (l.empty() ? "" : ", ") + crashPieceName(model->pieces[k].name); if (!l.empty()) out.push_back(std::string(head) + l); };
    list("Kopan: ", [&](size_t k) { return car.pieces[k].state == PieceState::Off; });
    static const struct { Harm how; const char* head; } kHow[] = {{Harm::OnWires, "Kablosundan sarkan: "}, {Harm::Crooked, "Yuvasından yarım çıkan: "}, {Harm::PushedIn, "Yuvasına gömülen: "}, {Harm::Smashed, "Camı dökülen: "}, {Harm::Cracked, "Çatlayan: "}, {Harm::Split, "Parçası kopan: "}, {Harm::CornerOut, "Köşesi açılan: "}, {Harm::Leaning, "Öne devrilen: "}, {Harm::Dragging, "Yerde sürünen: "}, {Harm::Ajar, "Tam kapanmayan: "}, {Harm::FlungOpen, "Açılıp kalan: "}, {Harm::HingeTorn, "Menteşesi kopan: "}, {Harm::Peeled, "Gövdeden ayrılan: "}, {Harm::Dangling, "Tek ucundan sarkan: "}, {Harm::FoldedBack, "Katlanan: "}};
    for (auto& how : kHow) list(how.head, [&](size_t k) { return car.pieces[k].state != PieceState::Off && car.pieces[k].harm == how.how; });
    int cracked = 0, gone = 0; for (auto& p : car.panes) { cracked += p.state == PaneState::Cracked; gone += p.state == PaneState::Gone; } if (cracked + gone) { std::snprintf(b, sizeof(b), "Cam: %d çatladı, %d kırıldı", cracked, gone); out.push_back(b); }
    const DriveDamage& d = car.drive; std::string l; if (d.power <= 0) l += "motor durdu, "; else if (d.power < .99f) { std::snprintf(b, sizeof(b), "motor gücü %%%.0f, ", d.power * 100); l += b; } if (d.cooling < .5f) l += "radyatör delik, "; if (std::fabs(d.pull) > .008f) l += d.pull > 0 ? "direksiyon sağa çekiyor, " : "direksiyon sola çekiyor, "; int flat = 0, lost = 0; for (int k = 0; k < 4; ++k) { lost += d.lost[k]; flat += d.burst[k] && !d.lost[k]; } if (flat) { std::snprintf(b, sizeof(b), "%d lastik patladı, ", flat); l += b; } if (lost) { std::snprintf(b, sizeof(b), "%d teker koptu, ", lost); l += b; }
    if (!l.empty()) out.push_back("Sürüş: " + l.substr(0, l.size() - 2)); const float ms = car.last.ms;
    for (int step = 1; step < 3; ++step) {
        WreckOptions o; o.refine = o.folds = step == 2; CrashMesh w = wreckMesh(car, *mesh, lod, o); std::snprintf(b, sizeof(b), "Hesap: çarpma %.0f ms, mesh %.0f ms", ms, w.ms);
        std::lock_guard<std::mutex> g(m); ready = std::move(w); events = ev; last = h; readyLines = out; readyLines.push_back(b); stage = step;
    }
}

void CrashBench::show(Renderer& r, float seconds) {
    CrashMesh w; int got = 0; std::vector<CrashEvent> ev; Impact h;
    if (working) { std::lock_guard<std::mutex> g(m); if (stage > taken) { w = std::move(ready); ready = CrashMesh(); got = stage; ev = events; h = last; lines = readyLines; } }
    if (got) { r.setWreck(w); if (taken == 0) play.start(w, car, ev, h); taken = got; on = falling = true; if (got == 2) { join(); } put(r); return; }
    if (on && falling) { falling = play.step(seconds); put(r); }
}
void CrashBench::finish(Renderer& r) { if (th.joinable()) th.join(); show(r, 0); working = false; for (int i = 0; i < 360 && falling; ++i) falling = play.step(1 / 60.f); if (on) put(r); }
