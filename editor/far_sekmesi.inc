// far_sekmesi.inc - "Far" tab of the studio: the headlamp workshop (included by main.cpp)
//
// Everything runs on the same core code the game uses (core/vk_lamp.*): the recipe (.vfar) is a
// few hundred bytes, buildLamp() turns it into lens, housing, inner parts and the body bay.

// ------------------------------------------------------------------ state
struct LampState {
    LampSpec spec;
    LampBuild build;
    std::vector<LampOutline> outlines;    // current outline (fast, also while dragging)
    std::string err;
    bool dirty = true, outlinesDirty = true, shown = false, built = false, partsShown = false;
    double ms = 0;
    VehicleMesh view;
    std::vector<LampSpec> undo, redo;
    int tmpl = -1;
    uint32_t seed = 101;
    int dragLoop = -1, dragPt = -1;
    Camera carCam;                        // car camera kept while the lamp is on screen
    std::vector<std::string> saved;
    bool showPanel = true;
    int addType = LP_MATRIS;
};
static LampState L;
static const float kLampY = 0.72f;      // lamp centre height in the view (a car's headlamp height)

static std::string lampDir() { return A.outDir + "/farlar"; }
static void lampRefreshSaved() { L.saved = listFiles(lampDir(), ".vfar"); }
static void lampChanged(bool outline = true) { L.dirty = true; if (outline) L.outlinesDirty = true; }
static void lampPushUndo() {
    L.undo.push_back(L.spec);
    if (L.undo.size() > 200) L.undo.erase(L.undo.begin());
    L.redo.clear();
}
static void lampSet(const LampSpec& s) { lampPushUndo(); L.spec = s; lampChanged(); }

static void lampCamera(bool snap) {
    float w = std::max(0.12f, L.build.size[0]), h = std::max(0.08f, L.build.size[1]);
    Camera c;
    c.yaw = 0.62f; c.pitch = 0.14f; c.fov = 30.f;
    c.dist = std::max(0.9f, std::max(w, h * 1.6f) * 2.9f + 0.45f);
    c.target[0] = 0; c.target[1] = kLampY; c.target[2] = -0.04f;
    A.camGoal = c;
    if (snap) A.cam = c;
}

// rebuilds the 3D lamp; light build (no inner parts) while something is being dragged
static void lampRebuild(bool light) {
    auto t0 = std::chrono::high_resolution_clock::now();
    LampBuild b; std::string err;
    bool ok = buildLamp(L.spec, b, &err, light, L.showPanel);
    L.ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    if (!ok) { L.err = err; return; }
    L.err.clear();
    bool first = !L.built;
    L.build = std::move(b);
    L.built = true;
    L.partsShown = !light;
    // put it at headlamp height so the floor, shadow and reflections read right
    L.view = L.build.mesh;
    for (auto& p : L.view.parts) for (auto& v : p.verts) v.pos[1] += kLampY;
    L.view.bmin[1] += kLampY; L.view.bmax[1] += kLampY;
    // the body piece around it takes the car's paint
    for (auto& m : L.view.materials) if (m.name == "Body_Paint") {
        m.base[0] = A.spec.get(P_PAINT_R); m.base[1] = A.spec.get(P_PAINT_G); m.base[2] = A.spec.get(P_PAINT_B);
    }
    A.R.setVehicle(L.view);
    if (first) lampCamera(true);
}

static void lampUpdate() {
    if (L.outlinesDirty) {
        std::vector<LampOutline> o; std::string err;
        if (lampOutlines(L.spec, o, &err)) { L.outlines = o; L.err.clear(); }
        else L.err = err;
        L.outlinesDirty = false;
    }
    bool dragging = A.editingSlider || ImGui::IsMouseDown(0);
    if (L.dirty && !dragging) { lampRebuild(false); L.dirty = false; }
    else if (L.dirty && dragging && L.dragPt < 0) { lampRebuild(true); L.dirty = false; }
    else if (!L.dirty && !dragging && !L.partsShown && L.built) lampRebuild(false);
    if (!L.shown) { A.R.setVehicle(L.view); L.shown = true; }
}

// ------------------------------------------------------------------ files
static void lampSave() {
    makeDir(A.outDir); makeDir(lampDir());
    auto b = saveLamp(L.spec);
    std::string n = safeName(L.spec.name[0] ? L.spec.name : "Far");
    if (writeFile(lampDir() + "/" + n + ".vfar", b.data(), b.size())) say("Far kaydedildi: " + n + ".vfar (" + fmtBytes(b.size()) + ")");
    else say("Kaydedilemedi: " + lampDir());
    lampRefreshSaved();
}
static void lampLoad(const std::string& f) {
    std::vector<uint8_t> b; LampSpec s; std::string err;
    if (!readFile(lampDir() + "/" + f, b) || !loadLamp(b.data(), b.size(), s, &err)) { say("Açılamadı: " + f + " " + err); return; }
    lampSet(s); say(std::string("Açıldı: ") + s.name);
}
static void lampExportGlb() {
    makeDir(A.outDir); makeDir(lampDir());
    LampBuild b; std::string err;
    if (!buildLamp(L.spec, b, &err)) { say("Far kurulamadı: " + err); return; }
    // both sides, as the body needs them: left as built, right mirrored
    VehicleMesh m = b.mesh;
    for (auto& p : b.mesh.parts) {
        Part r = p;
        std::string n = r.name;
        if (n.size() > 2 && n.compare(n.size() - 2, 2, "_L") == 0) n[n.size() - 1] = 'R'; else n += "_R";
        r.name = n;
        for (auto& v : r.verts) { v.pos[0] = -v.pos[0]; v.nrm[0] = -v.nrm[0]; }
        for (size_t i = 0; i + 2 < r.indices.size(); i += 3) std::swap(r.indices[i + 1], r.indices[i + 2]);
        m.parts.push_back(r);
    }
    for (int k = 0; k < 3; ++k) { m.bmin[k] = std::min(b.mesh.bmin[k], k == 0 ? -b.mesh.bmax[0] : b.mesh.bmin[k]); m.bmax[k] = std::max(b.mesh.bmax[k], k == 0 ? -b.mesh.bmin[0] : b.mesh.bmax[k]); }
    auto g = buildGLB(m);
    std::string n = safeName(L.spec.name[0] ? L.spec.name : "Far");
    if (writeFile(lampDir() + "/" + n + ".glb", g.data(), g.size())) say("Far .glb yazıldı (" + fmtBytes(g.size()) + ")"); else say("Yazılamadı");
}

// ------------------------------------------------------------------ small widgets
// slider on a float with its own text; returns true while it changes
static bool lampSlider(const char* id, const char* label, float* v, float lo, float hi, const char* fmtVal, float shown) {
    ImGui::PushID(id);
    char val[48]; std::snprintf(val, sizeof(val), fmtVal, shown);
    ImGui::TextUnformatted(label);
    float tw = ImGui::CalcTextSize(val).x;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - tw);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted(val); ImGui::PopStyleColor();
    ImGui::SetNextItemWidth(-1);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 2 * A.ui));
    float n = (*v - lo) / (hi - lo);
    bool ch = ImGui::SliderFloat("##s", &n, 0.f, 1.f, "", ImGuiSliderFlags_NoInput);
    if (ImGui::IsItemActivated()) lampPushUndo();
    if (ImGui::IsItemActive()) A.editingSlider = true;
    if (ch) *v = lo + clampf(n, 0, 1) * (hi - lo);
    ImGui::PopStyleVar();
    ImGui::PopID();
    return ch;
}
static bool lampMm(const char* id, const char* label, float* v, float lo, float hi) { return lampSlider(id, label, v, lo, hi, "%.0f mm", *v * 1000.f); }
static bool lampIntSlider(const char* id, const char* label, int* v, int lo, int hi) {
    float f = float(*v);
    bool ch = lampSlider(id, label, &f, float(lo), float(hi), "%.0f", float(*v));
    int nv = int(std::lround(f));
    if (ch && nv != *v) { *v = nv; return true; }
    return false;
}
static bool lampCombo(const char* id, int* v, int n, const char* (*name)(int)) {
    ImGui::PushID(id);
    ImGui::SetNextItemWidth(-1);
    bool ch = false;
    if (ImGui::BeginCombo("##c", name(*v))) {
        for (int i = 0; i < n; ++i) {
            if (ImGui::Selectable(name(i), i == *v) && i != *v) { lampPushUndo(); *v = i; ch = true; }
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return ch;
}

// ------------------------------------------------------------------ 2D outline canvas
// shows the real-size outline (10 mm grid), the inner parts' places, and for a freely drawn
// lamp the points: drag to move, double click on the line to add, right click to delete
static void lampCanvas() {
    float W = ImGui::GetContentRegionAvail().x, H = W * 0.62f;
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##canvas", ImVec2(W, H), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + W, p0.y + H), IM_COL32(255, 255, 255, 8), 8 * A.ui);
    // extent
    float mn[2] = {-0.1f, -0.06f}, mx[2] = {0.1f, 0.06f};
    auto grow = [&](float x, float y) { mn[0] = std::min(mn[0], x); mn[1] = std::min(mn[1], y); mx[0] = std::max(mx[0], x); mx[1] = std::max(mx[1], y); };
    for (auto& o : L.outlines) for (auto& q : o.loop) grow(q[0], q[1]);
    if (L.spec.family == LF_SERBEST) for (auto& l : L.spec.points) for (auto& q : l) grow(q[0], q[1]);
    float pad = 22 * A.ui;
    float sc = std::min((W - 2 * pad) / (mx[0] - mn[0]), (H - 2 * pad) / (mx[1] - mn[1]));
    float cx = (mn[0] + mx[0]) * 0.5f, cy = (mn[1] + mx[1]) * 0.5f;
    auto S = [&](float x, float y) { return ImVec2(p0.x + W * 0.5f + (x - cx) * sc, p0.y + H * 0.5f - (y - cy) * sc); };
    auto Inv = [&](ImVec2 s) { return P2{cx + (s.x - p0.x - W * 0.5f) / sc, cy - (s.y - p0.y - H * 0.5f) / sc}; };
    // grid: 10 mm, stronger every 50 mm
    dl->PushClipRect(p0, ImVec2(p0.x + W, p0.y + H), true);
    {
        P2 a = Inv(p0), b = Inv(ImVec2(p0.x + W, p0.y + H));
        for (int i = int(std::floor(a[0] / 0.01f)); i <= int(std::ceil(b[0] / 0.01f)); ++i) {
            float x = i * 0.01f; ImVec2 s = S(x, 0);
            dl->AddLine(ImVec2(s.x, p0.y), ImVec2(s.x, p0.y + H), IM_COL32(255, 255, 255, i % 5 == 0 ? 22 : 9));
        }
        for (int i = int(std::floor(b[1] / 0.01f)); i <= int(std::ceil(a[1] / 0.01f)); ++i) {
            float y = i * 0.01f; ImVec2 s = S(0, y);
            dl->AddLine(ImVec2(p0.x, s.y), ImVec2(p0.x + W, s.y), IM_COL32(255, 255, 255, i % 5 == 0 ? 22 : 9));
        }
    }
    // inner parts (from the last full build)
    if (L.built && L.partsShown) {
        static const ImU32 fc[] = {IM_COL32(170, 210, 255, 150), IM_COL32(255, 245, 220, 150), IM_COL32(150, 190, 255, 150), IM_COL32(255, 245, 220, 150),
                                   IM_COL32(255, 160, 40, 170), IM_COL32(140, 140, 140, 120)};
        for (size_t i = 0; i < L.build.footprints.size(); ++i) {
            const auto& f = L.build.footprints[i];
            int fn = i < L.build.placed.size() ? L.build.placed[i].func : LFN_YOK;
            ImU32 c = fc[std::max(0, std::min(5, fn))];
            float ca = std::cos(f.angle), sa = std::sin(f.angle);
            ImVec2 pts[24];
            for (int k = 0; k < 24; ++k) {
                float t = 6.2831853f * k / 24, ux = std::cos(t), uy = std::sin(t);
                float x = (ux > 0 ? 1 : -1) * (f.hx - f.r) + f.r * ux, y = (uy > 0 ? 1 : -1) * (f.hy - f.r) + f.r * uy;
                if (f.hx - f.r < 1e-5f) x = f.r * ux;
                if (f.hy - f.r < 1e-5f) y = f.r * uy;
                pts[k] = S(f.x + x * ca - y * sa, f.y + x * sa + y * ca);
            }
            dl->AddPolyline(pts, 24, c, ImDrawFlags_Closed, 1.2f * A.ui);
        }
    }
    // outline
    for (auto& o : L.outlines) {
        std::vector<ImVec2> pts; for (auto& q : o.loop) pts.push_back(S(q[0], q[1]));
        if (pts.size() > 2) dl->AddPolyline(pts.data(), int(pts.size()), col32(kAccent), ImDrawFlags_Closed, 2.f * A.ui);
    }
    // size label
    if (!L.outlines.empty()) {
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
        for (auto& o : L.outlines) for (auto& q : o.loop) { a0 = std::min(a0, q[0]); a1 = std::max(a1, q[0]); b0 = std::min(b0, q[1]); b1 = std::max(b1, q[1]); }
        char t[64]; std::snprintf(t, sizeof(t), "%.0f × %.0f mm", (a1 - a0) * 1000, (b1 - b0) * 1000);
        dl->AddText(ImVec2(p0.x + 10 * A.ui, p0.y + 6 * A.ui), col32(kMuted), t);
    }
    // free points
    if (L.spec.family == LF_SERBEST) {
        ImVec2 m = ImGui::GetIO().MousePos;
        int hl = -1, hp = -1; float best = 10 * A.ui;
        for (size_t l = 0; l < L.spec.points.size(); ++l)
            for (size_t k = 0; k < L.spec.points[l].size(); ++k) {
                ImVec2 s = S(L.spec.points[l][k][0], L.spec.points[l][k][1]);
                float d = std::hypot(s.x - m.x, s.y - m.y);
                if (d < best) { best = d; hl = int(l); hp = int(k); }
            }
        for (size_t l = 0; l < L.spec.points.size(); ++l) {
            auto& P = L.spec.points[l];
            for (size_t k = 0; k < P.size(); ++k) {
                ImVec2 a = S(P[k][0], P[k][1]), b = S(P[(k + 1) % P.size()][0], P[(k + 1) % P.size()][1]);
                dl->AddLine(a, b, IM_COL32(255, 255, 255, 60), 1.f * A.ui);
            }
            for (size_t k = 0; k < P.size(); ++k) {
                ImVec2 s = S(P[k][0], P[k][1]);
                bool h = int(l) == hl && int(k) == hp;
                dl->AddCircleFilled(s, (h ? 6.5f : 5.f) * A.ui, h ? col32(kAccent) : IM_COL32(235, 235, 235, 230));
            }
        }
        if (hov && ImGui::IsMouseClicked(0) && hl >= 0) { lampPushUndo(); L.dragLoop = hl; L.dragPt = hp; }
        if (L.dragPt >= 0) {
            if (ImGui::IsMouseDown(0)) {
                P2 q = Inv(m);
                q[0] = std::round(q[0] * 1000) / 1000; q[1] = std::round(q[1] * 1000) / 1000;   // 1 mm steps
                auto& pt = L.spec.points[L.dragLoop][L.dragPt];
                if (pt != q) { pt = q; L.outlinesDirty = true; L.dirty = true; }
            } else { L.dragLoop = L.dragPt = -1; lampChanged(); }
        }
        if (hov && ImGui::IsMouseClicked(1) && hl >= 0 && L.spec.points[hl].size() > 3) {
            lampPushUndo(); L.spec.points[hl].erase(L.spec.points[hl].begin() + hp); lampChanged();
        }
        if (hov && ImGui::IsMouseDoubleClicked(0) && hl < 0) {
            // add a point on the nearest edge
            P2 q = Inv(m); int bl = -1, bk = -1; float bd = 1e9f;
            for (size_t l = 0; l < L.spec.points.size(); ++l) {
                auto& P = L.spec.points[l];
                for (size_t k = 0; k < P.size(); ++k) {
                    P2 a = P[k], b = P[(k + 1) % P.size()];
                    float ex = b[0] - a[0], ey = b[1] - a[1], ll = ex * ex + ey * ey;
                    float t = ll > 0 ? clampf(((q[0] - a[0]) * ex + (q[1] - a[1]) * ey) / ll, 0, 1) : 0;
                    float dx = a[0] + ex * t - q[0], dy = a[1] + ey * t - q[1], d = dx * dx + dy * dy;
                    if (d < bd) { bd = d; bl = int(l); bk = int(k); }
                }
            }
            if (bl >= 0) { lampPushUndo(); L.spec.points[bl].insert(L.spec.points[bl].begin() + bk + 1, q); lampChanged(); }
        }
    }
    dl->PopClipRect();
}

// current outline -> free points (Ramer-Douglas-Peucker, ~1.5 mm)
static void lampToFree() {
    if (L.outlines.empty()) return;
    std::vector<std::vector<P2>> out;
    for (auto& o : L.outlines) {
        const auto& P = o.loop;
        if (P.size() < 4) continue;
        std::vector<char> keep(P.size(), 0);
        std::function<void(size_t, size_t)> rdp = [&](size_t a, size_t b) {
            float best = 0; size_t bi = a;
            for (size_t i = a + 1; i < b; ++i) {
                float ex = P[b][0] - P[a][0], ey = P[b][1] - P[a][1], ll = std::sqrt(ex * ex + ey * ey) + 1e-9f;
                float d = std::fabs((P[i][0] - P[a][0]) * ey - (P[i][1] - P[a][1]) * ex) / ll;
                if (d > best) { best = d; bi = i; }
            }
            if (best > 0.0015f) { keep[bi] = 1; rdp(a, bi); rdp(bi, b); }
        };
        size_t h = P.size() / 2;
        keep[0] = keep[h] = 1;
        rdp(0, h); rdp(h, P.size() - 1);
        keep[P.size() - 1] = 1;
        std::vector<P2> q; for (size_t i = 0; i < P.size(); ++i) if (keep[i]) q.push_back(P[i]);
        // fewer points read better: keep at most 40
        while (q.size() > 40) { std::vector<P2> r; for (size_t i = 0; i < q.size(); i += 2) r.push_back(q[i]); q = r; }
        out.push_back(q);
    }
    if (out.empty()) return;
    LampSpec s = L.spec;
    s.family = LF_SERBEST; s.points = out; s.scale = 1.0f;
    lampSet(s);
    say("Şekil serbest çizime çevrildi: noktaları sürükleyebilirsin");
}

// ------------------------------------------------------------------ the tab
static void tabLamp() {
    sectionTitle("Far atölyesi", "Gerçek ölçüde far: şekli seç ya da çiz, içine projektör, LED, şerit koy. Oyun aynı kodla bu küçük tariften farı kendi kurar.");
    if (!L.err.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
        ImGui::TextWrapped("Bu ayarla far kurulamıyor: %s. Son çalışan hali ekranda.", L.err.c_str());
        ImGui::PopStyleColor();
    }
    // quick actions
    {
        float hw = (ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().ItemSpacing.x) / 3;
        if (ImGui::Button("Rastgele", ImVec2(hw, 0))) { L.seed = L.seed * 1664525u + 1013904223u; LampSpec s = randomLamp(L.seed % 100000); lampSet(s); L.tmpl = -1; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rastgele şekil ve iç parçalar");
        ImGui::SameLine();
        if (ImGui::Button("Aynı şekil, yeni iç", ImVec2(hw, 0))) {
            L.seed = L.seed * 1664525u + 1013904223u;
            LampSpec r = randomLamp(L.seed % 100000, L.spec.family == LF_SERBEST ? -1 : L.spec.family);
            LampSpec s = L.spec; s.groups = r.groups; s.finish = r.finish; s.led = r.led; lampSet(s);
        }
        ImGui::SameLine();
        if (ImGui::Button("Karıştır", ImVec2(hw, 0))) {
            L.seed = L.seed * 1664525u + 1013904223u;
            LampSpec other = randomLamp(L.seed % 100000, L.spec.family == LF_SERBEST ? -1 : L.spec.family);
            lampSet(mixLamps(L.spec, other, 0.35f, L.seed));
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Bu farı rastgele bir farla %%35 karıştırır");
        ImGui::BeginDisabled(L.undo.empty());
        if (ImGui::Button("Geri al", ImVec2(hw, 0))) { L.redo.push_back(L.spec); L.spec = L.undo.back(); L.undo.pop_back(); lampChanged(); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(L.redo.empty());
        if (ImGui::Button("Yinele", ImVec2(hw, 0))) { L.undo.push_back(L.spec); L.spec = L.redo.back(); L.redo.pop_back(); lampChanged(); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Checkbox("Kaporta", &L.showPanel)) lampChanged(false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Farın etrafına boyalı bir kaporta parçası koyar (yalnızca görünüm)");
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##lname", "Far adı", L.spec.name, sizeof(L.spec.name));

    // real-size templates
    sectionTitle("Gerçek ölçüden başla", "Standart ölçülü eski farlar ve dönem tipleri. Modern farların ölçüleri tahmini.");
    for (int i = 0; i < lampTemplateCount(); ++i) {
        ImGui::PushID(i);
        bool sel = L.tmpl == i;
        if (sel) ImGui::PushStyleColor(ImGuiCol_Header, kAccentDim);
        if (ImGui::Selectable(lampTemplateName(i), sel)) { lampSet(lampTemplate(i)); L.tmpl = i; }
        if (sel) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", lampTemplateDesc(i));
        ImGui::PopID();
    }

    // shape
    sectionTitle("Şekil", "Turuncu çizgi farın gerçek ölçüsü, ızgara 10 mm.");
    lampCanvas();
    if (L.spec.family == LF_SERBEST) {
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TextWrapped("Noktayı sürükle. Çizginin yanına çift tık nokta ekler, sağ tık siler. Köşeler kendiliğinden yuvarlanır.");
        ImGui::PopStyleColor();
        if (ImGui::Button("İkinci parça ekle", ImVec2(-1, 0))) {
            lampPushUndo();
            float y0 = 1e9f; for (auto& l : L.spec.points) for (auto& q : l) y0 = std::min(y0, q[1]);
            L.spec.points.push_back({{-0.08f, y0 - 0.10f}, {0.08f, y0 - 0.10f}, {0.08f, y0 - 0.05f}, {-0.08f, y0 - 0.05f}});
            lampChanged();
        }
        if (L.spec.points.size() > 1 && ImGui::Button("Son parçayı sil", ImVec2(-1, 0))) { lampPushUndo(); L.spec.points.pop_back(); lampChanged(); }
    } else {
        if (ImGui::Button("Serbest çizime çevir", ImVec2(-1, 0))) lampToFree();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Bu şekli noktalara çevirir, sonra noktaları elle sürüklersin");
    }
    {
        int f = L.spec.family;
        ImGui::TextUnformatted("Şekil ailesi");
        if (lampCombo("fam", &f, LF_COUNT, lampFamilyName)) {
            LampSpec s = L.spec; L.undo.pop_back();
            if (f == LF_SERBEST) { L.spec = s; lampToFree(); }
            else { lampDefaultShape(s, f); s.family = f; lampSet(s); }
        }
        int n = 0; const int* ps = lampFamilyParams(L.spec.family, &n);
        bool ch = false;
        for (int i = 0; i < n; ++i) {
            const LampParamInfo& pi = lampParamInfo(ps[i]);
            float* v = &L.spec.shape[ps[i]];
            bool deg = std::strstr(pi.label, "derece") != nullptr;
            if (pi.integer) {
                int iv = int(std::lround(*v));
                if (lampIntSlider(pi.id, pi.label, &iv, int(pi.minV), int(pi.maxV))) { *v = float(iv); ch = true; }
            } else if (deg) ch |= lampSlider(pi.id, pi.label, v, pi.minV, pi.maxV, "%.0f°", *v);
            else if (pi.maxV <= 1.0f && pi.minV >= -1.0f && std::strstr(pi.id, "uc_") == pi.id) ch |= lampSlider(pi.id, pi.label, v, pi.minV, pi.maxV, "%.2f", *v);
            else if (!std::strcmp(pi.id, "incelme") || !std::strcmp(pi.id, "yatik")) ch |= lampSlider(pi.id, pi.label, v, pi.minV, pi.maxV, "%.2f", *v);
            else ch |= lampMm(pi.id, pi.label, v, pi.minV, pi.maxV);
        }
        ch |= lampSlider("olcek", "Ölçek (bütün şekil)", &L.spec.scale, 0.6f, 1.6f, "%.2f", L.spec.scale);
        if (ch) lampChanged();
    }
    sectionTitle("Gövdeye oturuş");
    {
        bool ch = false;
        ch |= lampMm("sweep", "Dış ucun geriye kıvrılması", &L.spec.sweep, 0.0f, 0.24f);
        ch |= lampSlider("vcurv", "Camın dikey kavisi", &L.spec.vcurv, 0.0f, 2.0f, "%.2f", L.spec.vcurv);
        ch |= lampMm("depth", "Kasa derinliği", &L.spec.depth, 0.12f, 0.30f);
        ch |= lampMm("frit", "Cam kenarındaki siyah baskı", &L.spec.frit, 0.0025f, 0.0065f);
        if (ch) lampChanged();
    }
    sectionTitle("Malzeme");
    {
        static const char* fin[LFI_COUNT]; static const char* led[LLED_COUNT];
        for (int i = 0; i < LFI_COUNT; ++i) fin[i] = lampFinishName(i);
        for (int i = 0; i < LLED_COUNT; ++i) led[i] = lampLedName(i);
        int f = L.spec.finish, l = L.spec.led;
        if (chips("fin", fin, LFI_COUNT, &f)) { lampPushUndo(); L.spec.finish = f; lampChanged(false); }
        {   const char* bez[LBZ_COUNT]; for (int i = 0; i < LBZ_COUNT; ++i) bez[i] = lampBezelName(i);
            ImGui::TextUnformatted("Far içinin kalıbı"); int b = L.spec.bezel;
            if (chips("bez", bez, LBZ_COUNT, &b)) { lampPushUndo(); L.spec.bezel = b; lampChanged(false); } }
        if (chips("led", led, LLED_COUNT, &l)) { lampPushUndo(); L.spec.led = l; lampChanged(false); }
        static const char* tin[LTN_COUNT]; for (int i = 0; i < LTN_COUNT; ++i) tin[i] = lampTintName(i);
        int t = L.spec.tint;
        if (chips("tint", tin, LTN_COUNT, &t)) { lampPushUndo(); L.spec.tint = t; lampChanged(false); }
    }

    // inner part groups
    sectionTitle("İç parçalar", "Her grup aynı türden parçalar: sayısını, yerini, boyunu, işlevini değiştir. Sığmayan parça önce küçülür, yine sığmazsa konmaz.");
    if (L.built && L.partsShown) {
        ImGui::PushStyleColor(ImGuiCol_Text, L.build.skipped ? kAccent : kMuted);
        ImGui::TextWrapped("%zu parça yerleşti%s%s", L.build.placed.size(),
                           L.build.skipped ? ", sığmayan: " : "", L.build.skipped ? std::to_string(L.build.skipped).c_str() : "");
        if (L.build.fallbackMain) ImGui::TextWrapped("Kısa far olan parça sığmadı, öne küçük kısa far hücreleri kondu.");
        ImGui::PopStyleColor();
    }
    int podCount = std::max(1, int(L.outlines.size()));
    int del = -1, up = -1;
    for (size_t gi = 0; gi < L.spec.groups.size(); ++gi) {
        LampGroup& g = L.spec.groups[gi];
        ImGui::PushID(int(gi) + 500);
        char head[128];
        std::snprintf(head, sizeof(head), "%zu. %s · %s · %d adet###g", gi + 1, lampPartName(g.type), lampFuncName(g.func), g.count * std::max(1, g.rows));
        if (ImGui::CollapsingHeader(head, gi == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            bool ch = false;
            ImGui::TextUnformatted("Tür"); ch |= lampCombo("type", &g.type, LP_COUNT, lampPartName);
            if (ch) { LampGroup d = lampDefaultGroup(g.type); g.size = d.size; g.style = 0; }
            ImGui::TextUnformatted("İşlev"); ch |= lampCombo("func", &g.func, LFN_COUNT, lampFuncName);
            ImGui::TextUnformatted("Dizilim"); ch |= lampCombo("lay", &g.layout, LL_COUNT, lampLayoutName);
            {
                std::vector<const char*> st; for (int s = 0; s < lampStyleCount(g.type); ++s) st.push_back(lampStyleName(g.type, s));
                int s = g.style;
                if (st.size() > 1 && chips("style", st.data(), int(st.size()), &s)) { lampPushUndo(); g.style = s; ch = true; }
            }
            if (g.layout != LL_TEK) ch |= lampIntSlider("count", "Sayı", &g.count, 1, 16);
            if (g.layout == LL_SIRA) ch |= lampIntSlider("rows", "Sıra", &g.rows, 1, 3);
            if (podCount > 1) ch |= lampIntSlider("pod", "Hangi parçada", &g.pod, 0, podCount - 1);
            ch |= lampSlider("start", g.layout == LL_TEK ? "Yeri (boyunca)" : "Başlangıç (boyunca)", &g.start, 0.f, 1.f, "%.0f%%", g.start * 100);
            if (g.layout != LL_TEK) ch |= lampSlider("end", "Bitiş (boyunca)", &g.end, 0.f, 1.f, "%.0f%%", g.end * 100);
            if (g.layout == LL_KENAR) ch |= lampMm("inset", "Kenardan uzaklık", &g.inset, 0.008f, 0.030f);
            else ch |= lampSlider("off", "Yukarı / aşağı", &g.offset, -1.f, 1.f, "%.2f", g.offset);
            {
                float lo, hi; lampSizeRange(g.type, &lo, &hi);
                char lab[96]; std::snprintf(lab, sizeof(lab), "Boy (%s)", lampSizeMeaning(g.type));
                ch |= lampMm("size", lab, &g.size, lo, hi);
            }
            ch |= lampSlider("ang", "Açı", &g.angle, -60.f, 60.f, "%.0f°", g.angle);
            float bw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (gi > 0 && ImGui::Button("Yukarı al", ImVec2(bw, 0))) up = int(gi);
            if (gi > 0) ImGui::SameLine();
            if (ImGui::Button("Grubu sil", ImVec2(gi > 0 ? bw : -1, 0))) del = int(gi);
            if (ch) lampChanged(false);
            ImGui::Dummy(ImVec2(0, 4 * A.ui));
        }
        ImGui::PopID();
    }
    if (del >= 0) { lampPushUndo(); L.spec.groups.erase(L.spec.groups.begin() + del); lampChanged(false); }
    if (up > 0) { lampPushUndo(); std::swap(L.spec.groups[up], L.spec.groups[up - 1]); lampChanged(false); }
    {
        float bw = ImGui::GetContentRegionAvail().x * 0.55f;
        ImGui::SetNextItemWidth(bw);
        ImGui::PushID("addt");
        if (ImGui::BeginCombo("##add", lampPartName(L.addType))) {
            for (int i = 0; i < LP_COUNT; ++i) if (ImGui::Selectable(lampPartName(i), i == L.addType)) L.addType = i;
            ImGui::EndCombo();
        }
        ImGui::PopID();
        ImGui::SameLine();
        if (ImGui::Button("Grup ekle", ImVec2(-1, 0))) { lampPushUndo(); L.spec.groups.push_back(lampDefaultGroup(L.addType)); lampChanged(false); }
    }
}

// right panel while the lamp is on screen
static void rightPanelLamp() {
    ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Oyuna aktar"); ImGui::PopFont();
    auto vv = saveLamp(L.spec);
    ImGui::PushFont(A.fHead, A.fHead->LegacySize * 1.9f);
    ImGui::TextColored(kAccent, "%zu", vv.size());
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 14 * A.ui);
    ImGui::TextUnformatted("bayt");
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("Bu farın tarifi (.vfar). Oyun yüklerken aynı kodla camı, kasayı, iç parçaları ve kaportadaki yuvayı kurar.");
    ImGui::PopStyleColor();
    if (L.built) {
        size_t tris = 0; for (auto& p : L.build.mesh.parts) if (p.name != "Preview_Panel") tris += p.indices.size() / 3;
        if (ImGui::BeginTable("lampinfo", 2, ImGuiTableFlags_SizingStretchProp)) {
            auto row = [](const char* a, const std::string& b) { ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextDisabled("%s", a); ImGui::TableNextColumn(); ImGui::TextUnformatted(b.c_str()); };
            char t[64];
            std::snprintf(t, sizeof(t), "%.0f × %.0f mm", L.build.size[0] * 1000, L.build.size[1] * 1000); row("Ön yüz", t);
            std::snprintf(t, sizeof(t), "%.0f mm", L.build.size[2] * 1000); row("Derinlik", t);
            std::snprintf(t, sizeof(t), "%zu", tris); row("Üçgen", t);
            std::snprintf(t, sizeof(t), "%.0f ms", L.ms); row("Kurulum", t);
            std::snprintf(t, sizeof(t), "%zu", L.build.placed.size()); row("İç parça", t);
            ImGui::EndTable();
        }
    }
    ImGui::Dummy(ImVec2(0, 4 * A.ui));
    ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.58f, 0.34f, 1));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.06f, 0.05f, 1));
    if (ImGui::Button("Araca tak", ImVec2(-1, 36 * A.ui)) && L.err.empty()) {
        pushUndo();
        A.spec.lamp = saveLamp(L.spec);
        const bool changedGrille = selectHeadlamp(A.spec, kitModCount(*A.kit, MS_HEADLAMP));
        changed();
        A.tab = 1;
        say(changedGrille ? "Fara yer açmak için ızgara değişti. Geri almak için Ctrl+Z." :
            std::string("Far takıldı: ") + L.spec.name);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Farı bu arabaya takar: sac farın çizgisinden kesilir, far burna göre ölçeklenir ve tarifin içinde saklanır");
    if (ImGui::Button("Farı kaydet (.vfar)", ImVec2(-1, 0))) lampSave();
    ImGui::PopStyleColor(3);
    if (ImGui::Button("Blender (.glb, sağ + sol)", ImVec2(-1, 0))) lampExportGlb();
    if (ImGui::Button("Klasörü aç", ImVec2(-1, 0))) { makeDir(A.outDir); makeDir(lampDir()); openFolder(lampDir()); }
    if (!L.saved.empty()) {
        ImGui::Dummy(ImVec2(0, 4 * A.ui));
        ImGui::PushFont(A.fHead, A.fHead->LegacySize); ImGui::TextUnformatted("Kayıtlı farlar"); ImGui::PopFont();
        ImGui::BeginChild("##lsaved", ImVec2(0, std::min(180.f * A.ui, (L.saved.size() * 30.f + 8) * A.ui)), 0);
        for (auto& f : L.saved) if (ImGui::Selectable(f.c_str())) lampLoad(f);
        ImGui::EndChild();
    }
}
