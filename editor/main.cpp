// main.cpp - Valtorre Araç Stüdyosu (editor v4: modular parts + smart automotive proportions)
#include "../core/vk_mud.h"
#include "gl_loader.h"
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "renderer.h"
#include "crash_bench.h"
#include "drive_bench.h"
#include "path_view.h"
#include "../core/vk_lamp.h"
#include "../core/vk_taillamp.h"
#include "../core/vk_pages.h"
#include "platform.h"
#include "fonts_embedded.h"
#include <memory>
#include <functional>
#include <algorithm>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "vk_damage.h"
#include <array>
#include "../third_party/stb_image_write.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

using namespace vg;

static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// ------------------------------------------------------------------ look & feel
static const ImVec4 kAccent = ImVec4(0.89f, 0.47f, 0.24f, 1.0f);    // Valtorre bakırı
static const ImVec4 kAccentDim = ImVec4(0.89f, 0.47f, 0.24f, 0.35f);
static const ImVec4 kInk = ImVec4(0.93f, 0.92f, 0.90f, 1.0f);
static const ImVec4 kMuted = ImVec4(0.62f, 0.61f, 0.60f, 1.0f);
static ImU32 col32(const ImVec4& c, float a = 1) { return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * a)); }

static void applyStyle(float s) {
    ImGuiStyle& st = ImGui::GetStyle();
    st = ImGuiStyle();
    st.WindowRounding = 10; st.ChildRounding = 8; st.FrameRounding = 6; st.GrabRounding = 6; st.PopupRounding = 8;
    st.ScrollbarRounding = 6; st.TabRounding = 6;
    st.WindowPadding = ImVec2(18, 16); st.FramePadding = ImVec2(10, 6); st.ItemSpacing = ImVec2(8, 8); st.ItemInnerSpacing = ImVec2(8, 6);
    st.WindowBorderSize = 1; st.FrameBorderSize = 0; st.ScrollbarSize = 10; st.GrabMinSize = 14;
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = kInk;
    c[ImGuiCol_TextDisabled] = kMuted;
    c[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.078f, 0.085f, 0.90f);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.09f, 0.095f, 0.10f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(1, 1, 1, 0.07f);
    c[ImGuiCol_FrameBg] = ImVec4(1, 1, 1, 0.05f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(1, 1, 1, 0.09f);
    c[ImGuiCol_FrameBgActive] = ImVec4(1, 1, 1, 0.12f);
    c[ImGuiCol_SliderGrab] = kAccent;
    c[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 0.62f, 0.38f, 1);
    c[ImGuiCol_Button] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_ButtonHovered] = ImVec4(1, 1, 1, 0.12f);
    c[ImGuiCol_ButtonActive] = kAccentDim;
    c[ImGuiCol_Header] = ImVec4(1, 1, 1, 0.05f);
    c[ImGuiCol_HeaderHovered] = ImVec4(1, 1, 1, 0.10f);
    c[ImGuiCol_HeaderActive] = kAccentDim;
    c[ImGuiCol_Separator] = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.12f);
    c[ImGuiCol_CheckMark] = kAccent;
    c[ImGuiCol_TextSelectedBg] = kAccentDim;
    st.ScaleAllSizes(s);
}

// ------------------------------------------------------------------ app state
struct App {
    GLFWwindow* win = nullptr;
    Renderer R;
    Camera cam, camGoal;
    bool seat = false; float seatTurn = 0, seatTilt = -0.10f, seatFov = 62;      // the picture from the driver's eye
    RenderSettings rs;
    float doorGoal = 0, hoodGoal = 0, trunkGoal = 0;
    bool turntable = false;
    std::shared_ptr<Kit> kit;
    std::string kitError;
    Spec spec;
    std::vector<Spec> undo, redo;
    VehicleMesh mesh{};
    bool dirty = true; int shownLod = -1;
    double genMs = 0;
    double lastEdit = 0; bool statsDirty = true;
    size_t lodTris[4] = {0, 0, 0, 0}; double lodMs[4] = {0, 0, 0, 0}; size_t vmeshBytes = 0, glbBytes = 0;
    ImFont *fBody = nullptr, *fBold = nullptr, *fHead = nullptr;
    float ui = 1;
    int tab = 0;
    std::vector<unsigned> thumbs, wheelThumbs, handThumbs;
    std::string outDir, toast; double toastT = -10;
    bool editingSlider = false;
    std::vector<std::string> saved;
    int activePreset = 0;
    uint32_t randSeed = 1234;
    int design = -1;
    int region = -1;            // picked region (RegionId), -1 none
    double regionT = -10;       // when it was picked (highlight pulse)
    bool regionScroll = false;  // scroll the region list to the picked region once
    bool sync = false;          // build on the main thread (screenshots, self test)
    double lastLatency = 0;     // seconds from an edit to its car on screen
    PathView path; uint64_t stamp = 1;      // "Gerçek ışık", and which car it shows
};
static App A;
static const int kTabLamp = 7;    // "Far" is the last tab
static CrashBench gCrash;         // "Çarpma denemesi"
static DriveBench gDrive;         // "Sürüş"

// The camera a picture is taken with: the one that goes round the car, or the driver's eyes.
static Camera viewCamera() {
    if (!A.seat || A.tab == kTabLamp) return A.cam;
    Camera c = A.cam; float eye[3] = {0.36f, 1.1f, 0};
    for (auto& k : A.mesh.sockets) if (k.name == "SKT_Camera_Driver") for (int i = 0; i < 3; ++i) eye[i] = k.pos[i];
    c.yaw = 3.14159265f + A.seatTurn; c.pitch = -A.seatTilt; c.dist = 0.6f; c.fov = A.seatFov;
    const float d[3] = {std::cos(c.pitch) * std::sin(c.yaw), std::sin(c.pitch), std::cos(c.pitch) * std::cos(c.yaw)};
    for (int i = 0; i < 3; ++i) c.target[i] = eye[i] - c.dist * d[i];
    return c;
}
static bool gRuntimeBody = true;    // the body is generated from its recipe at runtime (vk_bodygen); --kit: the baked kit bodies

static float gExplode = 0;
static MudOptions gMud = [] { MudOptions m; m.amount = 0; return m; }();      // the crust the studio lays on the car it shows; a recipe does not hold it
static int gForceLod = -1;     // --lod N: show this level of detail
static void explodeMesh(VehicleMesh& m, float t);

// ------------------------------------------------------------------ background building
// The car is built on a worker thread so the window never waits for it: a slider sends the newest spec, the worker
// always builds the newest one it has (older requests are dropped) and the main thread shows each result as it lands.
// The statistics panel (every LOD, baked mesh and glTF size) is measured on a second background thread.
struct Worker {
    std::thread th;
    std::mutex m;
    std::condition_variable cv;
    bool quit = false;
    // request
    bool hasReq = false; Spec req; int reqLod = 0; uint64_t reqSerial = 0;
    double reqTime = 0, resTime = 0;
    float reqExplode = 0; MudOptions reqMud;
    bool reqHasBase = false; Spec reqBase;   // runtime bodies: generate from this spec while a slider is dragged
    // result
    bool hasRes = false; VehicleMesh res{}; int resLod = 0; uint64_t resSerial = 0; double resMs = 0; std::string resErr;
    void start(std::shared_ptr<Kit> kit) {
        th = std::thread([this, kit] {
            for (;;) {
                Spec s, base; int lod; uint64_t serial; bool hasBase; double submitted; float explode; MudOptions mud;
                {
                    std::unique_lock<std::mutex> g(m);
                    cv.wait(g, [&] { return quit || hasReq; });
                    if (quit) return;
                    explode = reqExplode; mud = reqMud; submitted = reqTime; s = req; lod = reqLod; serial = reqSerial; hasReq = false; base = reqBase; hasBase = reqHasBase;
                }
                GenOptions o; o.lod = lod; o.runtimeBody = gRuntimeBody;
                if (hasBase) o.recipeBase = &base;
                std::string err; o.lampError = &err;
                auto t0 = std::chrono::high_resolution_clock::now();
                VehicleMesh mesh = assemble(*kit, s, o);
                if (mud.amount > 0) { mud.lod = lod; layMud(mesh, mud); }
                if (explode > 0) explodeMesh(mesh, explode);
                double ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
                // Leave the displaced mesh in a local so its buffers are freed outside the lock.
                std::lock_guard<std::mutex> g(m);
                resTime = submitted; std::swap(res, mesh); resLod = lod; resSerial = serial; resMs = ms; resErr = err; hasRes = true;
            }
        });
    }
    void submit(const Spec& s, int lod, uint64_t serial, const Spec* base = nullptr) {
        std::lock_guard<std::mutex> g(m);
        reqExplode = base ? 0.f : gExplode; reqMud = gMud; if (base) reqMud.amount = 0;      // while a slider is dragged the crust waits
        reqTime = glfwGetTime(); req = s; reqLod = lod; reqSerial = serial; hasReq = true;
        reqHasBase = base != nullptr; if (base) reqBase = *base;
        cv.notify_one();
    }
    void stop() {
        { std::lock_guard<std::mutex> g(m); quit = true; }
        cv.notify_all();
        if (th.joinable()) th.join();
    }
};
static Worker gBuild;
static uint64_t gSerial = 0, gShownSerial = 0;
static int gPendingLod = -1;


struct StatsWorker {
    std::thread th;
    std::mutex m;
    std::condition_variable cv;
    std::atomic<bool> quit{false}; bool hasReq = false;
    Spec req; std::atomic<uint64_t> gen{0}; uint64_t reqGen = 0, resGen = 0;
    bool hasRes = false; size_t tris[4] = {}; double ms[4] = {}; size_t vmesh = 0, glb = 0;
    void start(std::shared_ptr<Kit> kit) {
        th = std::thread([this, kit] {
            lowerStatsPriority();
            for (;;) {
                Spec s; uint64_t my;
                {
                    std::unique_lock<std::mutex> g(m);
                    cv.wait(g, [&] { return quit || hasReq; });
                    if (quit) return;
                    s = req; hasReq = false; my = reqGen;
                    if (gen.load() != my) continue;
                }
                size_t t[4] = {}; double ms4[4] = {}; size_t vb = 0, gb = 0; bool stale = false;
                for (int l : {3, 0, 1, 2}) {      // the level a drag starts from first: it is then ready in the cache
                    GenOptions o; o.lod = l; o.runtimeBody = gRuntimeBody;
                    auto t0 = std::chrono::high_resolution_clock::now();
                    auto mm = assemble(*kit, s, o);
                    ms4[l] = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
                    t[l] = mm.triangleCount();
                    if (l == 0 && gen.load() == my && !quit) {
                        vb = bakeVMesh(mm).size();
                        if (gen.load() == my && !quit) gb = buildGLB(mm).size();
                    }
                    stale = gen.load() != my || quit;
                    if (stale) break;
                }
                if (stale) continue;
                std::lock_guard<std::mutex> g(m);
                std::memcpy(tris, t, sizeof(t)); std::memcpy(ms, ms4, sizeof(ms4)); vmesh = vb; glb = gb; resGen = my; hasRes = true;
            }
        });
    }
    void submit(const Spec& s) {
        std::lock_guard<std::mutex> g(m);
        req = s; hasReq = true; hasRes = false; reqGen = ++gen;
        cv.notify_one();
    }
    void stop() {
        { std::lock_guard<std::mutex> g(m); quit = true; ++gen; }
        cv.notify_all();
        if (th.joinable()) th.join();
    }
};
static StatsWorker gStats;

static constexpr float kLeftPanelW = 424.f;
static constexpr float kRightPanelW = 300.f;

static double now() { return glfwGetTime(); }
static void say(const std::string& s) { A.toast = s; A.toastT = now(); }

static void pushUndo() {
    A.undo.push_back(A.spec);
    if (A.undo.size() > 200) A.undo.erase(A.undo.begin());
    A.redo.clear();
}
static void changed() { ++gStats.gen; A.dirty = true; A.statsDirty = true; A.lastEdit = now(); }

// ------------------------------------------------------------------ quick style ("hızlı karakter") steps
struct Delta { int p; float d; };
static const std::vector<Delta> kSport = {{P_ROOF, -0.025f}, {P_RIDE, -0.008f}, {P_WHEEL_SIZE, 0.03f}, {P_WIDTH, 0.015f}, {P_TRACK, 0.003f}, {P_RAKE, 0.22f}};
static const std::vector<Delta> kMuscle = {{P_DASH_AXLE, 0.28f}, {P_ROOFLINE, 0.26f}, {P_FLARE_R, 0.25f}, {P_SHOULDER, 0.22f}, {P_PLAN_TAPER, -0.20f}};
static const std::vector<Delta> kSize = {{P_FRONT_OH, 0.04f}, {P_REAR_OH, 0.04f}, {P_WHEELBASE, 0.03f}};
static const std::vector<Delta> kOff = {{P_RIDE, 0.015f}, {P_ROOF, 0.022f}, {P_WHEEL_SIZE, -0.03f}, {P_PLAN_TAPER, -0.20f}};
static const std::vector<Delta> kCab = {{P_WHEELBASE, 0.025f}, {P_FRONT_OH, -0.03f}, {P_REAR_OH, -0.03f}, {P_DASH_AXLE, -0.22f}};

static void applySteps(const std::vector<Delta>& ds, float sign) {
    pushUndo();
    for (auto& d : ds) A.spec.set(d.p, A.spec.get(d.p) + d.d * sign);
    changed();
}

struct Swatch { const char* name; float r, g, b; };
static const Swatch kPaints[] = {
    {"Rosso Corsa", 0.62f, 0.03f, 0.03f}, {"Rosso Scuro", 0.32f, 0.02f, 0.03f}, {"Arancio", 0.92f, 0.33f, 0.04f}, {"Giallo", 0.96f, 0.74f, 0.05f},
    {"Verde Toscana", 0.08f, 0.20f, 0.13f}, {"Verde Salvia", 0.55f, 0.62f, 0.50f}, {"Blu Notte", 0.03f, 0.06f, 0.16f}, {"Azzurro", 0.20f, 0.45f, 0.75f},
    {"Bianco Perla", 0.92f, 0.92f, 0.90f}, {"Argento", 0.66f, 0.67f, 0.68f}, {"Grigio Titanio", 0.30f, 0.31f, 0.32f}, {"Nero", 0.02f, 0.02f, 0.025f},
    {"Bronzo", 0.42f, 0.27f, 0.13f}, {"Sabbia", 0.70f, 0.62f, 0.48f}, {"Viola", 0.25f, 0.08f, 0.28f}, {"Menta", 0.45f, 0.75f, 0.68f}};

// ------------------------------------------------------------------ widgets
static bool chips(const char* id, const char* const* names, int n, int* value) {
    bool ch = false;
    ImGui::PushID(id);
    float avail = ImGui::GetContentRegionAvail().x;
    float x = 0;
    ImGuiStyle& st = ImGui::GetStyle();
    for (int i = 0; i < n; ++i) {
        float w = ImGui::CalcTextSize(names[i]).x + st.FramePadding.x * 2 + 6;
        if (i > 0) {
            if (x + st.ItemSpacing.x * 0.6f + w <= avail) ImGui::SameLine(0, st.ItemSpacing.x * 0.6f);
            else x = 0;
        }
        bool sel = *value == i;
        if (sel) {
            ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.58f, 0.34f, 1));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.06f, 0.05f, 1));
        }
        ImGui::PushID(i);
        if (ImGui::Button(names[i], ImVec2(w, 0)) && !sel) { *value = i; ch = true; }
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor(3);
        x += w + st.ItemSpacing.x * 0.6f;
    }
    ImGui::PopID();
    return ch;
}

static void syncDesignLamp();
static bool kitModChips(int pid) {
    int slot = paramModSlot(pid);
    if (slot < 0 || !A.kit) return false;
    int n = kitModCount(*A.kit, slot);
    if (n <= 0) return false;
    const ParamInfo& pi = paramInfo(pid);
    ImGui::TextUnformatted(pi.label);
    if (pi.tip && pi.tip[0] && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", pi.tip);
    // a car drawn as one design has parts of its own: they come first, the tables' parts after them
    int part = -1; for (int t = 0; t < PG_PARTS; ++t) if (pageParam(t) == pid) part = t;
    const int page = activePage(A.spec), own = part >= 0 && page ? pageAlternatives(page, part) : 0;
    std::vector<const char*> names;
    static std::string ownNames[8];
    for (int i = 0; i < own; ++i) { ownNames[i] = std::string(pageNames()[page]) + (own > 1 ? " " + std::to_string(i + 1) : ""); names.push_back(ownNames[i].c_str()); }
    for (int i = 0; i < n; ++i) names.push_back(kitModName(*A.kit, slot, i));
    if (slot == MS_HEADLAMP && !A.spec.lamp.empty()) { names.push_back("Kendi farım (atölye)"); ++n; }
    const int was = A.spec.geti(pid); const bool isOwn = own && ownPart(was) >= 0;
    int v = isOwn ? std::min(ownPart(was), own - 1) : own + std::max(0, std::min(was, n - 1));
    if (!isOwn && pid == P_TAILLAMP && tailLampIsGenerated(was)) v = -1;      // a generated one is picked below
    if (chips(pi.id, names.data(), own + n, &v)) {
        pushUndo();
        if (v < own) { A.spec.seti(pid, 255 - v); if (pid == P_HEADLAMP) syncDesignLamp(); changed(); return true; }
        v -= own;
        if (pid == P_HEADLAMP) {
            if (selectHeadlamp(A.spec, v)) say("Seçilen fara yer açmak için ızgara değişti.");
            syncDesignLamp();
        } else A.spec.seti(pid, v);
        changed();
        return true;
    }
    return false;
}

static void sectionTitle(const char* t, const char* sub = nullptr) {
    ImGui::Dummy(ImVec2(0, 4 * A.ui));
    ImGui::PushFont(A.fHead, A.fHead->LegacySize);
    ImGui::TextUnformatted(t);
    ImGui::PopFont();
    if (sub) { ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextWrapped("%s", sub); ImGui::PopStyleColor(); }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + 28 * A.ui, p.y + 2 * A.ui), col32(kAccent));
    ImGui::Dummy(ImVec2(0, 6 * A.ui));
}

static bool paramSlider(int pid, const char* labelOverride = nullptr) {
    const ParamInfo& pi = paramInfo(pid);
    ImGui::PushID(pid);
    const char* label = labelOverride ? labelOverride : pi.label;
    float v = A.spec.get(pid);
    char val[48];
    if (pi.enumCount > 0) std::snprintf(val, sizeof(val), "%s", pi.enumNames[A.spec.geti(pid)]);
    else if (pid > P_REGION_END && pi.unit[0] == 0) std::snprintf(val, sizeof(val), std::fabs(v) < 0.004f ? "fabrika" : "%+.0f", v * 100);
    else if (pid >= P_REGION_FIRST && pid < P_REGION_END) {
        float cm = v * shapeTravel(*A.kit, A.spec, pid) * 100.f;
        if (std::fabs(v) < 0.004f) std::snprintf(val, sizeof(val), "fabrika");
        else std::snprintf(val, sizeof(val), "%+.1f cm", cm);
    }
    else if (std::strcmp(pi.unit, "m") == 0) std::snprintf(val, sizeof(val), "%+.0f mm", v * 1000);
    else if (std::strcmp(pi.unit, "%") == 0) std::snprintf(val, sizeof(val), "%+.1f%%", v * 100);
    else std::snprintf(val, sizeof(val), "%.0f%%", 100.f * (v - pi.minV) / (pi.maxV - pi.minV));
    ImGui::TextUnformatted(label);
    float tw = ImGui::CalcTextSize(val).x;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - tw);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted(val); ImGui::PopStyleColor();
    ImGui::SetNextItemWidth(-1);
    float n = A.spec.norm(pid);
    if (pi.enumCount > 0) n = float(A.spec.geti(pid)) / std::max(1, pi.enumCount - 1);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 2 * A.ui));
    bool ch = false;
    float before = n;
    if (ImGui::SliderFloat("##s", &n, 0.f, 1.f, "", ImGuiSliderFlags_NoInput)) {
        A.spec.setNorm(pid, n);
        ch = before != n;
    }
    if (ImGui::IsItemActivated()) {
        pushUndo();
        int r = paramRegion(pid);
        if (r >= 0 && r != A.region && pid >= P_REGION_FIRST) { A.region = r; A.regionT = glfwGetTime(); A.dirty = true; }
    }
    if (ImGui::IsItemActive()) A.editingSlider = true;
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { pushUndo(); A.spec.set(pid, pi.defV); ch = true; }
    ImGui::PopStyleVar();
    if (pi.tip && pi.tip[0] && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", pi.tip);
    ImGui::PopID();
    if (ch) changed();
    return ch;
}

static bool paramChips(int pid) {
    const ParamInfo& pi = paramInfo(pid);
    ImGui::TextUnformatted(pi.label);
    int v = A.spec.geti(pid);
    if (chips(pi.id, pi.enumNames, pi.enumCount, &v)) { pushUndo(); A.spec.set(pid, float(v)); changed(); return true; }
    return false;
}

static void renderParamControl(int pid) {
    const ParamInfo& pi = paramInfo(pid);
    if (paramModSlot(pid) >= 0) kitModChips(pid);
    else if (pi.enumCount < 0) return;   // body / wheel picked via image cards
    else if (pi.enumCount > 0) paramChips(pid);
    else paramSlider(pid);
}

static bool colorSwatches(const char* id, int pr, float sz) {
    bool ch = false;
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float avail = ImGui::GetContentRegionAvail().x;
    int perRow = std::max(1, int((avail + 8 * A.ui) / (sz + 8 * A.ui)));
    float cr = A.spec.get(pr), cg = A.spec.get(pr + 1), cb = A.spec.get(pr + 2);
    for (int i = 0; i < int(sizeof(kPaints) / sizeof(kPaints[0])); ++i) {
        if (i % perRow) ImGui::SameLine(0, 8 * A.ui);
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("sw", ImVec2(sz, sz))) {
            pushUndo(); A.spec.set(pr, kPaints[i].r); A.spec.set(pr + 1, kPaints[i].g); A.spec.set(pr + 2, kPaints[i].b); changed(); ch = true;
        }
        bool hov = ImGui::IsItemHovered();
        ImVec2 c(p.x + sz * 0.5f, p.y + sz * 0.5f);
        bool sel = std::fabs(cr - kPaints[i].r) < 0.01f && std::fabs(cg - kPaints[i].g) < 0.01f && std::fabs(cb - kPaints[i].b) < 0.01f;
        dl->AddCircleFilled(c, sz * 0.5f, ImGui::GetColorU32(ImVec4(kPaints[i].r, kPaints[i].g, kPaints[i].b, 1)), 32);
        dl->AddCircleFilled(ImVec2(c.x - sz * 0.14f, c.y - sz * 0.16f), sz * 0.16f, IM_COL32(255, 255, 255, 38), 20);
        dl->AddCircle(c, sz * 0.5f, IM_COL32(255, 255, 255, hov ? 90 : 28), 32, 1.0f * A.ui);
        if (sel) dl->AddCircle(c, sz * 0.5f + 3.5f * A.ui, col32(kAccent), 32, 2.0f * A.ui);
        if (hov) ImGui::SetTooltip("%s", kPaints[i].name);
        ImGui::PopID();
    }
    ImGui::PopID();
    return ch;
}

static void stepRow(const char* minus, const char* plus, const char* label, const std::vector<Delta>& ds) {
    ImGui::PushID(label);
    float w = ImGui::GetContentRegionAvail().x;
    float bw = 42 * A.ui;
    if (ImGui::Button("-", ImVec2(bw, 0))) applySteps(ds, -1);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", minus);
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float mw = w - 2 * bw - 2 * ImGui::GetStyle().ItemSpacing.x;
    ImGui::Dummy(ImVec2(mw, ImGui::GetFrameHeight()));
    ImVec2 ts = ImGui::CalcTextSize(label);
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + (mw - ts.x) * 0.5f, p.y + (ImGui::GetFrameHeight() - ts.y) * 0.5f), col32(kInk), label);
    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(bw, 0))) applySteps(ds, 1);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", plus);
    ImGui::PopID();
}

// ------------------------------------------------------------------ actions
static std::string safeName(const char* n) {
    std::string s;
    for (const char* p = n; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') s += '_';
        else s += char(c);
    }
    if (s.empty()) s = "arac";
    return s;
}
static std::string fmtBytes(size_t b) {
    char t[32];
    if (b < 1024) std::snprintf(t, sizeof(t), "%zu bayt", b);
    else if (b < 1024 * 1024) std::snprintf(t, sizeof(t), "%.1f KB", b / 1024.0);
    else std::snprintf(t, sizeof(t), "%.2f MB", b / (1024.0 * 1024.0));
    return t;
}
static void refreshSaved() { A.saved = listFiles(A.outDir, ".vveh"); }

static void exportVveh() {
    makeDir(A.outDir);
    auto b = saveSpec(A.spec);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".vveh";
    if (writeFile(p, b.data(), b.size())) say("Kaydedildi: " + safeName(A.spec.name) + ".vveh (" + fmtBytes(b.size()) + ")");
    else say("Kaydedilemedi: " + p);
    refreshSaved();
}
static bool buildForExport(VehicleMesh& mesh) {
    std::string error;
    GenOptions o;
    o.runtimeBody=gRuntimeBody;
    o.lampError=&error;
    mesh=assemble(*A.kit,A.spec,o);
    if (mesh.parts.empty() || !error.empty()) {
        say("Dışa aktarılamadı. " + error);
        return false;
    }
    return true;
}
static void exportVmesh() {
    makeDir(A.outDir);
    VehicleMesh m;
    if (!buildForExport(m)) return;
    auto b = bakeVMesh(m);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".vmesh";
    if (writeFile(p, b.data(), b.size())) say("Pişmiş mesh yazıldı (" + fmtBytes(b.size()) + ")"); else say("Yazılamadı: " + p);
}
static void exportGlb() {
    makeDir(A.outDir);
    VehicleMesh m;
    if (!buildForExport(m)) return;
    auto b = buildGLB(m);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".glb";
    if (writeFile(p, b.data(), b.size())) say("Blender dosyası yazıldı (" + fmtBytes(b.size()) + ")"); else say("Yazılamadı: " + p);
}
static void loadFile(const std::string& name) {
    std::vector<uint8_t> b; Spec s; std::string err;
    if (!readFile(A.outDir + "/" + name, b) || !loadSpec(b.data(), b.size(), s, &err)) { say("Açılamadı: " + name + " " + err); return; }
    pushUndo(); A.spec = s; A.design = -1; syncDesignLamp(); changed(); say(std::string("Açıldı: ") + s.name);
}
// The quick picture learns where the car stands in its own light (vk_light_glsl.h) once the full mesh is on screen and nothing changes any more.
struct OpenBake {
    std::thread th; std::atomic<bool> stop{false}; std::atomic<int> done{0}; int given = 0; uint64_t stamp = 0; std::shared_ptr<VehicleMesh> car; CarOpenness shut, open;
    void end() { stop = true; if (th.joinable()) th.join(); stop = false; }
    void show(bool wait) {
        if (A.shownLod != 0 || A.mesh.parts.empty() || gCrash.active()) return;
        if (stamp != A.stamp) { if (!wait && now() - A.lastEdit < 0.6) return; end(); stamp = A.stamp; done = given = 0; car = std::make_shared<VehicleMesh>(A.mesh); const int n = wait ? 0 : std::max(1, int(std::thread::hardware_concurrency()) - 1);
            th = std::thread([this, n] { shut = carOpenness(*car, TracePose(), 32, n, &stop); if (stop) return; done = 1; TracePose p; p.doors = p.hood = p.trunk = 1; open = carOpenness(*car, p, 32, n, &stop); if (!stop) done = 2; }); }
        if (wait && th.joinable()) th.join(); const int d = done; if (d > given) { A.R.setOpenness(shut, d > 1 ? &open : nullptr); given = d; if (d > 1) car.reset(); }
    }
};
static OpenBake gOpen;
// where the car on screen gets dirty: some milliseconds, once per car, and only when asked for
static void showLife() { static uint64_t have = 0; if (A.rs.life <= 0 || A.mesh.parts.empty() || gCrash.active() || have == A.stamp || now() - A.lastEdit < .15) return; have = A.stamp; A.R.setLife(carLife(A.mesh)); }
// with "Gerçek ışık" on, the photo is traced too: on a thread of its own, the window stays free meanwhile
static std::thread gPhotoThread; static std::atomic<int> gPhotoState{0};      // 1 at work, 2 saved, 3 failed
static bool pathShown() { return A.path.on && A.tab != kTabLamp && !gCrash.active() && !gDrive.active(); }
static RenderSettings tracedLook() { RenderSettings r = A.rs; if (A.seat) r.exposure *= 2.3f; return r; }      // the eye opens in the shade of the cabin
static void tracedPhoto(const std::string& file, int passes) {
    if (gPhotoState == 1) { say("Önceki fotoğraf daha bitmedi"); return; } if (gPhotoThread.joinable()) gPhotoThread.join(); gPhotoState = 1; say("Fotoğraf gerçek ışıkla çekiliyor…");
    auto car = std::make_shared<VehicleMesh>(A.mesh); const Camera cam = viewCamera(); const RenderSettings rs = tracedLook();
    gPhotoThread = std::thread([car, cam, rs, file, passes] { PathView one; std::vector<uint8_t> px; Camera c = cam; c.shiftX = 0; one.still(*car, 1, c, rs, 1920, 1080, passes, px); int len = 0; unsigned char* png = stbi_write_png_to_mem(px.data(), 1920 * 4, 1920, 1080, 4, &len); gPhotoState = png && writeFile(file, png, size_t(len)) ? 2 : 3; if (png) STBIW_FREE(png); });
}
static void takePhoto() {
    makeDir(A.outDir);
    std::string dir = A.outDir + "/fotograflar"; makeDir(dir);
    char t[64]; std::time_t tt = std::time(nullptr); std::strftime(t, sizeof(t), "%Y%m%d_%H%M%S", std::localtime(&tt));
    std::string p = dir + "/" + safeName(A.spec.name) + "_" + t + ".png";
    if (pathShown()) { tracedPhoto(p, 192); return; }
    std::vector<unsigned char> px;
    A.R.renderToPixels(1920, 1080, viewCamera(), A.rs, px);
    int len = 0;
    unsigned char* png = stbi_write_png_to_mem(px.data(), 1920 * 4, 1920, 1080, 4, &len);
    if (png && writeFile(p, png, size_t(len))) say("Fotoğraf kaydedildi"); else say("Fotoğraf kaydedilemedi");
    if (png) STBIW_FREE(png);
}
static void chooseDesign(Spec s) {
    pushUndo();
    A.spec = std::move(s);
    A.activePreset = A.spec.geti(P_BODY);
    A.region = -1;
    syncDesignLamp();
    changed();
}
static void randomize(bool advance = true) {
    if (advance) A.randSeed = A.randSeed * 1664525u + 1013904223u;
    if (gRuntimeBody) chooseDesign(randomSpec(*A.kit, A.randSeed, A.design));
    else {
        static const int donors[] = {0,6,24,14,1,2,25,21,5};
        auto s = randomSpec(*A.kit, A.randSeed, donors[A.randSeed % 9]);
        s.seti(P_STYLE,0);
        chooseDesign(std::move(s));
    }
}

// ------------------------------------------------------------------ panels
static void imageCards(const char* id, int n, const std::vector<unsigned>& thumbs, int active, float aspect,
                       const std::function<std::string(int)>& title, const std::function<std::string(int)>& sub, const std::function<void(int)>& pick) {
    float avail = ImGui::GetContentRegionAvail().x;
    float cw = (avail - 10 * A.ui) * 0.5f, chh = cw * aspect;
    float textH = sub ? 40 * A.ui : 24 * A.ui;
    ImGui::PushID(id);
    for (int i = 0; i < n; ++i) {
        if (i % 2) ImGui::SameLine(0, 10 * A.ui);
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton("card", ImVec2(cw, chh + textH));
        bool hov = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + cw, p.y + chh + textH), IM_COL32(255, 255, 255, hov ? 16 : 8), 8 * A.ui);
        if (i < int(thumbs.size()) && thumbs[i])
            dl->AddImageRounded((ImTextureID)(intptr_t)thumbs[i], p, ImVec2(p.x + cw, p.y + chh), ImVec2(0, 1), ImVec2(1, 0), IM_COL32_WHITE, 8 * A.ui, ImDrawFlags_RoundCornersTop);
        if (active == i) dl->AddRect(p, ImVec2(p.x + cw, p.y + chh + textH), col32(kAccent), 8 * A.ui, 0, 1.6f * A.ui);
        dl->AddText(A.fBold, A.fBold->LegacySize, ImVec2(p.x + 10 * A.ui, p.y + chh + 4 * A.ui), col32(kInk), title(i).c_str());
        if (sub) dl->AddText(A.fBody, A.fBody->LegacySize * 0.86f, ImVec2(p.x + 10 * A.ui, p.y + chh + 21 * A.ui), col32(kMuted), sub(i).c_str());
        if (clicked) pick(i);
        ImGui::PopID();
    }
    ImGui::PopID();
}

// the name on a design's card: that of the page it was drawn on
static const char* cardName(int cls) { const auto& p = pagesOfClass(cls); return p.empty() ? designName(cls) : pageNames()[p.front()]; }

// A car drawn by hand keeps its shape: the panels that would bend it say so
static bool handNote() {
    if (A.spec.geti(P_HAND) <= 0) return false;
    sectionTitle(handNames()[A.spec.geti(P_HAND)], "Bu aracın yüzeyleri tek tek elle çizildi; oran, kalıp ve parça sürgüleri onu değiştirmez. Boya, kaplama, jant, kaliper, döşeme ve cam tonu Renk sekmesinde. Biçimi tools/yuzeyler klasöründeki çizimden gelir.");
    if (ImGui::Button("Renklere git", ImVec2(-1, 0))) A.tab = 5;
    ImGui::Checkbox("Yansıma çizgileri (yüzey denetimi)", &A.rs.zebra);
    if (ImGui::Button("Sürgülü bir araca dön", ImVec2(-1, 0))) randomize();
    return true;
}

static void tabStart() {
    if (gRuntimeBody) {
        sectionTitle("Elle çizilen arabalar", "Her biri yüzey yüzey çizildi: gövdesi, lambaları, jantları, kabini ve motoru yalnız ona ait.");
        imageCards("hand", handCount() - 1, A.handThumbs, A.spec.geti(P_HAND) - 1, 9.f / 16.f,
                   [](int i) { return std::string(handNames()[i + 1]); }, [](int i) { return std::string(handKind(i + 1)); },
                   [](int i) { Spec s; if (handSpec(i + 1, s)) { A.design = -1; chooseDesign(std::move(s)); } });
        sectionTitle("Yeni tasarım", "Bir sınıf seçerek örneği aç veya aynı sınıfta farklı bir araç üret.");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##design", A.design<0 ? "Tüm sınıflar" : designName(A.design))) {
            for (int i=-1; i<designCount(); ++i) {
                if (ImGui::Selectable(i<0 ? "Tüm sınıflar" : designName(i), i==A.design)) {
                    A.design=i;
                    if (i>=0) chooseDesign(designSpec(*A.kit,i));
                }
                if (i==A.design) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (ImGui::Button("Rastgele araç üret", ImVec2(-1,34*A.ui))) randomize();
        ImGui::SetNextItemWidth(135*A.ui);
        ImGui::InputScalar("Tohum", ImGuiDataType_U32, &A.randSeed);
        ImGui::SameLine();
        if (ImGui::Button("Tekrar üret")) randomize(false);
        if (A.design>=0) {
            ImGui::SameLine();
            if (ImGui::Button("Örnek")) chooseDesign(designSpec(*A.kit,A.design));
        }
    } else if (ImGui::Button("Rastgele gövde",ImVec2(-1,34*A.ui))) randomize();
    if (gRuntimeBody) {
        sectionTitle("Tasarımlar", "Her biri gövdesi, farı, ızgarası, tamponları ve stopuyla birlikte çizilmiş araçlar. Birini seç, sonra istediğin parçasını ve oranını değiştir.");
        imageCards("designs", designCount(), A.thumbs, A.design, 9.f / 16.f,
                   [](int i) { return std::string(cardName(i)); }, [](int i) { return std::string(designName(i)); },
                   [](int i) { A.design = i; chooseDesign(designSpec(*A.kit, i)); });
    } else {
    sectionTitle("Gövde Arketipleri", "Gerçek otomotiv oranlarıyla sıfırdan kurulmuş 9 temel arketip. Birini seç, sonra far, ızgara, tampon, spoyler ve silüetini istediğin araca dönüştür.");
    imageCards("bodies", kitBodyCount(*A.kit), A.thumbs, A.spec.geti(P_BODY), 9.f / 16.f,
               [](int i) { return std::string(kitBodyName(*A.kit, i)); }, [](int i) { return std::string(kitBodyDesc(*A.kit, i)); },
               [](int i) { A.design = -1; chooseDesign(factorySpec(*A.kit,i)); });
    }
    if (gRuntimeBody) {
        sectionTitle("Gövde kalıbı", "Yandan görünüşü, planı, burnu, kuyruğu ve camlarıyla çizilmiş gövde. İkinci kalıbı karıştırarak kendi hattını bul; oran sürgüleri ikisinin üstünde çalışır.");
        if (const int page = activePage(A.spec)) ImGui::TextWrapped("%s: kalıbı, farı, ızgarası, tamponları ve stopu birlikte çizilmiş bir tasarım. Başka bir kalıp seçersen gövdesi değişir, parçaları sınıfının tablolardaki parçalarına döner.", pageNames()[page]);
        const bool drawnWas = activePage(A.spec) > 0;
        paramChips(P_FORM);
        if (A.spec.geti(P_FORM)) { paramChips(P_FORM_B); if (A.spec.geti(P_FORM_B)) paramSlider(P_FORM_MIX); }
        if (drawnWas && !activePage(A.spec)) { leavePage(A.spec); syncDesignLamp(); changed(); }
        sectionTitle("Gövde Tipi", "Seçtiğin arketipin malzemesi ve parçaları kalır; oranlar, kapılar, bagaj ve kabin bu araç sınıfına göre yeniden kurulur.");
        const int styleWas = A.spec.geti(P_STYLE);
        paramChips(P_STYLE);
        if (A.spec.geti(P_STYLE) != styleWas && A.spec.geti(P_FORM)) { leavePage(A.spec); A.spec.seti(P_FORM, 0); syncDesignLamp(); changed(); }      // a form brings its own style: choosing one by hand leaves the form
        paramChips(P_DOORS);
    }
}

static void tabParts() {
    if (handNote()) return;
    sectionTitle("Hasar önizlemesi");
    bool exploded = gExplode > 0;
    if (ImGui::Checkbox("Parçaları ve kırık camı göster", &exploded)) {
        gExplode = exploded ? 0.5f : 0.f;
        A.dirty = true;
    }
    if (exploded) ImGui::TextWrapped("Hasar önizlemesi. Kaydedilen araç sağlam kalır.");
    sectionTitle("Ön far, ızgara ve tampon", "Modüller gövdeye göre biçimlenir. Elle seçimde tüm sınıfların parçalarını deneyebilirsin.");
    kitModChips(P_HEADLAMP);
    if (ImGui::Button("Far atölyesinde kendi farını çiz", ImVec2(-1, 0))) A.tab = kTabLamp;
    paramSlider(P_HEAD_SIZE);
    paramSlider(P_HEAD_Y);
    paramSlider(P_HEAD_X);
    paramSlider(P_HEAD_SLANT);
    ImGui::Separator();
    kitModChips(P_GRILLE);
    paramSlider(P_GRILLE_W);
    paramSlider(P_GRILLE_H);
    paramSlider(P_GRILLE_Y);
    ImGui::Separator();
    kitModChips(P_BUMPER_F);
    if (gRuntimeBody) { paramChips(P_BUMPER_KIND); paramSlider(P_INTAKE); paramChips(P_PLATE); paramChips(P_WINDOW_TRIM); for (int p : {P_SKIRT, P_ARCH_TRIM, P_SIDE_STRIP, P_FENDER_VENT, P_ROOF_RACK, P_SPARE}) paramChips(p); paramChips(P_ENGINE); }

    sectionTitle("Kaput ve Yan Aynalar");
    kitModChips(P_HOOD_MOD);
    kitModChips(P_MIRROR);

    sectionTitle("Arka Yüz: Stop, Difüzör ve Spoyler");
    ImGui::Checkbox("Dörtlü sinyal", &A.rs.hazards);
    ImGui::SameLine();
    ImGui::Checkbox("Geri vites", &A.rs.reverse);
    kitModChips(P_TAILLAMP);
    {   // generated tail lamps: a family and one of its variants (the recipe keeps one byte)
        const int k = A.spec.geti(P_TAILLAMP), first = tailLampGenFirst(), per = tailLampGenPerStyle(), ns = tailLampGenStyles();
        const bool gen = tailLampIsGenerated(k) && !(activePage(A.spec) && ownPart(k) >= 0);
        int style = gen ? (k - first) / per : -1, var = gen ? (k - first) % per : 0;
        ImGui::TextUnformatted(gen ? tailLampName(k) : "Üretilen stoplar");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Altın oranla çizilen %d aile x %d çeşit: ışık kılavuzu, 3B kanat, piksel matris...", ns, per);
        std::vector<const char*> names(static_cast<size_t>(ns), nullptr); for (int i = 0; i < ns; ++i) names[size_t(i)] = tailLampGenStyleName(i);
        int sel = style;
        if (chips("tail_gen", names.data(), ns, &sel)) { pushUndo(); A.spec.seti(P_TAILLAMP, tailLampGenKind(sel, var)); changed(); }
        if (gen) {
            int vv = var + 1;
            if (ImGui::SliderInt("Çeşit##tailvar", &vv, 1, per)) { A.spec.seti(P_TAILLAMP, tailLampGenKind(style, vv - 1)); changed(); }
            if (ImGui::IsItemActivated()) pushUndo();
        }
    }
    paramChips(P_TAIL_TRIM);
    paramChips(P_TAIL_LENS);
    paramSlider(P_TAILL_SIZE);
    paramSlider(P_TAILL_Y);
    paramSlider(P_TAILL_X);
    ImGui::Separator();
    kitModChips(P_BUMPER_R);
    if (gRuntimeBody) paramSlider(P_DIFFUSER);
    kitModChips(P_SPOILER);
}

static void tabRegions() {
    if (handNote()) return;
    sectionTitle("Bölgeler", "Araçta bir yere tıkla: o bölge turuncu yanar, parça seçimleri ve sürgüleri burada açılır. Sürgüye çift tıklamak varsayılana döndürür.");
    float sc = shapeScale(*A.kit, A.spec);
    if (sc < 0.999f) {
        ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
        ImGui::TextWrapped("Yüzey sürekliliğini korumak için birleşik bükme otomatik olarak %%%.0f oranında dengelendi.", sc * 100);
        ImGui::PopStyleColor();
    }
    std::vector<int> order;
    if (A.region >= 0) order.push_back(A.region);
    for (int r = 0; r < RG_COUNT; ++r) if (r != A.region) order.push_back(r);
    for (int r : order) {
        int n = 0; const int* ps = regionParams(r, &n);
        bool sel = r == A.region;
        ImGui::PushID(r);
        if (sel) ImGui::PushStyleColor(ImGuiCol_Header, kAccentDim);
        if (A.regionScroll && sel) { ImGui::SetNextItemOpen(true); }
        else if (A.regionScroll) ImGui::SetNextItemOpen(false);
        bool open = ImGui::CollapsingHeader(regionName(r), sel ? ImGuiTreeNodeFlags_DefaultOpen : 0);
        if (sel) ImGui::PopStyleColor();
        if (ImGui::IsItemClicked() && r != A.region) { A.region = r; A.regionT = glfwGetTime(); A.dirty = true; }
        if (open) {
            for (int i = 0; i < n; ++i) renderParamControl(ps[i]);
            if (r == RG_WHEELS) { if (ImGui::Button("Jant tasarımı seç", ImVec2(-1, 0))) A.tab = 4; }
            bool any = false;
            for (int i = 0; i < n; ++i) if (ps[i] >= P_REGION_FIRST && std::fabs(A.spec.get(ps[i])) > 0.004f) any = true;
            if (any && ImGui::Button("Bu bölgenin sürgülerini sıfırla", ImVec2(-1, 0))) {
                pushUndo(); for (int i = 0; i < n; ++i) if (ps[i] >= P_REGION_FIRST) A.spec.set(ps[i], 0.f); changed();
            }
            ImGui::Dummy(ImVec2(0, 6 * A.ui));
        }
        ImGui::PopID();
    }
    A.regionScroll = false;
}

// Build a car from its measurements (public data sheet numbers): the solver moves the proportion sliders.
static void dimensionPanel() {
    static float cm[7] = {};
    static std::string note;
    sectionTitle("Ölçüyle kur", "Santimetre olarak gir; boş (0) bıraktığın ölçü olduğu gibi kalır. Önce gövde tipini seç.");
    Dimensions have = measureDimensions(*A.kit, A.spec);
    const char* names[7] = {"Uzunluk", "Genişlik", "Yükseklik", "Dingil mesafesi", "Ön çıkıntı", "Ön lastik çapı", "Arka lastik çapı"};
    const float now[7] = {have.length, have.width, have.height, have.wheelbase, have.frontOverhang, have.tyreFront, have.tyreRear};
    for (int i = 0; i < 7; ++i) {
        ImGui::PushID(i);
        ImGui::SetNextItemWidth(96 * A.ui);
        ImGui::InputFloat("##cm", &cm[i], 0, 0, "%.1f");
        cm[i] = std::max(0.f, std::min(900.f, cm[i]));
        ImGui::SameLine();
        ImGui::Text("%s", names[i]);
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::Text("şu an %.1f", now[i] * 100); ImGui::PopStyleColor();
        ImGui::PopID();
    }
    if (ImGui::Button("Ölçüleri uygula", ImVec2(-1, 0))) {
        pushUndo();
        Dimensions w{cm[0] / 100, cm[1] / 100, cm[2] / 100, cm[3] / 100, cm[4] / 100, cm[5] / 100, cm[6] / 100};
        Dimensions r = fitDimensions(*A.kit, A.spec, w);
        const float got[7] = {r.length, r.width, r.height, r.wheelbase, r.frontOverhang, r.tyreFront, r.tyreRear};
        note.clear();
        for (int i = 0; i < 7; ++i) if (cm[i] > 0 && std::fabs(got[i] * 100 - cm[i]) > 1.5f) {
            char t[96]; std::snprintf(t, sizeof(t), "%s%s %.1f cm'de kaldı", note.empty() ? "" : ", ", names[i], got[i] * 100); note += t;
        }
        note = note.empty() ? "Bütün ölçüler tuttu." : "Bu gövde tipinin sınırı: " + note + ".";
        changed();
    }
    if (!note.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextWrapped("%s", note.c_str()); ImGui::PopStyleColor(); }
}

static void tabShape() {
    if (handNote()) return;
    sectionTitle("Hızlı Karakter", "Tek tıkla birbirine bağlı oranları birlikte kaydırır.");
    stepRow("Daha sakin", "Daha alçak ve geniş", "Sportiflik", kSport);
    stepRow("Kabin önde", "Uzun kaput & kaslı kalça", "Muscle / GT", kMuscle);
    stepRow("Asfalt duruşu", "Yüksek arazi duruşu", "Arazi / Overland", kOff);
    stepRow("Daha kompakt", "Daha uzun", "Boyut", kSize);
    stepRow("Kabin kısa", "Kabin ferah", "Kabin", kCab);

    sectionTitle("Ana Proporsiyonlar", "Otomotiv altın oran zarfı içinde kilitli: tekerlek iz genişliği ve davlumbazlar otomatik uyum sağlar.");
    for (int p : {P_FRONT_OH, P_WHEELBASE, P_REAR_OH, P_WIDTH, P_ROOF, P_RIDE}) paramSlider(p);

    sectionTitle("Silüet Dönüşümü", "Aynı gövdeyi arkadan itiş uzun kaputlu GT'ye, dik sedana veya akıcı fastback'e dönüştür.");
    for (int p : {P_DASH_AXLE, P_ROOFLINE, P_RAKE, P_PLAN_TAPER}) paramSlider(p);
    if (gRuntimeBody) {
        sectionTitle("Karakter", "Köşeli seksenlerden yuvarlak hatlara: kesitler, çamurluk sırtları ve bel çizgisi.");
        for (int p : {P_BOX, P_FENDER_F, P_FENDER_R, P_BELT, P_DECK_LEN, P_NOSE_CURVE, P_TAIL_CURVE, P_CREASE, P_SWAGE, P_ARCH_SPREAD, P_ARCH_LIP, P_CPILLAR, P_DLO_KICK, P_NOSE_EDGE, P_FACE, P_HOOD_LINE, P_NOSE_DROP, P_CHIN, P_SIDE_INTAKE, P_SIDE_DEPTH}) paramSlider(p);
        paramChips(P_NOSE_FORM); paramChips(P_SIDE_FORM);
        dimensionPanel();
    }
}

static void tabWheels() {
    if (handNote()) return;
    sectionTitle("Jant", "12 farklı 3B jant; seçilen aracın lastik çapına ve kaliper derinliğine otomatik uyarlanır.");
    imageCards("wheels", kitWheelCount(*A.kit), A.wheelThumbs, A.spec.geti(P_WHEEL), 0.62f,
               [](int i) { return std::string(kitWheelName(*A.kit, i)); }, nullptr,
               [](int i) { pushUndo(); A.spec.seti(P_WHEEL, i); changed(); });
    paramSlider(P_WHEEL_SIZE); paramSlider(P_TRACK);
    if (gRuntimeBody) { paramSlider(P_TYRE_D); paramSlider(P_TYRE_W); }
    sectionTitle("Renk");
    paramChips(P_RIM_COLOR); paramChips(P_CALIPER);
}

static void tabColor() {
    sectionTitle("Boya");
    colorSwatches("paint", P_PAINT_R, 30 * A.ui);
    float c[3] = {A.spec.get(P_PAINT_R), A.spec.get(P_PAINT_G), A.spec.get(P_PAINT_B)};
    ImGui::SetNextItemWidth(-1);
    if (ImGui::ColorEdit3("##paint", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) {
        if (ImGui::IsItemActivated()) pushUndo();
        A.spec.set(P_PAINT_R, c[0]); A.spec.set(P_PAINT_G, c[1]); A.spec.set(P_PAINT_B, c[2]); changed();
    }
    ImGui::SameLine(); ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted("Özel renk"); ImGui::PopStyleColor();
    paramChips(P_FINISH);
    if (gRuntimeBody) {
        paramChips(P_TWOTONE);
        if (A.spec.geti(P_TWOTONE) == 1) colorSwatches("paint2", P_PAINT2_R, 26 * A.ui);
    }
    sectionTitle("Kaplama, süs, cam ve kabin");
    paramChips(P_BODY_TRIM);
    paramChips(P_BRIGHT);
    paramSlider(P_GLASS_TINT);
    if (gRuntimeBody) paramChips(P_CABIN);
    paramChips(P_INTERIOR);
}

static void tabAll() {
    sectionTitle("Tüm ayarlar", "Her ayar .vveh tarifinde tek bayt olarak saklanır.");
    std::vector<const char*> groups = {"Parçalar", "Oranlar", "Tekerlek", "Renk"};
    for (int i = P_REGION_FIRST; i < P_COUNT; ++i) {
        if (i >= P_REGION_END && !gRuntimeBody) break;
        bool have = false;
        for (const char* g : groups) if (!std::strcmp(g, paramInfo(i).group)) have = true;
        if (!have) groups.push_back(paramInfo(i).group);
    }
    for (const char* g : groups) {
        if (ImGui::CollapsingHeader(g, ImGuiTreeNodeFlags_DefaultOpen)) {
            for (int i = 0; i < P_COUNT; ++i) {
                if (std::strcmp(paramInfo(i).group, g) != 0) continue;
                if (paramInfo(i).enumCount < 0 && paramModSlot(i) < 0) continue;
                ImGui::PushID(i + 1000);
                renderParamControl(i);
                ImGui::PopID();
            }
        }
    }
}

static float gShotScroll = -1;   // screenshots: scroll the left panel
#include "far_sekmesi.inc"
static void syncDesignLamp() {
    LampSpec lamp; const std::vector<uint8_t>& worn = carLamp(A.spec);
    L.tmpl = A.spec.geti(P_HEADLAMP);
    if (L.tmpl >= lampTemplateCount() && !worn.empty() && loadLamp(worn.data(), worn.size(), lamp)) {
        lampSet(lamp);
        L.tmpl=-1;
    } else {
        if (L.tmpl >= lampTemplateCount()) L.tmpl=6;
        lampSet(lampTemplate(L.tmpl));
    }
}

static void leftPanel(float W, float H) {
    float pw = kLeftPanelW * A.ui, m = 14 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(m, m));
    ImGui::SetNextWindowSize(ImVec2(pw, H - 2 * m));
    ImGui::Begin("##left", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushFont(A.fHead, A.fHead->LegacySize * 1.25f);
    ImGui::TextUnformatted("VALTORRE");
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 7 * A.ui);
    ImGui::TextUnformatted("araç stüdyosu");
    ImGui::PopStyleColor();
    dl->AddLine(ImVec2(p.x, p.y - 4 * A.ui), ImVec2(p.x + 46 * A.ui, p.y - 4 * A.ui), col32(kAccent), 2 * A.ui);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##name", "Araç adı", A.spec.name, sizeof(A.spec.name))) {}
    // tabs
    static const char* tabs[] = {"Gövde", "Parçalar", "Bölgeler", "Oranlar", "Jant", "Renk", "Tümü", "Far"};
    {
        const int nt = 8;
        float avail = ImGui::GetContentRegionAvail().x;
        // widths follow the words, so no tab name is cut
        float sum = 0, tws[nt];
        for (int i = 0; i < nt; ++i) { tws[i] = ImGui::CalcTextSize(tabs[i]).x + 8 * A.ui; sum += tws[i]; }
        float k = (avail - (nt - 1) * 3 * A.ui) / sum;
        for (int i = 0; i < nt; ++i) {
            float tw = tws[i] * k;
            if (i) ImGui::SameLine(0, 3 * A.ui);
            bool sel = A.tab == i;
            ImGui::PushStyleColor(ImGuiCol_Button, sel ? ImVec4(1, 1, 1, 0.13f) : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, sel ? kInk : kMuted);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 7 * A.ui));
            if (ImGui::Button(tabs[i], ImVec2(tw, 0))) A.tab = i;
            ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            if (sel) dl->AddLine(ImVec2(a.x + 6 * A.ui, b.y), ImVec2(b.x - 6 * A.ui, b.y), col32(kAccent), 2 * A.ui);
            ImGui::PopStyleVar(); ImGui::PopStyleColor(2);
        }
    }
    ImGui::Separator();
    ImGui::BeginChild("##scroll", ImVec2(0, 0), 0, 0);
    if (gShotScroll >= 0) ImGui::SetScrollY(gShotScroll * A.ui);
    A.editingSlider = false;
    switch (A.tab) {
    case 0: tabStart(); break;
    case 1: tabParts(); break;
    case 2: tabRegions(); break;
    case 3: tabShape(); break;
    case 4: tabWheels(); break;
    case 5: tabColor(); break;
    case kTabLamp: tabLamp(); break;
    default: tabAll(); break;
    }
    ImGui::Dummy(ImVec2(0, 20 * A.ui));
    ImGui::EndChild();
    ImGui::End();
    (void)W;
}

// The car on screen is driven into something; any change of the car makes it whole again.
static void crashSection() {
    ImGui::Dummy(ImVec2(0, 4 * A.ui));
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Çarpma denemesi"); ImGui::PopFont();
    ImGui::SetNextItemWidth(-1); ImGui::Combo("##neye", &gCrash.kind, kCrashTestName, CT_COUNT);
    ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##hiz", &gCrash.kmh, 5, 100, "%.0f km/s", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Çarpma hızı. Gerçek testler: duvar 50-56, yarım önden 64, yandan direk 32 km/s");
    static const char* const kPlace[CT_COUNT] = {nullptr, "yer %.0f", "yer %.0f", "yer %.0f", "yer %.0f", nullptr, nullptr}; const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (gCrash.kind != CT_ROOF) { ImGui::SetNextItemWidth(kPlace[gCrash.kind] ? half : -1); ImGui::SliderFloat("##aci", &gCrash.angle, -50, 50, "açı %.0f°", ImGuiSliderFlags_AlwaysClamp); if (ImGui::IsItemHovered()) ImGui::SetTooltip("0: tam karşıdan. Duvar o kadar çapraz durur, direğe ve öbür arabaya o kadar çapraz vurulur"); }
    if (kPlace[gCrash.kind]) { float at = gCrash.place * 100; ImGui::SameLine(); ImGui::SetNextItemWidth(-1); if (ImGui::SliderFloat("##yer", &at, -100, 100, kPlace[gCrash.kind], ImGuiSliderFlags_AlwaysClamp)) gCrash.place = at * .01f; if (ImGui::IsItemHovered()) ImGui::SetTooltip(gCrash.kind == CT_SIDE_POLE || gCrash.kind == CT_SIDE_CAR ? "Yanın neresinden çarptığı. 0: testteki yer, artı: öne doğru, eksi: arkaya doğru" : "Burnun neresinden çarptığı. 0: testteki yer, artı: arabanın soluna doğru, eksi: sağına doğru"); }
    ImGui::Checkbox("Her çarpma farklı", &gCrash.vary); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Açık: onarılan her araba başka türlü kırılır.\nKapalı: aynı numara, aynı çarpma, aynı hasar");
    ImGui::SameLine(); ImGui::SetNextItemWidth(-1); if (ImGui::InputInt("##no", &gCrash.number, 1, 100)) { gCrash.number = std::clamp(gCrash.number, 1, 9999); gCrash.vary = false; }
    const bool wait = gCrash.busy(), ready = A.kit && !A.dirty && gExplode <= 0 && (A.sync || gShownSerial == gSerial) && A.shownLod == std::max(0, gForceLod);
    const float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ImGui::BeginDisabled(wait || !ready);
    if (ImGui::Button(wait ? "Hesaplanıyor" : gCrash.active() ? "Bir daha çarp" : "Çarp", ImVec2(hw, 0))) { gDrive.stop(A.R); A.rs.brake = false; gCrash.hit(A.kit, A.spec, A.mesh, A.shownLod); }
    ImGui::EndDisabled(); ImGui::SameLine();
    ImGui::BeginDisabled(wait || !gCrash.active()); if (ImGui::Button("Onar", ImVec2(hw, 0))) A.dirty = true; ImGui::EndDisabled();
    if (gCrash.active()) { ImGui::BeginDisabled(wait); if (ImGui::Button("Sarsıp sallandır", ImVec2(-1, 0))) gCrash.shake(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Kablosundan sarkan far, sürünen tampon, menteşesinde kalan kapak sallanır"); ImGui::EndDisabled(); }
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); for (auto& l : gCrash.report()) ImGui::TextWrapped("%s", l.c_str()); ImGui::PopStyleColor();
    static std::vector<std::string> seen; if (seen != gCrash.report()) { seen = gCrash.report(); if (!seen.empty()) ImGui::SetScrollHereY(1); }      // a low window: what came of it scrolls into view
}

// What the car is made of and does on the road; the car at work on the spot.
static void driveSection() {
    ImGui::Dummy(ImVec2(0, 4 * A.ui));
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Sürüş"); ImGui::PopFont();
    const bool calm = A.kit && !A.dirty && (A.sync || gShownSerial == gSerial) && !ImGui::IsMouseDown(0) && now() - A.lastEdit > .8; if (calm) gDrive.measure(A.kit, A.spec);
    if (!gDrive.known()) { ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted("Hesaplanıyor"); ImGui::PopStyleColor(); return; }
    const DriveSpec& d = gDrive.spec(); const DriveReport& o = gDrive.report(); const bool ev = d.engine.type == EngineType::Electric; char b[240];
    // torque and power over the engine speed
    const ImVec2 at = ImGui::GetCursorScreenPos(); const float w = ImGui::GetContentRegionAvail().x, h = 76 * A.ui; ImDrawList* L = ImGui::GetWindowDrawList(); L->AddRectFilled(at, ImVec2(at.x + w, at.y + h), IM_COL32(255, 255, 255, 8), 6 * A.ui);
    if (d.engine.full.size() > 1) { const float r0 = d.engine.full.front().rpm, r1 = std::max(r0 + 1, d.engine.full.back().rpm); float most = 1, kw = 1; for (auto& p : d.engine.full) { most = std::max(most, p.Nm); kw = std::max(kw, p.Nm * p.rpm / 9549.3f); } const float pad = 7 * A.ui; std::vector<ImVec2> a, c; for (int i = 0; i <= 64; ++i) { const float r = r0 + (r1 - r0) * i / 64, q = d.engine.torque(r), x = at.x + pad + (w - 2 * pad) * i / 64; a.push_back(ImVec2(x, at.y + h - pad - (h - 2 * pad) * q / most)); c.push_back(ImVec2(x, at.y + h - pad - (h - 2 * pad) * q * r / 9549.3f / kw)); } L->AddPolyline(a.data(), int(a.size()), ImGui::GetColorU32(kAccent), 0, 2 * A.ui); L->AddPolyline(c.data(), int(c.size()), IM_COL32(225, 228, 235, 210), 0, 2 * A.ui); }
    ImGui::Dummy(ImVec2(w, h)); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Turuncu: tork, beyaz: güç, devire göre. En yüksek devir %.0f", d.engine.redline);
    float Nm = 0; for (auto& p : d.engine.full) Nm = std::max(Nm, p.Nm);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    if (ev) std::snprintf(b, sizeof b, "%s, %.0f kW, %.0f Nm, %s, %.0f kg", engineTypeName(d.engine.type), d.engine.power(), Nm, drivenName(d.driven), d.mass); else std::snprintf(b, sizeof b, "%.1f litre %s%s, %.0f kW, %.0f Nm, %d vites, %s, %.0f kg", d.engine.litres, engineTypeName(d.engine.type), d.engine.breath == Breath::Turbo ? " turbo" : d.engine.breath == Breath::Diesel ? " dizel" : "", d.engine.power(), Nm, int(d.gearbox.ratio.size()), drivenName(d.driven), d.mass); ImGui::TextWrapped("%s", b);
    std::snprintf(b, sizeof b, "0-100 km/s %.1f sn, son hız %.0f km/s, 100'den duruş %.0f m, viraj %.2f g, 100 km'de %.1f %s", o.to100, o.top, o.stop, o.corner, o.litres, ev ? "kWh" : "litre"); ImGui::TextWrapped("%s", b);
    std::snprintf(b, sizeof b, "Süspansiyon önde %s, arkada %s", suspensionName(d.axle[0].type), suspensionName(d.axle[1].type)); ImGui::TextWrapped("%s", b); ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Değerler arabanın sınıfına göre tahmin, ölçülmüş gerçek bir araba değil");
    const bool can = calm && gExplode <= 0 && !gCrash.active() && !gCrash.busy(); const float hw = (w - ImGui::GetStyle().ItemSpacing.x) * .5f;
    ImGui::SetNextItemWidth(-1); ImGui::BeginDisabled(gDrive.active()); ImGui::Combo("##surus", &gDrive.test, kDriveTestName, DT_COUNT); ImGui::EndDisabled();
    ImGui::BeginDisabled(!can); if (ImGui::Button("Sür", ImVec2(hw, 0))) gDrive.start(A.mesh); ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Araba olduğu yerde, silindir üzerindeymiş gibi çalışır");
    ImGui::SameLine(); ImGui::BeginDisabled(!gDrive.active()); if (ImGui::Button("Durdur", ImVec2(hw, 0))) { gDrive.stop(A.R); A.rs.brake = false; } ImGui::EndDisabled();
    if (gDrive.active()) { ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextWrapped("%s", gDrive.line().c_str()); ImGui::PopStyleColor(); }
}

static void rightPanel(float W, float H) {
    float pw = kRightPanelW * A.ui, m = 14 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(W - pw - m, m));
    ImGui::SetNextWindowSize(ImVec2(pw, 0)); ImGui::SetNextWindowSizeConstraints(ImVec2(pw, 0), ImVec2(pw, H - 2 * m));
    ImGui::Begin("##right", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    if (A.tab == kTabLamp) { rightPanelLamp(); ImGui::End(); return; }
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Oyuna aktar"); ImGui::PopFont();
    auto vv = saveSpec(A.spec);
    ImGui::PushFont(A.fHead, A.fHead->LegacySize * 1.9f);
    ImGui::TextColored(kAccent, "%zu", vv.size());
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 14 * A.ui);
    ImGui::TextUnformatted("bayt");
    int modTotal = 0;
    for (int s = 0; s < MS_COUNT; ++s) modTotal += kitModCount(*A.kit, s);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("Bu aracın tarifi (.vveh): gövde, modüler parçalar, oranlar, jant ve renkler. Oyun aracı yükleme anında ortak kütüphaneden kurar.");
    ImGui::TextWrapped("Ortak kütüphane: %s, %d gövde, %d jant, %d modüler parça, 4 LOD.", fmtBytes(kitByteSize(*A.kit)).c_str(), kitBodyCount(*A.kit), kitWheelCount(*A.kit), modTotal);
    ImGui::PopStyleColor();
    if (ImGui::BeginTable("lods", 3, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("LOD"); ImGui::TableSetupColumn("Üçgen"); ImGui::TableSetupColumn("Kurulum");
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted("LOD"); ImGui::TableNextColumn(); ImGui::TextUnformatted("Üçgen"); ImGui::TableNextColumn(); ImGui::TextUnformatted("Kurulum");
        ImGui::PopStyleColor();
        for (int l = 0; l < 4; ++l) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::Text("%d", l);
            ImGui::TableNextColumn();
            if (A.lodTris[l]) ImGui::Text("%zu", A.lodTris[l]); else ImGui::TextDisabled("...");
            ImGui::TableNextColumn();
            if (A.lodTris[l]) ImGui::Text("%.0f ms", A.lodMs[l]); else ImGui::TextDisabled("...");
        }
        ImGui::EndTable();
    }
    if (A.vmeshBytes) {
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TextWrapped("Kütüphanesiz motorlar için: pişmiş mesh %s, glTF %s.", fmtBytes(A.vmeshBytes).c_str(), fmtBytes(A.glbBytes).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Dummy(ImVec2(0, 4 * A.ui));
    ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.58f, 0.34f, 1));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.06f, 0.05f, 1));
    if (ImGui::Button("Kaydet (.vveh)", ImVec2(-1, 36 * A.ui))) exportVveh();
    ImGui::PopStyleColor(3);
    float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button("Pişmiş mesh", ImVec2(hw, 0))) exportVmesh();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Çekirdeği kullanmayan motorlar için hazır mesh (.vmesh)");
    ImGui::SameLine();
    if (ImGui::Button("Blender (.glb)", ImVec2(hw, 0))) exportGlb();
    if (ImGui::Button("Klasörü aç", ImVec2(-1, 0))) { makeDir(A.outDir); openFolder(A.outDir); }
    driveSection();
    crashSection();
    if (!A.saved.empty()) {
        ImGui::Dummy(ImVec2(0, 4 * A.ui));
        ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Kayıtlı araçlar"); ImGui::PopFont();
        ImGui::BeginChild("##saved", ImVec2(0, std::min(180.f * A.ui, (A.saved.size() * 30.f + 8) * A.ui)), 0);
        for (auto& f : A.saved) if (ImGui::Selectable(f.c_str())) loadFile(f);
        ImGui::EndChild();
    }
    ImGui::End();
    (void)H;
}

static void bottomBar(float W, float H) {
    float left = kLeftPanelW * A.ui + 28 * A.ui, right = kRightPanelW * A.ui + 28 * A.ui;
    float bw = W - left - right;
    ImGui::SetNextWindowPos(ImVec2(left + bw * 0.5f, H - 14 * A.ui), 0, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(0, 0));
    ImGui::Begin("##bottom", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    static const char* envs[] = {"Stüdyo", "Açık hava", "Gece", "Yol"};      // the road is the scanned one; the drawn one stands in while the .vkit has none
    const float room = bw - 2 * ImGui::GetStyle().WindowPadding.x;      // between the two panels; what does not fit there goes on a new row
    auto beside = [&](const char* n, float gap) { const float w = ImGui::CalcTextSize(n).x + 2 * ImGui::GetStyle().FramePadding.x; if (ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x - ImGui::GetStyle().WindowPadding.x + gap * A.ui + w <= room) ImGui::SameLine(0, gap * A.ui); };
    int e = std::min(A.rs.env, 3);
    if (chips("env", envs, 4, &e)) A.rs.env = e == 3 ? 4 : e;
    float gap = 24;
    auto toggle = [&](const char* n, bool* v) {
        beside(n, gap); gap = 6;
        const bool active = *v;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, kAccentDim);
        if (ImGui::Button(n)) *v = !*v;
        if (active) ImGui::PopStyleColor();
    };
    toggle("Farlar", &A.rs.lightsOn);
    toggle("Fren", &A.rs.brake);
    bool d = A.doorGoal > 0.5f, h = A.hoodGoal > 0.5f, t = A.trunkGoal > 0.5f;
    toggle("Kapılar", &d); toggle("Kaput", &h); toggle("Bagaj", &t);
    A.doorGoal = d ? 1.f : 0.f; A.hoodGoal = h ? 1.f : 0.f; A.trunkGoal = t ? 1.f : 0.f;
    toggle("Döndür", &A.turntable);
    toggle("Gerçek ışık", &A.path.on); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Resmi ışın ışın hesaplar: yansıma, gölge ve farların içi gerçektir.\nKamera durunca birkaç saniyede netleşir.");
    beside("Yaşanmışlık: kullanılmış", gap); ImGui::SetNextItemWidth(196 * A.ui); ImGui::SliderFloat("##yas", &A.rs.life, 0.f, 1.f, A.rs.life < .02f ? "Yaşanmışlık: yok" : A.rs.life < .45f ? "Yaşanmışlık: kullanılmış" : A.rs.life < .8f ? "Yaşanmışlık: tozlu" : "Yaşanmışlık: kirli", ImGuiSliderFlags_NoInput); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toz, yol çamuru, fren tozu, taş izleri ve cila çizikleri.\nCam yalnız sileceğin değdiği yerde temizdir.");
    beside("Çamur: kalın kabuk", gap); ImGui::SetNextItemWidth(150 * A.ui); ImGui::SliderFloat("##camur", &gMud.amount, 0.f, 1.f, gMud.amount < .02f ? "Çamur: yok" : gMud.amount < .4f ? "Çamur: sıçramış" : gMud.amount < .75f ? "Çamur: kalın" : "Çamur: kabuk bağlamış", ImGuiSliderFlags_NoInput); if (ImGui::IsItemDeactivatedAfterEdit()) { if (gMud.amount < .02f) gMud.amount = 0; else if (A.rs.life < .35f) A.rs.life = .35f; changed(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Kalınlığı olan çamur: tekerin savurduğu yerde kabuk bağlar,\nkenarı gölge düşürür, kapıyla açılır, çarpmada sacla bükülür.");
    if (A.rs.env == 4) { bool back = A.rs.roadTurn > .25f; toggle("Güneş arkada", &back); A.rs.roadTurn = back ? .5f : 0.f; }      // the front is lit as the place was scanned; this shows the tail in the same light
    gap = 24;
    struct CamP { const char* n; float yaw, pitch, dist; };
    static const CamP cams[] = {{"Ön ¾", 0.78f, 0.14f, 7.6f}, {"Yan", 1.5708f, 0.05f, 8.6f}, {"Arka ¾", -2.35f, 0.16f, 7.6f}, {"Üst", 0.6f, 1.2f, 8.5f}};
    for (auto& c : cams) {
        beside(c.n, gap); gap = 6;
        if (ImGui::Button(c.n)) {
            A.seat = false;
            A.camGoal.yaw = c.yaw; A.camGoal.pitch = c.pitch;
            if (A.tab != kTabLamp) A.camGoal.dist = c.dist;   // the lamp keeps its own distance
        }
    }
    if (A.tab != kTabLamp) { toggle("Sürücü", &A.seat); if (A.seat) A.turntable = false; }
    beside("Fotoğraf", 18);
    if (ImGui::Button("Fotoğraf")) takePhoto();
    ImGui::End();
}

static void topBar(float W) {
    float left = kLeftPanelW * A.ui + 28 * A.ui, right = kRightPanelW * A.ui + 28 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(left + (W - left - right) * 0.5f, 14 * A.ui), 0, ImVec2(0.5f, 0));
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::Begin("##top", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    if (A.tab != kTabLamp) {
        ImGui::BeginDisabled(A.undo.empty());
        if (ImGui::Button("Geri al")) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); A.design = -1; syncDesignLamp(); changed(); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(A.redo.empty());
        if (ImGui::Button("Yinele")) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); A.design = -1; syncDesignLamp(); changed(); }
        ImGui::EndDisabled();
        ImGui::SameLine(0, 14 * A.ui);
    }
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4 * A.ui);
    if (A.tab == kTabLamp) ImGui::Text("Far: %s · %.0f ms", L.spec.name, L.ms);
    else if (A.dirty || gPendingLod >= 0) ImGui::Text("%s · Hazırlanıyor…", A.spec.name);
    else if (pathShown()) ImGui::Text("%s · gerçek ışık, %d geçiş%s", A.spec.name, A.path.passes(), A.path.passes() ? "" : " (hazırlanıyor)");
    else ImGui::Text("%s · %.0f ms · %zu üçgen", A.spec.name, A.genMs, A.mesh.triangleCount());
    ImGui::PopStyleColor();
    ImGui::End();
    if (now() - A.toastT < 3.0) {
        float a = float(std::min(1.0, (3.0 - (now() - A.toastT)) * 2.0));
        ImGui::SetNextWindowPos(ImVec2(left + (W - left - right) * 0.5f, 64 * A.ui), 0, ImVec2(0.5f, 0));
        ImGui::SetNextWindowBgAlpha(0.85f * a);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a);
        ImGui::Begin("##toast", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
        ImGui::TextUnformatted(A.toast.c_str());
        ImGui::End();
        ImGui::PopStyleVar();
    }
}

// ------------------------------------------------------------------ picking
static int pickRegion(float px, float py, float W, float H) {
    float o[3], d[3];
    cameraRay(A.cam, W, H, px, py, o, d);
    float best = 1e9f; int region = -1;
    auto test = [&](const Part& p, bool mir, const float* off) {
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            float v[3][3];
            for (int k = 0; k < 3; ++k) {
                const float* q = p.verts[p.indices[i + k]].pos;
                v[k][0] = (mir ? -q[0] : q[0]) + (off ? off[0] : 0); v[k][1] = q[1] + (off ? off[1] : 0); v[k][2] = q[2] + (off ? off[2] : 0);
            }
            float e1[3] = {v[1][0] - v[0][0], v[1][1] - v[0][1], v[1][2] - v[0][2]}, e2[3] = {v[2][0] - v[0][0], v[2][1] - v[0][1], v[2][2] - v[0][2]};
            float pv[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
            float det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
            if (std::fabs(det) < 1e-12f) continue;
            float inv = 1.f / det, tv[3] = {o[0] - v[0][0], o[1] - v[0][1], o[2] - v[0][2]};
            float u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * inv;
            if (u < 0 || u > 1) continue;
            float qv[3] = {tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0]};
            float w = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) * inv;
            if (w < 0 || u + w > 1) continue;
            float t = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * inv;
            if (t > 1e-3f && t < best) { best = t; region = int(p.verts[p.indices[i]].uv[1] + 0.5f); }
        }
    };
    for (auto& p : A.mesh.parts) test(p, false, nullptr);
    for (int k = 0; k < 4; ++k)
        for (auto& p : (A.mesh.wheels[k].front || A.mesh.wheelRear.empty()) ? A.mesh.wheel : A.mesh.wheelRear) test(p, A.mesh.wheels[k].leftSide, A.mesh.wheels[k].pos);
    return region;
}

// ------------------------------------------------------------------ main
// --explode: the damage output (vk_damage) made visible: pieces moved away from the shell, windows in shards
static void explodeMesh(VehicleMesh& m, float t) {
    auto D = buildDamage(m);
    std::vector<std::array<float, 3>> off(m.parts.size(), {0.f, 0.f, 0.f});
    for (auto& q : D) if (q.parent >= 0) {
        float d[3] = {q.center[0] * 0.9f, std::max(0.f, q.center[1] - 0.55f) * 0.9f, q.center[2] * 0.30f};
        if (q.wheel >= 0) { for (int c = 0; c < 3; ++c) m.wheels[q.wheel].pos[c] += d[c] * t * 0.8f; continue; }
        for (int i : q.parts) for (size_t c = 0; c < 3; ++c) off[size_t(i)][c] = d[c] * t;
    }
    // The preview batches shards by material. The engine keeps their individual hulls.
    Part glass;
    glass.name = "Fracture_Preview";
    auto panes = findPanes(m);
    for (auto& g : panes) {
        ShatterOptions so; so.hasImpact = true; for (int c = 0; c < 3; ++c) so.impact[c] = g.center[c];
        for (auto& x : shatterPane(m, g, so)) {
            for (size_t c = 0; c < 3; ++c) { float k = off[size_t(g.part)][c] + (x.center[c] - g.center[c]) * 0.35f * t + (c == 0 ? 0.25f * x.center[0] * t : c == 1 ? 0.10f * t : 0.f); for (auto& v : x.mesh.verts) v.pos[c] += k; }
            const uint32_t base = uint32_t(glass.verts.size());
            glass.verts.insert(glass.verts.end(), x.mesh.verts.begin(), x.mesh.verts.end());
            for (const auto& sm : x.mesh.submeshes) {
                if (glass.submeshes.empty() || glass.submeshes.back().material != sm.material)
                    glass.submeshes.push_back({sm.material, uint32_t(glass.indices.size()), 0});
                for (uint32_t j = 0; j < sm.indexCount; ++j)
                    glass.indices.push_back(base + x.mesh.indices[sm.firstIndex + j]);
                glass.submeshes.back().indexCount += sm.indexCount;
            }
        }
    }
    for (auto& g : panes) removePane(m, g);
    for (size_t i = 0; i < off.size(); ++i) for (auto& v : m.parts[i].verts) for (size_t c = 0; c < 3; ++c) v.pos[c] += off[i][c];
    if (!glass.indices.empty()) m.parts.push_back(std::move(glass));
}


static void regenerateIfNeeded() {
    if (gCrash.active() || gCrash.busy()) {      // a wreck stays until the car is changed or repaired
        if (!A.dirty && A.tab != kTabLamp) return;
        gCrash.clear(); A.dirty = true; A.shownLod = -1;
    }
    if (A.tab == kTabLamp) {   // the lamp workshop owns the view
        if (!L.shown) { L.carCam = A.camGoal; if (L.built) lampCamera(false); }
        lampUpdate();
        return;
    }
    if (L.shown) { L.shown = false; A.dirty = true; A.shownLod = -1; A.camGoal = L.carCam; }
    bool dragging = A.editingSlider;
    int want = gForceLod >= 0 ? gForceLod : dragging ? 3 : 0;
    // generated bodies: during a drag every frame bends the body generated for the spec from before the drag
    static Spec settled = A.spec;
    static bool haveSettled = false;
    if (!dragging || !haveSettled) { settled = A.spec; haveSettled = true; }
    const Spec* base = (gRuntimeBody && dragging) ? &settled : nullptr;
    if (A.sync) {
        if (!A.dirty && A.shownLod <= want) return;
        GenOptions o; o.lod = want; o.runtimeBody = gRuntimeBody;
        auto t0 = std::chrono::high_resolution_clock::now();
        std::string lampErr; o.lampError = &lampErr;
        A.mesh = assemble(*A.kit, A.spec, o);
        if (gMud.amount > 0) { MudOptions w = gMud; w.lod = want; layMud(A.mesh, w); }
        if (gExplode > 0) explodeMesh(A.mesh, gExplode);
        if (!lampErr.empty()) say("Far takılamadı: " + lampErr);
        A.genMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        if (A.region >= 0) markRegion(A.mesh, A.region);
        A.R.setVehicle(A.mesh); gDrive.drop(); ++A.stamp; A.path.drop();
        A.shownLod = want;
        A.dirty = false;
        return;
    }
    // send the newest state; a finer LOD is asked for once the slider is let go
    if (A.dirty || ((A.shownLod > want || gPendingLod > want) && gPendingLod != want)) {
        gBuild.submit(A.spec, want, ++gSerial, base);
        gPendingLod = want;
        A.dirty = false;
    }
    // show whatever finished, as long as it is newer than what is on screen
    bool got = false;
    {
        std::lock_guard<std::mutex> g(gBuild.m);
        if (gBuild.hasRes && gBuild.resSerial > gShownSerial) {
            std::swap(A.mesh, gBuild.res);
            gBuild.hasRes = false;
            gShownSerial = gBuild.resSerial;
            A.shownLod = gBuild.resLod;
            A.genMs = gBuild.resMs;
            A.lastLatency = now() - gBuild.resTime;
            if (!gBuild.resErr.empty()) say("Far takılamadı: " + gBuild.resErr);
            got = true;
        }
    }
    if (got) {
        if (A.region >= 0) markRegion(A.mesh, A.region);
        A.R.setVehicle(A.mesh); gDrive.drop(); ++A.stamp; A.path.drop();
        if (gShownSerial == gSerial) gPendingLod = -1;
    }
}
static void updateStats() {
    if (!A.sync) {
        {
            std::lock_guard<std::mutex> g(gStats.m);
            if (gStats.hasRes && gStats.resGen == gStats.gen.load()) {
                std::memcpy(A.lodTris, gStats.tris, sizeof(A.lodTris)); std::memcpy(A.lodMs, gStats.ms, sizeof(A.lodMs));
                A.vmeshBytes = gStats.vmesh; A.glbBytes = gStats.glb; gStats.hasRes = false;
            }
        }
        if (!A.statsDirty || now() - A.lastEdit < 0.6 || A.editingSlider || gShownSerial != gSerial) return;
        A.statsDirty = false;
        gStats.submit(A.spec);
        return;
    }
    if (!A.statsDirty || now() - A.lastEdit < 0.8 || A.editingSlider) return;
    A.statsDirty = false;
    for (int l = 0; l < 4; ++l) {
        GenOptions o; o.lod = l; o.runtimeBody = gRuntimeBody;
        auto t0 = std::chrono::high_resolution_clock::now();
        auto m = assemble(*A.kit, A.spec, o);
        A.lodMs[l] = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        A.lodTris[l] = m.triangleCount();
        if (l == 0) { A.vmeshBytes = bakeVMesh(m).size(); A.glbBytes = buildGLB(m).size(); }
    }
}

// On a cache miss generate the bodies once and use a shared baked donor for wheel cards.
static void loadThumbnails(uint32_t kitKey) {
    constexpr int width = 400, bodyH = 225, wheelH = 248;
    const int bodies = gRuntimeBody ? designCount() : kitBodyCount(*A.kit), wheels = kitWheelCount(*A.kit);
    if (gRuntimeBody) for (int i = 0; i < bodies; ++i) { const uint64_t m = drawnMark(designSpec(*A.kit, i)); kitKey = (kitKey ^ uint32_t(m ^ (m >> 32))) * 16777619u; }      // a design drawn anew gets a new picture
    if (gRuntimeBody) for (int h = 1; h < handCount(); ++h) { Spec s; handSpec(h, s); const uint64_t m = drawnMark(s) + uint64_t(h); kitKey = (kitKey ^ uint32_t(m ^ (m >> 32))) * 16777619u; }
    const std::string file = A.outDir + (gRuntimeBody ? "/thumb-gen-v5-" : "/thumb-kit-v1-") +
                             std::to_string(kitKey) + ".rgba";
    std::vector<uint8_t> data;
    const int hands = gRuntimeBody ? handCount() - 1 : 0;
    const size_t bytes = size_t(width) * 4 * (bodyH * (bodies + hands) + wheelH * wheels);
    if (readFile(file, data) && data.size() == bytes) {
        const uint8_t* ptr = data.data();
        for (int i = 0; i < hands + bodies + wheels; ++i) {
            const int h = i < hands + bodies ? bodyH : wheelH;
            unsigned tex;
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, ptr);
            (i < hands ? A.handThumbs : i < hands + bodies ? A.thumbs : A.wheelThumbs).push_back(tex);
            ptr += size_t(width) * h * 4;
        }
        return;
    }
    data.resize(bytes);
    uint8_t* ptr = data.data();
    Camera tc; tc.yaw = 0.80f; tc.pitch = 0.10f; tc.dist = 8.4f; tc.fov = 30.f; tc.target[1] = 0.62f;
    GenOptions o; o.lod = 2; o.runtimeBody = gRuntimeBody;
    Camera hc = tc; hc.fov = 22.f;
    for (int h = 0; h < hands; ++h) { Spec s; handSpec(h + 1, s); auto m = assemble(*A.kit, s, o); A.handThumbs.push_back(A.R.renderThumbnail(m, width, bodyH, hc, 0, ptr)); ptr += size_t(width) * bodyH * 4; }
    const int lanes = std::max(1, std::min(8, int(std::thread::hardware_concurrency()) - 1));
    for (int i = 0; i < bodies; i += lanes) {      // built side by side, drawn one after the other
        std::vector<VehicleMesh> m(size_t(std::min(lanes, bodies - i))); std::vector<std::thread> th;
        for (size_t k = 0; k < m.size(); ++k) th.emplace_back([&, k] { m[k] = assemble(*A.kit, gRuntimeBody ? designSpec(*A.kit, i + int(k)) : factorySpec(*A.kit, i + int(k)), o); });
        for (auto& t : th) t.join();
        for (auto& q : m) { A.thumbs.push_back(A.R.renderThumbnail(q, width, 225, tc, 0, ptr)); ptr += width * 225 * 4; }
        glfwPollEvents();
    }
    o.runtimeBody = false;
    Spec ws = factorySpec(*A.kit, std::min(3, kitBodyCount(*A.kit) - 1));
    ws.set(P_PAINT_R, 0.30f); ws.set(P_PAINT_G, 0.31f); ws.set(P_PAINT_B, 0.32f);
    for (int w = 0; w < kitWheelCount(*A.kit); ++w) {
        ws.seti(P_WHEEL, w);
        auto m = assemble(*A.kit, ws, o);
        Camera wc; wc.yaw = 1.5708f; wc.pitch = 0.02f; wc.dist = 1.75f; wc.fov = 30.f;
        wc.target[0] = m.wheels[0].pos[0]; wc.target[1] = m.wheels[0].pos[1]; wc.target[2] = m.wheels[0].pos[2];
        A.wheelThumbs.push_back(A.R.renderThumbnail(m, width, 248, wc, 0, ptr));
        ptr += width * 248 * 4;
        glfwPollEvents();
    }
    writeFile(file, data.data(), bytes);
}

int main(int argc, char** argv) {
    std::vector<std::string> shotSets;
    std::string shotPath, vvehPath;
    std::string shotViews;   // --views frsnbt: several angles from one build, written as <shot>_<letter>.png
    size_t shotView = 0;
    int shotFrames = 8, shotTab = -1, shotPreset = -1, W0 = 1600, H0 = 900, pathWait = 0;
    bool selfTest = false, noUI = false, customCam = false, seeded = false;
    int benchFrames = 0;   // --bench N: drag two sliders for N frames, report frame times and edit-to-screen delay
    float cliYaw = 0.80f, cliPitch = 0.13f, cliDist = 8.4f; float cliTarget[3] = {0, -1, 0};
    int shotLamp = -1, shotLampSeed = -1; float shotYaw = -100.f; bool shotLampFit = false;
    std::string crashes, drives; bool held = false;      // held: the picture is of one moment of the drive
    int shotLampFinish = -1, shotLampTint = -1, cliHand = -1;
    A.rs.env = 4;            // the car is met out on the road; the studio is one press away
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shotPath = argv[++i];
        else if (a == "--vveh" && i + 1 < argc) vvehPath = argv[++i];
        else if (a == "--tab" && i + 1 < argc) shotTab = std::atoi(argv[++i]);
        else if (a == "--preset" && i + 1 < argc) shotPreset = std::atoi(argv[++i]);
        else if (a == "--size" && i + 2 < argc) { W0 = std::atoi(argv[++i]); H0 = std::atoi(argv[++i]); }
        else if (a == "--env" && i + 1 < argc) A.rs.env = std::atoi(argv[++i]);
        else if (a == "--yaw" && i + 1 < argc) { cliYaw = shotYaw = float(std::atof(argv[++i])); customCam = true; }
        else if (a == "--pitch" && i + 1 < argc) { cliPitch = float(std::atof(argv[++i])); customCam = true; }
        else if (a == "--dist" && i + 1 < argc) { cliDist = float(std::atof(argv[++i])); customCam = true; }
        else if (a == "--target" && i + 3 < argc) { for (float& c : cliTarget) c = float(std::atof(argv[++i])); customCam = true; }
        else if (a == "--views" && i + 1 < argc) shotViews = argv[++i];
        else if (a == "--lights") A.rs.lightsOn = true;
        else if (a == "--surucu") A.seat = true;      // the picture from the driver's seat
        else if (a == "--lod" && i + 1 < argc) gForceLod = std::max(0, std::min(3, std::atoi(argv[++i])));
        else if (a == "--brake") A.rs.brake = true;
        else if (a == "--reverse") A.rs.reverse = true;
        else if (a == "--hazards") A.rs.hazards = true;
        else if (a == "--el" && i + 1 < argc) cliHand = std::atoi(argv[++i]);      // a car drawn by hand
        else if (a == "--zebra") A.rs.zebra = true;
        else if (a == "--camur" && i + 1 < argc) gMud.amount = float(std::atof(argv[++i]));      // mud that stands on the car, 0..1
        else if (a == "--yas" && i + 1 < argc) A.rs.life = float(std::atof(argv[++i]));      // dust and wear, 0..1
        else if (a == "--design" && i+1<argc) A.design=std::atoi(argv[++i]);
        else if (a == "--seed" && i+1<argc) { seeded=true; A.randSeed=uint32_t(std::strtoul(argv[++i],nullptr,10)); }
        else if (a == "--doors" && i + 1 < argc) A.doorGoal = float(std::atof(argv[++i]));
        else if (a == "--hood" && i + 1 < argc) A.hoodGoal = float(std::atof(argv[++i]));
        else if (a == "--trunk" && i + 1 < argc) A.trunkGoal = float(std::atof(argv[++i]));
        else if (a == "--explode" && i + 1 < argc) gExplode = float(std::atof(argv[++i]));
        else if (a == "--carp" && i + 1 < argc) crashes = argv[++i];      // --carp on:50,yandirek:32 : what the car on the picture has been through; kind:km/h:angle:place
        else if (a == "--surus" && i + 1 < argc) drives = argv[++i];      // --surus fren:1.2 : the car on the picture 1.2 s into that drive (kalkis, fren, viraj, slalom, yay, kumanda)
        else if (a == "--carpno" && i + 1 < argc) gCrash.number = std::max(1, std::atoi(argv[++i]));      // the number of that wreck
        else if (a == "--noui") noUI = true;
        else if (a == "--gercek" && i + 1 < argc) pathWait = std::max(1, std::atoi(argv[++i]));      // the traced picture after so many passes
        else if (a == "--selftest") { selfTest = true; shotPath = "selftest"; }
        else if (a == "--gen") gRuntimeBody = true;
        else if (a == "--kit") gRuntimeBody = false;
        else if (a == "--bench" && i + 1 < argc) benchFrames = std::atoi(argv[++i]);
        else if (a == "--region" && i + 1 < argc) { A.region = std::atoi(argv[++i]); A.regionScroll = true; }
        else if (a == "--set" && i + 1 < argc) shotSets.push_back(argv[++i]);
        else if (a == "--far" && i + 1 < argc) shotLamp = std::atoi(argv[++i]);
        else if (a == "--far-seed" && i + 1 < argc) shotLampSeed = std::atoi(argv[++i]);
        else if (a == "--far-tak") shotLampFit = true;
        else if (a == "--far-kaplama" && i + 1 < argc) shotLampFinish = std::atoi(argv[++i]);
        else if (a == "--far-cam" && i + 1 < argc) shotLampTint = std::atoi(argv[++i]);
        else if (a == "--scroll" && i + 1 < argc) gShotScroll = float(std::atof(argv[++i]));
    }
    if (A.design < -1 || A.design >= designCount()) return 2;
    if (benchFrames > 0 && (gForceLod >= 0 || !shotPath.empty() || shotTab == kTabLamp)) return 2;
    if (!seeded && shotPath.empty()) A.randSeed = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count());
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 0);
    if (!shotPath.empty() || benchFrames > 0) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    A.win = glfwCreateWindow(W0, H0, "Valtorre Araç Stüdyosu", nullptr, nullptr);
    if (!A.win) { std::fprintf(stderr, "OpenGL 3.3 penceresi açılamadı\n"); return 1; }
    glfwMakeContextCurrent(A.win);
    glfwSwapInterval(benchFrames > 0 ? 0 : 1);   // the benchmark keeps 60 frames a second by itself; waiting for the screen as well would count twice
    if (!vglLoad((void* (*)(const char*))glfwGetProcAddress)) { std::fprintf(stderr, "OpenGL işlevleri yüklenemedi\n"); return 1; }
    if (shotPath.empty() && !benchFrames) glfwMaximizeWindow(A.win);
    std::string err;
    if (!A.R.init(&err)) { std::fprintf(stderr, "Renderer: %s\n", err.c_str()); return 1; }
    A.outDir = exeDir() + "/araclar";
    makeDir(A.outDir);
    refreshSaved();
    lampRefreshSaved();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    float xs = 1, ys = 1;
    glfwGetWindowContentScale(A.win, &xs, &ys);
    A.ui = std::max(1.0f, xs);
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    A.fBody = io.Fonts->AddFontFromMemoryTTF((void*)kBarlow_Medium, kBarlow_Medium_size, 17.f * A.ui, &fc);
    A.fBold = io.Fonts->AddFontFromMemoryTTF((void*)kBarlow_SemiBold, kBarlow_SemiBold_size, 17.f * A.ui, &fc);
    A.fHead = io.Fonts->AddFontFromMemoryTTF((void*)kBarlowCondensed_SemiBold, kBarlowCondensed_SemiBold_size, 22.f * A.ui, &fc);
    io.FontDefault = A.fBody;
    applyStyle(A.ui);
    ImGui_ImplGlfw_InitForOpenGL(A.win, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    uint32_t kitKey = 2166136261u;
    {
        std::vector<uint8_t> kb;
        if (readFile(exeDir() + "/valtorre.vkit", kb)) A.kit = loadKit(kb.data(), kb.size(), &A.kitError);
        else if (readFile("valtorre.vkit", kb)) A.kit = loadKit(kb.data(), kb.size(), &A.kitError);
        else A.kitError = "Dosya okunamadı: " + exeDir() + "/valtorre.vkit";
        if (!noUI) for (auto byte : kb) kitKey = (kitKey ^ byte) * 16777619u;
    }
    A.sync = !shotPath.empty();
    if (A.kit && !A.sync) { prioritizeEditorInput(); gBuild.start(A.kit); gStats.start(A.kit); }
    if (!A.kit) {
        std::fprintf(stderr, "valtorre.vkit: %s\n", A.kitError.c_str());
        while (!glfwWindowShouldClose(A.win) && shotPath.empty()) {
            glfwPollEvents();
            ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(40, 40));
            ImGui::Begin("Valtorre", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
            ImGui::TextUnformatted("Parça kütüphanesi (valtorre.vkit) bulunamadı.");
            ImGui::TextUnformatted("AracStudyosu.exe ile aynı klasörde olmalı.");
            ImGui::TextDisabled("%s", A.kitError.c_str());
            ImGui::End();
            ImGui::Render();
            int W, H; glfwGetFramebufferSize(A.win, &W, &H);
            glViewport(0, 0, W, H); glClearColor(0.07f, 0.07f, 0.08f, 1); glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(A.win);
        }
        return 2;
    }

    if (!noUI) loadThumbnails(kitKey);

    A.spec = seeded ? randomSpec(*A.kit,A.randSeed,A.design) :
             A.design>=0 ? designSpec(*A.kit,A.design) : gRuntimeBody && shotPreset < 0 ? designSpec(*A.kit, 14) : factorySpec(*A.kit, std::max(0, shotPreset));
    if (gRuntimeBody && !seeded && A.design < 0 && shotPreset < 0) handSpec(cliHand > 0 ? cliHand : handCount() - 1, A.spec);      // the studio opens on the newest car
    if (!vvehPath.empty()) {
        std::vector<uint8_t> vb; std::string verr;
        if (!readFile(vvehPath, vb) || !loadSpec(vb.data(), vb.size(), A.spec, &verr)) {
            std::fprintf(stderr, "%s: %s\n", vvehPath.c_str(), verr.c_str());
            gBuild.stop(); gStats.stop();
            return 2;
        }
    }
    A.activePreset = A.spec.geti(P_BODY);
    if (shotTab >= 0) A.tab = shotTab;
    for (auto& kv : shotSets) {
        auto e = kv.find('=');
        if (e == std::string::npos) continue;
        for (int p = 0; p < P_COUNT; ++p) if (kv.substr(0, e) == paramInfo(p).id) A.spec.set(p, float(std::atof(kv.c_str() + e + 1)));
    }
    if (customCam) { A.cam.yaw = cliYaw; A.cam.pitch = cliPitch; A.cam.dist = cliDist; if (cliTarget[1] >= 0) for (int c = 0; c < 3; ++c) A.cam.target[c] = cliTarget[c]; }
    A.camGoal = A.cam;
    if (shotLamp >= 0) { L.spec = lampTemplate(shotLamp); L.tmpl = shotLamp; }
    else if (shotLampSeed >= 0) L.spec = randomLamp(uint32_t(shotLampSeed));
    else if (!carLamp(A.spec).empty() && loadLamp(carLamp(A.spec).data(),carLamp(A.spec).size(),L.spec)) L.tmpl=-1;
    else { L.tmpl=std::min(A.spec.geti(P_HEADLAMP), lampTemplateCount()-1); L.spec=lampTemplate(L.tmpl); }
    if (shotLampFinish >= 0) L.spec.finish = shotLampFinish;
    if (shotLampTint >= 0) L.spec.tint = shotLampTint;
    if (shotLampFit) { A.spec.lamp = saveLamp(L.spec); selectHeadlamp(A.spec, kitModCount(*A.kit, MS_HEADLAMP)); }

    if (selfTest) {
        std::printf("klasör: %s\n", A.outDir.c_str());
        exportVveh(); std::printf("%s\n", A.toast.c_str());
        exportVmesh(); std::printf("%s\n", A.toast.c_str());
        exportGlb(); std::printf("%s\n", A.toast.c_str());
        refreshSaved();
        for (auto& f : A.saved) std::printf("kayıtlı: %s\n", f.c_str());
        if (!A.saved.empty()) { A.spec = factorySpec(*A.kit, 1); loadFile(A.saved[0]); std::printf("%s -> %s\n", A.toast.c_str(), A.spec.name); }
        regenerateIfNeeded();
        takePhoto(); std::printf("%s\n", A.toast.c_str());
        const std::string traced = A.outDir + "/fotograflar/gercek_isik_sinama.png"; tracedPhoto(traced, 2); if (gPhotoThread.joinable()) gPhotoThread.join(); const bool lightOk = gPhotoState == 2; gPhotoState = 0; std::printf("gerçek ışık fotoğrafı: %s\n", lightOk ? "tamam" : "olmadı");
        applySteps(kSport, 1); std::printf("sportif adım: tavan %+.3f\n", A.spec.get(P_ROOF));
        randomize(); std::printf("rastgele: %s\n", A.spec.name);
        A.spec = factorySpec(*A.kit, 3); A.dirty = true; regenerateIfNeeded();
        A.cam.shiftX = 0;
        int hits = 0;
        for (int i = 0; i < 9; ++i) {
            int r = pickRegion(W0 * (0.35f + 0.04f * i), H0 * 0.55f, float(W0), float(H0));
            std::printf("seçim %d: %s\n", i, r >= 0 ? regionName(r) : "-");
            hits += r >= 0;
        }
        A.spec.set(P_NOSE_H, 1.f); A.spec.set(P_FLARE_R, -1.f);
        std::printf("bölge sürgüleri: burun %+.1f cm, arka çamurluk %+.1f cm, ölçek %.2f\n", A.spec.get(P_NOSE_H) * shapeTravel(*A.kit, A.spec, P_NOSE_H) * 100,
                    A.spec.get(P_FLARE_R) * shapeTravel(*A.kit, A.spec, P_FLARE_R) * 100, shapeScale(*A.kit, A.spec));
        // lamp workshop: build, save, load, glb
        int lampOk = 0;
        for (int i = 0; i < lampTemplateCount(); ++i) { LampBuild b; std::string e; lampOk += buildLamp(lampTemplate(i), b, &e) ? 1 : 0; }
        std::printf("far şablonları: %d / %d kuruldu\n", lampOk, lampTemplateCount());
        L.spec = lampTemplate(1); lampSave(); std::printf("%s\n", A.toast.c_str());
        lampRefreshSaved();
        if (!L.saved.empty()) { L.spec = lampTemplate(2); lampLoad(L.saved[0]); std::printf("%s -> %s\n", A.toast.c_str(), L.spec.name); }
        lampExportGlb(); std::printf("%s\n", A.toast.c_str());
        L.spec = lampTemplate(3); lampToFree(); lampUpdate(); std::printf("serbest çizime çevrildi: %zu parça, %zu nokta, hata: %s\n", L.spec.points.size(),
                                                          L.spec.points.empty() ? size_t(0) : L.spec.points[0].size(), L.err.empty() ? "yok" : L.err.c_str());
        // the crash bench: a wreck, a second impact on it, repaired
        A.spec = factorySpec(*A.kit, 3); handSpec(1, A.spec); A.dirty = true; A.shownLod = -1; gForceLod = 1; regenerateIfNeeded(); bool crash = true;
        for (int k : {int(CT_OFFSET), int(CT_REAR)}) { gCrash.kind = k; gCrash.hit(A.kit, A.spec, A.mesh, A.shownLod); gCrash.finish(A.R); crash = crash && gCrash.active() && gCrash.report().size() > 2; std::printf("%s, %.0f km/s\n", kCrashTestName[k], gCrash.kmh); for (auto& line : gCrash.report()) std::printf("  %s\n", line.c_str()); }
        A.dirty = true; regenerateIfNeeded(); crash = crash && !gCrash.active();
        gDrive.measure(A.kit, A.spec); gDrive.wait(); bool drive = gDrive.known() && gDrive.report().to100 > 2 && gDrive.report().steady; for (int k = 0; k < DT_COUNT; ++k) { gDrive.test = k; gDrive.start(A.mesh); drive = drive && gDrive.active(); int n = 0; for (; n < 60 * 45 && gDrive.active(); ++n) gDrive.show(A.R, 1 / 60.f, A.rs); drive = drive && n > 60 && !gDrive.active(); std::printf("%s: %.1f s\n", kDriveTestName[k], n / 60.); } crash = crash && drive;
        return (lightOk && crash && hits >= 5 && lampOk == lampTemplateCount() && L.err.empty()) ? 0 : 3;
    }

    A.path.on = pathWait > 0;
    int frame = 0;
    double last = now();
    while (!glfwWindowShouldClose(A.win)) {
        glfwPollEvents();
        double t = now(); float dt = float(std::min(0.1, t - last)); last = t;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        int W, H; glfwGetFramebufferSize(A.win, &W, &H);
        if (!io.WantCaptureMouse) {
            const bool lampView = A.tab == kTabLamp;
            if (A.seat && A.tab != kTabLamp) {      // from the seat the drag turns the head and the wheel narrows the view
                if (ImGui::IsMouseDragging(0)) { A.seatTurn = clampf(A.seatTurn + io.MouseDelta.x * 0.004f, -2.9f, 2.9f); A.seatTilt = clampf(A.seatTilt + io.MouseDelta.y * 0.004f, -1.2f, 1.0f); }
                if (io.MouseWheel != 0) A.seatFov = clampf(A.seatFov * std::pow(0.93f, io.MouseWheel), 20.f, 85.f);
                if (ImGui::IsMouseDoubleClicked(0)) { A.seatTurn = 0; A.seatTilt = -0.10f; A.seatFov = 62; }
            } else {
            if (ImGui::IsMouseDragging(0)) { A.camGoal.yaw -= io.MouseDelta.x * 0.006f; A.camGoal.pitch = clampf(A.camGoal.pitch + io.MouseDelta.y * 0.004f, -0.05f, 1.45f); A.turntable = false; }
            if (ImGui::IsMouseDragging(1)) { A.camGoal.target[1] = clampf(A.camGoal.target[1] + io.MouseDelta.y * 0.004f, 0.1f, 2.0f); }
            if (io.MouseWheel != 0) A.camGoal.dist = clampf(A.camGoal.dist * std::pow(0.9f, io.MouseWheel), lampView ? 0.25f : 2.2f, lampView ? 4.f : 20.f);
            if (ImGui::IsMouseDoubleClicked(0)) { if (lampView) lampCamera(false); else A.camGoal = Camera(); }
            }
            // a click (no drag) on the car opens that region's sliders
            if (!lampView && !A.seat && !gCrash.active() && !gCrash.busy() && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] < 16.f * A.ui * A.ui) {
                int r = pickRegion(io.MousePos.x, io.MousePos.y, io.DisplaySize.x, io.DisplaySize.y);
                if (r >= 0) {
                    if (r != A.region) A.dirty = true;
                    A.region = r; A.regionT = now(); A.regionScroll = true;
                    if (A.tab != 2) A.tab = 2;
                    say(std::string(regionName(r)) + " seçildi");
                } else if (A.region >= 0) { A.region = -1; A.dirty = true; }
            }
        }
        if (!io.WantCaptureKeyboard) {
            bool ctrl = io.KeyCtrl;
            if (A.tab == kTabLamp) {
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !L.undo.empty()) { L.redo.push_back(L.spec); L.spec = L.undo.back(); L.undo.pop_back(); lampChanged(); }
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !L.redo.empty()) { L.undo.push_back(L.spec); L.spec = L.redo.back(); L.redo.pop_back(); lampChanged(); }
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S)) lampSave();
            } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !A.undo.empty()) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); A.design = -1; syncDesignLamp(); changed(); }
            if (A.tab != kTabLamp && ctrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !A.redo.empty()) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); A.design = -1; syncDesignLamp(); changed(); }
            if (A.tab != kTabLamp && ctrl && ImGui::IsKeyPressed(ImGuiKey_S)) exportVveh();
        }
        if (A.turntable) A.camGoal.yaw += dt * 0.35f;
        float k = 1 - std::exp(-dt * 9.f);
        A.cam.yaw += (A.camGoal.yaw - A.cam.yaw) * k;
        A.cam.pitch += (A.camGoal.pitch - A.cam.pitch) * k;
        A.cam.dist += (A.camGoal.dist - A.cam.dist) * k;
        for (int i = 0; i < 3; ++i) A.cam.target[i] += (A.camGoal.target[i] - A.cam.target[i]) * k;
        A.cam.fov += (A.camGoal.fov - A.cam.fov) * k;
        float ka = 1 - std::exp(-dt * 4.f);
        A.rs.doors += (A.doorGoal - A.rs.doors) * ka; A.rs.hood += (A.hoodGoal - A.rs.hood) * ka; A.rs.trunk += (A.trunkGoal - A.rs.trunk) * ka;
        if (!shotPath.empty() && shotView < shotViews.size()) {
            struct View { char id; float yaw, pitch, dist, y, z, x; };
            static const View views[] = {{'f', 0.72f, 0.12f, 7.6f, 0.55f, 0, 0}, {'r', 3.86f, 0.16f, 7.6f, 0.55f, 0, 0}, {'s', 1.5708f, 0.02f, 8.8f, 0.6f, 0, 0},
                                         {'n', 0.f, 0.06f, 7.4f, 0.6f, 0, 0}, {'b', 3.1416f, 0.06f, 7.4f, 0.6f, 0, 0}, {'t', 0.9f, 0.75f, 8.6f, 0.4f, 0, 0},
                                         {'h', 0.45f, 0.08f, 3.6f, 0.6f, 1.5f, 0}, {'l', 3.6f, 0.10f, 3.6f, 0.7f, -1.5f, 0}, {'q', 1.15f, 0.05f, 7.6f, 0.55f, 0, 0},
                                         // close-ups of the left headlamp and the left tail lamp
                                         {'H', 0.38f, 0.05f, 2.3f, 0.66f, 0.92f, 0.40f}, {'L', 2.78f, 0.07f, 1.55f, 0.86f, -0.92f, 0.62f}};
            for (const View& v : views) if (v.id == shotViews[shotView]) {
                A.camGoal.yaw = v.yaw; A.camGoal.pitch = v.pitch; A.camGoal.dist = v.dist;
                A.camGoal.target[0] = v.x; A.camGoal.target[1] = v.y; A.camGoal.target[2] = v.z;
                // close-ups go by the car's own length: the lamps sit near its ends
                if (v.id == 'H' || v.id == 'L') {
                    float zmin = 1e9f, zmax = -1e9f;
                    for (auto& p : A.mesh.parts) if (p.name == "Body") for (auto& q : p.verts) { zmin = std::min(zmin, q.pos[2]); zmax = std::max(zmax, q.pos[2]); }
                    if (zmax > zmin) A.camGoal.target[2] = v.z > 0 ? zmax - 0.42f : zmin + 0.42f;
                }
                A.cam = A.camGoal;
            }
            shotFrames = 1; frame = 0;
        }
        if (!shotPath.empty()) {
            if (shotYaw > -99.f) A.camGoal.yaw = shotYaw;
            A.cam = A.camGoal; A.rs.doors = A.doorGoal; A.rs.hood = A.hoodGoal; A.rs.trunk = A.trunkGoal;
        }
        {   // picked region: a short pulse, then a steady soft tint while its tab is open
            double age = now() - A.regionT;
            float pulse = age < 0.9 ? float(0.5 + 0.5 * std::cos(age * 3.14159 * 2.2)) : 0.f;
            A.rs.highlight = A.region < 0 ? 0.f : (A.tab == 2 ? 0.45f + 0.55f * pulse : 0.f);
        }

        if (!noUI) {
            leftPanel(float(W), float(H));
            rightPanel(float(W), float(H));
            bottomBar(float(W), float(H));
            topBar(float(W));
        }
        if (benchFrames > 0) {   // a scripted drag: one slider step every frame, then let go
            static int bf = 0; static double bt = 0, settleT = 0; static std::vector<double> ft, lat, work;
            static uint64_t lastShown = 0; static int shownCount = 0;
            // starts from a car at rest, with the background work done, and runs at 60 frames a second as on a screen
            static double rest = now() + 6.0;
            if (bf == 0 && (now() < rest || gShownSerial != gSerial || A.shownLod != 0)) { regenerateIfNeeded(); updateStats(); bt = now(); }
            else {
            if (bf > 1 && bf <= benchFrames) work.push_back((now() - bt) * 1000.0);
            // A timer for the bulk of the simulated refresh interval avoids handing
            // the rest of our time slice to a busy worker on each yield.
            if (bf <= benchFrames) waitForFrame(bt + 1.0/60);
            double tnow = now();
            if (bf > 0 && bf <= benchFrames) ft.push_back((tnow - bt) * 1000.0);
            if (bf == 0) { A.R.resetGpuMs(); lastShown = gShownSerial; }   // leave the thumbnails and the first build out
            bt = tnow;
            if (gShownSerial != lastShown) { lastShown = gShownSerial; ++shownCount; if (bf <= benchFrames + 1) lat.push_back(A.lastLatency * 1000.0); }
            if (bf < benchFrames) {
                A.editingSlider = true;
                A.camGoal.yaw += 0.01f;   // a turning camera: every frame is really drawn
                A.spec.set(P_HOOD_H, 0.8f * std::sin(bf * 0.07f));
                A.spec.set(P_WHEELBASE, 0.6f * std::sin(bf * 0.045f));
                changed();
            } else if (bf == benchFrames) {
                A.editingSlider = false; settleT = tnow;
            } else if (A.shownLod == 0 && gShownSerial == gSerial && gPendingLod < 0) {
                std::sort(ft.begin(), ft.end()); std::sort(lat.begin(), lat.end()); std::sort(work.begin(), work.end());
                auto pc = [](const std::vector<double>& v, double q) { return v.empty() ? 0.0 : v[std::min(v.size() - 1, size_t(q * v.size()))]; };
                std::printf("bench: %d kare, kare süresi ort %.1f ms, %%95 %.1f ms, en çok %.1f ms\n", benchFrames,
                            [&] { double a = 0; for (double x : ft) a += x; return ft.empty() ? 0 : a / ft.size(); }(), pc(ft, 0.95), ft.empty() ? 0 : ft.back());
                std::printf("bench: karede yapılan iş ort %.1f ms, %%95 %.1f ms\n", [&] { double a = 0; for (double x : work) a += x; return work.empty() ? 0 : a / work.size(); }(), pc(work, 0.95));
                std::printf("bench: sürüklerken %d araç ekrana geldi, düzenlemeden ekrana gecikme ort %.0f ms, %%95 %.0f ms\n", shownCount, 
                            [&] { double a = 0; for (double x : lat) a += x; return lat.empty() ? 0 : a / lat.size(); }(), pc(lat, 0.95));
                std::printf("bench: bırakınca LOD0 %.0f ms sonra ekranda\n", (tnow - settleT) * 1000.0);
                std::printf("bench: p99 %.2f ms, >20ms %zu, >33.33ms %zu, >50ms %zu\n", pc(ft,0.99),
                    size_t(ft.end()-std::upper_bound(ft.begin(),ft.end(),20.0)),
                    size_t(ft.end()-std::upper_bound(ft.begin(),ft.end(),1000.0/30)),
                    size_t(ft.end()-std::upper_bound(ft.begin(),ft.end(),50.0)));
                std::printf("bench: is p99 %.2f ms, max %.2f ms, >16.67ms %zu\n", pc(work,0.99),
                    work.empty() ? 0.0 : work.back(),size_t(work.end()-std::upper_bound(work.begin(),work.end(),1000.0/60)));
                std::printf("bench: GPU kare süresi ort %.2f ms\n", A.R.gpuMs());
                break;
            }
            ++bf;
            }
        }
        regenerateIfNeeded();
        if (!A.mesh.parts.empty()) for (std::stringstream list(crashes); std::getline(list, crashes, ',');) {
            const size_t c = crashes.find(':'); for (int k = 0; k < CT_COUNT; ++k) if (crashes.substr(0, c) == kCrashTestKey[k]) { gCrash.kind = k; if (c != std::string::npos) { gCrash.kmh = 50; gCrash.angle = gCrash.place = 0; std::sscanf(crashes.c_str() + c + 1, "%f:%f:%f", &gCrash.kmh, &gCrash.angle, &gCrash.place); } gCrash.hit(A.kit, A.spec, A.mesh, A.shownLod); gCrash.finish(A.R); }
        }
        if (!A.mesh.parts.empty()) crashes.clear();
        if (!A.mesh.parts.empty() && !drives.empty()) { const size_t c = drives.find(':'); for (int k = 0; k < DT_COUNT; ++k) if (drives.substr(0, c) == kDriveTestKey[k]) { gDrive.test = k; gDrive.measure(A.kit, A.spec); gDrive.wait(); gDrive.start(A.mesh); const int n = c == std::string::npos ? 60 : int(std::atof(drives.c_str() + c + 1) * 60); for (int i = 0; i < n && gDrive.active(); ++i) gDrive.show(A.R, 1 / 60.f, A.rs); std::printf("%s: %s\n", kDriveTestName[k], gDrive.line().c_str()); } drives.clear(); held = true; }
        gCrash.show(A.R, dt); if (!held) gDrive.show(A.R, dt, A.rs);
        if (!noUI) updateStats();

        if (!noUI) {
            float left = kLeftPanelW * A.ui + 28 * A.ui, right = kRightPanelW * A.ui + 28 * A.ui;
            float cx = (left + (W - right)) * 0.5f;
            // The projection stores the negative NDC shift. Keep picking in the same view.
            A.cam.shiftX = 1.f - 2.f * cx / std::max(1,W);
            if (!customCam && A.tab != kTabLamp) {
                const float freeWidth = std::max(0.48f*H, W-left-right);
                A.cam.fov = 2.f * std::atan(std::tan(A.camGoal.fov * 0.00872664626f) *
                    std::max(1.f, 1.08f*H/freeWidth)) * 57.2957795f;
            }
        } else {
            A.cam.shiftX = 0.f;
        }
        gOpen.show(A.sync || benchFrames < 0); showLife();
        if (gPhotoState >= 2) { say(gPhotoState == 2 ? "Fotoğraf kaydedildi" : "Fotoğraf kaydedilemedi"); gPhotoState = 0; }
        if (pathShown() && !A.mesh.parts.empty() && A.shownLod == 0) {      // traced over the quick picture as soon as the camera rests
            const double k = std::min(1.0, std::sqrt(1.45e6 / std::max(1.0, double(W) * H))); A.path.want(A.mesh, A.stamp, viewCamera(), tracedLook(), int(W * k), int(H * k));
            if (pathWait > 0) { while (A.path.show(), A.path.passes() < pathWait) std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
            if (A.path.show()) ImGui::GetBackgroundDrawList()->AddImage(ImTextureID(intptr_t(A.path.texture())), ImVec2(0, 0), io.DisplaySize);
        }
        ImGui::Render();
        A.R.render(W, H, viewCamera(), A.rs, 0);
        if (noUI && pathWait > 0) ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!noUI) ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!shotPath.empty() && ++frame >= shotFrames) {
            if (!noUI && frame == shotFrames) { A.statsDirty = true; A.lastEdit = -10; updateStats(); continue; }
            std::vector<unsigned char> px(size_t(W) * H * 4);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            for (int y = 0; y < H / 2; ++y) for (int x = 0; x < W * 4; ++x) std::swap(px[size_t(y) * W * 4 + x], px[size_t(H - 1 - y) * W * 4 + x]);
            const std::string out = shotViews.empty() ? shotPath : shotPath + "_" + shotViews[shotView] + ".png";
            stbi_write_png(out.c_str(), W, H, 4, px.data(), W * 4);
            if (++shotView < shotViews.size()) continue;
            break;
        }
        glfwSwapBuffers(A.win);
    }
    gOpen.end(); A.path.stop(); if (gPhotoThread.joinable()) gPhotoThread.join(); gBuild.stop(); gStats.stop();
    if (!A.thumbs.empty()) glDeleteTextures(int(A.thumbs.size()), A.thumbs.data());
    if (!A.handThumbs.empty()) glDeleteTextures(int(A.handThumbs.size()), A.handThumbs.data());
    if (!A.wheelThumbs.empty()) glDeleteTextures(int(A.wheelThumbs.size()), A.wheelThumbs.data());
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    A.R.shutdown();
    glfwTerminate();
    return 0;
}
