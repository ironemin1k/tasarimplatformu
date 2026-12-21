// main.cpp - Valtorre Araç Stüdyosu (editor)
#include "gl_loader.h"
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "renderer.h"
#include "../core/vk_lamp.h"
#include "platform.h"
#include "fonts_embedded.h"
#include <memory>
#include <functional>
#include <algorithm>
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
    RenderSettings rs;
    float doorGoal = 0, hoodGoal = 0, trunkGoal = 0;
    bool turntable = false;
    std::shared_ptr<Kit> kit;
    std::string kitError;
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
    std::vector<unsigned> thumbs, wheelThumbs;
    std::string outDir, toast; double toastT = -10;
    bool editingSlider = false;
    std::vector<std::string> saved;
    int activePreset = 0;
    unsigned randSeed = 1234;
    int region = -1;            // picked region (RegionId), -1 none
    double regionT = -10;       // when it was picked (highlight pulse)
    bool regionScroll = false;  // scroll the region list to the picked region once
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
static const std::vector<Delta> kSport = {{P_ROOF, -0.025f}, {P_RIDE, -0.010f}, {P_WHEEL_SIZE, 0.03f}, {P_WIDTH, 0.012f}, {P_TRACK, 0.004f}};
static const std::vector<Delta> kSize = {{P_FRONT_OH, 0.04f}, {P_REAR_OH, 0.04f}, {P_WHEELBASE, 0.025f}};
static const std::vector<Delta> kOff = {{P_RIDE, 0.015f}, {P_ROOF, 0.02f}, {P_WHEEL_SIZE, -0.03f}};
static const std::vector<Delta> kCab = {{P_WHEELBASE, 0.02f}, {P_FRONT_OH, -0.03f}, {P_REAR_OH, -0.03f}};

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
    else if (pid >= P_REGION_FIRST) {
        float cm = v * shapeTravel(*A.kit, A.spec, pid) * 100.f;
        if (std::fabs(v) < 0.004f) std::snprintf(val, sizeof(val), "fabrika");
        else std::snprintf(val, sizeof(val), "%+.1f cm", cm);
    }
    else if (std::strcmp(pi.unit, "m") == 0) std::snprintf(val, sizeof(val), "%+.0f mm", v * 1000);
    else if (std::strcmp(pi.unit, "%") == 0) std::snprintf(val, sizeof(val), "%+.1f%%", v * 100);
    else std::snprintf(val, sizeof(val), "%.0f%%", 100.f * (v - pi.minV) / (pi.maxV - pi.minV));
    ImGui::TextUnformatted(label);
    float tw = ImGui::CalcTextSize(val).x;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - tw + ImGui::GetCursorPosX() - ImGui::GetCursorPosX());
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - tw);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted(val); ImGui::PopStyleColor();
    ImGui::SetNextItemWidth(-1);
    float n = A.spec.norm(pid);
    if (pi.enumCount > 0) n = float(A.spec.geti(pid)) / std::max(1, pi.enumCount - 1);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 2 * A.ui));
    bool ch = false;
    float before = n;
    if (ImGui::SliderFloat("##s", &n, 0.f, 1.f, "", ImGuiSliderFlags_NoInput)) {
        if (ImGui::IsItemActivated() || A.undo.empty() || !A.editingSlider) {}
        A.spec.setNorm(pid, n);
        ch = before != n;
    }
    if (ImGui::IsItemActivated()) {
        pushUndo();
        int r = paramRegion(pid);
        if (r >= 0 && r != A.region && pid >= P_REGION_FIRST) { A.region = r; A.regionT = glfwGetTime(); A.dirty = true; }
    }
    if (ImGui::IsItemActive()) A.editingSlider = true;
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && pid >= P_REGION_FIRST) { pushUndo(); A.spec.set(pid, 0.f); ch = true; }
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
    auto m = assemble(*A.kit, A.spec);
    auto b = bakeVMesh(m);
    std::string p = A.outDir + "/" + safeName(A.spec.name) + ".vmesh";
    if (writeFile(p, b.data(), b.size())) say("Pişmiş mesh yazıldı (" + fmtBytes(b.size()) + ")"); else say("Yazılamadı: " + p);
}
static void exportGlb() {
    makeDir(A.outDir);
    auto m = assemble(*A.kit, A.spec);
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
    Spec s = factorySpec(*A.kit, int(rnd() * kitBodyCount(*A.kit)) % kitBodyCount(*A.kit));
    s.seti(P_WHEEL, int(rnd() * kitWheelCount(*A.kit)) % kitWheelCount(*A.kit));
    for (int p : {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE}) s.setNorm(p, 0.3f + 0.4f * rnd());
    s.setNorm(P_WHEEL_SIZE, rnd() * 0.6f);
    for (int p : {P_RIM_COLOR, P_CALIPER, P_BRIGHT}) s.setNorm(p, rnd());
    const Swatch& sw = kPaints[int(rnd() * 16) % 16];
    s.set(P_PAINT_R, sw.r); s.set(P_PAINT_G, sw.g); s.set(P_PAINT_B, sw.b);
    s.seti(P_FINISH, int(rnd() * finishCount()) % finishCount());
    std::snprintf(s.name, sizeof(s.name), "Valtorre Prova %03d", int(rnd() * 999));
    A.spec = s; A.activePreset = s.geti(P_BODY); changed();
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

static void tabStart() {
    sectionTitle("Gövdeler", "Blender'da kurulmuş dokuz Valtorre. Birini seç, sonra oranlarını, jantını ve rengini değiştir.");
    imageCards("bodies", kitBodyCount(*A.kit), A.thumbs, A.spec.geti(P_BODY), 9.f / 16.f,
               [](int i) { return std::string(kitBodyName(*A.kit, i)); }, [](int i) { return std::string(kitBodyDesc(*A.kit, i)); },
               [](int i) { pushUndo(); A.spec = factorySpec(*A.kit, i); A.activePreset = i; changed(); });
    sectionTitle("Şans");
    if (ImGui::Button("Rastgele bir Valtorre üret", ImVec2(-1, 34 * A.ui))) randomize();
}

static void tabRegions() {
    sectionTitle("Bölgeler", "Araçta bir yere tıkla: o bölge turuncu yanar ve sürgüleri burada açılır. Sürgüye çift tıklamak fabrika haline döndürür.");
    float sc = shapeScale(*A.kit, A.spec);
    if (sc < 0.999f) {
        ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
        ImGui::TextWrapped("Bu kadar ayar birlikte gövdeyi katlayacak kadar büktüğü için hepsi birlikte %%%.0f'e indirildi. Gövde yine kusursuz kalır.", sc * 100);
        ImGui::PopStyleColor();
    }
    // the picked region first, the rest below it in body order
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
            for (int i = 0; i < n; ++i) {
                const ParamInfo& pi = paramInfo(ps[i]);
                if (pi.enumCount < 0) continue;   // body / rim design: picked on their own tabs
                if (pi.enumCount > 0) paramChips(ps[i]); else paramSlider(ps[i]);
            }
            if (r == RG_WHEELS) { if (ImGui::Button("Jant tasarımı seç", ImVec2(-1, 0))) A.tab = 3; }
            bool any = false;
            for (int i = 0; i < n; ++i) if (ps[i] >= P_REGION_FIRST && std::fabs(A.spec.get(ps[i])) > 0.004f) any = true;
            if (any && ImGui::Button("Bu bölgeyi fabrika haline döndür", ImVec2(-1, 0))) {
                pushUndo(); for (int i = 0; i < n; ++i) if (ps[i] >= P_REGION_FIRST) A.spec.set(ps[i], 0.f); changed();
            }
            ImGui::Dummy(ImVec2(0, 6 * A.ui));
        }
        ImGui::PopID();
    }
    A.regionScroll = false;
}

static void tabShape() {
    sectionTitle("Hızlı oran", "Her tık birkaç oranı birlikte değiştirir.");
    stepRow("Daha sakin", "Daha sportif", "Sportiflik", kSport);
    stepRow("Daha kısa", "Daha uzun", "Boy", kSize);
    stepRow("Daha alçak", "Daha yüksek", "Arazi duruşu", kOff);
    stepRow("Kabin kısa", "Kabin uzun", "Kabin", kCab);
    sectionTitle("Oranlar", "Tüm araç tek parça bükülür: camlar, farlar ve kapılar birlikte uzar, teker yuvaları aynı kalır.");
    for (int p : {P_FRONT_OH, P_WHEELBASE, P_REAR_OH, P_WIDTH, P_ROOF, P_RIDE}) paramSlider(p);
}

static void tabWheels() {
    sectionTitle("Jant", "Her jant bu aracın lastiğine ve frenine göre ölçeklenir.");
    imageCards("wheels", kitWheelCount(*A.kit), A.wheelThumbs, A.spec.geti(P_WHEEL), 0.62f,
               [](int i) { return std::string(kitWheelName(*A.kit, i)); }, nullptr,
               [](int i) { pushUndo(); A.spec.seti(P_WHEEL, i); changed(); });
    paramSlider(P_WHEEL_SIZE); paramSlider(P_TRACK);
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
    sectionTitle("Süs, cam ve kabin");
    paramChips(P_BRIGHT); paramSlider(P_GLASS_TINT); paramChips(P_INTERIOR);
}

static void tabAll() {
    sectionTitle("Tüm ayarlar", "Her ayar tek bayt olarak saklanır.");
    std::vector<const char*> groups = {"Oranlar", "Tekerlek", "Renk"};
    for (int i = P_REGION_FIRST; i < P_COUNT; ++i) {
        bool have = false;
        for (const char* g : groups) if (!std::strcmp(g, paramInfo(i).group)) have = true;
        if (!have) groups.push_back(paramInfo(i).group);
    }
    for (const char* g : groups) {
        if (ImGui::CollapsingHeader(g, ImGuiTreeNodeFlags_DefaultOpen)) {
            for (int i = 0; i < P_COUNT; ++i) {
                if (std::strcmp(paramInfo(i).group, g) != 0 || paramInfo(i).enumCount < 0) continue;
                ImGui::PushID(i + 1000);
                if (paramInfo(i).enumCount > 0) paramChips(i); else paramSlider(i);
                ImGui::PopID();
            }
        }
    }
}

static float gShotScroll = -1;   // screenshots: scroll the left panel
#include "far_sekmesi.inc"

static void leftPanel(float W, float H) {
    float pw = 430 * A.ui, m = 14 * A.ui;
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
    static const char* tabs[] = {"Gövde", "Bölgeler", "Oranlar", "Tekerlek", "Renk", "Tümü", "Far"};
    {
        const int nt = 7;
        float avail = ImGui::GetContentRegionAvail().x;
        // widths follow the words, so no tab name is cut
        float sum = 0, tws[nt];
        for (int i = 0; i < nt; ++i) { tws[i] = ImGui::CalcTextSize(tabs[i]).x + 10 * A.ui; sum += tws[i]; }
        float k = (avail - (nt - 1) * 4 * A.ui) / sum;
        for (int i = 0; i < nt; ++i) {
            float tw = tws[i] * k;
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
    if (gShotScroll >= 0) ImGui::SetScrollY(gShotScroll * A.ui);
    A.editingSlider = false;
    switch (A.tab) {
    case 0: tabStart(); break;
    case 1: tabRegions(); break;
    case 2: tabShape(); break;
    case 3: tabWheels(); break;
    case 4: tabColor(); break;
    case 6: tabLamp(); break;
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
    if (A.tab == 6) { rightPanelLamp(); ImGui::End(); return; }
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Oyuna aktar"); ImGui::PopFont();
    auto vv = saveSpec(A.spec);
    ImGui::PushFont(A.fHead, A.fHead->LegacySize * 1.9f);
    ImGui::TextColored(kAccent, "%zu", vv.size());
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 14 * A.ui);
    ImGui::TextUnformatted("bayt");
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("Bu aracın tarifi (.vveh): hangi gövde, oranlar, jant ve renkler. Oyun aracı yükleme anında ortak parça kütüphanesinden kurar.");
    ImGui::TextWrapped("Ortak kütüphane oyunla bir kez gelir: %s, %d gövde, %d jant, 4 LOD.", fmtBytes(kitByteSize(*A.kit)).c_str(), kitBodyCount(*A.kit), kitWheelCount(*A.kit));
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
    float left = 430 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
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
        if (ImGui::Button(c.n)) {
            A.camGoal.yaw = c.yaw; A.camGoal.pitch = c.pitch;
            if (A.tab != 6) A.camGoal.dist = c.dist;   // the lamp keeps its own distance
        }
    }
    ImGui::SameLine(0, 18 * A.ui);
    if (ImGui::Button("Fotoğraf")) takePhoto();
    ImGui::End();
}

static void topBar(float W) {
    // undo / redo / stats floating at top centre of the viewport
    float left = 430 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
    ImGui::SetNextWindowPos(ImVec2(left + (W - left - right) * 0.5f, 14 * A.ui), 0, ImVec2(0.5f, 0));
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::Begin("##top", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    if (A.tab != 6) {
        ImGui::BeginDisabled(A.undo.empty());
        if (ImGui::Button("Geri al")) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); changed(); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(A.redo.empty());
        if (ImGui::Button("Yinele")) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); changed(); }
        ImGui::EndDisabled();
        ImGui::SameLine(0, 14 * A.ui);
    }
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4 * A.ui);
    if (A.tab == 6) ImGui::Text("Far: %s · %.0f ms", L.spec.name, L.ms);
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
// nearest triangle under the cursor (both sides), its region from the vertex tag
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
static void regenerateIfNeeded() {
    if (A.tab == 6) {   // the lamp workshop owns the view
        if (!L.shown) { L.carCam = A.camGoal; if (L.built) lampCamera(false); }
        lampUpdate();
        return;
    }
    if (L.shown) { L.shown = false; A.dirty = true; A.shownLod = -1; A.camGoal = L.carCam; }
    bool dragging = A.editingSlider || ImGui::IsMouseDown(0);
    int want = dragging ? 2 : 0;   // light level while a slider moves, full detail when it stops
    if (!A.dirty && A.shownLod == want) return;
    if (!A.dirty && A.shownLod <= want) return;
    GenOptions o; o.lod = want;
    auto t0 = std::chrono::high_resolution_clock::now();
    A.mesh = assemble(*A.kit, A.spec, o);
    A.genMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    if (A.region >= 0) markRegion(A.mesh, A.region);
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
        auto m = assemble(*A.kit, A.spec, o);
        A.lodMs[l] = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        A.lodTris[l] = m.triangleCount();
        if (l == 0) { A.vmeshBytes = bakeVMesh(m).size(); A.glbBytes = buildGLB(m).size(); }
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> shotSets;   // "id=value" for screenshots
    int shotLamp = -1, shotLampSeed = -1; float shotYaw = -100.f;
    std::string shotPath; int shotFrames = 8, shotTab = -1, shotPreset = -1, W0 = 1600, H0 = 900; bool selfTest = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shotPath = argv[++i];
        else if (a == "--tab" && i + 1 < argc) shotTab = std::atoi(argv[++i]);
        else if (a == "--preset" && i + 1 < argc) shotPreset = std::atoi(argv[++i]);
        else if (a == "--size" && i + 2 < argc) { W0 = std::atoi(argv[++i]); H0 = std::atoi(argv[++i]); }
        else if (a == "--env" && i + 1 < argc) A.rs.env = std::atoi(argv[++i]);
        else if (a == "--selftest") { selfTest = true; shotPath = "selftest"; }
        else if (a == "--region" && i + 1 < argc) { A.region = std::atoi(argv[++i]); A.regionScroll = true; }
        else if (a == "--set" && i + 1 < argc) shotSets.push_back(argv[++i]);
        else if (a == "--far" && i + 1 < argc) shotLamp = std::atoi(argv[++i]);
        else if (a == "--far-seed" && i + 1 < argc) shotLampSeed = std::atoi(argv[++i]);
        else if (a == "--lights") A.rs.lightsOn = true;
        else if (a == "--scroll" && i + 1 < argc) gShotScroll = float(std::atof(argv[++i]));
        else if (a == "--yaw" && i + 1 < argc) shotYaw = float(std::atof(argv[++i]));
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

    // part library next to the exe
    {   // read through the platform layer: the folder name may hold Turkish letters (UTF-8 on Windows)
        std::vector<uint8_t> kb;
        if (readFile(exeDir() + "/valtorre.vkit", kb)) A.kit = loadKit(kb.data(), kb.size(), &A.kitError);
        else A.kitError = "Dosya okunamadı: " + exeDir() + "/valtorre.vkit";
    }
    if (!A.kit) {
        std::fprintf(stderr, "valtorre.vkit: %s\n", A.kitError.c_str());
        // keep the window up with a readable message instead of vanishing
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
    // body and wheel thumbnails
    {
        Camera tc; tc.yaw = 0.80f; tc.pitch = 0.10f; tc.dist = 8.4f; tc.fov = 30.f; tc.target[1] = 0.62f;
        GenOptions o; o.lod = 1;
        for (int i = 0; i < kitBodyCount(*A.kit); ++i) {
            auto m = assemble(*A.kit, factorySpec(*A.kit, i), o);
            A.thumbs.push_back(A.R.renderThumbnail(m, 400, 225, tc, 0));
        }
        Spec ws = factorySpec(*A.kit, 3);
        ws.set(P_PAINT_R, 0.30f); ws.set(P_PAINT_G, 0.31f); ws.set(P_PAINT_B, 0.32f);
        for (int w = 0; w < kitWheelCount(*A.kit); ++w) {
            ws.seti(P_WHEEL, w);
            auto m = assemble(*A.kit, ws, o);
            Camera wc; wc.yaw = 1.5708f; wc.pitch = 0.02f; wc.dist = 1.75f; wc.fov = 30.f;
            wc.target[0] = m.wheels[0].pos[0]; wc.target[1] = m.wheels[0].pos[1]; wc.target[2] = m.wheels[0].pos[2];
            A.wheelThumbs.push_back(A.R.renderThumbnail(m, 400, 248, wc, 0));
        }
    }
    A.spec = factorySpec(*A.kit, shotPreset >= 0 ? shotPreset : 0);
    A.activePreset = A.spec.geti(P_BODY);
    if (shotTab >= 0) A.tab = shotTab;
    for (auto& kv : shotSets) {
        auto e = kv.find('=');
        if (e == std::string::npos) continue;
        for (int p = 0; p < P_COUNT; ++p) if (kv.substr(0, e) == paramInfo(p).id) A.spec.set(p, float(std::atof(kv.c_str() + e + 1)));
    }
    A.camGoal = A.cam;
    if (shotLamp >= 0) { L.spec = lampTemplate(shotLamp); L.tmpl = shotLamp; }
    else if (shotLampSeed >= 0) L.spec = randomLamp(uint32_t(shotLampSeed));
    else { L.spec = lampTemplate(6); L.tmpl = 6; }

    if (selfTest) {   // exercises the export / load / photo paths and exits
        std::printf("klasör: %s\n", A.outDir.c_str());
        exportVveh(); std::printf("%s\n", A.toast.c_str());
        exportVmesh(); std::printf("%s\n", A.toast.c_str());
        exportGlb(); std::printf("%s\n", A.toast.c_str());
        refreshSaved();
        for (auto& f : A.saved) std::printf("kayıtlı: %s\n", f.c_str());
        if (!A.saved.empty()) { A.spec = factorySpec(*A.kit, 1); loadFile(A.saved[0]); std::printf("%s -> %s\n", A.toast.c_str(), A.spec.name); }
        regenerateIfNeeded();
        takePhoto(); std::printf("%s\n", A.toast.c_str());
        applySteps(kSport, 1); std::printf("sportif adım: tavan %+.3f\n", A.spec.get(P_ROOF));
        randomize(); std::printf("rastgele: %s\n", A.spec.name);
        // picking: a ray through the middle of the car must find a region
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
        return (hits >= 5 && lampOk == lampTemplateCount() && L.err.empty()) ? 0 : 3;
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
            bool lampView = A.tab == 6;
            if (io.MouseWheel != 0) A.camGoal.dist = clampf(A.camGoal.dist * std::pow(0.9f, io.MouseWheel), lampView ? 0.25f : 2.2f, lampView ? 4.f : 20.f);
            if (ImGui::IsMouseDoubleClicked(0)) { if (lampView) lampCamera(false); else A.camGoal = Camera(); }
            // a click (no drag) on the car opens that region's sliders
            if (!lampView && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] < 16.f * A.ui * A.ui) {
                int r = pickRegion(io.MousePos.x, io.MousePos.y, io.DisplaySize.x, io.DisplaySize.y);
                if (r >= 0) {
                    if (r != A.region) A.dirty = true;
                    A.region = r; A.regionT = now(); A.regionScroll = true;
                    if (A.tab != 1) A.tab = 1;
                    say(std::string(regionName(r)) + " seçildi");
                } else if (A.region >= 0) { A.region = -1; A.dirty = true; }
            }
        }
        if (!io.WantCaptureKeyboard) {
            bool ctrl = io.KeyCtrl;
            if (A.tab == 6) {
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !L.undo.empty()) { L.redo.push_back(L.spec); L.spec = L.undo.back(); L.undo.pop_back(); lampChanged(); }
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !L.redo.empty()) { L.undo.push_back(L.spec); L.spec = L.redo.back(); L.redo.pop_back(); lampChanged(); }
                if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S)) lampSave();
            } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !A.undo.empty()) { A.redo.push_back(A.spec); A.spec = A.undo.back(); A.undo.pop_back(); changed(); }
            if (A.tab != 6 && ctrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !A.redo.empty()) { A.undo.push_back(A.spec); A.spec = A.redo.back(); A.redo.pop_back(); changed(); }
            if (A.tab != 6 && ctrl && ImGui::IsKeyPressed(ImGuiKey_S)) exportVveh();
        }
        if (A.turntable) A.camGoal.yaw += dt * 0.35f;
        float k = 1 - std::exp(-dt * 9.f);
        // shortest path for yaw
        A.cam.yaw += (A.camGoal.yaw - A.cam.yaw) * k;
        A.cam.pitch += (A.camGoal.pitch - A.cam.pitch) * k;
        A.cam.dist += (A.camGoal.dist - A.cam.dist) * k;
        for (int i = 0; i < 3; ++i) A.cam.target[i] += (A.camGoal.target[i] - A.cam.target[i]) * k;
        A.cam.fov += (A.camGoal.fov - A.cam.fov) * k;
        float ka = 1 - std::exp(-dt * 4.f);
        A.rs.doors += (A.doorGoal - A.rs.doors) * ka; A.rs.hood += (A.hoodGoal - A.rs.hood) * ka; A.rs.trunk += (A.trunkGoal - A.rs.trunk) * ka;
        if (!shotPath.empty()) {
            if (shotYaw > -99.f) A.camGoal.yaw = shotYaw;
            A.cam = A.camGoal; A.rs.doors = A.doorGoal;
        }
        {   // picked region: a short pulse, then a steady soft tint while its tab is open
            double age = now() - A.regionT;
            float pulse = age < 0.9 ? float(0.5 + 0.5 * std::cos(age * 3.14159 * 2.2)) : 0.f;
            A.rs.highlight = A.region < 0 ? 0.f : (A.tab == 1 ? 0.45f + 0.55f * pulse : 0.f);
        }

        leftPanel(float(W), float(H));
        rightPanel(float(W), float(H));
        bottomBar(float(W), float(H));
        topBar(float(W));
        regenerateIfNeeded();
        updateStats();

        {
            float left = 430 * A.ui + 28 * A.ui, right = 300 * A.ui + 28 * A.ui;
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
