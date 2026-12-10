// SensiPanel - ImGui draw-list UI. Everything is drawn in "dp" units * scale so
// text stays readable on phones. All switches are plain bools (UI demo only).
#define IMGUI_DEFINE_MATH_OPERATORS
#include "ui.h"
#include "gl_backend.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <vector>

// ------------------------------------------------------------------ branding
static const char* NAME1   = "SENSI";
static const char* NAME2   = "CHAK4";
static const char* LINK    = "discord.gg/yourlink";
static const char* LICENSE = "Demo Build";

// ------------------------------------------------------------------ state
namespace
{
    // ---- globals
    ImFont* g_font = nullptr;
    ImFont* g_icon = nullptr;
    float   g_density = 2.f;     // physical px per dp
    float   g_uiscale = 1.f;     // user "UI Scale" slider
    float   g_S = 2.f;           // density * uiscale
    float   g_W = 0.f, g_H = 0.f;
    float   g_alpha = 1.f;       // global alpha multiplier for C()
    float   g_time = 0.f;
    float   g_open = 0.f;        // open animation 0..1
    float   g_tab_t = 1.f;       // tab switch animation
    int     g_tab = 0;
    int     g_action = 0;
    bool    g_ready = false;
    bool    g_clear_mouse = false;

    inline float D(float v) { return v * g_S; }
    inline float approach(float v, float t, float k, float dt) { return v + (t - v) * (1.f - expf(-k * dt)); }
    inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
    inline bool  inside(ImVec2 mn, ImVec2 mx, ImVec2 p) { return p.x >= mn.x && p.x < mx.x && p.y >= mn.y && p.y < mx.y; }

    // ---- colours (alpha is multiplied by the global alpha)
    inline ImU32 C(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, (int)(a * g_alpha)); }
    inline ImU32 Am(ImU32 c, float m)
    {
        int a = (int)(((c >> IM_COL32_A_SHIFT) & 0xFF) * m);
        return (c & 0x00FFFFFFu) | ((ImU32)a << IM_COL32_A_SHIFT);
    }
    inline ImU32 Mix(ImU32 a, ImU32 b, float t)
    {
        auto ch = [](ImU32 c, int s) { return (int)((c >> s) & 0xFF); };
        return IM_COL32(
            ch(a, IM_COL32_R_SHIFT) + (int)((ch(b, IM_COL32_R_SHIFT) - ch(a, IM_COL32_R_SHIFT)) * t),
            ch(a, IM_COL32_G_SHIFT) + (int)((ch(b, IM_COL32_G_SHIFT) - ch(a, IM_COL32_G_SHIFT)) * t),
            ch(a, IM_COL32_B_SHIFT) + (int)((ch(b, IM_COL32_B_SHIFT) - ch(a, IM_COL32_B_SHIFT)) * t),
            ch(a, IM_COL32_A_SHIFT) + (int)((ch(b, IM_COL32_A_SHIFT) - ch(a, IM_COL32_A_SHIFT)) * t));
    }
    inline ImU32 RED()     { return C(214, 30, 36); }
    inline ImU32 RED_HI()  { return C(255, 70, 70); }
    inline ImU32 RED_DIM() { return C(120, 14, 18); }
    inline ImU32 TXT()     { return C(236, 236, 242); }
    inline ImU32 DIM()     { return C(132, 132, 148); }
    inline ImU32 WID()     { return C(26, 26, 33); }

    // ---- icons (fontello codepoints)
    enum : unsigned {
        IC_COG = 0xE0B7, IC_CHECK = 0xE09C, IC_HOME = 0xEB25, IC_EYE = 0xEA3D, IC_TARGET = 0xEABA,
        IC_SEARCH = 0xE0B2, IC_OFF = 0xEB92, IC_USERS = 0xEB10, IC_CODE = 0xF121, IC_DROP = 0xEAE4,
        IC_BOX = 0xEA69, IC_CLOCK = 0xE0CD, IC_LEFT = 0xEA8B, IC_RIGHT = 0xEA8C, IC_DOWN = 0xEA8A,
        IC_LOCK = 0xE9C8
    };
    const char* Ico(unsigned cp)
    {
        static char bufs[16][8];
        static int n = 0;
        char* b = bufs[n++ & 15];
        memset(b, 0, 8);
        ImTextCharToUtf8(b, cp);
        return b;
    }

    // ---- text helpers
    float TextW(float sz, const char* s) { return g_font->CalcTextSizeA(sz, FLT_MAX, 0.f, s).x; }
    void Text(ImDrawList* dl, ImVec2 p, float sz, ImU32 c, const char* s, bool bold = false)
    {
        p.x = floorf(p.x + 0.5f); p.y = floorf(p.y + 0.5f);
        dl->AddText(g_font, sz, p, c, s);
        if (bold) dl->AddText(g_font, sz, ImVec2(p.x + fmaxf(0.7f, sz * 0.035f), p.y), c, s);
    }
    // text vertically centred on cy
    void TextC(ImDrawList* dl, float x, float cy, float sz, ImU32 c, const char* s, bool bold = false)
    {
        Text(dl, ImVec2(x, cy - sz * 0.54f), sz, c, s, bold);
    }
    void TextMid(ImDrawList* dl, ImVec2 mn, ImVec2 mx, float sz, ImU32 c, const char* s, bool bold = false)
    {
        float w = TextW(sz, s) + (bold ? 0.7f : 0.f);
        TextC(dl, mn.x + (mx.x - mn.x - w) * 0.5f, (mn.y + mx.y) * 0.5f, sz, c, s, bold);
    }
    void Icon(ImDrawList* dl, ImVec2 center, float sz, ImU32 c, unsigned cp)
    {
        const char* g = Ico(cp);
        ImVec2 ts = g_icon->CalcTextSizeA(sz, FLT_MAX, 0.f, g);
        dl->AddText(g_icon, sz, ImVec2(floorf(center.x - ts.x * 0.5f + 0.5f), floorf(center.y - ts.y * 0.5f + 0.5f)), c, g);
    }

    // ---- data model
    enum Kind { K_HEAD, K_TOGGLE, K_SLIDER, K_COMBO, K_BTN };
    struct Item
    {
        Kind kind = K_HEAD;
        const char* name = "";
        bool  on = false;
        float mn = 0.f, mx = 1.f, val = 0.f;
        int   dec = 0;
        const char* suf = "";
        std::vector<const char*> opts;
        int   sel = 0;
        int   id = 0;
        // animation
        float a = 0.f, hov = 0.f, flash = 0.f, disp = 0.f, cmb = 1.f;
        int   cdir = 1;
        ImVec2 rip = { 0.f, 0.f };
    };
    struct Tab
    {
        const char* name;
        const char* section;
        unsigned    icon;
        std::vector<Item> left, right;
    };

    Item H(const char* n) { Item i; i.kind = K_HEAD; i.name = n; return i; }
    Item T(const char* n, bool on = false) { Item i; i.kind = K_TOGGLE; i.name = n; i.on = on; i.a = on ? 1.f : 0.f; return i; }
    Item S_(const char* n, float mn, float mx, float def, int dec = 0, const char* suf = "")
    {
        Item i; i.kind = K_SLIDER; i.name = n; i.mn = mn; i.mx = mx; i.val = def; i.disp = def; i.dec = dec; i.suf = suf; return i;
    }
    Item CB(const char* n, std::initializer_list<const char*> o) { Item i; i.kind = K_COMBO; i.name = n; i.opts = o; return i; }
    Item BT(const char* n, int id) { Item i; i.kind = K_BTN; i.name = n; i.id = id; return i; }
    std::vector<Item> Ts(std::initializer_list<const char*> n)
    {
        std::vector<Item> v;
        for (const char* s : n) v.push_back(T(s));
        return v;
    }
    std::vector<Item> cat(std::vector<Item> a, const std::vector<Item>& b)
    {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    }

    std::vector<Tab> g_tabs;
    Item* g_opacity = nullptr;
    Item* g_scale_item = nullptr;

    void build_tabs()
    {
        g_tabs.clear();
        g_tabs.push_back({ "Aimbot", "PRINCIPAL", IC_TARGET,
            { H("MAIN CONTROLS"),
              T("Aimbot", true), T("Ignore Derrubados", true), T("Attributes Weapon 2+"),
              T("Modo Noite"), T("BackJump"), T("Sabor Tela Parada", true),
              T("No Recoil", true), T("Bloquear Mira"), T("Skyler Infinit"),
              T("Troca Rapido AWM"), T("Sniper Scope"), T("AimTrick Ombro"),
              T("Prefire Tiro Insta"), T("Recarga Rapida"), T("Spinbot") },
            { H("ADJUSTMENTS & FOV"),
              S_("Recoil Porcentagem", 0, 100, 100, 0, "%"),
              H("AIMBOT CONFIG"),
              T("Aim Por Tiro", true), T("Aim Por Mira", true), T("Show Aimbot FOV", true),
              S_("Aimbot FOV", 0, 360, 320),
              S_("Aimbot Smooth", 0, 10, 1, 1),
              CB("Aimbot Target", { "Head", "Chest" }),
              H("SILENT AIM"),
              T("Silent Aim"), T("Silent Kill"),
              S_("Head", 0, 6, 0), S_("Chest", 0, 6, 0), S_("Fov Silent", 0, 180, 0),
              T("Draw Fov") } });
        g_tabs.push_back({ "Visuals", "PRINCIPAL", IC_EYE,
            cat({ H("ESP") }, Ts({ "Draw Lines", "Draw Name", "Draw Distance", "Draw Box", "Draw Health",
                                   "Draw Skeleton", "ESP Target Line", "ESP Gradient Box",
                                   "ESP Offscreen Arrow", "Visible Check", "Cronometro CS" })),
            { H("ESP SETTINGS"),
              CB("ESP Color", { "Red", "Green", "Blue", "White" }),
              S_("ESP Distance", 0, 500, 200, 0, "m"),
              S_("Line Thickness", 1, 5, 2, 1) } });
        g_tabs.push_back({ "Exploits", "PRINCIPAL", IC_CODE,
            cat({ H("MAIN") }, Ts({ "Ghost Hack", "Wall Hack", "Noclip BETA", "Invisible", "Underground",
                                    "Sync Under", "Sync Fly 100m", "Fly Hack 2m", "Camera Direita",
                                    "Teleport", "Teleport Lite", "Under Player 50m" })),
            cat(cat({ H("MOVEMENT") },
                    Ts({ "Down Enemy", "Up Enemy", "Climb Object", "Magnet RAGE (Head)", "Magnet RAGE (Chest)",
                         "Magnet Kill V2", "Auto Habilidade", "Speed Hack" })),
                { S_("Valor da Camera", 0, 3, 0), S_("Velocidade do Noclip", 0, 50, 0) }) });
        g_tabs.push_back({ "Players", "PRINCIPAL", IC_USERS,
            cat({ H("PLAYER LIST") }, Ts({ "Player List Enemy Teleport", "Player List Enemy Teleport (HACK)",
                                           "Teleport to Teammate", "Teleport de Mapa" })),
            { H("MAP TELEPORT"),
              CB("Map", { "Peak", "Mil", "Factory", "Bermuda" }),
              BT("Teleport to Map", 3) } });
        g_tabs.push_back({ "Skins", "COSMÉTICOS", IC_DROP,
            cat({ H("SKINS") }, Ts({ "Skin Changer", "Bundle Preview", "Emote Preview" })), {} });
        g_tabs.push_back({ "Armas", "COSMÉTICOS", IC_BOX,
            cat({ H("WEAPONS") }, Ts({ "Weapon Skin", "Gun Camo", "Attachment Preview" })), {} });
        g_tabs.push_back({ "Config", "SISTEMA", IC_COG,
            { H("PANEL"), T("Menu Bind"), T("Hide/Show Bind Panel") },
            { H("INTERFACE"),
              S_("Menu Opacity", 30, 100, 100, 0, "%"),
              S_("UI Scale", 80, 150, 100, 0, "%"),
              BT("Hide Panel", 1),
              BT("Close Overlay", 2) } });
        for (auto& it : g_tabs.back().right)
        {
            if (it.kind == K_SLIDER && !strcmp(it.name, "Menu Opacity")) g_opacity = &it;
            if (it.kind == K_SLIDER && !strcmp(it.name, "UI Scale"))     g_scale_item = &it;
        }
    }

    // ---- scroll areas: 0 = left, 1 = right, 2 = sidebar
    struct Area { ImVec2 mn{ 0, 0 }, mx{ 0, 0 }; float scroll = 0.f, content = 0.f, vel = 0.f; };
    Area g_area[3];

    // ---- input (touch -> tap / scroll / slider-drag)
    struct Input
    {
        ImVec2 pos{ -1, -1 }, start{ 0, 0 }, last{ 0, 0 };
        bool down = false, prev = false, pressed = false, released = false, tap = false;
        float dist = 0.f, vel = 0.f;
        int mode = 0;            // 0 undecided, 1 scroll, 2 slider drag, 3 ignore
        int area = -1;
        Item* slider = nullptr;
        Item* cand = nullptr;
    } g_in;

    int area_at(ImVec2 p)
    {
        for (int i = 0; i < 3; ++i)
            if (g_area[i].mx.x > g_area[i].mn.x && inside(g_area[i].mn, g_area[i].mx, p)) return i;
        return -1;
    }

    void input_begin(float dt)
    {
        ImGuiIO& io = ImGui::GetIO();
        const bool valid = io.MousePos.x > -1e8f;
        g_in.down = io.MouseDown[0];
        g_in.pressed = g_in.down && !g_in.prev;
        g_in.released = !g_in.down && g_in.prev;
        g_in.tap = false;
        if (valid) g_in.pos = io.MousePos;

        if (g_in.pressed)
        {
            g_in.start = g_in.last = g_in.pos;
            g_in.mode = 0; g_in.dist = 0.f; g_in.vel = 0.f;
            g_in.cand = nullptr; g_in.slider = nullptr;
            g_in.area = area_at(g_in.pos);
            if (g_in.area >= 0) g_area[g_in.area].vel = 0.f;
        }
        if (g_in.down)
        {
            const ImVec2 d = g_in.pos - g_in.last;
            g_in.dist = sqrtf((g_in.pos.x - g_in.start.x) * (g_in.pos.x - g_in.start.x) +
                              (g_in.pos.y - g_in.start.y) * (g_in.pos.y - g_in.start.y));
            if (g_in.mode == 0 && g_in.dist > D(9.f))
            {
                const float dx = fabsf(g_in.pos.x - g_in.start.x), dy = fabsf(g_in.pos.y - g_in.start.y);
                if (g_in.cand && dx > dy) { g_in.mode = 2; g_in.slider = g_in.cand; }
                else if (g_in.area >= 0)  { g_in.mode = 1; }
                else                      { g_in.mode = 3; }
            }
            if (g_in.mode == 1 && g_in.area >= 0)
            {
                g_area[g_in.area].scroll -= d.y;
                g_in.vel = approach(g_in.vel, -d.y / fmaxf(dt, 0.001f), 18.f, dt);
            }
            g_in.last = g_in.pos;
        }
        if (g_in.released)
        {
            if (g_in.mode == 0 && g_in.dist < D(12.f)) g_in.tap = true;
            if (g_in.mode == 1 && g_in.area >= 0) g_area[g_in.area].vel = g_in.vel;
        }

        // inertia + bounds
        for (int i = 0; i < 3; ++i)
        {
            Area& A = g_area[i];
            const float view = A.mx.y - A.mn.y;
            const float maxs = fmaxf(0.f, A.content - view);
            const bool dragging = g_in.down && g_in.mode == 1 && g_in.area == i;
            if (!dragging)
            {
                A.scroll += A.vel * dt;
                A.vel *= expf(-4.2f * dt);
                if (fabsf(A.vel) < 6.f) A.vel = 0.f;
                if (A.scroll < 0.f)  { A.scroll = approach(A.scroll, 0.f, 16.f, dt);  A.vel = 0.f; }
                if (A.scroll > maxs) { A.scroll = approach(A.scroll, maxs, 16.f, dt); A.vel = 0.f; }
            }
            else
                A.scroll = ImClamp(A.scroll, -D(46.f), maxs + D(46.f));
        }
    }
    void input_end() { g_in.prev = g_in.down; }

    bool tapped(const Area* A, ImVec2 mn, ImVec2 mx)
    {
        if (!g_in.tap || !inside(mn, mx, g_in.pos)) return false;
        return !A || inside(A->mn, A->mx, g_in.pos);
    }
    bool held(const Area* A, ImVec2 mn, ImVec2 mx)
    {
        if (!g_in.down || g_in.mode != 0 || g_in.dist > D(10.f)) return false;
        if (!inside(mn, mx, g_in.start)) return false;
        return !A || inside(A->mn, A->mx, g_in.start);
    }

    // ---- row drawing
    float item_h(const Item& it)
    {
        switch (it.kind)
        {
        case K_HEAD:   return D(36.f);
        case K_TOGGLE: return D(41.f);
        case K_SLIDER: return D(60.f);
        case K_COMBO:  return D(48.f);
        case K_BTN:    return D(54.f);
        }
        return D(40.f);
    }

    void ripple(ImDrawList* dl, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        if (it.flash <= 0.f) return;
        const float t = 1.f - it.flash;
        const float r = (mx.x - mn.x) * (0.15f + 0.85f * t);
        dl->PushClipRect(mn, mx, true);
        dl->AddCircleFilled(it.rip, r, Am(RED(), 0.30f * it.flash), 48);
        dl->PopClipRect();
        it.flash -= dt * 2.4f;
    }

    void draw_head(ImDrawList* dl, Item& it, ImVec2 mn, ImVec2 mx)
    {
        const float cy = mn.y + (mx.y - mn.y) * 0.62f;
        const float sz = D(12.5f);
        TextC(dl, mn.x + D(2.f), cy, sz, RED(), it.name, true);
        const float tx = mn.x + D(2.f) + TextW(sz, it.name) + D(10.f);
        dl->AddLine(ImVec2(tx, cy), ImVec2(mx.x, cy), C(255, 255, 255, 22), 1.f);
    }

    void draw_toggle(ImDrawList* dl, const Area& A, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        const bool hold = held(&A, mn, mx);
        it.hov = approach(it.hov, hold ? 1.f : 0.f, 22.f, dt);
        if (it.hov > 0.01f) dl->AddRectFilled(mn, mx, C(255, 255, 255, (int)(16 * it.hov)), D(9.f));
        if (tapped(&A, mn, mx)) { it.on = !it.on; it.flash = 1.f; it.rip = g_in.pos; }
        it.a = approach(it.a, it.on ? 1.f : 0.f, 17.f, dt);
        ripple(dl, it, mn, mx, dt);

        const float cy = (mn.y + mx.y) * 0.5f;
        dl->PushClipRect(mn, ImVec2(mx.x - D(70.f), mx.y), true);
        TextC(dl, mn.x + D(10.f), cy, D(16.f), Mix(DIM(), TXT(), it.a), it.name);
        dl->PopClipRect();

        // switch
        const float sw = D(48.f), sh = D(26.f);
        const ImVec2 s0(mx.x - D(10.f) - sw, cy - sh * 0.5f), s1(s0.x + sw, s0.y + sh);
        if (it.a > 0.02f) // glow
            for (int i = 3; i >= 1; --i)
                dl->AddRectFilled(s0 - ImVec2(D(2.f * i), D(2.f * i)), s1 + ImVec2(D(2.f * i), D(2.f * i)),
                                  Am(RED(), 0.10f * it.a), sh * 0.5f + D(2.f * i));
        dl->AddRectFilled(s0, s1, Mix(C(44, 44, 54), RED(), it.a), sh * 0.5f);
        dl->AddRect(s0, s1, Mix(C(70, 70, 84), RED_HI(), it.a), sh * 0.5f, 0, D(1.f));
        const float r = sh * 0.5f - D(3.f);
        const float kx = s0.x + sh * 0.5f + (sw - sh) * it.a;
        dl->AddCircleFilled(ImVec2(kx, cy + D(1.f)), r + D(1.5f), C(0, 0, 0, 60), 24);
        dl->AddCircleFilled(ImVec2(kx, cy), r, Mix(C(150, 150, 165), C(255, 255, 255), it.a), 24);
        if (it.a > 0.35f) Icon(dl, ImVec2(kx, cy), D(12.f), Am(RED(), clamp01((it.a - 0.35f) / 0.65f)), IC_CHECK);
    }

    void draw_slider(ImDrawList* dl, const Area& A, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        const float pad = D(12.f);
        const float tx0 = mn.x + pad, tx1 = mx.x - pad;
        const float ty = mn.y + D(46.f);
        const ImVec2 hit0(mn.x, mn.y + D(28.f)), hit1(mx.x, mx.y);

        if (g_in.pressed && inside(hit0, hit1, g_in.start) && inside(A.mn, A.mx, g_in.start)) g_in.cand = &it;
        auto from_x = [&](float x) {
            float f = clamp01((x - tx0) / (tx1 - tx0));
            float v = it.mn + f * (it.mx - it.mn);
            if (it.dec == 0) v = roundf(v); else v = roundf(v * 10.f) / 10.f;
            it.val = v;
        };
        const bool active = g_in.down && g_in.mode == 2 && g_in.slider == &it;
        if (active) from_x(g_in.pos.x);
        if (tapped(&A, hit0, hit1)) { from_x(g_in.pos.x); it.flash = 0.6f; }
        it.hov = approach(it.hov, active ? 1.f : (held(&A, hit0, hit1) ? 0.6f : 0.f), 20.f, dt);
        it.disp = approach(it.disp, it.val, 22.f, dt);
        if (it.flash > 0.f) it.flash -= dt * 3.f;

        const float cy1 = mn.y + D(18.f);
        TextC(dl, mn.x + D(10.f), cy1, D(16.f), TXT(), it.name);

        char buf[32];
        if (it.dec == 0) snprintf(buf, sizeof(buf), "%d%s", (int)roundf(it.val), it.suf);
        else             snprintf(buf, sizeof(buf), "%.1f%s", it.val, it.suf);
        const float vw = fmaxf(D(58.f), TextW(D(14.f), buf) + D(20.f));
        const ImVec2 b0(mx.x - D(10.f) - vw, cy1 - D(13.f)), b1(mx.x - D(10.f), cy1 + D(13.f));
        dl->AddRectFilled(b0, b1, C(40, 12, 16), D(7.f));
        dl->AddRect(b0, b1, Am(RED(), 0.55f + 0.45f * it.hov), D(7.f), 0, D(1.f));
        TextMid(dl, b0, b1, D(14.f), TXT(), buf);

        const float th = D(6.f);
        const ImVec2 t0(tx0, ty - th * 0.5f), t1(tx1, ty + th * 0.5f);
        dl->AddRectFilled(t0, t1, C(44, 44, 54), th);
        const float f = clamp01((it.disp - it.mn) / (it.mx - it.mn));
        const float fx = tx0 + (tx1 - tx0) * f;
        if (fx > tx0 + 1.f)
        {
            dl->PushClipRect(ImVec2(tx0 - 2.f, t0.y - 8.f), ImVec2(fx, t1.y + 8.f), true);
            dl->AddRectFilled(t0, t1, RED(), th);
            dl->AddRectFilled(ImVec2(t0.x, t0.y), ImVec2(t1.x, ty), C(255, 120, 120, 70), th);
            dl->PopClipRect();
        }
        const float kr = D(9.f) + D(2.5f) * it.hov;
        for (int i = 3; i >= 1; --i)
            dl->AddCircleFilled(ImVec2(fx, ty), kr + D(3.f * i), Am(RED(), (0.06f + 0.10f * it.hov) ), 28);
        dl->AddCircleFilled(ImVec2(fx, ty), kr, C(255, 255, 255), 28);
        dl->AddCircleFilled(ImVec2(fx, ty), kr - D(3.5f), RED(), 28);
    }

    void draw_combo(ImDrawList* dl, const Area& A, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        const float cy = (mn.y + mx.y) * 0.5f;
        TextC(dl, mn.x + D(10.f), cy, D(16.f), TXT(), it.name);
        const float w = D(150.f), h = D(32.f);
        const ImVec2 b0(mx.x - D(10.f) - w, cy - h * 0.5f), b1(mx.x - D(10.f), cy + h * 0.5f);
        const int n = (int)it.opts.size();
        if (tapped(&A, b0, b1))
        {
            const float x = g_in.pos.x - b0.x;
            it.cdir = (x < w * 0.33f) ? -1 : 1;
            it.sel = (it.sel + it.cdir + n) % n;
            it.cmb = 0.f;
            it.flash = 1.f; it.rip = g_in.pos;
        }
        it.cmb = approach(it.cmb, 1.f, 14.f, dt);
        const bool hold = held(&A, b0, b1);
        it.hov = approach(it.hov, hold ? 1.f : 0.f, 22.f, dt);
        dl->AddRectFilled(b0, b1, Mix(WID(), C(46, 18, 22), it.hov), D(8.f));
        dl->AddRect(b0, b1, Am(RED(), 0.45f + 0.4f * it.hov), D(8.f), 0, D(1.f));
        ripple(dl, it, b0, b1, dt);
        Icon(dl, ImVec2(b0.x + D(16.f), cy), D(13.f), RED(), IC_LEFT);
        Icon(dl, ImVec2(b1.x - D(16.f), cy), D(13.f), RED(), IC_RIGHT);
        dl->PushClipRect(ImVec2(b0.x + D(28.f), b0.y), ImVec2(b1.x - D(28.f), b1.y), true);
        const float off = (1.f - it.cmb) * D(16.f) * (float)it.cdir;
        const char* s = it.opts[it.sel];
        const float tw = TextW(D(15.f), s);
        TextC(dl, (b0.x + b1.x) * 0.5f - tw * 0.5f + off, cy, D(15.f), Am(TXT(), it.cmb), s);
        dl->PopClipRect();
    }

    void draw_button(ImDrawList* dl, const Area& A, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        const ImVec2 b0(mn.x + D(4.f), mn.y + D(6.f)), b1(mx.x - D(4.f), mx.y - D(6.f));
        const bool hold = held(&A, b0, b1);
        it.hov = approach(it.hov, hold ? 1.f : 0.f, 24.f, dt);
        if (tapped(&A, b0, b1))
        {
            it.flash = 1.f; it.rip = g_in.pos;
            if (it.id == 1 || it.id == 2) g_action = it.id;
        }
        const ImU32 base = Mix(C(150, 20, 26), C(214, 30, 36), it.hov);
        dl->AddRectFilled(b0, b1, base, D(10.f));
        dl->AddRectFilled(b0, ImVec2(b1.x, (b0.y + b1.y) * 0.5f), C(255, 255, 255, 18), D(10.f), ImDrawFlags_RoundCornersTop);
        dl->AddRect(b0, b1, C(255, 90, 90, 150), D(10.f), 0, D(1.f));
        ripple(dl, it, b0, b1, dt);
        TextMid(dl, b0, b1, D(16.f), C(255, 255, 255), it.name, true);
    }

    void draw_item(ImDrawList* dl, const Area& A, Item& it, ImVec2 mn, ImVec2 mx, float dt)
    {
        switch (it.kind)
        {
        case K_HEAD:   draw_head(dl, it, mn, mx); break;
        case K_TOGGLE: draw_toggle(dl, A, it, mn, mx, dt); break;
        case K_SLIDER: draw_slider(dl, A, it, mn, mx, dt); break;
        case K_COMBO:  draw_combo(dl, A, it, mn, mx, dt); break;
        case K_BTN:    draw_button(dl, A, it, mn, mx, dt); break;
        }
    }

    void draw_column(ImDrawList* dl, int ai, std::initializer_list<std::vector<Item>*> lists, float dt, float yoff)
    {
        Area& A = g_area[ai];
        dl->PushClipRect(A.mn, A.mx, true);
        const float pad = D(10.f);
        float y = A.mn.y + D(4.f) - A.scroll + yoff;
        const float x0 = A.mn.x + pad, x1 = A.mx.x - pad;
        for (auto* L : lists)
            for (Item& it : *L)
            {
                const float h = item_h(it);
                if (y + h > A.mn.y - 2.f && y < A.mx.y + 2.f) draw_item(dl, A, it, ImVec2(x0, y), ImVec2(x1, y + h), dt);
                y += h;
            }
        A.content = (y + A.scroll - yoff) - A.mn.y + D(10.f);
        // scrollbar
        const float view = A.mx.y - A.mn.y;
        if (A.content > view + 1.f)
        {
            const float f = view / A.content;
            const float bh = fmaxf(D(24.f), view * f);
            const float maxs = A.content - view;
            const float by = A.mn.y + (view - bh) * clamp01(A.scroll / maxs);
            dl->AddRectFilled(ImVec2(A.mx.x - D(5.f), by), ImVec2(A.mx.x - D(2.5f), by + bh), Am(RED(), 0.55f), D(2.f));
        }
        dl->PopClipRect();
    }

    // ---- particles (falling red tiles + icons, like the ImGui sample)
    struct Particle { float x, y, speed, size, alpha, phase, drift; int kind; };
    constexpr int kParticles = 34;
    Particle g_p[kParticles];
    bool g_p_ready = false;
    float hash01(int i, int salt)
    {
        unsigned n = (unsigned)i * 374761393u + (unsigned)salt * 668265263u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return (float)(n & 0xFFFFu) / 65535.f;
    }
    void particles(ImDrawList* dl, ImVec2 mn, ImVec2 mx, float dt)
    {
        const float w = mx.x - mn.x, h = mx.y - mn.y;
        if (!g_p_ready)
        {
            for (int i = 0; i < kParticles; ++i)
            {
                Particle& p = g_p[i];
                p.x = hash01(i, 1); p.y = hash01(i, 2);
                p.speed = 0.04f + hash01(i, 3) * 0.10f;      // fraction of height per second
                p.alpha = 0.14f + hash01(i, 4) * 0.34f;
                p.phase = hash01(i, 5) * 6.28318f;
                p.drift = 0.004f + hash01(i, 6) * 0.02f;
                p.kind = (int)(hash01(i, 7) * 6.f);
                p.size = (p.kind == 0) ? 3.f + hash01(i, 8) * 7.f : 9.f + hash01(i, 8) * 12.f;
            }
            g_p_ready = true;
        }
        static const unsigned icons[] = { IC_HOME, IC_EYE, IC_TARGET, IC_SEARCH, IC_OFF };
        dl->PushClipRect(mn, mx, true);
        for (int i = 0; i < kParticles; ++i)
        {
            Particle& p = g_p[i];
            p.y += p.speed * dt;
            p.x += sinf(p.phase + p.y * 7.f) * p.drift * dt;
            if (p.y > 1.08f) { p.y = -0.08f; p.x = hash01(i, (int)(g_time * 10.f) + 11); }
            if (p.x < -0.05f) p.x = 1.05f;
            if (p.x > 1.05f)  p.x = -0.05f;
            const ImVec2 pos(mn.x + p.x * w, mn.y + p.y * h);
            const float s = D(p.size);
            if (p.kind == 0)
                dl->AddRectFilled(ImVec2(pos.x - s * 0.5f, pos.y - s * 0.5f), ImVec2(pos.x + s * 0.5f, pos.y + s * 0.5f),
                                  Am((i & 1) ? RED() : RED_DIM(), p.alpha), s * 0.22f);
            else
                Icon(dl, pos, s, Am(RED(), p.alpha), icons[(p.kind - 1) % 5]);
        }
        dl->PopClipRect();
    }

    // ---- spring pill for the sidebar
    float g_pill = 0.f, g_pill_v = 0.f;   // dp units from nav area top
    float g_nav_anim[16] = {};
    float g_nav_pos[16] = {};             // dp, filled each frame

    void draw_clock_pill(ImDrawList* dl, ImVec2 mn, ImVec2 mx, unsigned icon, ImU32 icol, const char* s, float tx = 0.f)
    {
        dl->AddRectFilled(mn, mx, C(22, 22, 28, 240), (mx.y - mn.y) * 0.5f);
        dl->AddRect(mn, mx, C(255, 255, 255, 22), (mx.y - mn.y) * 0.5f, 0, D(1.f));
        if (icon) Icon(dl, ImVec2(mn.x + D(16.f), (mn.y + mx.y) * 0.5f), D(13.f), icol, icon);
        TextC(dl, mn.x + D(tx > 0.f ? tx : (icon ? 30.f : 12.f)), (mn.y + mx.y) * 0.5f, D(13.5f), TXT(), s, true);
    }

    void switch_tab(int i)
    {
        if (i == g_tab) return;
        g_tab = i; g_tab_t = 0.f;
        for (int k = 0; k < 2; ++k) { g_area[k].scroll = 0.f; g_area[k].vel = 0.f; }
    }

    // ---- the whole frame
    void draw_all(ImDrawList* dl, float dt)
    {
        const bool compact = (g_W / g_density) < 600.f;
        const float M = D(6.f);
        const ImVec2 pmn(M, M), pmx(g_W - M, g_H - M);
        const float R = D(16.f);

        // panel + pulsing neon border
        dl->AddRectFilled(pmn, pmx, C(9, 9, 13, 240), R);
        const float pulse = 0.6f + 0.4f * sinf(g_time * 2.2f);
        for (int i = 3; i >= 1; --i)
            dl->AddRect(pmn - ImVec2(D(1.5f * i), D(1.5f * i)), pmx + ImVec2(D(1.5f * i), D(1.5f * i)),
                        Am(RED(), (0.10f + 0.04f * (4 - i)) * pulse), R + D(1.5f * i), 0, D(1.5f));
        dl->AddRect(pmn, pmx, Am(RED(), 0.75f), R, 0, D(1.2f));

        particles(dl, pmn, pmx, dt);

        // ---------------- sidebar
        const float sbw = compact ? D(60.f) : D(158.f);
        const ImVec2 smn(pmn.x + D(8.f), pmn.y + D(8.f)), smx(pmn.x + D(8.f) + sbw, pmx.y - D(8.f));
        dl->AddRectFilled(smn, smx, C(14, 14, 19, 245), D(12.f));
        dl->AddRect(smn, smx, C(255, 255, 255, 14), D(12.f), 0, D(1.f));

        // logo (fixed)
        {
            const float ls = D(42.f);
            const ImVec2 c(smn.x + sbw * 0.5f, smn.y + D(12.f) + ls * 0.5f);
            for (int i = 3; i >= 1; --i)
                dl->AddRectFilled(c - ImVec2(ls * 0.5f + D(2.f * i), ls * 0.5f + D(2.f * i)),
                                  c + ImVec2(ls * 0.5f + D(2.f * i), ls * 0.5f + D(2.f * i)),
                                  Am(RED(), 0.07f * pulse), D(10.f + 2 * i));
            dl->AddRectFilled(c - ImVec2(ls * 0.5f, ls * 0.5f), c + ImVec2(ls * 0.5f, ls * 0.5f), C(26, 8, 10), D(10.f));
            dl->AddRect(c - ImVec2(ls * 0.5f, ls * 0.5f), c + ImVec2(ls * 0.5f, ls * 0.5f), RED(), D(10.f), 0, D(1.4f));
            const float r = ls * 0.22f;
            dl->AddCircle(c, r, RED(), 28, D(1.8f));
            const float rot = 0.f;
            (void)rot;
            for (int k = 0; k < 4; ++k)
            {
                const float a = k * 1.5707963f;
                const ImVec2 d(cosf(a), sinf(a));
                dl->AddLine(c + d * (r * 0.55f), c + d * (r * 1.55f), RED(), D(1.8f));
            }
            dl->AddCircleFilled(c, D(2.2f), RED(), 12);
        }
        const float logo_bottom = smn.y + D(12.f) + D(42.f) + D(12.f);

        // license box (fixed, normal mode only)
        float nav_bottom = smx.y - D(8.f);
        if (!compact)
        {
            const ImVec2 l0(smn.x + D(10.f), smx.y - D(8.f) - D(50.f)), l1(smx.x - D(10.f), smx.y - D(8.f));
            dl->AddRectFilled(l0, l1, C(22, 22, 28, 250), D(10.f));
            dl->AddRect(l0, l1, C(255, 255, 255, 20), D(10.f), 0, D(1.f));
            TextC(dl, l0.x + D(10.f), l0.y + D(15.f), D(11.f), DIM(), "Licença");
            TextC(dl, l0.x + D(10.f), l0.y + D(34.f), D(14.f), TXT(), LICENSE, true);
            dl->AddCircleFilled(ImVec2(l1.x - D(14.f), (l0.y + l1.y) * 0.5f), D(4.f), C(60, 220, 110), 16);
            nav_bottom = l0.y - D(8.f);
        }

        // nav scroll area
        Area& NA = g_area[2];
        NA.mn = ImVec2(smn.x, logo_bottom);
        NA.mx = ImVec2(smx.x, nav_bottom);

        // layout of nav items in dp (relative to area top)
        const int nt = (int)g_tabs.size();
        float ny = 4.f;
        const char* last_sec = "";
        for (int i = 0; i < nt; ++i)
        {
            if (strcmp(last_sec, g_tabs[i].section) != 0)
            {
                last_sec = g_tabs[i].section;
                ny += compact ? 8.f : 24.f;
            }
            g_nav_pos[i] = ny;
            ny += 42.f;
        }
        NA.content = D(ny + 6.f);

        // spring pill
        {
            const float target = g_nav_pos[g_tab];
            const float k = 1800.f, dmp = 2.f * sqrtf(k) * 0.72f;
            g_pill_v += (k * (target - g_pill) - dmp * g_pill_v) * dt;
            g_pill += g_pill_v * dt;
        }

        dl->PushClipRect(NA.mn, NA.mx, true);
        {
            const float oy = NA.mn.y - NA.scroll;
            const ImVec2 p0(NA.mn.x + D(8.f), oy + D(g_pill)), p1(NA.mx.x - D(8.f), oy + D(g_pill) + D(38.f));
            dl->AddRectFilled(p0, p1, Am(RED(), 0.16f), D(10.f));
            dl->AddRect(p0, p1, Am(RED(), 0.9f), D(10.f), 0, D(1.2f));
            dl->AddRectFilled(ImVec2(p0.x + D(1.f), p0.y + D(9.f)), ImVec2(p0.x + D(4.5f), p1.y - D(9.f)), RED(), D(2.f));

            last_sec = "";
            for (int i = 0; i < nt; ++i)
            {
                const Tab& t = g_tabs[i];
                if (!compact && strcmp(last_sec, t.section) != 0)
                {
                    TextC(dl, NA.mn.x + D(14.f), oy + D(g_nav_pos[i] - 12.f), D(11.f), DIM(), t.section, true);
                }
                last_sec = t.section;
                const ImVec2 i0(NA.mn.x + D(8.f), oy + D(g_nav_pos[i])), i1(NA.mx.x - D(8.f), oy + D(g_nav_pos[i]) + D(38.f));
                if (tapped(&NA, i0, i1)) switch_tab(i);
                g_nav_anim[i] = approach(g_nav_anim[i], (i == g_tab) ? 1.f : 0.f, 14.f, dt);
                const float cy = (i0.y + i1.y) * 0.5f;
                const ImU32 col = Mix(DIM(), TXT(), g_nav_anim[i]);
                Icon(dl, ImVec2(i0.x + (compact ? (i1.x - i0.x) * 0.5f : D(26.f)), cy), D(17.f),
                     Mix(DIM(), RED_HI(), g_nav_anim[i]), t.icon);
                if (!compact) TextC(dl, i0.x + D(48.f), cy, D(16.f), col, t.name, g_nav_anim[i] > 0.5f);
            }
        }
        dl->PopClipRect();

        // ---------------- header
        const float hx0 = smx.x + D(14.f), hx1 = pmx.x - D(14.f);
        const float hy0 = pmn.y + D(10.f);
        const float header_h = D(46.f);
        {
            float x = hx0;
            const float cy = hy0 + D(16.f);
            const float tsz = D(20.f);
            Text(dl, ImVec2(x, cy - tsz * 0.54f), tsz, TXT(), NAME1, true);
            x += TextW(tsz, NAME1) + D(1.f);
            Text(dl, ImVec2(x, cy - tsz * 0.54f), tsz, RED(), NAME2, true);
            x += TextW(tsz, NAME2) + D(12.f);
            if (!compact)
            {
                Icon(dl, ImVec2(x + D(4.f), cy), D(12.f), DIM(), IC_RIGHT);
                x += D(18.f);
                Icon(dl, ImVec2(x + D(8.f), cy), D(17.f), RED(), g_tabs[g_tab].icon);
                x += D(24.f);
                Text(dl, ImVec2(x, cy - D(17.f) * 0.54f), D(17.f), TXT(), g_tabs[g_tab].name);
                TextC(dl, hx0, hy0 + D(37.f), D(12.5f), DIM(), LINK);
            }
            else
                TextC(dl, hx0, hy0 + D(37.f), D(13.f), DIM(), g_tabs[g_tab].name);
        }
        // hide button (right)
        {
            const float bs = D(36.f);
            const ImVec2 c(hx1 - bs * 0.5f, hy0 + D(18.f));
            const ImVec2 b0 = c - ImVec2(bs * 0.5f, bs * 0.5f), b1 = c + ImVec2(bs * 0.5f, bs * 0.5f);
            const bool hold = held(nullptr, b0 - ImVec2(D(8), D(8)), b1 + ImVec2(D(8), D(8)));
            dl->AddRectFilled(b0, b1, hold ? C(90, 16, 20) : C(34, 12, 15), D(11.f));
            dl->AddRect(b0, b1, RED(), D(11.f), 0, D(1.2f));
            Icon(dl, c, D(16.f), hold ? C(255, 255, 255) : RED_HI(), IC_OFF);
            if (tapped(nullptr, b0 - ImVec2(D(8), D(8)), b1 + ImVec2(D(8), D(8)))) g_action = 1;

            float px = b0.x - D(10.f);
            if (!compact)
            {
                time_t tt = time(nullptr);
                struct tm tmv;
                localtime_r(&tt, &tmv);
                char clk[16];
                snprintf(clk, sizeof(clk), "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
                const float cw = D(30.f) + TextW(D(13.5f), clk) + D(14.f);
                draw_clock_pill(dl, ImVec2(px - cw, c.y - D(15.f)), ImVec2(px, c.y + D(15.f)), IC_CLOCK, RED_HI(), clk);
                px -= cw + D(8.f);
                char fps[16];
                snprintf(fps, sizeof(fps), "%d FPS", (int)roundf(ImGui::GetIO().Framerate));
                const float fw = D(30.f) + TextW(D(13.5f), fps) + D(14.f);
                const ImVec2 f0(px - fw, c.y - D(15.f)), f1(px, c.y + D(15.f));
                draw_clock_pill(dl, f0, f1, 0, 0, fps, 26.f);
                dl->AddCircleFilled(ImVec2(f0.x + D(14.f), c.y), D(4.f), C(60, 220, 110), 16);
            }
        }

        // ---------------- content columns
        const float cy0 = hy0 + header_h + D(8.f), cy1 = pmx.y - D(10.f);
        const float gap = D(10.f);
        Tab& tab = g_tabs[g_tab];
        const float fade = g_tab_t * g_tab_t * (3.f - 2.f * g_tab_t);
        const float old_alpha = g_alpha;
        g_alpha *= fade;
        const float yoff = (1.f - fade) * D(14.f);

        auto panel_bg = [&](ImVec2 mn, ImVec2 mx) {
            dl->AddRectFilled(mn, mx, C(16, 16, 22, 232), D(12.f));
            dl->AddRect(mn, mx, C(255, 255, 255, 16), D(12.f), 0, D(1.f));
        };

        if (compact)
        {
            g_area[0].mn = ImVec2(hx0, cy0); g_area[0].mx = ImVec2(hx1, cy1);
            g_area[1].mn = g_area[1].mx = ImVec2(0, 0);
            g_alpha = old_alpha;
            panel_bg(g_area[0].mn, g_area[0].mx);
            g_alpha *= fade;
            draw_column(dl, 0, { &tab.left, &tab.right }, dt, yoff);
        }
        else
        {
            const float cw = (hx1 - hx0 - gap) * 0.5f;
            g_area[0].mn = ImVec2(hx0, cy0);            g_area[0].mx = ImVec2(hx0 + cw, cy1);
            g_area[1].mn = ImVec2(hx0 + cw + gap, cy0); g_area[1].mx = ImVec2(hx1, cy1);
            g_alpha = old_alpha;
            panel_bg(g_area[0].mn, g_area[0].mx);
            panel_bg(g_area[1].mn, g_area[1].mx);
            g_alpha *= fade;
            draw_column(dl, 0, { &tab.left }, dt, yoff);
            draw_column(dl, 1, { &tab.right }, dt, yoff);
        }
        g_alpha = old_alpha;
    }
}

// ------------------------------------------------------------------ public API
namespace ui
{
    void init(const unsigned char* font, size_t font_size, const unsigned char* icons, size_t icons_size, float density)
    {
        if (g_ready) return;
        g_density = density;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        io.DisplaySize = ImVec2(800.f, 400.f);

        // Fonts are baked once at a generous size and scaled down when drawn.
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        cfg.PixelSnapH = false;
        g_font = io.Fonts->AddFontFromMemoryTTF((void*)font, (int)font_size, roundf(20.f * density), &cfg);
        static const ImWchar icon_range[] = { 0xE000, 0xF8FF, 0 };
        ImFontConfig icfg;
        icfg.FontDataOwnedByAtlas = false;
        g_icon = io.Fonts->AddFontFromMemoryTTF((void*)icons, (int)icons_size, roundf(24.f * density), &icfg, icon_range);
        io.Fonts->Build();

        ImGui::GetStyle().AntiAliasedLines = true;
        ImGui::GetStyle().AntiAliasedFill = true;
        build_tabs();
        g_S = density;
        g_ready = true;
    }

    void gl_created()
    {
        if (!g_ready) return;
        glb::init();
        g_open = 0.f;          // replay the open animation each time the panel appears
        g_tab_t = 0.f;
    }

    void resize(int w, int h)
    {
        g_W = (float)w; g_H = (float)h;
        ImGui::GetIO().DisplaySize = ImVec2(g_W, g_H);
    }

    void touch(int action, float x, float y)
    {
        if (!g_ready) return;
        ImGuiIO& io = ImGui::GetIO();
        switch (action)
        {
        case 0:  // DOWN
            io.AddMousePosEvent(x, y);
            io.AddMouseButtonEvent(0, true);
            break;
        case 2:  // MOVE
            io.AddMousePosEvent(x, y);
            break;
        case 1:  // UP
        case 3:  // CANCEL
            io.AddMousePosEvent(x, y);
            io.AddMouseButtonEvent(0, false);
            g_clear_mouse = true;
            break;
        }
    }

    int poll_action()
    {
        const int a = g_action;
        g_action = 0;
        return a;
    }

    void frame(float dt)
    {
        if (!g_ready || g_W < 8.f) return;
        dt = ImClamp(dt, 0.001f, 0.05f);
        g_time += dt;
        ImGuiIO& io = ImGui::GetIO();
        io.DeltaTime = dt;

        // user scale / opacity (changed by sliders in the Config tab)
        if (g_scale_item) g_uiscale = g_scale_item->val / 100.f;
        g_S = g_density * g_uiscale;

        ImGui::NewFrame();

        g_open = approach(g_open, 1.f, 9.f, dt);
        g_tab_t = fminf(1.f, g_tab_t + dt * 5.5f);
        const float op = g_opacity ? g_opacity->val / 100.f : 1.f;
        const float open_a = clamp01(g_open * 1.15f);
        g_alpha = op * open_a;

        input_begin(dt);
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const int v0 = dl->VtxBuffer.Size;
        draw_all(dl, dt);
        input_end();

        // open animation: scale the freshly drawn vertices around the centre
        const float sc = 0.90f + 0.10f * (1.f - powf(1.f - clamp01(g_open), 3.f));
        if (sc < 0.999f)
        {
            const ImVec2 c(g_W * 0.5f, g_H * 0.5f);
            for (int i = v0; i < dl->VtxBuffer.Size; ++i)
            {
                ImDrawVert& v = dl->VtxBuffer[i];
                v.pos.x = c.x + (v.pos.x - c.x) * sc;
                v.pos.y = c.y + (v.pos.y - c.y) * sc;
            }
        }

        ImGui::Render();
        glb::render(ImGui::GetDrawData());

        if (g_clear_mouse && !io.MouseDown[0])
        {
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            g_clear_mouse = false;
        }
    }

    void shutdown()
    {
        if (!g_ready) return;
        glb::shutdown();
        ImGui::DestroyContext();
        g_ready = false;
    }

    void debug_select_tab(int i) { g_tab = i; g_tab_t = 1.f; g_pill = g_nav_pos[i]; }
    void debug_set_scale(float s) { if (g_scale_item) g_scale_item->val = s; }
}
