#pragma once
// Little Bakery intro window: a pixel-art bakery whose every dot is a coloured ASCII glyph.
// Customers walk in and out, the cat swishes its tail and desserts float around the shop.
#ifdef _WIN32
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "pixel_art.h"
#include "title_menu.h"
#include "audio.h"
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")

namespace bakery_intro {
using namespace Gdiplus;
constexpr float CanvasW = 1120, CanvasH = 720;
constexpr float Dot = 8;                           // one pixel-art dot = one ASCII glyph cell
constexpr float SceneX = 20, SceneY = 152;
constexpr int Cycle = 400;                         // customer loop length in frames
constexpr float Tau = 6.2831853f;

struct Runtime {
    ULONG_PTR token = 0;
    Runtime() { GdiplusStartupInput in; if (GdiplusStartup(&token, &in, nullptr) != Ok) throw std::runtime_error("GDI+ init"); }
    ~Runtime() { if (token) GdiplusShutdown(token); }
};
// Draw at the real screen resolution: without this Windows stretches the window and the dots blur.
inline void enableDpiAwareness() {
    using SetContext = BOOL(WINAPI*)(HANDLE);
    if (const auto user = GetModuleHandleW(L"user32.dll"))
        if (const auto set = reinterpret_cast<SetContext>(GetProcAddress(user, "SetProcessDpiAwarenessContext")))
            if (set(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)))) return;  // per-monitor v2
    SetProcessDPIAware();
}
inline float screenScale() {
    const HDC dc = GetDC(nullptr); const int dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc);
    return std::max(1.0f, dpi / 96.0f);
}
inline Color cocoa(BYTE a = 255) { return Color(a, 128, 86, 98); }
inline Color rose(BYTE a = 255) { return Color(a, 240, 132, 166); }
inline Color cream(BYTE a = 255) { return Color(a, 255, 252, 250); }

// ---- ASCII dot renderer shared with the recipe book -------------------------------------
inline const pixel_art::Ink* ink(char key) {
    static const auto table = [] {
        std::array<const pixel_art::Ink*, 128> t{};
        for (const auto& i : pixel_art::Palette) t[static_cast<unsigned char>(i.key) & 127] = &i;
        return t;
    }();
    return table[static_cast<unsigned char>(key) & 127];
}
struct Art { const char* const* rows; int w, h; };
#define PIXEL_ART(name) bakery_intro::Art{pixel_art::name, pixel_art::name##W, pixel_art::name##H}
// Each dot: a filled square in the palette colour, then its ASCII glyph in a darker shade.
// With glyphs off (tiny thumbnails) only the squares are drawn.
inline void drawArt(Graphics& g, const Art& art, float x, float y, float dot, bool glyphs = true, float shade = .72f) {
    std::unique_ptr<Font> font;
    if (glyphs) font = std::make_unique<Font>(L"Consolas", dot * 1.15f, FontStyleBold, UnitPixel);
    StringFormat center; center.SetAlignment(StringAlignmentCenter); center.SetLineAlignment(StringAlignmentCenter);
    const auto oldSmoothing = g.GetSmoothingMode(); g.SetSmoothingMode(SmoothingModeNone);
    for (int row = 0; row < art.h; ++row)
        for (int col = 0; art.rows[row][col]; ++col) {
            const auto* i = ink(art.rows[row][col]);
            if (!i) continue;
            SolidBrush fill(Color(255, i->r, i->g, i->b));
            const float px = x + col * dot, py = y + row * dot;
            g.FillRectangle(&fill, px, py, dot + 0.4f, dot + 0.4f);
            if (glyphs && i->glyph != ' ') {
                SolidBrush text(Color(255, static_cast<BYTE>(i->r * shade), static_cast<BYTE>(i->g * shade), static_cast<BYTE>(i->b * shade)));
                const wchar_t glyph[2] = {static_cast<wchar_t>(i->glyph), 0};
                g.DrawString(glyph, 1, font.get(), RectF(px - 2, py - 1, dot + 4, dot + 2), &center, &text);
            }
        }
    g.SetSmoothingMode(oldSmoothing);
}
// Sprites are pre-rendered once per dot size and stamped at whole device pixels,
// so every dot stays a sharp square whatever the window size or screen scaling.
class SpriteCache {
    std::map<std::pair<const void*, int>, std::unique_ptr<Bitmap>> cache;
public:
    Bitmap* get(const Art& art, int dot) {
        auto& slot = cache[{art.rows, dot}];
        if (!slot) {
            slot = std::make_unique<Bitmap>(art.w * dot, art.h * dot, PixelFormat32bppPARGB);
            Graphics g(slot.get()); g.Clear(Color(0, 0, 0, 0)); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            drawArt(g, art, 0, 0, static_cast<float>(dot), dot >= 6, .8f);
        }
        return slot.get();
    }
    // (x, y) are device pixels; the caller's transform is ignored for the stamp.
    void stamp(Graphics& g, const Art& art, int x, int y, int dot, float alpha = 1) {
        auto* bitmap = get(art, dot);
        const auto state = g.Save(); g.ResetTransform();
        g.SetInterpolationMode(InterpolationModeNearestNeighbor); g.SetPixelOffsetMode(PixelOffsetModeHalf);
        const Rect target(x, y, static_cast<INT>(bitmap->GetWidth()), static_cast<INT>(bitmap->GetHeight()));
        if (alpha >= 0.99f) g.DrawImage(bitmap, target);
        else {
            ColorMatrix fade = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, alpha, 0}, {0, 0, 0, 0, 1}}};
            ImageAttributes attributes; attributes.SetColorMatrix(&fade);
            g.DrawImage(bitmap, target, 0, 0, target.Width, target.Height, UnitPixel, &attributes);
        }
        g.Restore(state);
    }
    // Smoothly scaled stamp used while the camera is moving (opening close-up).
    void stampScaled(Graphics& g, const Art& art, float x, float y, int cacheDot, float drawScale, float alpha = 1) {
        auto* bitmap = get(art, cacheDot);
        const auto state = g.Save(); g.ResetTransform();
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.SetPixelOffsetMode(PixelOffsetModeHalf);
        const RectF target(x, y, bitmap->GetWidth() * drawScale, bitmap->GetHeight() * drawScale);
        ColorMatrix fade = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, std::min(1.0f, alpha), 0}, {0, 0, 0, 0, 1}}};
        ImageAttributes attributes; attributes.SetColorMatrix(&fade);
        g.DrawImage(bitmap, target, 0, 0, static_cast<REAL>(bitmap->GetWidth()), static_cast<REAL>(bitmap->GetHeight()), UnitPixel, &attributes);
        g.Restore(state);
    }
};

// ---- animation data -----------------------------------------------------------------------
struct Floater { Art art; float x, speed, sway; int offset; bool behind; };
inline const std::vector<Floater>& floaters() {
    static const std::vector<Floater> list = {
        {PIXEL_ART(FloatCupcake), 26, 1.0f, 8, 0, false},   {PIXEL_ART(FloatHeart), 96, 1.4f, 6, 55, false},
        {PIXEL_ART(FloatCookie), 18, 0.8f, 8, 150, false},  {PIXEL_ART(FloatStar), 120, 1.6f, 5, 30, false},
        {PIXEL_ART(FloatDonut), 690, 0.9f, 8, 90, false},   {PIXEL_ART(FloatHeart), 750, 1.2f, 5, 200, false},
        {PIXEL_ART(FloatSlice), 820, 0.8f, 8, 20, false},   {PIXEL_ART(FloatStar), 900, 1.5f, 6, 120, false},
        {PIXEL_ART(FloatMacaron), 980, 0.9f, 8, 260, false}, {PIXEL_ART(FloatHeart), 1050, 1.3f, 6, 70, false},
        {PIXEL_ART(FloatCupcake), 1010, 0.7f, 8, 180, false}, {PIXEL_ART(FloatCookie), 1070, 0.9f, 8, 300, false},
        {PIXEL_ART(FloatDonut), 210, 0.9f, 10, 10, true},   {PIXEL_ART(FloatHeart), 330, 1.3f, 8, 110, true},
        {PIXEL_ART(FloatStar), 440, 1.5f, 6, 60, true},     {PIXEL_ART(FloatSlice), 560, 0.8f, 10, 230, true},
        {PIXEL_ART(FloatMacaron), 650, 0.9f, 8, 160, true},
    };
    return list;
}
struct Customer { Art step[2]; int start; bool fromLeft; };
inline const std::vector<Customer>& customers() {
    static const std::vector<Customer> list = {
        {{PIXEL_ART(Guest0Step0), PIXEL_ART(Guest0Step1)}, 0, true},
        {{PIXEL_ART(Guest1Step0), PIXEL_ART(Guest1Step1)}, 100, false},
        {{PIXEL_ART(Guest2Step0), PIXEL_ART(Guest2Step1)}, 200, true},
        {{PIXEL_ART(Guest3Step0), PIXEL_ART(Guest3Step1)}, 300, false},
    };
    return list;
}
struct CustomerPose { bool visible = false; float x = 0, lift = 0, alpha = 1; bool bag = false, step = false, atDoor = false; };
// Walk to the door, step inside, shop, step out with a box, walk away (positions in dots).
inline CustomerPose pose(const Customer& c, int frame) {
    constexpr float speed = 0.55f;
    const float door = pixel_art::DoorX + 1.0f;
    const float edge = c.fromLeft ? -10.0f : pixel_art::SceneW + 3.0f, away = c.fromLeft ? pixel_art::SceneW + 3.0f : -10.0f;
    const int walkIn = static_cast<int>(std::abs(door - edge) / speed), walkOut = static_cast<int>(std::abs(away - door) / speed);
    const int enter = 10, inside = 50, leave = 10;
    int t = ((frame - c.start) % Cycle + Cycle) % Cycle;
    CustomerPose p;
    if (t < walkIn) { p.visible = true; p.x = edge + (door - edge) * t / walkIn; p.step = (t / 3) % 2; p.atDoor = t > walkIn - 8; return p; }
    t -= walkIn;
    if (t < enter) { p.visible = true; p.x = door; p.lift = t / static_cast<float>(enter); p.alpha = 1 - p.lift; p.atDoor = true; return p; }
    t -= enter;
    if (t < inside) return p;
    t -= inside;
    if (t < leave) { p.visible = true; p.x = door; p.lift = 1 - t / static_cast<float>(leave); p.alpha = 1 - p.lift; p.bag = true; p.atDoor = true; return p; }
    t -= leave;
    if (t < walkOut) { p.visible = true; p.bag = true; p.x = door + (away - door) * t / walkOut; p.step = (t / 3) % 2; p.atDoor = t < 8; return p; }
    return p;
}

// Easing helpers for the opening film.
inline float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
inline float smooth(float v) { v = clamp01(v); return v * v * (3 - 2 * v); }
inline float backOut(float v) { v = clamp01(v); const float c = 1.6f; return 1 + (c + 1) * std::pow(v - 1, 3.0f) + c * std::pow(v - 1, 2.0f); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
constexpr float FilmEnd = 7000;    // ms: the opening close-up, then title and menu arrive

struct App {
    Runtime runtime;
    bool& hints; bool& clean; bool& motion;
    HWND window = nullptr;
    int frame = 0, selected = 0, result = 0;
    bool settings = false, done = false;
    float scale = 1, ox = 0, oy = 0;
    float filmMs = FilmEnd;                        // time into the opening film
    bool fastTimer = true;
    ULONGLONG started = 0;
    float camZoom = 1, camX = CanvasW / 2, camY = CanvasH / 2;
    std::unique_ptr<Bitmap> title;
    int titleDot = 0;
    SpriteCache sprites;
    int dot = 8;                                   // device pixels per art dot (still camera)
    int filmDot = 16;                              // high-resolution cache used while zooming
    App(bool& h, bool& c, bool& m) : hints(h), clean(c), motion(m) { if (motion) filmMs = 0; }
    bool still() const { return camZoom == 1 && camX == CanvasW / 2 && camY == CanvasH / 2; }
    bool filming() const { return filmMs < FilmEnd; }
    // Canvas -> device, through the camera.
    float wx(float x) const { return ox + scale * (CanvasW / 2 + (x - camX) * camZoom); }
    float wy(float y) const { return oy + scale * (CanvasH / 2 + (y - camY) * camZoom); }
    int devX(float canvasX) const { return static_cast<int>(std::lround(ox + canvasX * scale)); }
    int devY(float canvasY) const { return static_cast<int>(std::lround(oy + canvasY * scale)); }
    // Draw a sprite whose top-left is at storefront cell (col, row) or at a canvas point.
    void cellArt(Graphics& g, const Art& art, float col, float row, float alpha = 1) {
        if (still()) sprites.stamp(g, art, devX(SceneX) + static_cast<int>(std::lround(col * dot)),
                                   devY(SceneY) + static_cast<int>(std::lround(row * dot)), dot, alpha);
        else sprites.stampScaled(g, art, wx(SceneX + col * Dot), wy(SceneY + row * Dot), filmDot, Dot * scale * camZoom / filmDot, alpha);
    }
    void canvasArt(Graphics& g, const Art& art, float x, float y, float alpha = 1) {
        if (still()) sprites.stamp(g, art, devX(x), devY(y), dot, alpha);
        else sprites.stampScaled(g, art, wx(x), wy(y), filmDot, Dot * scale * camZoom / filmDot, alpha);
    }
    int count() const { return settings ? 6 : 3; }
    RectF button(int i) const { return settings ? RectF(806, 262.0f + i * 54, 288, 44) : RectF(818, 330.0f + i * 84, 264, 64); }
    void finish(int action) { result = action; done = true; if (window) DestroyWindow(window); }
    void activate(int item) {
        if (settings) {
            if (item == 0) hints = !hints;
            if (item == 1) clean = !clean;
            if (item == 2) motion = !motion;
            if (item == 3) bakery_audio::setEnabled(!bakery_audio::enabled);
            if (item == 4) { hints = clean = motion = true; bakery_audio::setEnabled(true); }
            if (item == 5) { settings = false; selected = 1; }
        } else if (item == 0) finish(1);
        else if (item == 1) { settings = true; selected = 0; }
        else finish(0);
        bakery_audio::play(bakery_audio::Cue::Select);
        if (window && !done) InvalidateRect(window, nullptr, FALSE);
    }
    void label(Graphics& g, const std::wstring& text, RectF r, float size, Color color, bool bold = false,
               StringAlignment align = StringAlignmentCenter) {
        Font font(L"Malgun Gothic", size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        SolidBrush brush(color); StringFormat f; f.SetAlignment(align); f.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(text.c_str(), -1, &font, r, &f, &brush);
    }
    static void roundRect(GraphicsPath& path, RectF r, float radius) {
        const float d = radius * 2;
        path.AddArc(r.X, r.Y, d, d, 180, 90); path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
        path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
        path.CloseFigure();
    }
    // ---- the opening film: slow tilt from the roof down to the door, then pull back --------
    void updateCamera() {
        if (!filming()) { camZoom = 1; camX = CanvasW / 2; camY = CanvasH / 2; return; }
        const float shopX = SceneX + 46 * Dot, roofY = SceneY + 16 * Dot, doorY = SceneY + 54 * Dot;
        if (filmMs < 4300) {
            const float t = smooth(filmMs / 4300);
            camZoom = lerp(2.6f, 2.15f, t); camX = shopX; camY = lerp(roofY, doorY, t);
        } else {
            const float t = smooth((filmMs - 4300) / 1700);
            camZoom = lerp(2.15f, 1.0f, t); camX = lerp(shopX, CanvasW / 2, t); camY = lerp(doorY, CanvasH / 2, t);
            if (t >= 1) { camZoom = 1; camX = CanvasW / 2; camY = CanvasH / 2; }
        }
    }
    // The sky and polka dots cover the whole window (maximised / full screen too),
    // not just the 16:9 canvas, so there are no empty bars around the scene.
    float viewW = CanvasW, viewH = CanvasH;
    void paintBackground(Graphics& g) {
        const float x0 = -ox / scale, y0 = -oy / scale, w = viewW / scale, h = viewH / scale;
        LinearGradientBrush sky(PointF(0, y0 - 1), PointF(0, y0 + h + 1), Color(255, 255, 240, 246), Color(255, 244, 238, 255));
        g.FillRectangle(&sky, x0 - 1, y0 - 1, w + 2, h + 2);
        SolidBrush dotBrush(Color(255, 252, 226, 236));
        const int rowFirst = static_cast<int>(std::floor((y0 - 14) / 40)) - 1, rowLast = static_cast<int>(std::ceil((y0 + h) / 40)) + 1;
        const int colFirst = static_cast<int>(std::floor((x0 - 38) / 40)) - 1, colLast = static_cast<int>(std::ceil((x0 + w) / 40)) + 1;
        for (int row = rowFirst; row <= rowLast; ++row)
            for (int col = colFirst; col <= colLast; ++col)
                g.FillRectangle(&dotBrush, 18.0f + col * 40 + ((row % 2 + 2) % 2) * 20, 14.0f + row * 40, 4.0f, 4.0f);
    }
    void paintClouds(Graphics& g) {
        struct Cloud { Art art; float y, speed, start; };
        static const Cloud clouds[] = {{PIXEL_ART(CloudBig), 150, 0.25f, 60}, {PIXEL_ART(CloudSmall), 118, 0.4f, 520},
                                       {PIXEL_ART(CloudSmall), 212, 0.3f, 300}, {PIXEL_ART(CloudBig), 96, 0.18f, 900}};
        for (const auto& c : clouds) {
            // Clouds drift across the whole visible window, not only the canvas.
            const float left = std::min(0.0f, -ox / scale), span = std::max(CanvasW, viewW / scale) + 220;
            const float x = left + std::fmod(c.start + (motion ? frame : 0) * c.speed, span) - 160;
            canvasArt(g, c.art, x, c.y, 0.95f);
        }
    }
    // Title letters are dots as well: a coloured square with a '#' glyph, like the shop.
    void paintTitle(Graphics& g, float alpha, float drop) {
        if (alpha <= 0) return;
        const auto logo = bakery_menu::logo();
        const int px = std::max(5, static_cast<int>(std::lround(11 * scale)));
        if (!title || titleDot != px) {
            titleDot = px;
            title = std::make_unique<Bitmap>(static_cast<INT>(logo[0].size() * px + 6), static_cast<INT>(logo.size() * px + 6), PixelFormat32bppPARGB);
            Graphics t(title.get()); t.Clear(Color(0, 0, 0, 0)); t.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            Font font(L"Consolas", px * 1.1f, FontStyleBold, UnitPixel);
            StringFormat center; center.SetAlignment(StringAlignmentCenter); center.SetLineAlignment(StringAlignmentCenter);
            SolidBrush shadow(Color(255, 255, 212, 226));
            const int lift = std::max(2, px / 3);
            for (int pass = 0; pass < 2; ++pass)
                for (int row = 0; row < static_cast<int>(logo.size()); ++row)
                    for (int col = 0; col < static_cast<int>(logo[row].size()); ++col) {
                        if (logo[row][col] != '#') continue;
                        const int x = col * px + (pass ? 0 : lift), y = row * px + (pass ? 0 : lift);
                        if (!pass) { t.FillRectangle(&shadow, x, y, px, px); continue; }
                        const bool bakery = col >= 39;  // "BAKERY" starts after "LITTLE "
                        const Color base = bakery ? Color(255, 214, 156, 140) : Color(255, 244, 140, 176);
                        SolidBrush fill(base); t.FillRectangle(&fill, x, y, px, px);
                        SolidBrush inkBrush(Color(255, static_cast<BYTE>(base.GetR() * .86f), static_cast<BYTE>(base.GetG() * .86f), static_cast<BYTE>(base.GetB() * .86f)));
                        t.DrawString(L"#", 1, &font, RectF(x - 2.0f, y - 1.0f, px + 4.0f, px + 2.0f), &center, &inkBrush);
                    }
        }
        const float bob = motion && !filming() ? std::sin(frame * Tau / 60.0f) * 2.0f : 0.0f;
        const auto state = g.Save(); g.ResetTransform();
        ColorMatrix fade = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, alpha, 0}, {0, 0, 0, 0, 1}}};
        ImageAttributes attributes; attributes.SetColorMatrix(&fade);
        const INT w = title->GetWidth(), h = title->GetHeight();
        g.DrawImage(title.get(), Rect(devX(CanvasW / 2) - w / 2, devY(22 + bob + drop), w, h), 0, 0, w, h, UnitPixel, &attributes);
        g.Restore(state);
        label(g, L"작은 빵집에서 시작하는 달콤한 20일", RectF(0, 90 + drop * 0.5f, CanvasW, 34), 19, cocoa(static_cast<BYTE>(alpha * 255)));
    }
    void paintSparkles(Graphics& g, float burst) {
        // A puff of sparkles around the title when it lands, then gentle twinkles.
        const float base[][2] = {{170, 30}, {300, 98}, {470, 18}, {660, 100}, {820, 24}, {950, 92}, {110, 96}, {1000, 36}};
        for (int i = 0; i < 8; ++i) {
            const float tw = motion ? (std::sin((frame + i * 7) * Tau / 24.0f) + 1) / 2 : 0.6f;
            const float a = burst > 0 ? std::max(burst, tw * 0.7f) : tw * 0.7f;
            canvasArtStill(g, PIXEL_ART(Sparkle), base[i][0], base[i][1] - burst * 10, a);
        }
    }
    void canvasArtStill(Graphics& g, const Art& art, float x, float y, float alpha) {
        sprites.stamp(g, art, devX(x), devY(y), std::max(3, dot / 2), alpha);
    }
    void paintFloaters(Graphics& g, bool behind) {
        if (!motion) return;
        for (const auto& f : floaters()) {
            if (f.behind != behind) continue;
            const float bottom = behind ? 330.0f : 700.0f, top = 128.0f;
            const float period = (bottom - top) * 1.15f / f.speed;
            const float t = std::fmod((frame + f.offset * 3) / period, 1.0f);
            const float y = bottom - t * (bottom - top), x = f.x + std::sin(t * Tau * 2 + f.offset) * f.sway;
            canvasArt(g, f.art, x, y, std::min(1.0f, std::min(t * 5, (1 - t) * 5)));
        }
    }
    void paintSmoke(Graphics& g) {
        if (!motion) return;
        for (int i = 0; i < 4; ++i) {
            const float t = std::fmod((frame + i * 14) / 56.0f, 1.0f);
            cellArt(g, PIXEL_ART(Puff), pixel_art::ChimneyX + std::sin(t * Tau) * 0.8f + t * 3, -t * 9, (1 - t) * 0.8f);
        }
    }
    void paintDoor(Graphics& g, bool open) {
        if (!open) return;
        cellArt(g, PIXEL_ART(DoorOpen), pixel_art::DoorX + 2.0f, 56);
        const float size = 14 * scale * camZoom;
        const auto state = g.Save(); g.ResetTransform();
        Font font(L"Malgun Gothic", size, FontStyleBold, UnitPixel); SolidBrush brush(rose());
        g.DrawString(L"딸랑~", -1, &font, PointF(wx(SceneX + (pixel_art::DoorX + 8.5f) * Dot), wy(SceneY + 56.5f * Dot)), &brush);
        g.Restore(state);
    }
    void paintCat(Graphics& g) {
        const bool blink = motion && frame % 50 >= 46, swish = motion && (frame / 6) % 2;
        cellArt(g, blink ? PIXEL_ART(CatBlink) : swish ? PIXEL_ART(CatB) : PIXEL_ART(CatA), 76, 50);
    }
    void paintCustomers(Graphics& g) {
        for (const auto& c : customers()) {
            const auto p = motion ? pose(c, frame) : CustomerPose{};
            if (!p.visible) continue;
            const auto& art = c.step[p.step ? 1 : 0];
            const float row = std::round(69.0f - art.h - p.lift * 2), col = std::round(p.x);
            cellArt(g, art, col, row, p.alpha);
            if (p.bag) cellArt(g, PIXEL_ART(Bag), col + (c.fromLeft ? 5 : -3), row + 4, p.alpha);
        }
    }
    void paintMenu(Graphics& g, float alpha, float slide) {
        if (alpha <= 0) return;
        const auto state = g.Save(); g.TranslateTransform(slide, 0);
        const auto a = [alpha](int v) { return static_cast<BYTE>(v * alpha); };
        const RectF card(790, settings ? 170.0f : 222.0f, 320, settings ? 450.0f : 400.0f);
        GraphicsPath shadowPath; roundRect(shadowPath, RectF(card.X + 4, card.Y + 10, card.Width, card.Height), 26);
        SolidBrush shade(Color(a(46), 220, 150, 180)); g.FillPath(&shade, &shadowPath);
        GraphicsPath cardPath; roundRect(cardPath, card, 26);
        SolidBrush paper(cream(a(255))); g.FillPath(&paper, &cardPath);
        // Soft scalloped awning at the top of the card.
        g.SetClip(&cardPath);
        for (int i = 0; i < 16; ++i) {
            SolidBrush stripe((i % 2) != 0 ? Color(a(255), 255, 242, 246) : Color(a(255), 250, 182, 202));
            g.FillRectangle(&stripe, card.X + i * 20, card.Y, 20.0f, 24.0f);
            g.FillEllipse(&stripe, card.X + i * 20, card.Y + 13, 20.0f, 20.0f);
        }
        g.ResetClip();
        Pen frameP(Color(a(255), 246, 178, 200), 3); g.DrawPath(&frameP, &cardPath);
        label(g, settings ? L"설정" : L"어서 오세요!", RectF(card.X, card.Y + 44, card.Width, 44), 26, cocoa(a(255)), true);
        const std::wstring names[3] = {L"가게 열기", L"설정", L"나가기"}, keys[3] = {L"1", L"2", L"0"};
        for (int i = 0; i < count(); ++i) {
            const auto r = button(i); const bool active = i == selected;
            GraphicsPath pill; roundRect(pill, r, r.Height / 2);
            SolidBrush fill(active ? Color(a(255), 244, 146, 178) : Color(a(255), 255, 245, 248)); g.FillPath(&fill, &pill);
            Pen edge(active ? Color(a(255), 226, 120, 156) : Color(a(255), 248, 204, 218), 2); g.DrawPath(&edge, &pill);
            const Color text = active ? cream(a(255)) : cocoa(a(255));
            if (!settings) {
                label(g, keys[i], RectF(r.X + 14, r.Y, 40, r.Height), 18, active ? cream(a(255)) : Color(a(255), 236, 150, 176), true);
                label(g, (active ? L"♥ " : L"") + names[i], RectF(r.X + 40, r.Y, r.Width - 80, r.Height), 25, text, true);
            } else {
                const wchar_t* item[6] = {L"도움말 표시", L"화면 정리", L"움직임", L"효과음", L"기본 설정으로", L"돌아가기"};
                label(g, item[i], RectF(r.X + 24, r.Y, 190, r.Height), 21, text, active, StringAlignmentNear);
                if (i < 4) label(g, (i == 0 ? hints : i == 1 ? clean : i == 2 ? motion : bakery_audio::enabled) ? L"켜짐" : L"꺼짐",
                    RectF(r.GetRight() - 86, r.Y, 70, r.Height), 21, text, true);
            }
        }
        if (!settings) label(g, L"방향키·숫자·마우스로 고르고 Enter", RectF(card.X, card.GetBottom() - 46, card.Width, 30), 16, Color(a(255), 196, 140, 160));
        g.Restore(state);
    }
    void paint(Graphics& g, int width, int height) {
        g.Clear(Color(255, 255, 240, 246));
        viewW = static_cast<float>(width); viewH = static_cast<float>(height);
        scale = std::min(width / CanvasW, height / CanvasH); ox = (width - CanvasW * scale) / 2; oy = (height - CanvasH * scale) / 2;
        const auto state = g.Save(); g.TranslateTransform(ox, oy); g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        dot = std::max(4, static_cast<int>(std::lround(Dot * scale)));
        filmDot = std::min(28, std::max(dot, static_cast<int>(std::lround(Dot * scale * 2.6f))));
        updateCamera();
        paintBackground(g);
        paintClouds(g);
        paintFloaters(g, true);               // desserts peeking out from behind the roof
        paintSmoke(g);
        cellArt(g, PIXEL_ART(Scene), 0, 0);
        bool doorOpen = false;
        for (const auto& c : customers()) if (motion && pose(c, frame).atDoor) doorOpen = true;
        paintDoor(g, doorOpen);
        paintCat(g);
        paintCustomers(g);
        paintFloaters(g, false);              // desserts drifting up the open edges
        // Title drops in with a little bounce; the menu card floats in from the right.
        const float titleT = filming() ? clamp01((filmMs - 5300) / 900) : 1;
        const float menuT = filming() ? smooth((filmMs - 5900) / 900) : 1;
        paintTitle(g, clamp01(titleT * 1.6f), (1 - backOut(titleT)) * -50);
        if (filming() && filmMs > 5900) paintSparkles(g, 1 - clamp01((filmMs - 6000) / 900));
        else if (!filming()) paintSparkles(g, 0);
        paintMenu(g, menuT, (1 - menuT) * 80);
        if (filming()) {
            // Soft caption during the close-up and a fade from warm white at the start.
            const float cap = clamp01(std::min((filmMs - 900) / 600, (4600 - filmMs) / 600));
            if (cap > 0) {
                SolidBrush band(Color(static_cast<BYTE>(cap * 150), 255, 255, 255));
                g.FillRectangle(&band, 0.0f, 640.0f, CanvasW, 56.0f);
                label(g, L"오늘도 달콤한 냄새가 솔솔… 작은 빵집이 문을 열어요", RectF(0, 640, CanvasW, 56), 22, cocoa(static_cast<BYTE>(cap * 255)), true);
            }
            const float white = 1 - clamp01(filmMs / 1300);
            if (white > 0) { SolidBrush veil(Color(static_cast<BYTE>(white * 255), 255, 250, 252)); g.FillRectangle(&veil, -ox / scale, -oy / scale, width / scale, height / scale); }
            if (filmMs > 1500) label(g, L"아무 키나 누르면 건너뛰기", RectF(CanvasW - 260, CanvasH - 34, 250, 26), 14, cocoa(150), false, StringAlignmentFar);
        }
        g.Restore(state);
    }
    void draw(HDC dc, int width, int height) {
        if (width <= 0 || height <= 0) return;
        Bitmap back(width, height, PixelFormat32bppPARGB);
        { Graphics buffer(&back); paint(buffer, width, height); buffer.Flush(FlushIntentionSync); }
        Graphics target(dc); target.DrawImage(&back, 0, 0); target.Flush(FlushIntentionSync);
    }
    int hit(int x, int y) {
        const float px = (x - ox) / scale, py = (y - oy) / scale;
        for (int i = 0; i < count(); ++i) if (button(i).Contains(px, py)) return i;
        return -1;
    }
    void tick() {
        const ULONGLONG now = GetTickCount64();
        if (!started) started = now;
        const ULONGLONG elapsed = now - started;
        if (filming()) filmMs = static_cast<float>(elapsed);
        frame = static_cast<int>((elapsed / 90) % (Cycle * 6));
        // Smooth 25 fps for the camera move, then a calmer pace for the idle loop.
        if (!filming() && fastTimer && window) { SetTimer(window, 1, 80, nullptr); fastTimer = false; }
    }
    bool skipFilm() {
        if (!filming()) return false;
        filmMs = FilmEnd; tick(); if (window) InvalidateRect(window, nullptr, FALSE);
        return true;
    }
    static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            app = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams); app->window = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        }
        if (!app) return DefWindowProcW(hwnd, message, w, l);
        switch (message) {
        case WM_CREATE: SetTimer(hwnd, 1, 40, nullptr); return 0;
        case WM_TIMER: if (app->motion || app->filming()) { app->tick(); InvalidateRect(hwnd, nullptr, FALSE); } return 0;
        case WM_ERASEBKGND: return 1;
        case WM_SIZE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_PAINT: { PAINTSTRUCT p; const auto dc = BeginPaint(hwnd, &p); RECT r; GetClientRect(hwnd, &r); app->draw(dc, r.right, r.bottom); EndPaint(hwnd, &p); return 0; }
        case WM_PRINTCLIENT: { RECT r; GetClientRect(hwnd, &r); app->draw(reinterpret_cast<HDC>(w), r.right, r.bottom); return 0; }
        case WM_GETMINMAXINFO: { auto* m = reinterpret_cast<MINMAXINFO*>(l); m->ptMinTrackSize = {840, 560}; return 0; }
        case WM_MOUSEMOVE: { if (app->filming()) return 0; int i = app->hit(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l))); if (i >= 0 && i != app->selected) { app->selected = i; InvalidateRect(hwnd, nullptr, FALSE); } return 0; }
        case WM_LBUTTONUP: { if (app->skipFilm()) return 0; int i = app->hit(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l))); if (i >= 0) { app->selected = i; app->activate(i); } return 0; }
        case WM_KEYDOWN:
            if (app->skipFilm()) return 0;
            if (w == VK_UP || w == 'W') app->selected = (app->selected + app->count() - 1) % app->count();
            else if (w == VK_DOWN || w == 'S') app->selected = (app->selected + 1) % app->count();
            else if (w == VK_RETURN || w == VK_SPACE) app->activate(app->selected);
            else if (w == VK_ESCAPE) { if (app->settings) { app->settings = false; app->selected = 1; } else app->finish(0); }
            else if (!app->settings && (w == '1' || w == '2' || w == '0' || w == VK_NUMPAD1 || w == VK_NUMPAD2 || w == VK_NUMPAD0))
                app->activate(w == '1' || w == VK_NUMPAD1 ? 0 : w == '2' || w == VK_NUMPAD2 ? 1 : 2);
            if (!app->done) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_CLOSE: app->finish(0); return 0;
        case WM_DESTROY: KillTimer(hwnd, 1); app->window = nullptr; PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(hwnd, message, w, l);
    }
};
inline int show(bool& hints, bool& clean, bool& motion) {
    App app(hints, clean, motion);
    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW cls{}; cls.lpfnWndProc = App::procedure; cls.hInstance = instance; cls.lpszClassName = L"LittleBakeryIntro";
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&cls);
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const float fit = std::min((work.right - work.left) * 0.92f / CanvasW, (work.bottom - work.top) * 0.88f / CanvasH);
    const float size = std::max(0.6f, std::min(screenScale(), fit));
    RECT r{0, 0, static_cast<LONG>(CanvasW * size), static_cast<LONG>(CanvasH * size)};
    const DWORD style = WS_OVERLAPPEDWINDOW; AdjustWindowRect(&r, style, FALSE);
    const int width = r.right - r.left, height = r.bottom - r.top;
    const auto hwnd = CreateWindowExW(0, cls.lpszClassName, L"Little Bakery", style,
        std::max(0, (GetSystemMetrics(SM_CXSCREEN) - width) / 2), std::max(0, (GetSystemMetrics(SM_CYSCREEN) - height) / 2),
        width, height, nullptr, nullptr, instance, &app);
    if (!hwnd) throw std::runtime_error("intro window creation");
    wchar_t hide[4]{};
    const bool hidden = GetEnvironmentVariableW(L"LITTLE_BAKERY_TEST_HIDE_WINDOW", hide, 4) != 0;
    ShowWindow(hwnd, hidden ? SW_HIDE : SW_SHOW); if (!hidden) SetForegroundWindow(hwnd);
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) { TranslateMessage(&message); DispatchMessageW(&message); }
    return app.result;
}
inline bool pngEncoder(CLSID& id) {
    UINT n = 0, bytes = 0; GetImageEncodersSize(&n, &bytes); if (!bytes) return false;
    std::vector<BYTE> memory(bytes); auto* codecs = reinterpret_cast<ImageCodecInfo*>(memory.data()); GetImageEncoders(n, bytes, codecs);
    for (UINT i = 0; i < n; ++i) if (wcscmp(codecs[i].MimeType, L"image/png") == 0) { id = codecs[i].Clsid; return true; }
    return false;
}
// Saves sample frames of the opening film, the main menu and the settings card.
inline void exportFrames(const std::wstring& directory) {
    bool hints = true, clean = true, motion = true; App app(hints, clean, motion); CLSID png;
    if (!pngEncoder(png)) throw std::runtime_error("PNG encoder");
    CreateDirectoryW(directory.c_str(), nullptr);
    const float film[] = {700, 2000, 3500, 4800, 5600, 6300, FilmEnd, FilmEnd, FilmEnd};
    const int frames[] = {8, 22, 39, 53, 62, 70, 95, 175, 40};
    for (int i = 0; i < 9; ++i) {
        app.filmMs = film[i]; app.frame = frames[i]; app.settings = i == 8;
        Bitmap bitmap(static_cast<int>(CanvasW), static_cast<int>(CanvasH), PixelFormat32bppPARGB);
        Graphics g(&bitmap); app.paint(g, static_cast<int>(CanvasW), static_cast<int>(CanvasH));
        g.Flush(FlushIntentionSync);
        const auto path = directory + L"\\frame-" + std::to_wstring(i) + L".png";
        if (bitmap.Save(path.c_str(), &png) != Ok) throw std::runtime_error("intro export");
    }
}
} // namespace bakery_intro
#endif
