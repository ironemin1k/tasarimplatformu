// main.cpp - Valtorre Araç Stüdyosu (editor)
#include "gl_loader.h"
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "renderer.h"
#include "platform.h"
#include "fonts_embedded.h"
#include "../core/vg_math.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <ctime>

using namespace vg;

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
    RenderSettings rs;
    float doorGoal = 0, hoodGoal = 0, trunkGoal = 0;
    bool turntable = false;
    Spec spec;
    std::vector<Spec> undo, redo;
    VehicleMesh mesh;
    bool dirty = true; int shownLod = -1;
    double genMs = 0;
    double lastEdit = 0; bool statsDirty = true;
    size_t lodTris[4] = {0, 0, 0, 0}; double lodMs[4] = {0, 0, 0, 0}; size_t vmeshBytes = 0, glbBytes = 0;
    ImFont *fBody = nullptr, *fBold = nullptr, *fHead = nullptr;
    float ui = 1;
    int tab = 0;
    std::vector<unsigned> thumbs;
    std::string outDir, toast; double toastT = -10;
    bool editingSlider = false;
    std::vector<std::string> saved;
    int activePreset = 0;
    unsigned randSeed = 1234;
};
static App A;

static double now() { return glfwGetTime(); }
static void say(const std::string& s) { A.toast = s; A.toastT = now(); }

static void pushUndo() {
    A.undo.push_back(A.spec);
    if (A.undo.size() > 200) A.undo.erase(A.undo.begin());
    A.redo.clear();
}
static void changed() { A.dirty = true; A.statsDirty = true; A.lastEdit = now(); }

// ------------------------------------------------------------------ quick shape ("hızlı şekil") steps
struct Delta { int p; float d; };
static const std::vector<Delta> kSport = {{P_HEIGHT, -0.09f}, {P_WS_ANGLE, -4.f}, {P_RW_ANGLE, -6.f}, {P_BELT_RISE, 0.015f}, {P_FLARE, 0.012f},
                                          {P_RIM_IN, 1.f}, {P_TIRE_ASPECT, -0.04f}, {P_CLEARANCE, -0.015f}, {P_TUMBLE, 0.03f}, {P_NOSE_H, -0.06f},
                                          {P_SIDE_BOX, -0.3f}, {P_ROOF_BOX, -0.3f}, {P_HEAD_SLANT, 0.15f}, {P_TIRE_W, 0.012f}, {P_WAIST, 0.006f}};
static const std::vector<Delta> kSize = {{P_LENGTH, 0.22f}, {P_WIDTH, 0.05f}, {P_HEIGHT, 0.03f}, {P_RIM_IN, 0.5f}};
static const std::vector<Delta> kLux = {{P_CHROME, 0.25f}, {P_GRILLE_SIZE, 0.12f}, {P_NOSE_SHAPE, 0.4f}, {P_DECK_H, 0.012f}, {P_HOOD_LEN, 0.015f},
                                        {P_LENGTH, 0.06f}, {P_TAIL_SHAPE, 0.3f}};
static const std::vector<Delta> kOff = {{P_CLEARANCE, 0.035f}, {P_HEIGHT, 0.09f}, {P_CLADDING, 0.35f}, {P_TIRE_ASPECT, 0.06f}, {P_SIDE_BOX, 0.35f},
                                        {P_RW_ANGLE, 10.f}, {P_ROOF_BOX, 0.3f}, {P_NOSE_H, 0.06f}};
static const std::vector<Delta> kAggro = {{P_INTAKE, 0.2f}, {P_HEAD_SLANT, 0.2f}, {P_HEAD_SIZE, -0.1f}, {P_GRILLE_SIZE, 0.1f}, {P_DIFFUSER, 0.2f},
                                          {P_SIDE_VENT, 0.2f}, {P_CREASE, 0.002f}, {P_SHOULDER, 0.008f}};
static const std::vector<Delta> kCab = {{P_HOOD_LEN, -0.03f}, {P_DECK_LEN, 0.02f}, {P_AXLE_SHIFT, 0.03f}};

static void applySteps(const std::vector<Delta>& ds, float sign) {
    pushUndo();
    for (auto& d : ds) A.spec.set(d.p, A.spec.get(d.p) + d.d * sign);
    changed();
}

// body type templates: only silhouette parameters, colours/wheels/details stay
struct BodyType { const char* name; std::vector<std::pair<int, float>> v; };
static const std::vector<BodyType>& bodyTypes() {
    static const std::vector<BodyType> T = {
        {"Sedan", {{P_HEIGHT, 1.45f}, {P_HOOD_LEN, 0.29f}, {P_WS_ANGLE, 27.f}, {P_ROOF_LEN, 0.22f}, {P_RW_ANGLE, 24.f}, {P_DECK_LEN, 0.10f}, {P_DECK_H, 0.06f}, {P_BELT, 0.63f}, {P_DOORS, 1}, {P_CLEARANCE, 0.13f}}},
        {"Hatchback", {{P_HEIGHT, 1.48f}, {P_HOOD_LEN, 0.24f}, {P_WS_ANGLE, 29.f}, {P_ROOF_LEN, 0.32f}, {P_RW_ANGLE, 62.f}, {P_DECK_LEN, 0.0f}, {P_DECK_H, 0.0f}, {P_BELT, 0.62f}, {P_DOORS, 1}, {P_CLEARANCE, 0.14f}}},
        {"Coupé", {{P_HEIGHT, 1.30f}, {P_HOOD_LEN, 0.36f}, {P_WS_ANGLE, 24.f}, {P_ROOF_LEN, 0.14f}, {P_RW_ANGLE, 18.f}, {P_DECK_LEN, 0.07f}, {P_DECK_H, 0.03f}, {P_BELT, 0.66f}, {P_DOORS, 0}, {P_CLEARANCE, 0.11f}}},
        {"SUV", {{P_HEIGHT, 1.72f}, {P_HOOD_LEN, 0.27f}, {P_WS_ANGLE, 32.f}, {P_ROOF_LEN, 0.34f}, {P_RW_ANGLE, 66.f}, {P_DECK_LEN, 0.01f}, {P_DECK_H, 0.0f}, {P_BELT, 0.62f}, {P_DOORS, 1}, {P_CLEARANCE, 0.21f}, {P_CLADDING, 0.6f}}},
        {"Minivan", {{P_HEIGHT, 1.85f}, {P_HOOD_LEN, 0.18f}, {P_WS_ANGLE, 36.f}, {P_ROOF_LEN, 0.50f}, {P_RW_ANGLE, 80.f}, {P_DECK_LEN, 0.0f}, {P_DECK_H, 0.0f}, {P_BELT, 0.52f}, {P_DOORS, 1}, {P_CLEARANCE, 0.16f}}},
        {"Süper otomobil", {{P_HEIGHT, 1.17f}, {P_HOOD_LEN, 0.27f}, {P_WS_ANGLE, 22.f}, {P_ROOF_LEN, 0.12f}, {P_RW_ANGLE, 15.f}, {P_DECK_LEN, 0.10f}, {P_DECK_H, 0.03f}, {P_BELT, 0.68f}, {P_DOORS, 0}, {P_CLEARANCE, 0.10f}}},
    };
    return T;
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
    if (pi.enumCount) std::snprintf(val, sizeof(val), "%s", pi.enumNames[A.spec.geti(pid)]);
    else if (std::strcmp(pi.unit, "m") == 0) std::snprintf(val, sizeof(val), v >= 1 ? "%.2f m" : "%.0f mm", v >= 1 ? v : v * 1000);
    else if (std::strcmp(pi.unit, "°") == 0) std::snprintf(val, sizeof(val), "%.0f°", v);
    else if (std::strcmp(pi.unit, "\"") == 0) std::snprintf(val, sizeof(val), "%.0f\"", v);
    else std::snprintf(val, sizeof(val), "%.0f%%", 100.f * (v - pi.minV) / (pi.maxV - pi.minV));
    ImGui::TextUnformatted(label);
    float tw = ImGui::CalcTextSize(val).x;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - tw + ImGui::GetCursorPosX() - ImGui::GetCursorPosX());
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - tw);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted(val); ImGui::PopStyleColor();
    ImGui::SetNextItemWidth(-1);
    float n = A.spec.norm(pid);
    if (pi.enumCount) n = float(A.spec.geti(pid)) / std::max(1, pi.enumCount - 1);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 2 * A.ui));
    bool ch = false;
    float before = n;
    if (ImGui::SliderFloat("##s", &n, 0.f, 1.f, "", ImGuiSliderFlags_NoInput)) {
        if (ImGui::IsItemActivated() || A.undo.empty() || !A.editingSlider) {}
        A.spec.setNorm(pid, n);
        ch = before != n;
    }
    if (ImGui::IsItemActivated()) { pushUndo(); }
    if (ImGui::IsItemActive()) A.editingSlider = true;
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
        // a soft highlight so swatches read like paint chips, not flat dots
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
static void exportVmesh() {
    makeDir(A.outDir);
    GenOptions o; o.lod = 0;
    auto m = generate(A.spec, o);
    auto b = bakeVMesh(m);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".vmesh";
    if (writeFile(p, b.data(), b.size())) say("Pişmiş mesh yazıldı (" + fmtBytes(b.size()) + ")"); else say("Yazılamadı: " + p);
}
static void exportGlb() {
    makeDir(A.outDir);
    GenOptions o; o.lod = 0;
    auto m = generate(A.spec, o);
    auto b = buildGLB(m);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".glb";
    if (writeFile(p, b.data(), b.size())) say("Blender dosyası yazıldı (" + fmtBytes(b.size()) + ")"); else say("Yazılamadı: " + p);
}
static void loadFile(const std::string& name) {
    std::vector<uint8_t> b; Spec s; std::string err;
    if (!readFile(A.outDir + "/" + name, b) || !loadSpec(b.data(), b.size(), s, &err)) { say("Açılamadı: " + name + " " + err); return; }
    pushUndo(); A.spec = s; changed(); say(std::string("Açıldı: ") + s.name);
}
static void takePhoto() {
    makeDir(A.outDir);
    std::string dir = A.outDir + "/fotograflar"; makeDir(dir);
    std::vector<unsigned char> px;
    A.R.renderToPixels(1920, 1080, A.cam, A.rs, px);
    char t[64]; std::time_t tt = std::time(nullptr); std::strftime(t, sizeof(t), "%Y%m%d_%H%M%S", std::localtime(&tt));
    std::string p = dir + "/" + safeName(A.spec.name) + "_" + t + ".png";
    int len = 0;
    unsigned char* png = stbi_write_png_to_mem(px.data(), 1920 * 4, 1920, 1080, 4, &len);
    if (png && writeFile(p, png, size_t(len))) say("Fotoğraf kaydedildi"); else say("Fotoğraf kaydedilemedi");
    if (png) STBIW_FREE(png);
}
static void randomize() {
    pushUndo();
    auto rnd = [&]() { A.randSeed = A.randSeed * 1664525u + 1013904223u; return (A.randSeed >> 8) / float(1 << 24); };
    Spec s = preset(int(rnd() * presetCount()) % presetCount());
    const int keep[] = {P_LENGTH, P_WIDTH, P_HEIGHT};
    (void)keep;
    for (int p : {P_HEAD_STYLE, P_GRILLE_STYLE, P_TAIL_STYLE, P_RIM_STYLE, P_RIM_FINISH, P_CALIPER, P_MIRROR, P_HANDLE, P_SPOILER, P_EXHAUST, P_TRIM, P_INTERIOR})
        s.setNorm(p, rnd());
    for (int p : {P_HEAD_SIZE, P_HEAD_SLANT, P_GRILLE_SIZE, P_TAIL_SIZE, P_INTAKE, P_FLARE, P_SHOULDER, P_CREASE_H})
        s.setNorm(p, 0.2f + 0.6f * rnd());
    const Swatch& sw = kPaints[int(rnd() * 16) % 16];
    s.set(P_PAINT_R, sw.r); s.set(P_PAINT_G, sw.g); s.set(P_PAINT_B, sw.b);
    s.set(P_PAINT_FINISH, float(int(rnd() * 5) % 5));
    std::snprintf(s.name, sizeof(s.name), "Valtorre Prova %03d", int(rnd() * 999));
    A.spec = s; changed();
}

// ------------------------------------------------------------------ panels
static void tabStart() {
    sectionTitle("Hazır modeller", "Bir modelle başla, sonra istediğin gibi değiştir.");
    float avail = ImGui::GetContentRegionAvail().x;
    float cw = (avail - 10 * A.ui) * 0.5f, chh = cw * 9.f / 16.f;
    for (int i = 0; i < presetCount(); ++i) {
        if (i % 2) ImGui::SameLine(0, 10 * A.ui);
        ImGui::PushID(i);
        ImGui::BeginGroup();
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton("card", ImVec2(cw, chh + 40 * A.ui));
        bool hov = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + cw, p.y + chh + 40 * A.ui), IM_COL32(255, 255, 255, hov ? 16 : 8), 8 * A.ui);
        if (i < int(A.thumbs.size()) && A.thumbs[i])
            dl->AddImageRounded((ImTextureID)(intptr_t)A.thumbs[i], p, ImVec2(p.x + cw, p.y + chh), ImVec2(0, 1), ImVec2(1, 0), IM_COL32_WHITE, 8 * A.ui, ImDrawFlags_RoundCornersTop);
        if (A.activePreset == i) dl->AddRect(p, ImVec2(p.x + cw, p.y + chh + 40 * A.ui), col32(kAccent), 8 * A.ui, 0, 1.6f * A.ui);
        std::string nm = presetName(i);
        if (nm.rfind("Valtorre ", 0) == 0) nm = nm.substr(9);
        dl->AddText(A.fBold, A.fBold->LegacySize, ImVec2(p.x + 10 * A.ui, p.y + chh + 4 * A.ui), col32(kInk), nm.c_str());
        dl->AddText(A.fBody, A.fBody->LegacySize * 0.86f, ImVec2(p.x + 10 * A.ui, p.y + chh + 21 * A.ui), col32(kMuted), presetDesc(i));
        ImGui::EndGroup();
        if (clicked) { pushUndo(); A.spec = preset(i); A.activePreset = i; changed(); }
        ImGui::PopID();
    }
    sectionTitle("Gövde tipi", "Renk, jant ve detaylar korunur; yalnızca siluet değişir.");
    {
        std::vector<const char*> names;
        for (auto& b : bodyTypes()) names.push_back(b.name);
        int v = -1;
        if (chips("bt", names.data(), int(names.size()), &v) && v >= 0) {
            pushUndo();
            for (auto& kv : bodyTypes()[v].v) A.spec.set(kv.first, kv.second);
            changed();
        }
    }
    sectionTitle("Şans");
    if (ImGui::Button("Rastgele bir Valtorre üret", ImVec2(-1, 34 * A.ui))) randomize();
}

static void tabShape() {
    sectionTitle("Hızlı şekil", "Her tık birkaç ayarı birlikte değiştirir.");
    stepRow("Daha sakin", "Daha sportif", "Sportiflik", kSport);
    stepRow("Daha küçük", "Daha büyük", "Boyut", kSize);
    stepRow("Daha sade", "Daha lüks", "Lüks", kLux);
    stepRow("Daha alçak", "Daha arazi", "Arazi", kOff);
    stepRow("Daha yumuşak", "Daha sert", "Agresif yüz", kAggro);
    stepRow("Kabin arkaya", "Kabin öne", "Kabin konumu", kCab);
    sectionTitle("Ölçüler");
    for (int p : {P_LENGTH, P_WIDTH, P_HEIGHT, P_WHEELBASE, P_CLEARANCE}) paramSlider(p);
    sectionTitle("Siluet");
    for (int p : {P_HOOD_LEN, P_NOSE_H, P_WS_ANGLE, P_ROOF_LEN, P_RW_ANGLE, P_DECK_LEN, P_BELT, P_BELT_RISE}) paramSlider(p);
    sectionTitle("Yüzeyler");
    for (int p : {P_FLARE, P_SHOULDER, P_CREASE, P_CREASE_H, P_TUMBLE, P_SIDE_BOX, P_HOOD_BULGE}) paramSlider(p);
    paramChips(P_DOORS);
    paramChips(P_ROOF_TYPE);
}

static void tabDetail() {
    sectionTitle("Ön");
    paramChips(P_HEAD_STYLE); paramSlider(P_HEAD_SIZE); paramSlider(P_HEAD_SLANT);
    paramChips(P_GRILLE_STYLE); paramSlider(P_GRILLE_SIZE); paramSlider(P_INTAKE); paramChips(P_SPLITTER);
    sectionTitle("Arka");
    paramChips(P_TAIL_STYLE); paramSlider(P_TAIL_SIZE); paramChips(P_EXHAUST); paramSlider(P_DIFFUSER); paramChips(P_SPOILER);
    sectionTitle("Yan");
    paramChips(P_MIRROR); paramChips(P_HANDLE); paramSlider(P_SIDE_VENT); paramChips(P_HOOD_VENT); paramSlider(P_CHROME); paramSlider(P_CLADDING);
}

static void tabWheels() {
    sectionTitle("Jant");
    paramChips(P_RIM_STYLE);
    paramSlider(P_RIM_IN); paramSlider(P_SPOKES);
    paramChips(P_RIM_FINISH);
    sectionTitle("Lastik ve fren");
    paramSlider(P_TIRE_W); paramSlider(P_TIRE_ASPECT); paramSlider(P_TRACK); paramChips(P_CALIPER); paramSlider(P_BRAKE_SIZE);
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
    paramChips(P_PAINT_FINISH);
    sectionTitle("İkinci renk");
    paramChips(P_TWO_TONE);
    if (A.spec.geti(P_TWO_TONE) > 0) colorSwatches("paint2", P_PAINT2_R, 24 * A.ui);
    sectionTitle("Süs, cam ve kabin");
    paramChips(P_TRIM); paramSlider(P_GLASS_TINT); paramChips(P_INTERIOR);
}

static void tabAll() {
    sectionTitle("Tüm ayarlar", "Her parametre tek bayt olarak saklanır.");
    const char* groups[] = {"Ölçüler", "Siluet", "Gövde", "Ön", "Arka", "Detay", "Tekerlek", "Renk"};
    for (const char* g : groups) {
        if (ImGui::CollapsingHeader(g)) {
            for (int i = 0; i < P_COUNT; ++i) {
                if (std::strcmp(paramInfo(i).group, g) != 0) continue;
                if (paramInfo(i).enumCount) paramChips(i); else paramSlider(i);
            }
        }
    }
}

static void leftPanel(float W, float H) {
    float pw = 392 * A.ui, m = 14 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(m, m));
    ImGui::SetNextWindowSize(ImVec2(pw, H - 2 * m));
    ImGui::Begin("##left", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    // wordmark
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
    // name
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##name", "Araç adı", A.spec.name, sizeof(A.spec.name))) {}
    // tabs
    static const char* tabs[] = {"Başla", "Şekil", "Detay", "Tekerlek", "Renk", "Tümü"};
    {
        float avail = ImGui::GetContentRegionAvail().x;
        float tw = (avail - 5 * 4 * A.ui) / 6;
        for (int i = 0; i < 6; ++i) {
            if (i) ImGui::SameLine(0, 4 * A.ui);
            bool sel = A.tab == i;
            ImGui::PushStyleColor(ImGuiCol_Button, sel ? ImVec4(1, 1, 1, 0.13f) : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, sel ? kInk : kMuted);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 7 * A.ui));
            if (ImGui::Button(tabs[i], ImVec2(tw, 0))) A.tab = i;
            ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            if (sel) dl->AddLine(ImVec2(a.x + 8 * A.ui, b.y), ImVec2(b.x - 8 * A.ui, b.y), col32(kAccent), 2 * A.ui);
            ImGui::PopStyleVar(); ImGui::PopStyleColor(2);
        }
    }
    ImGui::Separator();
    ImGui::BeginChild("##scroll", ImVec2(0, 0), 0, 0);
    A.editingSlider = false;
    switch (A.tab) {
    case 0: tabStart(); break;
    case 1: tabShape(); break;
    case 2: tabDetail(); break;
    case 3: tabWheels(); break;
    case 4: tabColor(); break;
    default: tabAll(); break;
    }
    ImGui::Dummy(ImVec2(0, 20 * A.ui));
    ImGui::EndChild();
    ImGui::End();
    (void)W;
}

static void rightPanel(float W, float H) {
    float pw = 300 * A.ui, m = 14 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(W - pw - m, m));
    ImGui::SetNextWindowSize(ImVec2(pw, 0));
    ImGui::Begin("##right", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Oyuna aktar"); ImGui::PopFont();
    auto vv = saveSpec(A.spec);
    ImGui::PushFont(A.fHead, A.fHead->LegacySize * 1.9f);
    ImGui::TextColored(kAccent, "%zu", vv.size());
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 14 * A.ui);
    ImGui::TextUnformatted("bayt");
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("Oyuna giden tarif dosyası (.vveh). Oyun aynı çekirdekle aracı yükleme anında üretir; LOD'lar ayrıca saklanmaz.");
    ImGui::PopStyleColor();
    if (ImGui::BeginTable("lods", 3, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("LOD"); ImGui::TableSetupColumn("Üçgen"); ImGui::TableSetupColumn("Üretim");
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted("LOD"); ImGui::TableNextColumn(); ImGui::TextUnformatted("Üçgen"); ImGui::TableNextColumn(); ImGui::TextUnformatted("Üretim");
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
        ImGui::TextWrapped("Kıyas: pişmiş mesh %s, glTF %s.", fmtBytes(A.vmeshBytes).c_str(), fmtBytes(A.glbBytes).c_str());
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
    float left = 392 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
    float bw = W - left - right;
    ImGui::SetNextWindowPos(ImVec2(left + bw * 0.5f, H - 14 * A.ui), 0, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(0, 0));
    ImGui::Begin("##bottom", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    static const char* envs[] = {"Stüdyo", "Toscana", "Gece"};
    int e = A.rs.env;
    if (chips("env", envs, 3, &e)) A.rs.env = e;
    ImGui::SameLine(0, 18 * A.ui);
    auto toggle = [&](const char* n, bool* v) {
        ImGui::SameLine(0, 6 * A.ui);
        if (*v) { ImGui::PushStyleColor(ImGuiCol_Button, kAccentDim); }
        if (ImGui::Button(n)) *v = !*v;
        if (*v) ImGui::PopStyleColor();
    };
    ImGui::SameLine(0, 18 * A.ui);
    toggle("Farlar", &A.rs.lightsOn);
    toggle("Fren", &A.rs.brake);
    bool d = A.doorGoal > 0.5f, h = A.hoodGoal > 0.5f, t = A.trunkGoal > 0.5f;
    toggle("Kapılar", &d); toggle("Kaput", &h); toggle("Bagaj", &t);
    A.doorGoal = d ? 1.f : 0.f; A.hoodGoal = h ? 1.f : 0.f; A.trunkGoal = t ? 1.f : 0.f;
    toggle("Döndür", &A.turntable);
    ImGui::SameLine(0, 18 * A.ui);
    struct CamP { const char* n; float yaw, pitch, dist; };
    static const CamP cams[] = {{"Ön ¾", 0.78f, 0.14f, 7.6f}, {"Yan", 1.5708f, 0.05f, 8.6f}, {"Arka ¾", -2.35f, 0.16f, 7.6f}, {"Üst", 0.6f, 1.2f, 8.5f}};
    for (auto& c : cams) {
        ImGui::SameLine(0, 6 * A.ui);
        if (ImGui::Button(c.n)) { A.camGoal.yaw = c.yaw; A.camGoal.pitch = c.pitch; A.camGoal.dist = c.dist; }
    }
    ImGui::SameLine(0, 18 * A.ui);
    if (ImGui::Button("Fotoğraf")) takePhoto();
    ImGui::End();
}

static void topBar(float W) {
    // undo / redo / stats floating at top centre of the viewport
    float left = 392 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(left + (W - left - right) * 0.5f, 14 * A.ui), 0, ImVec2(0.5f, 0));
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::Begin("##top", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::BeginDisabled(A.undo.empty());
    if (ImGui::Button("Geri al")) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); changed(); }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(A.redo.empty());
    if (ImGui::Button("Yinele")) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); changed(); }
    ImGui::EndDisabled();
    ImGui::SameLine(0, 14 * A.ui);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4 * A.ui);
    ImGui::Text("%s · %.0f ms · %zu üçgen", A.spec.name, A.genMs, A.mesh.triangleCount());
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

// ------------------------------------------------------------------ main
static void regenerateIfNeeded() {
    bool dragging = A.editingSlider || ImGui::IsMouseDown(0);
    int want = dragging ? 2 : 0;
    if (!A.dirty && A.shownLod == want) return;
    if (!A.dirty && A.shownLod <= want) return;
    GenOptions o; o.lod = want;
    auto t0 = std::chrono::high_resolution_clock::now();
    A.mesh = generate(A.spec, o);
    A.genMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    A.R.setVehicle(A.mesh);
    A.shownLod = want;
    A.dirty = false;
}
static void updateStats() {
    if (!A.statsDirty || now() - A.lastEdit < 0.8 || A.editingSlider) return;
    A.statsDirty = false;
    for (int l = 0; l < 4; ++l) {
        GenOptions o; o.lod = l;
        auto t0 = std::chrono::high_resolution_clock::now();
        auto m = generate(A.spec, o);
        A.lodMs[l] = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        A.lodTris[l] = m.triangleCount();
        if (l == 0) { A.vmeshBytes = bakeVMesh(m).size(); A.glbBytes = buildGLB(m).size(); }
    }
}

int main(int argc, char** argv) {
    std::string shotPath; int shotFrames = 8, shotTab = -1, shotPreset = -1, W0 = 1600, H0 = 900; bool selfTest = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shotPath = argv[++i];
        else if (a == "--tab" && i + 1 < argc) shotTab = std::atoi(argv[++i]);
        else if (a == "--preset" && i + 1 < argc) shotPreset = std::atoi(argv[++i]);
        else if (a == "--size" && i + 2 < argc) { W0 = std::atoi(argv[++i]); H0 = std::atoi(argv[++i]); }
        else if (a == "--env" && i + 1 < argc) A.rs.env = std::atoi(argv[++i]);
        else if (a == "--selftest") { selfTest = true; shotPath = "selftest"; }
    }
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 0);
    if (!shotPath.empty()) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    A.win = glfwCreateWindow(W0, H0, "Valtorre Araç Stüdyosu", nullptr, nullptr);
    if (!A.win) { std::fprintf(stderr, "OpenGL 3.3 penceresi açılamadı\n"); return 1; }
    glfwMakeContextCurrent(A.win);
    glfwSwapInterval(1);
    if (!vglLoad((void* (*)(const char*))glfwGetProcAddress)) { std::fprintf(stderr, "OpenGL işlevleri yüklenemedi\n"); return 1; }
    if (shotPath.empty()) glfwMaximizeWindow(A.win);
    std::string err;
    if (!A.R.init(&err)) { std::fprintf(stderr, "Renderer: %s\n", err.c_str()); return 1; }
    A.outDir = exeDir() + "/araclar";
    makeDir(A.outDir);
    refreshSaved();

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

    // preset thumbnails
    {
        Camera tc; tc.yaw = 0.80f; tc.pitch = 0.10f; tc.dist = 7.2f; tc.fov = 30.f; tc.target[1] = 0.55f;
        for (int i = 0; i < presetCount(); ++i) {
            GenOptions o; o.lod = 2; o.interior = true;
            auto m = generate(preset(i), o);
            A.thumbs.push_back(A.R.renderThumbnail(m, 400, 225, tc, 0));
        }
    }
    A.spec = preset(shotPreset >= 0 ? shotPreset : 0);
    A.activePreset = shotPreset >= 0 ? shotPreset : 0;
    if (shotTab >= 0) A.tab = shotTab;
    A.camGoal = A.cam;

    if (selfTest) {   // exercises the export / load / photo paths and exits
        std::printf("klasör: %s\n", A.outDir.c_str());
        exportVveh(); std::printf("%s\n", A.toast.c_str());
        exportVmesh(); std::printf("%s\n", A.toast.c_str());
        exportGlb(); std::printf("%s\n", A.toast.c_str());
        refreshSaved();
        for (auto& f : A.saved) std::printf("kayıtlı: %s\n", f.c_str());
        if (!A.saved.empty()) { A.spec = preset(1); loadFile(A.saved[0]); std::printf("%s -> %s\n", A.toast.c_str(), A.spec.name); }
        takePhoto(); std::printf("%s\n", A.toast.c_str());
        applySteps(kSport, 1); std::printf("sportif adım: yükseklik %.3f\n", A.spec.get(P_HEIGHT));
        randomize(); std::printf("rastgele: %s\n", A.spec.name);
        return 0;
    }
    int frame = 0;
    double last = now();
    while (!glfwWindowShouldClose(A.win)) {
        glfwPollEvents();
        double t = now(); float dt = float(std::min(0.1, t - last)); last = t;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        int W, H; glfwGetFramebufferSize(A.win, &W, &H);
        // camera input
        if (!io.WantCaptureMouse) {
            if (ImGui::IsMouseDragging(0)) { A.camGoal.yaw -= io.MouseDelta.x * 0.006f; A.camGoal.pitch = clampf(A.camGoal.pitch + io.MouseDelta.y * 0.004f, -0.05f, 1.45f); A.turntable = false; }
            if (ImGui::IsMouseDragging(1)) { A.camGoal.target[1] = clampf(A.camGoal.target[1] + io.MouseDelta.y * 0.004f, 0.1f, 2.0f); }
            if (io.MouseWheel != 0) A.camGoal.dist = clampf(A.camGoal.dist * std::pow(0.9f, io.MouseWheel), 2.2f, 20.f);
            if (ImGui::IsMouseDoubleClicked(0)) A.camGoal = Camera();
        }
        if (!io.WantCaptureKeyboard) {
            bool ctrl = io.KeyCtrl;
            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !A.undo.empty()) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); changed(); }
            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !A.redo.empty()) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); changed(); }
            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S)) exportVveh();
        }
        if (A.turntable) A.camGoal.yaw += dt * 0.35f;
        float k = 1 - std::exp(-dt * 9.f);
        // shortest path for yaw
        A.cam.yaw += (A.camGoal.yaw - A.cam.yaw) * k;
        A.cam.pitch += (A.camGoal.pitch - A.cam.pitch) * k;
        A.cam.dist += (A.camGoal.dist - A.cam.dist) * k;
        A.cam.target[1] += (A.camGoal.target[1] - A.cam.target[1]) * k;
        float ka = 1 - std::exp(-dt * 4.f);
        A.rs.doors += (A.doorGoal - A.rs.doors) * ka; A.rs.hood += (A.hoodGoal - A.rs.hood) * ka; A.rs.trunk += (A.trunkGoal - A.rs.trunk) * ka;
        if (!shotPath.empty()) { A.cam = A.camGoal; A.rs.doors = A.doorGoal; }

        leftPanel(float(W), float(H));
        rightPanel(float(W), float(H));
        bottomBar(float(W), float(H));
        topBar(float(W));
        regenerateIfNeeded();
        updateStats();

        {
            float left = 392 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
            float cx = (left + (W - right)) * 0.5f;
            A.cam.shiftX = (cx / W) * 2.f - 1.f;
        }
        ImGui::Render();
        A.R.render(W, H, A.cam, A.rs, 0);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!shotPath.empty() && ++frame >= shotFrames) {
            if (frame == shotFrames) { A.statsDirty = true; A.lastEdit = -10; updateStats(); continue; }
            std::vector<unsigned char> px(size_t(W) * H * 4);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            for (int y = 0; y < H / 2; ++y) for (int x = 0; x < W * 4; ++x) std::swap(px[size_t(y) * W * 4 + x], px[size_t(H - 1 - y) * W * 4 + x]);
            stbi_write_png(shotPath.c_str(), W, H, 4, px.data(), W * 4);
            break;
        }
        glfwSwapBuffers(A.win);
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    A.R.shutdown();
    glfwTerminate();
    return 0;
}
