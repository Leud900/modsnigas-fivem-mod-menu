// ImGui menu: dark, minimal, left category bar.
// All options only change local UI state and call empty stubs (features.cpp).
#include "menu.h"
#include "features.h"
#include "imgui.h"

namespace {

constexpr int kCategoryCount = 6;
const char* const kCategories[kCategoryCount] = { "Aim", "ESP", "Self", "Vehicle", "Settings", "Safety" };

struct MenuState {
    bool open = false;
    int category = 0;

    // Draggable window position (pixels, screen space).
    ImVec2 pos = ImVec2(0.0f, 0.0f);
    bool posInit = false;

    // Aim
    bool silentAim = false;
    float silentAimFov = 90.0f;
    bool triggerbot = false;
    int triggerDelay = 50;

    // ESP
    bool skeleton = false;
    float skeletonColor[4] = { 0.69f, 0.55f, 1.00f, 1.00f };
    bool headCircle = false;
    float headCircleColor[4] = { 1.00f, 0.78f, 0.28f, 1.00f };
    bool tracer = false;
    int tracerMode = 0; // 0 = Top, 1 = Crosshair, 2 = Bottom
    float tracerColor[4] = { 0.31f, 0.82f, 1.00f, 1.00f };
    bool box = false;
    float boxColor[4] = { 0.54f, 0.95f, 0.62f, 1.00f };

    // Self
    bool noClip = false;
    bool shrink = false;
    bool fastRun = false;
    bool noStamina = false;
    bool highJump = false;

    // Settings
    float accent[4] = { 0.49f, 0.36f, 1.00f, 1.00f };

    // Safety
    bool antiBan = false;
    bool bypassFiveGuard = false;
    bool bypassWave = false;
    bool bypassElectron = false;
};

MenuState g_state;

float Clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

ImVec4 Accent() {
    return ImVec4(g_state.accent[0], g_state.accent[1], g_state.accent[2], 1.0f);
}

ImVec4 AccentHover() {
    ImVec4 c = Accent();
    return ImVec4(Clamp01(c.x + 0.08f), Clamp01(c.y + 0.08f), Clamp01(c.z + 0.08f), 1.0f);
}

ImVec4 AccentDim() {
    ImVec4 c = Accent();
    return ImVec4(c.x * 0.40f, c.y * 0.40f, c.z * 0.40f, 1.0f);
}

ImU32 AccentU32() {
    return ImGui::ColorConvertFloat4ToU32(Accent());
}

void InitStyle() {
    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 12.0f;
    s.ChildRounding = 0.0f;
    s.FrameRounding = 6.0f;
    s.GrabRounding = 6.0f;
    s.PopupRounding = 6.0f;
    s.ScrollbarRounding = 6.0f;
    s.WindowBorderSize = 0.0f;
    s.ChildBorderSize = 0.0f;
    s.FrameBorderSize = 0.0f;
    s.WindowPadding = ImVec2(0.0f, 0.0f);
    s.FramePadding = ImVec2(10.0f, 6.0f);
    s.ItemSpacing = ImVec2(10.0f, 10.0f);
    s.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.063f, 0.078f, 0.98f);
    s.Colors[ImGuiCol_ChildBg] = ImVec4(0.071f, 0.082f, 0.102f, 1.0f);
    s.Colors[ImGuiCol_Text] = ImVec4(0.93f, 0.94f, 0.97f, 1.0f);
    s.Colors[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.47f, 0.53f, 1.0f);
    s.Colors[ImGuiCol_Separator] = ImVec4(0.16f, 0.18f, 0.23f, 1.0f);
}

// Pill toggle switch with label drawn by hand.
bool Toggle(const char* label, bool* value) {
    ImGui::PushID(label);
    const float h = ImGui::GetFrameHeight();
    const float w = 38.0f;
    const ImVec2 p = ImGui::GetCursorScreenPos();

    const bool pressed = ImGui::InvisibleButton("##switch", ImVec2(w, h));
    if (pressed) *value = !*value;
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bg = *value ? AccentU32() : ImGui::GetColorU32(ImVec4(0.20f, 0.22f, 0.28f, 1.0f));
    if (hovered && !*value) bg = ImGui::GetColorU32(ImVec4(0.26f, 0.29f, 0.36f, 1.0f));

    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, h * 0.5f);

    const float r = (h - 6.0f) * 0.5f;
    const float knobX = *value ? (p.x + w - 3.0f - r) : (p.x + 3.0f + r);
    dl->AddCircleFilled(ImVec2(knobX, p.y + h * 0.5f), r, IM_COL32(255, 255, 255, 255));

    const float textY = p.y + (h - ImGui::GetTextLineHeight()) * 0.5f;
    dl->AddText(ImVec2(p.x + w + 10.0f, textY), ImGui::GetColorU32(ImGuiCol_Text), label);

    ImGui::PopID();
    return pressed;
}

void ColorPicker(const char* id, float color[4]) {
    ImGui::ColorEdit4(id, color,
        ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel |
            ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf);
}

bool CategoryButton(const char* label, bool selected) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 size(140.0f, 36.0f);
    const bool pressed = ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), AccentU32(), 8.0f);
    } else if (hovered) {
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(255, 255, 255, 14), 8.0f);
    }

    const ImU32 textColor = selected ? IM_COL32(255, 255, 255, 255)
        : (hovered ? IM_COL32(235, 238, 245, 255) : IM_COL32(165, 172, 190, 255));
    const float textY = p.y + (size.y - ImGui::GetTextLineHeight()) * 0.5f;
    dl->AddText(ImVec2(p.x + 14.0f, textY), textColor, label);
    return pressed;
}

void Section(const char* title) {
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.50f, 0.53f, 0.62f, 1.0f), "%s", title);
    ImGui::Separator();
    ImGui::Spacing();
}

void RowSliderFloat(const char* label, bool* value, float* v, float minV, float maxV, const char* format) {
    Toggle(label, value);
    ImGui::SameLine(220.0f);
    ImGui::SetNextItemWidth(170.0f);
    ImGui::PushID(label);
    ImGui::SliderFloat("##slider", v, minV, maxV, format);
    ImGui::PopID();
}

void RowSliderInt(const char* label, bool* value, int* v, int minV, int maxV, const char* format) {
    Toggle(label, value);
    ImGui::SameLine(220.0f);
    ImGui::SetNextItemWidth(170.0f);
    ImGui::PushID(label);
    ImGui::SliderInt("##slider", v, minV, maxV, format);
    ImGui::PopID();
}

void RowColor(const char* label, bool* value, const char* colorId, float color[4]) {
    Toggle(label, value);
    ImGui::SameLine(220.0f);
    ColorPicker(colorId, color);
}

// ---------------------------------------------------------------------------
// Categories
// ---------------------------------------------------------------------------
void RenderAim() {
    Section("AIM ASSIST");
    RowSliderFloat("Silent Aim", &g_state.silentAim, &g_state.silentAimFov, 10.0f, 360.0f, "FOV %.0f");
    RowSliderInt("Triggerbot", &g_state.triggerbot, &g_state.triggerDelay, 0, 500, "Delay %d ms");

    // Empty stubs.
    Feature_SilentAim(g_state.silentAim, g_state.silentAimFov);
    Feature_Triggerbot(g_state.triggerbot, g_state.triggerDelay);
}

void RenderEsp() {
    Section("PLAYER ESP");
    RowColor("Skeleton ESP", &g_state.skeleton, "##skeletonColor", g_state.skeletonColor);
    RowColor("Head Circle", &g_state.headCircle, "##headCircleColor", g_state.headCircleColor);

    Toggle("Tracer", &g_state.tracer);
    ImGui::SameLine(220.0f);
    ImGui::SetNextItemWidth(104.0f);
    ImGui::Combo("##tracerMode", &g_state.tracerMode, "Top\0Crosshair\0Bottom\0");
    ImGui::SameLine();
    ColorPicker("##tracerColor", g_state.tracerColor);

    RowColor("Box", &g_state.box, "##boxColor", g_state.boxColor);

    // Local drawing preview only. It does not show real players.
    ImGui::Spacing();
    {
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 size(220.0f, 112.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(10, 12, 17, 255), 8.0f);
        dl->AddRect(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(40, 44, 56, 255), 8.0f);
        ImGui::Dummy(size);

        auto col4 = [](const float c[4], float a) {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3] * a));
        };
        const ImVec2 c(p0.x + size.x * 0.5f, p0.y + size.y * 0.5f);
        const float bw = 36.0f;
        const float bh = 84.0f;
        const ImVec2 tl(c.x - bw * 0.5f, c.y - bh * 0.5f);
        const ImVec2 br(c.x + bw * 0.5f, c.y + bh * 0.5f);

        if (g_state.tracer) {
            const float startY = g_state.tracerMode == 0 ? p0.y
                : (g_state.tracerMode == 1 ? c.y : p0.y + size.y);
            dl->AddLine(ImVec2(c.x, startY), ImVec2(c.x, tl.y + bh * 0.28f), col4(g_state.tracerColor, 0.9f), 1.5f);
        }
        if (g_state.box) {
            dl->AddRect(tl, br, col4(g_state.boxColor, 0.9f), 0.0f, 0, 1.5f);
        }
        if (g_state.headCircle) {
            dl->AddCircle(ImVec2(c.x, tl.y + 9.0f), 9.0f, col4(g_state.headCircleColor, 0.95f), 32, 1.5f);
        }
        if (g_state.skeleton) {
            const ImU32 sc = col4(g_state.skeletonColor, 0.95f);
            const ImVec2 head(c.x, tl.y + 9.0f);
            const ImVec2 neck(c.x, tl.y + 20.0f);
            const ImVec2 pelvis(c.x, tl.y + 50.0f);
            const ImVec2 lsh(c.x - 14.0f, tl.y + 28.0f);
            const ImVec2 rsh(c.x + 14.0f, tl.y + 28.0f);
            const ImVec2 lhand(c.x - 19.0f, tl.y + 48.0f);
            const ImVec2 rhand(c.x + 19.0f, tl.y + 48.0f);
            dl->AddLine(head, neck, sc, 1.5f);
            dl->AddLine(neck, pelvis, sc, 1.5f);
            dl->AddLine(neck, lsh, sc, 1.5f);
            dl->AddLine(lsh, lhand, sc, 1.5f);
            dl->AddLine(neck, rsh, sc, 1.5f);
            dl->AddLine(rsh, rhand, sc, 1.5f);
            dl->AddLine(pelvis, ImVec2(c.x - 10.0f, br.y), sc, 1.5f);
            dl->AddLine(pelvis, ImVec2(c.x + 10.0f, br.y), sc, 1.5f);
        }
        if (!g_state.skeleton && !g_state.headCircle && !g_state.tracer && !g_state.box) {
            const char* msg = "No option active";
            const ImVec2 ts = ImGui::CalcTextSize(msg);
            dl->AddText(ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f),
                ImGui::GetColorU32(ImVec4(0.45f, 0.48f, 0.56f, 1.0f)), msg);
        }
    }

    // Empty stubs.
    Feature_SkeletonEsp(g_state.skeleton, g_state.skeletonColor);
    Feature_HeadCircleEsp(g_state.headCircle, g_state.headCircleColor);
    Feature_TracerEsp(g_state.tracer, g_state.tracerMode, g_state.tracerColor);
    Feature_BoxEsp(g_state.box, g_state.boxColor);
}

void RenderSelf() {
    Section("HEAL");
    if (ImGui::Button("Heal Health", ImVec2(150.0f, 32.0f))) Feature_HealHealth();
    ImGui::SameLine();
    if (ImGui::Button("Heal Armor", ImVec2(150.0f, 32.0f))) Feature_HealArmor();

    Section("MOVEMENT");
    Toggle("No Clip", &g_state.noClip);
    Toggle("Shrink", &g_state.shrink);
    Toggle("Fast Run", &g_state.fastRun);
    Toggle("No Stamina", &g_state.noStamina);
    Toggle("High Jump", &g_state.highJump);

    // Empty stubs.
    Feature_NoClip(g_state.noClip);
    Feature_Shrink(g_state.shrink);
    Feature_FastRun(g_state.fastRun);
    Feature_NoStamina(g_state.noStamina);
    Feature_HighJump(g_state.highJump);
}

void RenderVehicle() {
    Section("VEHICLE & WEAPONS");
    if (ImGui::Button("Vehicle Spawner", ImVec2(-1.0f, 34.0f))) Feature_VehicleSpawner();
    if (ImGui::Button("Weapon Spawner", ImVec2(-1.0f, 34.0f))) Feature_WeaponSpawner();
    if (ImGui::Button("Ammo Full", ImVec2(-1.0f, 34.0f))) Feature_AmmoFull();
    if (ImGui::Button("Force Weapon Wheel", ImVec2(-1.0f, 34.0f))) Feature_ForceWeaponWheel();
}

void RenderSettings() {
    Section("APPEARANCE");
    ImGui::TextUnformatted("Menu Color");
    ImGui::SameLine(220.0f);
    ColorPicker("##menuColor", g_state.accent);

    Section("SESSION");
    if (ImGui::Button("Eject Menu", ImVec2(-1.0f, 34.0f))) {
        g_state.open = false;
    }
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.50f, 0.53f, 0.62f, 1.0f), "Press INSERT to toggle the menu.");
}

void RenderSafety() {
    Section("PROTECTION");
    auto row = [](const char* label, bool* value) {
        Toggle(label, value);
        ImGui::SameLine(300.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImVec4(0.96f, 0.70f, 0.26f, 1.0f), "in progress");
    };
    row("Antiban", &g_state.antiBan);
    row("Bypass FiveGuard", &g_state.bypassFiveGuard);
    row("Bypass Wave", &g_state.bypassWave);
    row("Bypass Electron", &g_state.bypassElectron);

    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.50f, 0.53f, 0.62f, 1.0f),
        "Placeholders only. No function is implemented.");

    // Empty stubs.
    Feature_AntiBan(g_state.antiBan);
    Feature_BypassFiveGuard(g_state.bypassFiveGuard);
    Feature_BypassWave(g_state.bypassWave);
    Feature_BypassElectron(g_state.bypassElectron);
}

} // namespace

void Menu_Toggle() {
    g_state.open = !g_state.open;
}

void Menu_SetOpen(bool open) {
    g_state.open = open;
}

bool Menu_IsOpen() {
    return g_state.open;
}

bool Menu_HasOverlayVisuals() {
    // Silent Aim shows the FOV circle, sized by the FOV slider.
    return g_state.silentAim;
}

void Menu_RenderOverlay() {
    if (!g_state.silentAim) return;

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 center(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f);
    // FOV 90 = a quarter of the screen height. The slider (10..360) scales it.
    const float radius = (g_state.silentAimFov / 90.0f) * (vp->WorkSize.y * 0.25f);

    // Foreground list: the circle stays visible above the menu while the slider is moved.
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(g_state.accent[0], g_state.accent[1], g_state.accent[2], 0.9f));
    dl->AddCircle(center, radius, col, 96, 2.0f);
    dl->AddCircleFilled(center, 3.0f, col);
}

void Menu_Render() {
    if (!g_state.open) return;

    static bool styleReady = false;
    if (!styleReady) {
        InitStyle();
        styleReady = true;
    }

    ImVec4 accent = Accent();
    ImGui::PushStyleColor(ImGuiCol_CheckMark, accent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, accent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, AccentHover());
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.13f, 0.15f, 0.21f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, AccentHover());
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.10f, 0.12f, 0.16f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.14f, 0.16f, 0.22f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.17f, 0.19f, 0.26f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Header, accent);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, AccentHover());
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, AccentHover());
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.16f, 0.18f, 0.23f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.09f, 0.10f, 0.13f, 1.0f));

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (!g_state.posInit) {
        g_state.pos = ImVec2(viewport->WorkPos.x + (viewport->WorkSize.x - 640.0f) * 0.5f,
            viewport->WorkPos.y + (viewport->WorkSize.y - 440.0f) * 0.5f);
        g_state.posInit = true;
    }
    // Keep the window inside the screen while dragging.
    {
        const float minX = viewport->WorkPos.x;
        const float minY = viewport->WorkPos.y;
        const float maxX = minX + viewport->WorkSize.x - 640.0f;
        const float maxY = minY + viewport->WorkSize.y - 440.0f;
        if (g_state.pos.x < minX) g_state.pos.x = minX;
        if (g_state.pos.y < minY) g_state.pos.y = minY;
        if (maxX > minX && g_state.pos.x > maxX) g_state.pos.x = maxX;
        if (maxY > minY && g_state.pos.y > maxY) g_state.pos.y = maxY;
    }
    ImGui::SetNextWindowPos(g_state.pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
    ImGui::Begin("##modsnigas_menu", nullptr, flags);

    const ImVec2 windowPos = ImGui::GetWindowPos();

    // ---- Sidebar ----
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.055f, 0.063f, 0.078f, 1.0f));
    ImGui::BeginChild("##sidebar", ImVec2(164.0f, 0.0f), ImGuiChildFlags_None);

    ImGui::SetCursorPos(ImVec2(18.0f, 22.0f));
    ImGui::TextColored(accent, "modsnigas");
    ImGui::SetCursorPos(ImVec2(18.0f, 40.0f));
    ImGui::TextColored(ImVec4(0.45f, 0.48f, 0.56f, 1.0f), "FiveM b3095");

    for (int i = 0; i < kCategoryCount; ++i) {
        ImGui::SetCursorPos(ImVec2(12.0f, 84.0f + static_cast<float>(i) * 43.0f));
        if (CategoryButton(kCategories[i], g_state.category == i)) {
            g_state.category = i;
        }
    }

    ImGui::SetCursorPos(ImVec2(18.0f, 398.0f));
    ImGui::TextColored(ImVec4(0.40f, 0.43f, 0.51f, 1.0f), "INSERT  toggle");

    ImGui::EndChild();
    ImGui::PopStyleColor();

    // Divider between sidebar and content.
    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(windowPos.x + 164.0f, windowPos.y),
        ImVec2(windowPos.x + 164.0f, windowPos.y + 440.0f),
        IM_COL32(255, 255, 255, 20));

    // ---- Content ----
    ImGui::SetCursorPos(ImVec2(164.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 24.0f));
    ImGui::BeginChild("##content", ImVec2(476.0f, 440.0f), ImGuiChildFlags_None);

    // Drag handle: the content header moves the whole menu.
    {
        ImGui::PushID("##dragbar");
        const ImVec2 dragPos = ImGui::GetCursorScreenPos();
        const float dragWidth = ImGui::GetContentRegionAvail().x;
        ImGui::InvisibleButton("##drag", ImVec2(dragWidth, 28.0f));
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        if (ImGui::IsItemActive()) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            g_state.pos.x += delta.x;
            g_state.pos.y += delta.y;
        }
        ImDrawList* headerDraw = ImGui::GetWindowDrawList();
        headerDraw->AddText(dragPos, ImGui::GetColorU32(accent), kCategories[g_state.category]);
        const char* hint = "drag to move";
        const ImVec2 hintSize = ImGui::CalcTextSize(hint);
        headerDraw->AddText(ImVec2(dragPos.x + dragWidth - hintSize.x, dragPos.y + (28.0f - hintSize.y) * 0.5f),
            ImGui::GetColorU32(ImVec4(0.45f, 0.48f, 0.56f, 1.0f)), hint);
        ImGui::PopID();
    }
    ImGui::Separator();
    ImGui::Spacing();

    switch (g_state.category) {
    case 0: RenderAim(); break;
    case 1: RenderEsp(); break;
    case 2: RenderSelf(); break;
    case 3: RenderVehicle(); break;
    case 4: RenderSettings(); break;
    case 5: RenderSafety(); break;
    default: break;
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::End();
    ImGui::PopStyleColor(14);
}
