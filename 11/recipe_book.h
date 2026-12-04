#pragma once
// Illustrated recipe book window. Included after Game, inside namespace dessert.
// Look: cream pages framed by a wavy burgundy border on a blue polka-dot table cloth.
#ifdef _WIN32
namespace recipe_window {
using namespace Gdiplus;
constexpr int BookWidth = 1180, BookHeight = 800;
constexpr int MakeButton = 102, ShopButton = 103, PrevButton = 105, NextButton = 106, IndexButton = 107, CardButton = 300;
inline std::wstring wide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(size, L' ');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}
inline std::wstring won(int value) {
    std::wstring digits = std::to_wstring(value), result;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) result += L',';
        result += digits[i];
    }
    return result + L"원";
}
// Breaks a sentence between words so Korean text never splits in the middle of a word.
inline std::wstring wrapWords(const std::wstring& value, int columns) {
    std::wstring word, result; int used = 0;
    for (size_t i = 0; i <= value.size(); ++i) {
        if (i < value.size() && value[i] != L' ') { word += value[i]; continue; }
        int width = 0; for (wchar_t ch : word) width += ch >= 0x1100 ? 2 : 1;
        if (used && used + 1 + width > columns) { result += L'\n'; used = 0; }
        else if (used) { result += L' '; ++used; }
        result += word; used += width; word.clear();
    }
    return result;
}
inline Color berry(BYTE a = 255) { return Color(a, 142, 28, 38); }
inline Color ink() { return Color(255, 52, 34, 32); }
inline Color soft() { return Color(255, 120, 96, 92); }
inline Color sky() { return Color(255, 198, 216, 242); }
inline Color paper() { return Color(255, 255, 249, 238); }
inline void text(Graphics& g, const std::wstring& value, float x, float y, float w, float h,
                 float size = 24, Color color = ink(), bool bold = false,
                 StringAlignment align = StringAlignmentNear, const wchar_t* family = L"맑은 고딕") {
    Font font(family, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    SolidBrush brush(color); StringFormat format;
    format.SetLineAlignment(StringAlignmentCenter); format.SetAlignment(align);
    g.DrawString(value.c_str(), -1, &font, RectF(x, y, w, h), &format, &brush);
}
inline void pill(Graphics& g, RectF r, Color fill, Color edge) {
    GraphicsPath path; const float d = r.Height;
    path.AddArc(r.X, r.Y, d, d, 90, 180); path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 180); path.CloseFigure();
    SolidBrush brush(fill); g.FillPath(&brush, &path);
    Pen pen(edge, 2); g.DrawPath(&pen, &path);
}
// Rectangle whose edges wiggle like the scalloped frames in bakery posters.
inline void wavyFrame(Graphics& g, RectF r, float amplitude, Color fill) {
    std::vector<PointF> points;
    const auto edge = [&](PointF a, PointF b, PointF normal) {
        const float length = std::hypot(b.X - a.X, b.Y - a.Y);
        const int steps = static_cast<int>(length / 4);
        for (int i = 0; i < steps; ++i) {
            const float t = static_cast<float>(i) / steps, wave = std::sin(t * length / 22.0f * 6.2831853f) * amplitude;
            points.emplace_back(a.X + (b.X - a.X) * t + normal.X * wave, a.Y + (b.Y - a.Y) * t + normal.Y * wave);
        }
    };
    edge({r.X, r.Y}, {r.GetRight(), r.Y}, {0, -1}); edge({r.GetRight(), r.Y}, {r.GetRight(), r.GetBottom()}, {1, 0});
    edge({r.GetRight(), r.GetBottom()}, {r.X, r.GetBottom()}, {0, 1}); edge({r.X, r.GetBottom()}, {r.X, r.Y}, {-1, 0});
    SolidBrush brush(fill); g.FillPolygon(&brush, points.data(), static_cast<INT>(points.size()));
}
// Desserts and ingredients are the same ASCII dot art as the intro (see pixel_art.h).
// They are drawn in device pixels with a whole number of pixels per dot so they never blur.
inline float bookZoom = 1;
inline void pixelPicture(Graphics& g, const bakery_intro::Art& art, float cx, float cy, float canvasDot, bool glyphs) {
    const int dot = std::max(2, static_cast<int>(std::lround(canvasDot * bookZoom)));
    const auto state = g.Save(); g.ResetTransform();
    const float left = std::round(cx * bookZoom - art.w * dot / 2.0f), top = std::round(cy * bookZoom - art.h * dot / 2.0f);
    bakery_intro::drawArt(g, art, left, top, static_cast<float>(dot), glyphs && dot >= 8, .84f);
    g.Restore(state);
}
inline void dessertPicture(Graphics& g, int menu, float cx, float cy, bool large) {
    pixelPicture(g, {pixel_art::Desserts[Recipes[menu].picture], pixel_art::DessertW, pixel_art::DessertH}, cx, cy, large ? 11.0f : 3.6f, large);
}
inline void ingredientIcon(Graphics& g, int ingredient, float x, float y) {
    pixelPicture(g, {pixel_art::Ingredients[ingredient], pixel_art::IngredientW, pixel_art::IngredientH}, x + 20, y + 20, 5, false);
}
struct Window {
    bakery_intro::Runtime runtime;
    Game& game;
    HWND handle = nullptr;
    std::array<HWND, MenuCount> tabs{};
    int selected = 2;
    float zoom = 1;          // shrinks the whole book on small screens
    bool done = false, catalog = false;
    std::wstring message;
    explicit Window(Game& value) : game(value) {}
    ~Window() { if (handle && IsWindow(handle)) DestroyWindow(handle); }
    int S(float value) const { return static_cast<int>(std::lround(value * zoom)); }
    HWND control(const std::wstring& label, int x, int y, int width, int height, int id) {
        return CreateWindowExW(0, L"BUTTON", label.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            S(static_cast<float>(x)), S(static_cast<float>(y)), S(static_cast<float>(width)), S(static_cast<float>(height)),
            handle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    }
    int missing(int ingredient) const { return std::max(0, Recipes[selected].needs[ingredient] - game.ingredients[ingredient]); }
    std::wstring advice() const {
        if (game.unlocked[selected]) return L"이미 해금했어요.\n가게의 [디저트 굽기]에서 만들 수 있어요.";
        std::wstring lack;
        for (int i = 0; i < 4; ++i) if (missing(i)) lack += (lack.empty() ? L"" : L", ") + wide(IngredientNames[i]) + L" " + std::to_wstring(missing(i)) + L"개";
        if (!lack.empty()) return lack + L"가 부족해요.\n가게에서 재료를 사 오세요.";
        if (game.produced >= game.capacity()) return L"오늘 굽기 한도를 다 썼어요.\n내일 다시 해 보세요.";
        return L"재료가 모두 있어요!\n아래 버튼을 눌러 해금해요.";
    }
    void paintBackdrop(Graphics& g) {
        g.Clear(sky());
        SolidBrush dot(Color(255, 168, 60, 70));
        for (int row = 0; row < 30; ++row) for (int col = 0; col < 44; ++col)
            g.FillEllipse(&dot, 8.0f + col * 28 + (row % 2) * 14, 6.0f + row * 28, 4.5f, 4.5f);
        // Header strip.
        SolidBrush band(berry()); g.FillRectangle(&band, 0, 0, BookWidth, 76);
        text(g, L"Little Bakery", 28, 8, 260, 60, 30, paper(), false, StringAlignmentNear, L"Segoe Script");
        text(g, L"레시피북", 280, 10, 200, 56, 28, paper(), true);
        for (float x : {30.0f, 596.0f}) {
            wavyFrame(g, RectF(x, 96, 554, 680), 5, berry());
            SolidBrush page(paper()); g.FillRectangle(&page, x + 12, 108.0f, 530.0f, 656.0f);
        }
    }
    void paintCatalog(Graphics& g) {
        text(g, L"Menu", 66, 116, 140, 56, 32, berry(), false, StringAlignmentNear, L"Segoe Script");
        text(g, L"레시피 목차", 200, 118, 330, 56, 32, berry(), true);
        const auto count = std::count(game.unlocked.begin(), game.unlocked.end(), true);
        text(g, L"해금 " + std::to_wstring(count) + L" / " + std::to_wstring(MenuCount) + L"종", 640, 122, 300, 56, 26, ink(), true);
        text(g, L"카드를 누르면 레시피가 열려요", 640, 174, 480, 36, 19, soft());
        text(g, L"해금한 메뉴는 가게에서 바로 구울 수 있어요", 70, 174, 480, 36, 19, soft());
    }
    void paintRecipe(Graphics& g) {
        const auto& recipe = Recipes[selected];
        // Left page: what the dessert is.
        pill(g, RectF(70, 124, 120, 38), sky(), berry());
        text(g, wide(recipe.category), 70, 124, 120, 38, 20, berry(), true, StringAlignmentCenter);
        text(g, L"No." + std::to_wstring(selected + 1), 440, 120, 110, 44, 24, berry(), false, StringAlignmentFar, L"Segoe Script");
        text(g, wide(recipe.name), 66, 170, 480, 64, 44, berry(), true);
        SolidBrush plate(Color(255, 232, 240, 252)); Pen ring(berry(), 3);
        g.FillEllipse(&plate, 90.0f, 250.0f, 420.0f, 260.0f); g.DrawEllipse(&ring, 90.0f, 250.0f, 420.0f, 260.0f);
        dessertPicture(g, selected, 300, 378, true);
        text(g, wrapWords(wide(recipe.description), 38), 70, 524, 470, 92, 22, ink());
        pill(g, RectF(70, 636, 250, 54), berry(), berry());
        text(g, L"판매가 " + won(recipe.price), 70, 636, 250, 54, 25, paper(), true, StringAlignmentCenter);
        if (game.unlocked[selected]) {
            pill(g, RectF(336, 642, 150, 42), Color(255, 226, 238, 222), Color(255, 88, 130, 80));
            text(g, L"판매 중", 336, 642, 150, 42, 21, Color(255, 60, 104, 56), true, StringAlignmentCenter);
        }
        // Right page: what it needs and whether we have it.
        text(g, L"필요한 재료", 640, 120, 300, 54, 32, berry(), true);
        text(g, L"디저트 1개 기준", 900, 126, 210, 44, 20, soft(), false, StringAlignmentFar);
        Pen wave(berry(), 2);
        for (int i = 0; i < 46; ++i) g.DrawLine(&wave, 640.0f + i * 10, 178 + std::sin(i * 1.3f) * 2.5f, 650.0f + i * 10, 178 + std::sin((i + 1) * 1.3f) * 2.5f);
        text(g, L"필요", 840, 192, 80, 36, 20, soft(), true, StringAlignmentCenter);
        text(g, L"가진 것", 930, 192, 90, 36, 20, soft(), true, StringAlignmentCenter);
        Pen rule(Color(255, 226, 214, 204), 1);
        for (int i = 0; i < 4; ++i) {
            const float y = 232.0f + i * 68;
            const bool used = recipe.needs[i] > 0;
            const Color tone = used ? ink() : Color(255, 190, 176, 170);
            ingredientIcon(g, i, 646, y + 11);
            text(g, wide(IngredientNames[i]), 700, y, 140, 62, 27, tone, used);
            text(g, used ? std::to_wstring(recipe.needs[i]) : L"-", 840, y, 80, 62, 30, used ? berry() : tone, true, StringAlignmentCenter);
            text(g, std::to_wstring(game.ingredients[i]), 930, y, 90, 62, 27, tone, false, StringAlignmentCenter);
            if (used && !game.unlocked[selected]) {
                const bool lack = missing(i) > 0;
                pill(g, RectF(1028, y + 14, 86, 34), lack ? berry() : sky(), berry());
                text(g, lack ? L"부족" : L"OK", 1028, y + 14, 86, 34, 18, lack ? paper() : berry(), true, StringAlignmentCenter);
            }
            g.DrawLine(&rule, 640.0f, y + 64, 1112.0f, y + 64);
        }
        SolidBrush note(Color(255, 236, 243, 252)); g.FillRectangle(&note, 640.0f, 520.0f, 472.0f, 96.0f);
        Pen noteEdge(berry(), 2); noteEdge.SetDashStyle(DashStyleDash); g.DrawRectangle(&noteEdge, 640.0f, 520.0f, 472.0f, 96.0f);
        text(g, message.empty() ? advice() : message, 656, 524, 444, 88, 21, ink(), false);
        text(g, L"오늘 구운 수 " + std::to_wstring(game.produced) + L" / " + std::to_wstring(game.capacity()) + L"개 · 해금하면 시제품 1개가 진열돼요",
            640, 704, 480, 40, 18, soft());
    }
    void paint(HDC dc) {
        Graphics g(dc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.ScaleTransform(zoom, zoom);
        paintBackdrop(g);
        if (catalog) paintCatalog(g); else paintRecipe(g);
    }
    void updateVisibility() {
        for (auto tab : tabs) ShowWindow(tab, catalog ? SW_SHOW : SW_HIDE);
        for (int id : {MakeButton, PrevButton, NextButton}) ShowWindow(GetDlgItem(handle, id), catalog ? SW_HIDE : SW_SHOW);
        EnableWindow(GetDlgItem(handle, MakeButton), !game.unlocked[selected]);
        SetWindowTextW(GetDlgItem(handle, MakeButton), game.unlocked[selected] ? L"해금 완료" : L"만들고 해금하기");
        SetWindowTextW(GetDlgItem(handle, IndexButton), catalog ? L"레시피 보기" : L"목차");
    }
    void refresh() {
        updateVisibility();
        InvalidateRect(handle, nullptr, FALSE);
        for (auto tab : tabs) InvalidateRect(tab, nullptr, FALSE);
    }
    void selectRecipe(int index) {
        selected = (index + MenuCount) % MenuCount;
        catalog = false; message.clear(); refresh();
    }
    void experiment() {
        const auto discovery = game.research(Recipes[selected].needs);
        bakery_audio::play(discovery.status == ResearchStatus::Unlocked ? bakery_audio::Cue::Unlock : bakery_audio::Cue::Error);
        switch (discovery.status) {
        case ResearchStatus::Unlocked:
            message = wide(Recipes[selected].name) + L" 해금 성공!\n시제품 1개를 가게 진열대에 올렸어요."; break;
        case ResearchStatus::Known: message = L"이미 해금한 레시피예요."; break;
        case ResearchStatus::Insufficient: message = advice(); break;
        case ResearchStatus::Capacity: message = L"오늘 굽기 한도를 다 썼어요.\n내일 다시 해 보세요."; break;
        default: message = L"레시피를 확인해 주세요. 재료는 쓰지 않았어요."; break;
        }
        refresh();
    }
    void create() {
        for (int i = 0; i < MenuCount; ++i)
            tabs[i] = control(wide(Recipes[i].name), 64 + (i / 3) * 566, 230 + (i % 3) * 170, 484, 150, CardButton + i);
        control(L"만들고 해금하기", 640, 630, 472, 64, MakeButton);
        control(L"< 이전", 640, 12, 110, 52, PrevButton);
        control(L"목차", 760, 12, 140, 52, IndexButton);
        control(L"다음 >", 910, 12, 110, 52, NextButton);
        control(L"가게로", 1036, 12, 120, 52, ShopButton);
        updateVisibility();
    }
    void drawButton(DRAWITEMSTRUCT& item) {
        const int id = static_cast<int>(item.CtlID);
        const bool card = id >= CardButton && id < CardButton + MenuCount;
        const bool disabled = (item.itemState & ODS_DISABLED) != 0, focus = (item.itemState & ODS_FOCUS) != 0;
        Graphics g(item.hDC); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.ScaleTransform(zoom, zoom);
        const float w = (item.rcItem.right - item.rcItem.left) / zoom, h = (item.rcItem.bottom - item.rcItem.top) / zoom;
        wchar_t label[120]{}; GetWindowTextW(item.hwndItem, label, 120);
        if (card) {
            const int menu = id - CardButton; const bool open = game.unlocked[menu];
            g.Clear(paper());
            SolidBrush fill(open ? Color(255, 255, 255, 255) : Color(255, 246, 240, 232)); g.FillRectangle(&fill, 1.0f, 1.0f, w - 3, h - 3);
            Pen edge(focus ? berry() : Color(255, 222, 196, 190), focus ? 3.0f : 2.0f); g.DrawRectangle(&edge, 1.0f, 1.0f, w - 3, h - 3);
            dessertPicture(g, menu, 66, h / 2, false);
            text(g, label, 132, h / 2 - 44, 220, 50, 25, open ? berry() : ink(), true);
            text(g, won(Recipes[menu].price), 132, h / 2 + 2, 200, 38, 19, soft());
            pill(g, RectF(w - 128, h / 2 - 19, 112, 38), open ? berry() : sky(), berry());
            text(g, open ? L"판매 중" : L"연구 전", w - 128, h / 2 - 19, 112, 38, 18, open ? paper() : berry(), true, StringAlignmentCenter);
            return;
        }
        const bool primary = id == MakeButton, header = !primary;
        g.Clear(header ? berry() : paper());
        const Color fill = disabled ? Color(255, 232, 226, 222) : primary ? berry() : id == ShopButton ? paper() : Color(255, 176, 60, 70);
        pill(g, RectF(2, 2, w - 5, h - 5), fill, header ? paper() : berry());
        const Color tone = disabled ? soft() : (primary || id != ShopButton) ? paper() : berry();
        text(g, label, 0, 0, w, h, primary ? 28.0f : 22.0f, tone, true, StringAlignmentCenter);
        if (focus) { Pen ring(primary ? Color(255, 255, 214, 120) : paper(), 2); ring.SetDashStyle(DashStyleDot); g.DrawRectangle(&ring, 8.0f, 6.0f, w - 17, h - 13); }
    }
    static LRESULT CALLBACK procedure(HWND hwnd, UINT event, WPARAM wparam, LPARAM lparam) {
        auto self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (event == WM_NCCREATE) {
            self = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
            self->handle = hwnd; SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (!self) return DefWindowProcW(hwnd, event, wparam, lparam);
        switch (event) {
        case WM_CREATE: self->create(); return 0;
        case WM_PAINT: {
            PAINTSTRUCT p{}; const auto dc = BeginPaint(hwnd, &p);
            RECT r; GetClientRect(hwnd, &r);
            const auto memory = CreateCompatibleDC(dc); const auto bitmap = CreateCompatibleBitmap(dc, r.right, r.bottom);
            const auto old = SelectObject(memory, bitmap);
            self->paint(memory); BitBlt(dc, 0, 0, r.right, r.bottom, memory, 0, 0, SRCCOPY);
            SelectObject(memory, old); DeleteObject(bitmap); DeleteDC(memory);
            EndPaint(hwnd, &p); return 0;
        }
        case WM_PRINTCLIENT: self->paint(reinterpret_cast<HDC>(wparam)); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_COMMAND: {
            const int id = LOWORD(wparam);
            if (id != MakeButton) bakery_audio::play(bakery_audio::Cue::Select);
            if (id >= CardButton && id < CardButton + MenuCount) self->selectRecipe(id - CardButton);
            if (id == MakeButton) self->experiment();
            if (id == ShopButton) DestroyWindow(hwnd);
            if (id == PrevButton) self->selectRecipe(self->selected - 1);
            if (id == NextButton) self->selectRecipe(self->selected + 1);
            if (id == IndexButton) { self->catalog = !self->catalog; self->message.clear(); self->refresh(); }
            return 0;
        }
        case WM_DRAWITEM: self->drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lparam)); return TRUE;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_DESTROY: self->done = true; return 0;
        }
        return DefWindowProcW(hwnd, event, wparam, lparam);
    }
    bool open(bool fitScreen = true) {
        const auto instance = GetModuleHandleW(nullptr);
        const wchar_t* name = L"LittleBakeryRecipeBook";
        WNDCLASSW type{}; type.lpfnWndProc = procedure; type.hInstance = instance;
        type.lpszClassName = name; type.hCursor = LoadCursor(nullptr, IDC_ARROW);
        if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
        if (fitScreen) {
            RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
            RECT frame{0, 0, 100, 100}; AdjustWindowRect(&frame, style, FALSE);
            const float room = std::min((work.right - work.left - (frame.right - frame.left - 100)) / static_cast<float>(BookWidth),
                (work.bottom - work.top - (frame.bottom - frame.top - 100)) / static_cast<float>(BookHeight));
            zoom = std::clamp(std::min(room, bakery_intro::screenScale()), 0.6f, 2.5f);
        }
        bookZoom = zoom;
        RECT size{0, 0, S(BookWidth), S(BookHeight)};
        AdjustWindowRect(&size, style, FALSE);
        return CreateWindowExW(0, name, L"Little Bakery · 레시피북", style,
            CW_USEDEFAULT, CW_USEDEFAULT, size.right - size.left, size.bottom - size.top,
            nullptr, nullptr, instance, this) != nullptr;
    }
    bool show() {
        if (!open()) return false;
        ShowWindow(handle, SW_SHOWNORMAL); UpdateWindow(handle); SetForegroundWindow(handle);
        MSG event{};
        while (!done) {
            const BOOL received = GetMessageW(&event, nullptr, 0, 0);
            if (received <= 0) { if (!received) PostQuitMessage(static_cast<int>(event.wParam)); break; }
            if (event.message == WM_KEYDOWN && !catalog && (event.wParam == VK_LEFT || event.wParam == VK_RIGHT)) {
                selectRecipe(selected + (event.wParam == VK_LEFT ? -1 : 1)); continue;
            }
            if (event.message == WM_KEYDOWN && event.wParam == VK_ESCAPE) { DestroyWindow(handle); continue; }
            if (!IsDialogMessageW(handle, &event)) { TranslateMessage(&event); DispatchMessageW(&event); }
        }
        return true;
    }
    bool exportImage(const std::wstring& path) {
        if (!open(false)) return false;
        BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = BookWidth; info.bmiHeader.biHeight = -BookHeight;
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
        const auto dc = CreateCompatibleDC(nullptr);
        if (!dc) return false;
        void* bits = nullptr;
        const auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap) { DeleteDC(dc); return false; }
        const auto old = SelectObject(dc, bitmap);
        if (!old) { DeleteObject(bitmap); DeleteDC(dc); return false; }
        paint(dc);
        // Draw our owner-drawn buttons into the same canvas without showing a window.
        struct PrintContext { Window* window; HDC dc; } context{this, dc};
        EnumChildWindows(handle, [](HWND child, LPARAM data) -> BOOL {
            if (!(GetWindowLongPtrW(child, GWL_STYLE) & WS_VISIBLE)) return TRUE;
            const auto& context = *reinterpret_cast<PrintContext*>(data);
            RECT bounds{}; GetWindowRect(child, &bounds);
            MapWindowPoints(nullptr, context.window->handle, reinterpret_cast<POINT*>(&bounds), 2);
            const int saved = SaveDC(context.dc);
            SetViewportOrgEx(context.dc, bounds.left, bounds.top, nullptr);
            IntersectClipRect(context.dc, 0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top);
            DRAWITEMSTRUCT item{}; item.CtlID = GetDlgCtrlID(child); item.hwndItem = child;
            if (!IsWindowEnabled(child)) item.itemState |= ODS_DISABLED;
            item.hDC = context.dc; item.rcItem = {0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top};
            context.window->drawButton(item);
            RestoreDC(context.dc, saved);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&context));
        bool saved = false;
        {
            Bitmap image(bitmap, nullptr);
            const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
            saved = image.Save(path.c_str(), &png, nullptr) == Ok;
        }
        SelectObject(dc, old); DeleteObject(bitmap); DeleteDC(dc);
        return saved;
    }
};
inline bool show(Game& game) { Window window(game); return window.show(); }
inline bool exportImage(Game& game, const std::wstring& path, bool catalog = false) {
    Window window(game); window.catalog = catalog; return window.exportImage(path);
}
} // namespace recipe_window
#endif
