// Dessert Shop Tycoon - November 8 console MVP (C++17, UTF-8)
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cwchar>
#include <thread>
#include <chrono>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "title_menu.h"
#include "pixel_art.h"
#include "audio.h"
#include "console_art.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include "intro_window.h"
#pragma comment(lib,"shell32.lib")
#endif

namespace dessert {
constexpr int TotalDays = 20;
constexpr int FinalDay = 19;      // last day you play; 20일째 is the ending
constexpr int DailyCapacity = 18;
constexpr int OperatingCost = 500;
constexpr int MenuCount = 6;
const std::array<std::string, 4> IngredientNames = {"밀가루", "설탕", "크림", "딸기"};
const std::array<int, 4> IngredientPrices = {100, 100, 200, 300};
struct Recipe {
    std::string name;
    std::array<int, 4> needs;
    int price;
    std::string category;
    std::string description;
    int picture;                 // index into pixel_art::Desserts (the recipe book picture)
};
// Six menus: two to start with, four to unlock in the recipe book.
const std::array<Recipe, MenuCount> Recipes = {{
    {"쿠키", {1, 1, 0, 0}, 700, "쿠키", "작고 바삭한 기본 과자. 가게의 첫 번째 메뉴예요.", 0},
    {"케이크", {2, 1, 1, 0}, 1600, "케이크", "크림을 곁들인 기본 케이크. 꾸미기와 예약 주문에 사용해요.", 1},
    {"딸기 케이크", {2, 1, 1, 1}, 2200, "케이크", "기본 케이크에 딸기를 더한 상큼한 디저트예요.", 2},
    {"크림 머핀", {2, 2, 1, 0}, 1800, "머핀", "작은 컵 모양으로 구운 폭신한 크림 빵이에요.", 6},
    {"크림 타르트", {3, 1, 2, 0}, 2600, "타르트", "바삭한 과자 그릇에 크림을 채운 디저트예요.", 8},
    {"딸기 타르트", {3, 1, 2, 2}, 3600, "타르트", "크림 타르트 위에 딸기를 넉넉하게 올린 메뉴예요.", 9}
}};
enum class ResearchStatus { Unlocked, Known, Unknown, Invalid, Insufficient, Capacity };
struct ResearchResult { ResearchStatus status; int menu = -1; };
using Design = std::array<std::string, 3>;
struct Evaluation { int score; int bonus; int cream; int strawberry; };
Evaluation evaluate(const Design& design) {
    int cream = 0, strawberry = 0, symmetry = 0;
    for (const auto& row : design) {
        cream += static_cast<int>(std::count(row.begin(), row.end(), 'C'));
        strawberry += static_cast<int>(std::count(row.begin(), row.end(), 'S'));
        for (int col = 0; col < 2; ++col)
            if (row[col] != '.' && row[col] == row[4 - col]) ++symmetry;
    }
    if (cream + strawberry == 0) return {0, 0, 0, 0};
    const int score = std::min(100, 40 + (cream > 0 && strawberry > 0 ? 20 : 0)
        + (strawberry > 0 ? 20 : 0) + symmetry * 5);
    return {score, score * 5, cream, strawberry};
}
struct Report {
    int day = 0, openingCash = 0, closingCash = 0;
    int revenue = 0, purchases = 0, overhead = 0;
    int orderRevenue = 0, sold = 0, waste = 0, fameChange = 0, reputationChange = 0;
    bool accepted = false, delivered = false;
    std::array<int, MenuCount> madeBy{}, soldBy{};   // per menu, for the sales screen
    int decoratedSold = 0, decorationBonus = 0;
    int eventSpend = 0, wage = 0;                    // money spent on today's event / staff
    int eventIncome = 0;                             // prize or reward money from today's event
    bool special = false, specialDelivered = false;  // story order (12일째 사연 주문)
    int specialMenu = -1, specialReward = 0;
    int score = 0, rivalScore = 0;                   // today's competition points (0 outside a contest)
    int contest = 0;                                 // 2 = final contest day (18~19일째)
    int profit() const { return revenue + eventIncome - purchases - overhead - eventSpend - wage; }
};
struct Game {
    int day = 1, cash = 20000, openingCash = 20000, fame = 0, reputation = 50;
    int purchases = 0, produced = 0, decorated = 0, bonus = 0;
    bool orderAccepted = false;
    std::array<bool, MenuCount> unlocked = {true, true};
    // ---- events, competitions and endings (see events.h) -------------------------------
    int eventDay = 0;                                // the day whose morning event already ran
    std::string todayNews;                           // one line for the status screen
    int demandToday = 0;                             // all menus, today only
    std::array<int, MenuCount> menuDemandToday{};    // one menu, today only
    int demandSteady = 0, steadyUntil = 0;           // all menus until a day (e.g. lost a contest)
    int markupToday = 0;                             // ingredient price change today, in percent
    int discountToday = 0;                           // sale price discount today, in percent
    std::array<int, 4> priceDelta{};                 // lasting ingredient price change (won)
    int eventSpend = 0, eventIncome = 0;             // event money spent / received today
    bool staff = false; int wage = 0, extraCapacity = 0;
    bool special = false; int specialMenu = -1, specialReward = 0, specialRep = 0;
    bool mysteryShopper = false;
    int localResult = 0;                             // 7일째 데코 대결: 1 win, -1 lose
    int localDeco = 0, localRivalDeco = 60;          // 쿠키봇 점수 (우리 / 달빛)
    int finalScore = 0, finalRival = 0, finalRivalDaily = 37, franchisePressure = 1;  // 최종 대결 판매 점수 (18~19일째)
    int finalDeco = 0, finalRivalDeco = 72;          // 최종 데코 대결 (19일째)
    int totalSold = 0;
    int capacity() const { return DailyCapacity + extraCapacity; }
    int ingredientPrice(int i, bool today = true) const {
        const int base = std::max(10, IngredientPrices[i] + priceDelta[i]);
        return today ? base * (100 + markupToday) / 100 : base;
    }
    bool spend(int amount) {                         // event costs come straight out of cash
        if (amount < 0 || cash < amount) return false;
        cash -= amount; eventSpend += amount;
        return true;
    }
    // Days you play yourself; the days in between pass by "빵 굽는 중…" (see skipDays).
    static bool played(int day) { return day <= 7 || day == 14 || day == 18 || day == 19; }
    static int nextPlayed(int day) { do ++day; while (day < TotalDays && !played(day)); return day; }
    static int contestOf(int day) { return day == 18 || day == 19 ? 2 : 0; }
    // Final contest total: sales points of 18~19일째 + half the decoration score.
    int finalTotal() const { return finalScore + finalDeco / 2; }
    int rivalTotal() const { return finalRival + finalRivalDeco / 2; }
    void winLocal(bool won) {                        // result of the 7일째 decoration contest
        localResult = won ? 1 : -1;
        if (won) { cash += 3000; eventIncome += 3000; fame = std::min(100, fame + 10); priceDelta[3] -= 100; }
        else { demandSteady = -1; steadyUntil = 13; }
    }
    // Skipped days: bake what today's guests want (best margin first) with what money allows.
    void autoBake() {
        std::array<int, MenuCount> order{};
        for (int i = 0; i < MenuCount; ++i) order[i] = i;
        std::sort(order.begin(), order.end(), [](int a, int b) { return Recipes[a].price > Recipes[b].price; });
        for (int m : order) {
            if (!unlocked[m]) continue;
            int want = std::min(demand(m) - stock[m], capacity() - produced);
            for (; want > 0; --want) {
                std::array<int, 4> missing{};
                for (int i = 0; i < 4; ++i)
                    missing[i] = std::max(0, Recipes[m].needs[i] * want - ingredients[i]);
                const bool needsPurchase = std::any_of(missing.begin(), missing.end(), [](int amount) { return amount > 0; });
                if (needsPurchase && !buyBasket(missing)) continue;
                // The batch fits the oven and all required ingredients are now in stock.
                produce(m, want);
                break;
            }
        }
    }
    std::array<int, 4> ingredients = {0, 0, 0, 0};
    std::array<int, MenuCount> stock{};
    std::array<int, MenuCount> prices = [] {
        std::array<int, MenuCount> result{};
        for (int i = 0; i < MenuCount; ++i) result[i] = Recipes[i].price;
        return result;
    }();
    int trend() const { return (day - 1) % 2; }
    bool buyBasket(const std::array<int, 4>& quantities) {
        int cost = 0;
        for (int i = 0; i < 4; ++i) {
            if (quantities[i] < 0 || quantities[i] > 99) return false;
            cost += quantities[i] * ingredientPrice(i);
        }
        if (cost == 0 || cash < cost) return false;
        cash -= cost; purchases += cost;
        for (int i = 0; i < 4; ++i) ingredients[i] += quantities[i];
        return true;
    }
    bool buy(int ingredient, int quantity) {                // one ingredient = a basket with one line
        if (ingredient < 0 || ingredient >= 4 || quantity < 1) return false;
        std::array<int, 4> basket{};
        basket[ingredient] = quantity;
        return buyBasket(basket);
    }
    ResearchResult research(const std::array<int, 4>& mix) {
        for (int amount : mix) if (amount < 0 || amount > 99) return {ResearchStatus::Invalid};
        int menu = -1;
        for (int i = 0; i < MenuCount; ++i) if (mix == Recipes[i].needs) { menu = i; break; }
        if (menu < 0) return {ResearchStatus::Unknown};
        if (unlocked[menu]) return {ResearchStatus::Known, menu};
        if (produced >= capacity()) return {ResearchStatus::Capacity, menu};
        for (int i = 0; i < 4; ++i)
            if (ingredients[i] < mix[i]) return {ResearchStatus::Insufficient, menu};
        for (int i = 0; i < 4; ++i) ingredients[i] -= mix[i];
        unlocked[menu] = true; stock[menu]++; produced++;
        return {ResearchStatus::Unlocked, menu};
    }
    bool produce(int menu, int quantity) {
        if (menu < 0 || menu >= MenuCount || !unlocked[menu]
            || quantity < 1 || quantity > capacity() - produced) return false;
        for (int i = 0; i < 4; ++i)
            if (ingredients[i] < Recipes[menu].needs[i] * quantity) return false;
        for (int i = 0; i < 4; ++i) ingredients[i] -= Recipes[menu].needs[i] * quantity;
        stock[menu] += quantity; produced += quantity;
        return true;
    }
    bool decorate(const Design& design, int quantity) {
        // This prototype applies one confirmed design to plain cakes only.
        if (decorated > 0 || quantity < 1 || quantity > stock[1]) return false;
        for (const auto& row : design) {
            if (row.size() != 5 || row.find_first_not_of(".CS") != std::string::npos) return false;
        }
        const auto e = evaluate(design);
        if (!e.score || ingredients[2] < e.cream * quantity
            || ingredients[3] < e.strawberry * quantity) return false;
        ingredients[2] -= e.cream * quantity; ingredients[3] -= e.strawberry * quantity;
        decorated = quantity; bonus = e.bonus;
        return true;
    }
    int demand(int menu) const {
        // No randomness: the same state always gives the same result for a demo.
        const int reference = Recipes[menu].price + (menu == trend() ? 200 : 0);
        const int pricePenalty = std::max(0, (prices[menu] - reference + 199) / 200);
        int events = demandToday + menuDemandToday[menu] + (day <= steadyUntil ? demandSteady : 0);
        if (contestOf(day) == 2) events -= franchisePressure;            // the franchise takes some guests
        return std::max(0, 4 + fame / 5 + (menu == trend() ? 3 : 0) - pricePenalty + events);
    }
    Report closeDay() {
        Report r;
        r.day = day; r.openingCash = openingCash; r.purchases = purchases;
        r.overhead = OperatingCost; r.accepted = orderAccepted;
        r.eventSpend = eventSpend; r.eventIncome = eventIncome; r.wage = staff ? wage : 0;
        // Story order first: one dessert of the asked menu.
        r.special = special; r.specialMenu = specialMenu; r.specialReward = specialReward;
        if (special && specialMenu >= 0 && stock[specialMenu] > 0) {
            if (specialMenu == 1 && stock[1] <= decorated) --decorated;
            --stock[specialMenu]; r.specialDelivered = true;
            r.revenue += specialReward; r.orderRevenue += specialReward; r.sold += 1;
        }
        int plainCakes = stock[1] - decorated;
        // Reserve order inventory before ordinary sales. Decorated cakes are valid too.
        if (orderAccepted && stock[1] >= 2) {
            const int usedDecorated = std::max(0, 2 - plainCakes);
            decorated -= usedDecorated; stock[1] -= 2;
            r.delivered = true; r.orderRevenue = 3600; r.revenue += 3600; r.sold += 2;
        }
        for (int menu = 0; menu < MenuCount; ++menu) {
            const int sold = std::min(stock[menu], demand(menu));
            r.madeBy[menu] = stock[menu]; r.soldBy[menu] = sold;
            const int decoratedSold = menu == 1 ? std::min(decorated, sold) : 0;
            if (menu == 1) { r.decoratedSold = decoratedSold; r.decorationBonus = bonus; }
            r.revenue += sold * (prices[menu] * (100 - discountToday) / 100) + decoratedSold * bonus;
            r.fameChange += decoratedSold;
            r.sold += sold; r.waste += stock[menu] - sold;
        }
        r.reputationChange = (r.delivered ? 2 : (orderAccepted ? -3 : 0)) + (r.sold > 0 ? 1 : 0)
            + (special ? (r.specialDelivered ? specialRep : -5) : 0);
        const int nextFame = std::min(100, fame + r.fameChange);
        const int nextReputation = std::clamp(reputation + r.reputationChange, 0, 100);
        r.fameChange = nextFame - fame; r.reputationChange = nextReputation - reputation;
        fame = nextFame; reputation = nextReputation;
        cash += r.revenue - OperatingCost - r.wage;
        totalSold += r.sold;
        // Competition: today's points = desserts sold + profit / 1,000 won (+ bonus).
        r.contest = contestOf(day);
        if (r.contest) {
            r.score = r.sold + std::max(0, r.profit()) / 1000 + (mysteryShopper && r.waste == 0 && r.sold > 0 ? 10 : 0);
            finalScore += r.score; finalRival += finalRivalDaily; r.rivalScore = finalRivalDaily;
        }
        r.closingCash = cash;
        return r;
    }
    bool canContinue() const {
        for (int menu = 0; menu < MenuCount; ++menu) {
            if (!unlocked[menu]) continue;
            int cost = 0;
            for (int i = 0; i < 4; ++i)
                cost += std::max(0, Recipes[menu].needs[i] - ingredients[i]) * ingredientPrice(i, false);
            if (cash >= 0 && cash >= cost) return true;
        }
        return false;
    }
    void nextDay() {
        ++day; openingCash = cash; purchases = produced = decorated = bonus = 0;
        orderAccepted = false; stock.fill(0);
        todayNews.clear(); demandToday = markupToday = discountToday = eventSpend = eventIncome = 0;
        menuDemandToday.fill(0); special = false; specialMenu = -1; specialReward = specialRep = 0;
        mysteryShopper = false;
    }
    // Endings (shown as 20일째): 0 = keep going, 1 = 파산, 2 = 프랜차이즈 (final contest won), 3 = 동네 빵집.
    int ending() const {
        if (!canContinue()) return 1;
        if (day >= FinalDay) return finalTotal() > rivalTotal() ? 2 : 3;
        return 0;
    }
};

#include "recipe_book.h"
#include "contest.h"
#include "events.h"

struct EndOfInput {};
struct DisplaySettings {
    bool showHints = true;
    bool clearBetweenScreens = true;
    bool titleAnimation = true;
};
DisplaySettings displaySettings;
bool virtualTerminalEnabled = false;
bool liveConsole() {
#ifdef _WIN32
    DWORD mode = 0;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
#else
    return false;
#endif
}
// ---- console style: colours only on a real console, plain text when redirected ----------
constexpr const char* BaseColor = "\033[48;2;255;252;246m\033[38;2;40;34;34m";
bool colorOn() { return liveConsole() && virtualTerminalEnabled; }
void clearScreen() {
    // Clearing with the cream colour active fills the whole window, even when maximised.
    if (liveConsole() && displaySettings.clearBetweenScreens)
        std::cout << (colorOn() ? BaseColor : "") << "\033[2J\033[H";
}
#ifdef _WIN32
// Make the console's own default background cream so a maximised / full-screen window
// (or the area uncovered by resizing) matches the game instead of turning black.
CONSOLE_SCREEN_BUFFER_INFOEX savedConsole{};
bool consolePaletteChanged = false, consoleDefaultsChanged = false;
void restoreConsoleBackground() {
    if (consoleDefaultsChanged) { std::cout << "\033[0m\033]110\033\\\033]111\033\\" << std::flush; consoleDefaultsChanged = false; }
    if (consolePaletteChanged) {
        auto restore = savedConsole; restore.srWindow.Right++; restore.srWindow.Bottom++;
        SetConsoleScreenBufferInfoEx(GetStdHandle(STD_OUTPUT_HANDLE), &restore); consolePaletteChanged = false;
    }
}
void paintConsoleBackground() {
    if (!colorOn()) return;
    // Windows Terminal: change the default colours (OSC 10/11).
    std::cout << "\033]11;rgb:ff/fc/f6\033\\\033]10;rgb:28/22/22\033\\";
    consoleDefaultsChanged = true;
    // Classic console window: recolour the palette slots used for the default text/background.
    const auto out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFOEX info{}; info.cbSize = sizeof(info);
    if (GetConsoleScreenBufferInfoEx(out, &info)) {
        const WORD back = (info.wAttributes >> 4) & 0xF, fore = info.wAttributes & 0xF;
        if (back != fore) {
            savedConsole = info;
            info.ColorTable[back] = RGB(255, 252, 246); info.ColorTable[fore] = RGB(40, 34, 34);
            info.srWindow.Right++; info.srWindow.Bottom++;   // the API shrinks the window by one otherwise
            consolePaletteChanged = SetConsoleScreenBufferInfoEx(out, &info) != 0;
        }
    }
    std::atexit(restoreConsoleBackground);
    std::cout << BaseColor << "\033[2J\033[H" << std::flush;
}
#endif
std::string tint(const char* code, const std::string& text) {
    if (!colorOn()) return text;
    return std::string("\033[") + code + "m" + text + "\033[0m" + BaseColor;
}
std::string key(const std::string& text) { return tint("1;38;2;196;52;92", text); }     // [1] numbers
std::string strong(const std::string& text) { return tint("1;38;2;40;34;34", text); }
std::string good(const std::string& text) { return tint("1;38;2;40;140;80", text); }
std::string warn(const std::string& text) { return tint("1;38;2;200;70;40", text); }
std::string dim(const std::string& text) { return tint("38;2;140;126;120", text); }
std::string mark(const std::string& text) { return tint("1;48;2;255;226;150;38;2;120;50;20", text); } // "now" marker
// Display width on the console grid: Hangul and other wide characters take two cells.
int cells(const std::string& text) {
    int width = 0;
    for (size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c == 0x1B) { while (i < text.size() && text[i] != 'm') ++i; ++i; continue; }   // colour codes take no space
        unsigned cp = c; int len = 1;
        if (c >= 0xF0) { len = 4; cp = c & 7; } else if (c >= 0xE0) { len = 3; cp = c & 15; } else if (c >= 0xC0) { len = 2; cp = c & 31; }
        for (int k = 1; k < len && i + k < text.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(text[i + k]) & 63);
        width += (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xFF00 && cp <= 0xFF60) ? 2 : 1;
        i += len;
    }
    return width;
}
std::string pad(const std::string& text, int width) { return text + std::string(std::max(0, width - cells(text)), ' '); }
// A number badge such as [1], drawn as a coloured chip on a real console.
std::string badge(int number) {
    const std::string n = std::to_string(number);
    return colorOn() ? tint("1;48;2;240;132;166;38;2;255;255;255", " " + n + " ") : "[" + n + "]";
}
std::string dimBadge(int number) {
    const std::string n = std::to_string(number);
    return colorOn() ? tint("1;48;2;250;220;230;38;2;160;80;110", " " + n + " ") : "[" + n + "]";
}
// A horizontal bar made of coloured blanks (or # and . when colours are off).
std::string bar(int value, int maximum, int width, const char* fill = "48;2;244;160;186") {
    const int full = maximum > 0 ? std::min(width, (value * width + maximum - 1) / maximum) : 0;
    if (!colorOn()) return std::string(full, '#') + std::string(width - full, '.');
    return tint(fill, std::string(full, ' ')) + tint("48;2;246;234;238", std::string(width - full, ' '));
}
void section(const std::string& title) { std::cout << "\n  " << tint("1;38;2;214;96;136", title) << "\n"; }
void screen(const std::string& title) {
    if (colorOn()) std::cout << BaseColor;
    clearScreen();
    std::cout << "\n  " << tint("1;48;2;214;88;120;38;2;255;255;255", "  " + title + "  ") << "\n\n";
}
void configureGameConsole() {
#ifdef _WIN32
    if (!liveConsole()) return;
    const auto window = GetConsoleWindow();
    if (window && IsZoomed(window)) return;
    const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO initial{};
    if (GetConsoleScreenBufferInfo(output, &initial)
        && initial.srWindow.Right - initial.srWindow.Left + 1 >= 96
        && initial.srWindow.Bottom - initial.srWindow.Top + 1 >= 34) return;
    CONSOLE_FONT_INFOEX font{}; font.cbSize = sizeof(font);
    if (GetCurrentConsoleFontEx(output, FALSE, &font)) {
        font.dwFontSize = {0, 22}; font.FontWeight = FW_NORMAL;
        wcscpy_s(font.FaceName, L"맑은 고딕");
        SetCurrentConsoleFontEx(output, FALSE, &font);
    }
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(output, &info)) {
        const auto maxSize = GetLargestConsoleWindowSize(output);
        const SHORT width = std::min<SHORT>(96, maxSize.X);
        const SHORT height = std::min<SHORT>(34, maxSize.Y);
        if (width >= 74 && height >= 26) {
            const COORD buffer{std::max(info.dwSize.X, width), std::max(info.dwSize.Y, height)};
            if (SetConsoleScreenBufferSize(output, buffer)) {
                SMALL_RECT rect{0, 0, static_cast<SHORT>(width - 1), static_cast<SHORT>(height - 1)};
                SetConsoleWindowInfo(output, TRUE, &rect);
            }
        }
    }
#endif
}
// Reads one line; drops a UTF-8 byte-order mark that some hosts put before piped input.
// While the game waits for input, the empty space below the prompt is painted cream and a
// small pastel strip is drawn at the very bottom of the window, so a maximised / full-screen
// console never shows a big black area. Right after Enter it is cleared again.
void decorateBottom() {
#ifdef _WIN32
    if (!colorOn()) return;
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (!GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) return;
    const int width = info.srWindow.Right - info.srWindow.Left + 1;
    const int height = info.srWindow.Bottom - info.srWindow.Top + 1;
    const int row = info.dwCursorPosition.Y - info.srWindow.Top;
    std::string out = std::string("\033" "7") + BaseColor + "\033[J";
    if (width >= 40 && row >= 0 && height - row >= 7) {
        auto at = [&](int r, const char* colours, const std::string& text) {
            out += "\033[" + std::to_string(r + 1) + ";1H\033[0m\033[" + colours + "m" + text + "\033[K";
        };
        auto repeatTo = [&](const std::string& unit) {
            std::string text;
            while (static_cast<int>(text.size()) < width - 1) text += unit;
            return text.substr(0, width - 1);
        };
        const std::string title = "Little Bakery  -  오늘도 달콤하게 <3";
        const int left = std::max(0, (width - cells(title)) / 2);
        at(height - 4, "48;2;255;252;246;38;2;244;178;200", repeatTo("    +        <3        .      "));
        at(height - 3, "48;2;255;252;246;38;2;246;196;214", repeatTo("  .      +         .        <3   "));
        at(height - 2, "48;2;252;226;236;38;2;176;96;128", std::string(left, ' ') + title);
        at(height - 1, "48;2;246;204;220;38;2;236;170;196", repeatTo(" o  "));
    }
    out += std::string("\033" "8") + BaseColor;
    std::cout << out << std::flush;
#endif
}
void clearBottom() {
    if (colorOn()) std::cout << BaseColor << "\033[J" << std::flush;
}
std::string readLine() {
    std::string line;
    decorateBottom();
    if (!std::getline(std::cin, line)) throw EndOfInput{};
    bakery_audio::play(bakery_audio::Cue::Select);
    clearBottom();
    if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}
void pause() {
    if (!liveConsole()) return;
    std::cout << "\n  " << dim("Enter를 누르면 계속해요.") << std::flush;
    readLine();
}
// One whole number between low and high, nothing else on the line.
bool parseNumber(const std::string& line, int low, int high, int& value) {
    std::istringstream input(line);
    char extra;
    return (input >> value) && !(input >> extra) && value >= low && value <= high;
}
bool blank(const std::string& line) { return line.find_first_not_of(" \t") == std::string::npos; }
// Asks until the answer is valid. fallback >= low: a bare Enter picks it.
int askNumber(const std::string& prompt, int low, int high, int fallback) {
    while (true) {
        std::cout << "\n" << prompt << " > " << std::flush;
        const std::string line = readLine();
        int value;
        if (fallback >= low && blank(line)) return fallback;
        if (parseNumber(line, low, high, value)) return value;
        bakery_audio::play(bakery_audio::Cue::Error);
        std::cout << "  " << warn(std::to_string(low) + "~" + std::to_string(high) + " 사이의 정수 하나를 입력하세요.") << "\n";
    }
}
int readNumber(const std::string& prompt, int low, int high) { return askNumber(prompt, low, high, low - 1); }
// Title: the pastel intro window; plain text if the window cannot open (or for tests).
int chooseTitle() {
#ifdef _WIN32
    wchar_t textTitle[4]{};
    if (liveConsole() && !GetEnvironmentVariableW(L"LITTLE_BAKERY_TEXT_TITLE", textTitle, 4)) {
        try {
            const int action = bakery_intro::show(displaySettings.showHints, displaySettings.clearBetweenScreens,
                displaySettings.titleAnimation);
            wchar_t hidden[4]{};
            if (action == 1 && !GetEnvironmentVariableW(L"LITTLE_BAKERY_TEST_HIDE_WINDOW", hidden, 4)) {
                const auto console = GetConsoleWindow();
                if (console) { ShowWindow(console, SW_SHOW); SetForegroundWindow(console); }
            }
            return action;
        } catch (const std::exception& error) {
            std::cout << "인트로 창을 열지 못해 문자 화면으로 진행합니다: " << error.what() << '\n';
        }
    }
#endif
    clearScreen();
    for (const auto& line : bakery_menu::content()) std::cout << line << '\n';
    return readNumber("  선택", 0, 2);
}
void settingsMenu() {
    while (true) {
        screen("설정");
        std::cout << "  [1] 도움말 표시       " << (displaySettings.showHints ? "켜짐" : "꺼짐")
            << "\n      모카 점장의 튜토리얼과 지금 할 일을 보여줍니다.\n\n"
            << "  [2] 화면 정리         " << (displaySettings.clearBetweenScreens ? "켜짐" : "꺼짐")
            << "\n      실제 콘솔에서 이전 화면을 지우고 표시합니다.\n\n"
            << "  [3] 기본 설정으로 복원\n"
            << "  [4] 타이틀 움직임      " << (displaySettings.titleAnimation ? "켜짐" : "꺼짐") << "\n"
            << "  [5] 효과음            " << (bakery_audio::enabled ? "켜짐" : "꺼짐") << "\n"
            << "  [0] 돌아가기\n\n"
            << "  설정은 게임을 종료할 때까지 유지됩니다.\n\n";
        const int action = readNumber("  선택", 0, 5);
        if (action == 0) return;
        if (action == 1) displaySettings.showHints = !displaySettings.showHints;
        if (action == 2) displaySettings.clearBetweenScreens = !displaySettings.clearBetweenScreens;
        if (action == 3) { displaySettings = DisplaySettings{}; bakery_audio::setEnabled(true); }
        if (action == 4) displaySettings.titleAnimation = !displaySettings.titleAnimation;
        if (action == 5) { bakery_audio::setEnabled(!bakery_audio::enabled); bakery_audio::play(bakery_audio::Cue::Select); }
    }
}
std::string won(int value) {
    std::string digits = std::to_string(std::abs(value)), result;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) result += ',';
        result += digits[i];
    }
    return (value < 0 ? "-" : "") + result + "원";
}
int totalStock(const Game& g) { return std::accumulate(g.stock.begin(), g.stock.end(), 0); }
// Largest batch of one menu that today's ingredients and oven capacity allow.
int maxBatch(const Game& g, int menu) {
    int most = g.capacity() - g.produced;
    for (int i = 0; i < 4; ++i)
        if (Recipes[menu].needs[i]) most = std::min(most, g.ingredients[i] / Recipes[menu].needs[i]);
    return std::max(0, most);
}
std::string ingredientLine(const std::array<int, 4>& amounts, bool skipZero) {
    std::string text;
    for (int i = 0; i < 4; ++i) {
        if (skipZero && !amounts[i]) continue;
        if (!text.empty()) text += "   ";
        text += IngredientNames[i] + " " + std::to_string(amounts[i]);
    }
    return text.empty() ? "없음" : text;
}
// Number input where a bare Enter picks the suggested value.
int readNumberOr(const std::string& prompt, int low, int high, int fallback) { return askNumber(prompt, low, high, fallback); }

// Tutorial (practice day) and a one-line result shown at the top of the next status screen.
bool practice = false;
int tourPage = 0;              // tutorial: 1 = "how to read the screen" page
bool devMode = false;          // --dev or typing dev: developer menu for quick checks
std::string notice;
// ---- 모카 점장: the shop cat who walks new players through their first days --------------
// The tutorial guide: a big Mocha at the bottom of the screen with a speech bubble beside her.
enum class Mood { Happy, Wow, Oops, Cheer };
void mochaPanel(Mood mood, const std::string& title, const std::vector<std::string>& lines, bool always = false);
void mocha(Mood mood, const std::string& title, std::initializer_list<std::string> lines) {
    mochaPanel(mood, title, std::vector<std::string>(lines));
}
// always = true: story scenes (events, endings) show Mocha even when hints are off.
void mochaPanel(Mood mood, const std::string& title, const std::vector<std::string>& lines, bool always) {
    if (!displaySettings.showHints && !always) return;
    // The same little cat as before ( ^.^ ), just standing up a bit taller.
    const char* face = mood == Mood::Happy ? "   ( ^.^ )   " : mood == Mood::Wow ? "   ( *.* )   " : mood == Mood::Oops ? "   ( o.o )   " : "   ( >.< )   ";
    // The little ASCII cat from the first version of the game, holding a mini heart <3.
    const auto paw = [](const char* t) { return tint("1;38;2;214;130;60", t); };
    const std::vector<std::string> cat = {
        paw("             "), paw("             "), paw("    /\\_/\\    "), paw(face), paw("    > ") + tint("1;38;2;240;110;150", "<3") + paw(" <   "),
        paw("             "), paw("  모카 점장  "), paw("             ")};
    std::vector<std::string> bubble;
    if (!title.empty()) { bubble.push_back(tint("1;38;2;214;96;136", title)); bubble.emplace_back(""); }
    for (const auto& line : lines) bubble.push_back(line);
    int width = 0;
    for (const auto& line : bubble) width = std::max(width, cells(line));
    width = std::max(width, 46);
    std::vector<std::string> box;
    box.push_back("+" + std::string(width + 2, '-') + "+");
    for (const auto& line : bubble) box.push_back("| " + pad(line, width) + " |");
    box.push_back("+" + std::string(width + 2, '-') + "+");
    const int rows = std::max<int>(static_cast<int>(cat.size()), static_cast<int>(box.size()));
    const int boxTop = std::max(0, (static_cast<int>(cat.size()) - static_cast<int>(box.size())) / 2);
    std::cout << "\n";
    for (int r = 0; r < rows; ++r) {
        const std::string body = r < static_cast<int>(cat.size()) ? cat[r] : std::string(13, ' ');   // rows are pre-coloured
        std::cout << "  " << body;
        const int b = r - boxTop;
        if (b >= 0 && b < static_cast<int>(box.size())) {
            const bool tail = b == static_cast<int>(box.size()) / 2;   // the bubble's tail points at Mocha
            std::cout << (tail ? tint("38;2;196;150;160", " <") : "  ") << tint("38;2;196;150;160", box[b].substr(0, 1))
                      << box[b].substr(1, box[b].size() - 2) << tint("38;2;196;150;160", box[b].substr(box[b].size() - 1));
        }
        std::cout << "\n";
    }
}
void coach(std::initializer_list<std::string> lines) {
    if (!displaySettings.showHints) return;
    if (practice) { mocha(Mood::Happy, "", lines); return; }
    std::cout << "\n";
    size_t row = 0;
    for (const auto& text : lines) {
        const char* face = row == 0 ? "   /\\_/\\   " : row == 1 ? "  ( ^.^ )  " : "           ";
        std::cout << tint("1;38;2;214;120;40", face) << (row == 0 ? strong("모카 점장  ") : "           ")
                  << text << "\n";
        ++row;
    }
    if (row < 2) std::cout << tint("1;38;2;214;120;40", "  ( ^.^ )  ") << "\n";
}
// Tutorial progress shown inside Mocha's bubble.
std::string tutorialSteps(int step) {
    const char* names[3] = {"재료 사기", "디저트 굽기", "영업 시작"};
    std::string text;
    for (int i = 0; i < 3; ++i) {
        const std::string label = std::string(i + 1 < step ? "[v] " : i + 1 == step ? "[>] " : "[ ] ") + names[i];
        text += (i ? "   " : "") + (i + 1 == step ? strong(label) : i + 1 < step ? good(label) : dim(label));
    }
    return text;
}
// Which of the three daily steps to highlight next.
bool canBakeAnything(const Game& g) {
    for (int i = 0; i < MenuCount; ++i) if (g.unlocked[i] && maxBatch(g, i) > 0) return true;
    return false;
}
int guideStep(const Game& g) {
    if (totalStock(g) == 0) return canBakeAnything(g) ? 2 : 1;   // nothing to bake with? buy first
    return 3;                                                            // open the shop
}
// Returns true when the player wants the practice day first.
bool askTutorial() {
    if (!displaySettings.showHints) return false;
    screen("어서 오세요, 사장님!");
    std::cout << "  작은 빵집 " << strong("LITTLE BAKERY") << "의 사장님이 됐어요.\n"
        << "  목표: " << strong("19일째 슈가킹과의 최종 대결에서 이기기") << "\n\n"
        << "  " << key("[1]") << " 튜토리얼 " << dim("(연습 하루, 1분)") << "\n"
        << "  " << key("[2]") << " 바로 시작\n";
    return readNumberOr("  번호를 쓰고 Enter (Enter = 튜토리얼)", 1, 2, 1) == 1;
}
void status(const Game& g) {
    const int step = displaySettings.showHints || practice ? guideStep(g) : 0;
    if (practice) screen("튜토리얼 · 연습 영업   " + std::to_string(step) + " / 3 단계");
    else screen("LITTLE BAKERY   " + std::to_string(g.day) + "일째 / 20일");
    const std::string rule = tint("38;2;230;200;210", std::string(56, '-'));
    std::cout << "  " << rule << "\n"
        << "  " << pad("가진 돈", 10) << strong(won(g.cash)) << "      오늘 인기  " << strong(Recipes[g.trend()].name) << "\n";
    if (practice) std::cout << "  " << dim("연습이라 여기서 쓴 돈은 본 게임에 남지 않아요") << "\n";
    else {
        if (!g.todayNews.empty()) std::cout << "  " << pad("소식", 10) << tint("1;38;2;214;96;136", g.todayNews) << "\n";
        if (Game::contestOf(g.day))
            std::cout << "  " << pad("최종 대결", 10) << strong("우리 " + std::to_string(g.finalTotal()) + "점")
                << "  vs  " << FranchiseName << " " << g.rivalTotal() << "점" << dim("  (판매 + 데코/2)") << "\n";
        if (g.special)
            std::cout << "  " << pad("사연 주문", 10) << Recipes[g.specialMenu].name << " 1개" << (g.stock[g.specialMenu] ? good("  준비 완료") : warn("  아직 없어요")) << "\n";
    }
    std::cout << "  " << rule << "\n";
    if (!notice.empty()) {
        std::cout << "  " << (notice[0] == '!' ? warn("! " + notice.substr(1)) : good("✓ " + notice)) << "\n";
        notice.clear();
    }
    if (devMode) std::cout << "  " << dim("[DEV] dev 또는 9 = 개발자 메뉴") << "\n";

    // The day in three lines: the current step gets a pink ">" and bold text.
    int stockCount = totalStock(g), guests = 0, haveIngredients = 0;
    for (int i = 0; i < MenuCount; ++i) if (g.unlocked[i]) guests += g.demand(i);
    for (int v : g.ingredients) haveIngredients += v;
    const bool baked = stockCount > 0, bought = baked || canBakeAnything(g);
    const auto item = [&](int number, const std::string& name, const std::string& info, bool done) {
        const bool now = number == step;
        std::cout << "\n   " << (now ? tint("1;38;2;214;96;136", ">") : std::string(" ")) << "  ";
        const std::string label = std::to_string(number) + "   " + pad(name, 16);
        std::cout << (now ? tint("1;38;2;214;96;136", label) : done ? dim(label) : strong(label))
                  << (now ? strong(info) : done ? good("✓ " + info) : dim(info))
                  << (now ? tint("1;38;2;214;96;136", "   <- 지금 여기") : "") << "\n";
    };
    std::cout << "\n";
    item(1, "재료 사기", bought ? "재료 있어요" : haveIngredients ? "재료가 모자라요" : "재료가 비었어요", bought);
    item(2, "디저트 굽기", "진열대 " + std::to_string(stockCount) + "개", baked);
    item(3, "영업 시작", "손님 약 " + std::to_string(guests) + "명", false);
    std::cout << "\n\n      " << (practice ? dim("0 튜토리얼 건너뛰기") : dim("4 레시피북    5 더보기    0 타이틀")) << "\n";
    if (practice && tourPage) {
        mocha(Mood::Happy, "점장 모카예요!", {"하루는 " + strong("1 재료 사기") + " -> " + strong("2 굽기") + " -> " + strong("3 영업") + " 순서예요.",
              "분홍색 " + tint("1;38;2;214;96;136", ">") + " 가 붙은 줄이 지금 할 일이에요.", "",
              "> " + strong("Enter") + " = 연습 시작!"});
        return;
    }
    if (practice) {
        const std::string head = "STEP " + std::to_string(step) + " / 3";
        if (step == 1 && (g.purchases > 0 || g.produced > 0))
            mocha(Mood::Oops, head + "   재료가 모자라요!", {"지금 재료로는 구울 수 없어요. 조금 더 사요.", "> " + key("1") + " + Enter", "", tutorialSteps(step)});
        else if (step == 1)
            mocha(Mood::Happy, head + "   재료 사기", {"빵을 구우려면 먼저 재료가 필요해요.", "> " + key("1") + " + Enter  " + dim("(그냥 Enter 도 OK)"), "", tutorialSteps(step)});
        else if (step == 2)
            mocha(Mood::Wow, head + "   디저트 굽기", {"재료가 들어왔어요! 오븐을 켜요.", "> " + key("2") + " + Enter  " + dim("(메뉴·개수는 그냥 Enter)"), "", tutorialSteps(step)});
        else
            mocha(Mood::Cheer, head + "   영업 시작", {"진열대 준비 끝! 문을 열어요.", "> " + key("3") + " + Enter", "", tutorialSteps(step)});
    }
    if (!practice && g.day == 2 && displaySettings.showHints && g.produced == 0)
        coach({"오늘의 팁: " + key("4") + " 레시피북에서 새 메뉴를 해금하면 더 비싸게 팔 수 있어요."});
    if (!practice && g.day == 3 && displaySettings.showHints && g.produced == 0)
        coach({"오늘의 팁: " + key("5") + " 더보기에서 케이크를 꾸미거나 예약 주문을 받을 수 있어요."});
}
void inventory(const Game& g) {
    screen("재고 자세히 보기");
    std::cout << "  " << strong("재료") << "\n";
    for (int i = 0; i < 4; ++i)
        std::cout << "  " << IngredientNames[i] << "  " << g.ingredients[i] << "개   " << dim("(1개 " + won(g.ingredientPrice(i)) + ")") << "\n";
    std::cout << "\n  " << strong("디저트") << "\n";
    for (int i = 0; i < MenuCount; ++i) {
        if (!g.unlocked[i]) continue;
        std::cout << "  " << Recipes[i].name << "  진열 " << g.stock[i] << "개   판매가 " << won(g.prices[i])
            << "   " << dim("오늘 올 손님 약 " + std::to_string(g.demand(i)) + "명") << "\n";
    }
    if (g.decorated) std::cout << "\n  꾸민 케이크 " << g.decorated << "개 (1개 팔 때마다 +" << won(g.bonus) << ")\n";
    std::cout << "\n  " << dim("매일 가게 운영비 500원이 나가요.") << "\n";
}
void recipeDetails(int menu) {
    const auto& recipe = Recipes[menu];
    screen(recipe.name + "   " + recipe.category);
    for (const auto& row : bakery_ascii::menu(menu, colorOn())) std::cout << "  " << row << '\n';
    std::cout << "  " << recipe.description << "\n\n  1개에 필요한 재료: " << ingredientLine(recipe.needs, true)
        << "\n  판매가 " << won(recipe.price) << "\n";
}
bool readBasket(std::array<int, 4>& basket, bool research = false, const std::array<int, 4>* suggestion = nullptr) {
    while (true) {
        std::cout << "\n  " << strong("밀가루 설탕 크림 딸기") << " 순서로 수량을 띄어 쓰세요.\n"
            << dim(research ? "  예: 2 1 1 1   (안 넣는 재료는 0)" : "  예: 20 12 6 4   (안 사는 재료는 0)") << "\n";
        if (suggestion) std::cout << "  " << mark(" Enter만 누르면 추천: " + ingredientLine(*suggestion, true) + " ") << "\n";
        std::cout << dim("  0 하나만 쓰면 취소해요.") << "\n\n  수량 > " << std::flush;
        const std::string line = readLine();
        if (suggestion && line.find_first_not_of(" \t") == std::string::npos) { basket = *suggestion; return true; }
        std::istringstream input(line);
        std::array<int, 4> candidate{};
        char extra;
        if ((input >> candidate[0]) && candidate[0] == 0 && !(input >> extra)) return false;
        input.clear(); input.str(line);
        bool valid = true;
        int total = 0;
        for (auto& quantity : candidate) {
            if (!(input >> quantity) || quantity < 0 || quantity > 99) { valid = false; break; }
            total += quantity;
        }
        if (valid && !(input >> extra) && total > 0) { basket = candidate; return true; }
        std::cout << "  " << warn("수량 4개를 각각 0~99 사이로 입력하세요. 한 종류 이상 담아주세요.") << "\n";
    }
}
void researchLab(Game& g) {
#ifdef _WIN32
    if (liveConsole() && recipe_window::show(g)) {
        // Give the keyboard back to the console, or the next number typed goes nowhere.
        if (const auto console = GetConsoleWindow()) { ShowWindow(console, SW_SHOW); SetForegroundWindow(console); }
        notice = "레시피북을 닫았어요.";
        return;
    }
#endif
    while (true) {
        screen("레시피북   10종");
        for (int i = 0; i < MenuCount; ++i)
            std::cout << "  " << key("[" + std::to_string(i + 1) + "]") << " " << Recipes[i].name
                << (g.unlocked[i] ? "   " + good("판매 중") : "   " + dim("연구 전")) << "\n";
        std::cout << "\n  레시피를 고르면 배합을 보고 시제품을 만들 수 있어요.\n  " << key("[0]") << " 가게로 돌아가기\n";
        const int selected = readNumber("  레시피", 0, MenuCount);
        if (!selected) return;
        const int menu = selected - 1;
        recipeDetails(menu);
        if (g.unlocked[menu]) { std::cout << "\n  이미 해금한 레시피예요. [2] 디저트 굽기에서 만들어 주세요.\n"; pause(); continue; }
        std::cout << "  가진 재료: " << ingredientLine(g.ingredients, false)
            << "\n  배합이 맞으면 재료를 쓰고 시제품 1개를 진열해요.\n";
        std::array<int, 4> mix{};
        if (!readBasket(mix, true)) continue;
        if (!readNumber("  1 시제품 만들기 / 0 취소", 0, 1)) continue;
        const auto result = g.research(mix);
        switch (result.status) {
        case ResearchStatus::Unlocked: std::cout << "  " << good(Recipes[result.menu].name + " 해금 성공!") << " 시제품 1개가 진열됐어요.\n"; break;
        case ResearchStatus::Known: std::cout << "  이미 해금한 레시피예요. 재료는 쓰지 않았어요.\n"; break;
        case ResearchStatus::Insufficient: std::cout << "  " << warn("재료가 부족해요.") << " 재료는 쓰지 않았어요.\n"; break;
        case ResearchStatus::Capacity: std::cout << "  오늘 굽기 한도 18개를 다 썼어요. 재료는 쓰지 않았어요.\n"; break;
        default: std::cout << "  " << warn("레시피와 배합이 달라요.") << " 재료는 쓰지 않았어요.\n"; break;
        }
        pause();
    }
}
// Enough for seven cookies and four cakes (day-one demand), minus what is already in the pantry.
// Plans today's cookies and cakes from expected customers; buys only what is missing.
// If money is short, it plans fewer cakes and then fewer cookies so the basket is always payable.
std::array<int, 4> suggestedBasket(const Game& g) {
    const int wantCookies = std::max(1, std::min(9, g.demand(0))), wantCakes = std::max(0, std::min(8, g.demand(1)));
    for (int cookies = wantCookies; cookies >= 1; --cookies)
        for (int cakes = wantCakes; cakes >= 0; --cakes) {
            const std::array<int, 4> wanted = {cookies + cakes * 2, cookies + cakes, cakes, 0};
            std::array<int, 4> basket{};
            int cost = 0;
            for (int i = 0; i < 4; ++i) { basket[i] = std::max(0, wanted[i] - g.ingredients[i]); cost += basket[i] * g.ingredientPrice(i); }
            if (std::accumulate(basket.begin(), basket.end(), 0) == 0) return {7, 5, 2, 0};
            if (cost <= g.cash) return basket;
        }
    return {1, 1, 0, 0};
}
void shop(Game& g) {
    screen("재료 가게");
    std::cout << "  가진 돈 " << strong(won(g.cash)) << "\n\n";
    std::cout << "  " << dim(pad("재료", 10) + pad("1개 값", 10) + "가진 것") << "\n";
    for (int i = 0; i < 4; ++i)
        std::cout << "  " << pad(IngredientNames[i], 10) << pad(won(g.ingredientPrice(i)), 10) << g.ingredients[i] << "개\n";
    if (practice)
        mocha(Mood::Happy, "STEP 1 / 3   재료 가게", {"여기는 재료 가게예요.", "오늘 올 손님 수에 딱 맞는 양을 골라 뒀어요.", "",
              "> 그냥 " + strong("Enter") + " = 추천 재료 담기", dim("  (직접 사려면 밀가루 설탕 크림 딸기 순서로 숫자 4개)"), "", tutorialSteps(1)});
    const auto suggestion = suggestedBasket(g);
    std::array<int, 4> basket{};
    if (!readBasket(basket, false, &suggestion)) { std::cout << "  구매를 취소했어요.\n"; notice = "!구매를 취소했어요."; return; }
    while (true) {
        screen("장바구니");
        int total = 0;
        for (int i = 0; i < 4; ++i) {
            if (!basket[i]) continue;
            const int cost = basket[i] * g.ingredientPrice(i);
            std::cout << "  " << IngredientNames[i] << " " << basket[i] << "개   " << won(cost) << "\n";
            total += cost;
        }
        std::cout << "\n  합계     " << strong(won(total)) << "\n  가진 돈  " << won(g.cash) << "\n";
        if (g.cash >= total) std::cout << "  결제 후  " << won(g.cash - total) << "\n";
        else std::cout << "  " << warn("돈이 " + won(total - g.cash) + " 부족해요.") << "\n";
        std::cout << "\n  " << key("[1]") << " 결제하기   " << key("[2]") << " 다시 고르기   " << key("[0]") << " 취소\n";
        if (practice && g.cash >= total)
            mocha(Mood::Wow, "STEP 1 / 3   장바구니", {"장바구니에 담겼어요! 합계를 확인해요.", "", "> 그냥 " + strong("Enter") + " = 결제하기", "", tutorialSteps(1)});
        const int action = readNumberOr("  선택 (Enter = 결제)", 0, 2, 1);
        if (action == 0) { std::cout << "  구매를 취소했어요.\n"; notice = "!구매를 취소했어요."; return; }
        if (action == 2) { if (!readBasket(basket, false, &suggestion)) return; continue; }
        if (g.buyBasket(basket)) {
            bakery_audio::play(bakery_audio::Cue::Purchase);
            std::cout << "\n  " << good("구매 완료! " + won(total) + "을 냈어요.") << "\n";
            notice = "구매 완료! " + won(total) + "을 냈어요.";
            return;
        }
        std::cout << "  " << warn("돈이 부족해서 사지 못했어요.") << "\n";
        bakery_audio::play(bakery_audio::Cue::Error);
        pause();
    }
}
void bake(Game& g) {
    screen("디저트 굽기   오늘 " + std::to_string(g.produced) + " / " + std::to_string(g.capacity()) + "개");
    std::cout << "  " << dim(pad("    메뉴", 18) + pad("판매가", 10) + pad("오늘 손님", 11) + "지금 구울 수 있는 수") << "\n";
    for (int i = 0; i < MenuCount; ++i) {
        if (!g.unlocked[i]) continue;
        const int most = maxBatch(g, i);
        std::cout << "  " << badge(i + 1) << " " << pad(Recipes[i].name, 13) << pad(won(g.prices[i]), 10)
            << pad(std::to_string(g.demand(i)) + "명", 11) << (most ? good(std::to_string(most) + "개") : dim("재료 부족")) << "\n"
            << "       " << dim("재료 " + ingredientLine(Recipes[i].needs, true)) << "\n";
    }
    std::cout << "\n  " << dimBadge(0) << " 돌아가기\n";
    if (!canBakeAnything(g))
        coach({"재료가 모자라서 지금은 아무것도 못 구워요.", key("0") + "으로 돌아가서 " + key("1") + " 재료 사기 → " + strong("Enter") + "를 눌러요.",
               "모자란 만큼만 담아 드릴게요."});
    else if (practice) {
        if (g.stock[0] == 0)
            mocha(Mood::Happy, "STEP 2 / 3   오븐 앞이에요", {"오늘 인기 메뉴는 쿠키! 쿠키부터 구워요.", "",
                  "> 메뉴 번호: 그냥 " + strong("Enter") + " = 쿠키", "> 몇 개?:    그냥 " + strong("Enter") + " = 손님 수만큼", "", tutorialSteps(2)});
        else
            mocha(Mood::Happy, "STEP 2 / 3   케이크도 구워요", {"케이크는 하나에 1,600원이라 쏠쏠해요.", "",
                  "> 메뉴 번호: 그냥 " + strong("Enter") + " = 케이크", "> 몇 개?:    그냥 " + strong("Enter"), "", tutorialSteps(2)});
    }
    // Enter picks a sensible menu: one that still has fewer on the shelf than expected customers,
    // today's popular menu first (cookies first in practice).
    int pick = -1;
    const int first = practice ? 0 : g.trend();
    for (int pass = 0; pass < 2 && pick < 0; ++pass)
        for (int k = 0; k < MenuCount && pick < 0; ++k) {
            const int i = k == 0 ? first : (k == first ? 0 : k);
            if (g.unlocked[i] && maxBatch(g, i) > 0 && (pass == 1 || g.stock[i] < g.demand(i))) pick = i;
        }
    const int menu = (pick >= 0 ? readNumberOr("  메뉴 번호 (Enter = " + Recipes[pick].name + ")", 0, MenuCount, pick + 1)
                                : readNumber("  메뉴 번호", 0, MenuCount)) - 1;
    if (menu < 0) return;
    if (!g.unlocked[menu]) { notice = "!아직 해금하지 않은 메뉴예요. [4] 레시피북에서 해금해요."; return; }
    const int most = maxBatch(g, menu);
    if (!most) { notice = "!재료가 모자라거나 오늘 굽기 한도를 다 썼어요. [1] 재료 사기를 먼저 해요."; std::cout << "  " << warn("재료가 모자라거나 오늘 굽기 한도를 다 썼어요.") << "\n"; return; }
    screen("오븐 앞 · " + Recipes[menu].name);
    for (const auto& row : bakery_ascii::menu(menu, colorOn())) std::cout << "  " << row << '\n';
    std::cout << "\n  " << Recipes[menu].name << "  " << won(g.prices[menu]) << "  / 오늘 손님 " << g.demand(menu) << "명\n";
    // A sensible default: about what customers will buy today, never more than we can make.
    const int suggestion = std::max(1, std::min(most, g.demand(menu) - g.stock[menu]));
    const int quantity = readNumberOr("  몇 개 구울까요? (Enter = " + std::to_string(suggestion) + "개, 최대 "
        + std::to_string(most) + "개, 0 취소)", 0, 18, suggestion);
    if (!quantity) return;
    if (g.produce(menu, quantity)) {
        bakery_audio::play(bakery_audio::Cue::Bake);
        std::cout << "  " << good("다 구웠어요! " + Recipes[menu].name + " " + std::to_string(quantity) + "개를 진열했어요.") << "\n";
        notice = Recipes[menu].name + " " + std::to_string(quantity) + "개를 구워서 진열했어요.";
    } else { notice = "!굽지 못했어요. 재료가 부족하거나 오늘 굽기 한도를 넘었어요."; std::cout << "  " << warn("굽지 못했어요. 재료가 부족하거나 오늘 굽기 한도를 넘었어요.") << "\n"; }
}
void editCake(Game& g) {
    if (g.stock[1] == 0 || g.decorated > 0) {
        std::cout << "  꾸밀 케이크가 없어요. 케이크를 먼저 굽고, 꾸미기는 하루 한 번만 할 수 있어요.\n"; return;
    }
    Design design = {".....", ".....", "....."};
    while (true) {
        screen("케이크 꾸미기   C 크림 / S 딸기");
        for (const auto& row : bakery_ascii::decorated(design, colorOn())) std::cout << "  " << row << '\n';
        const auto e = evaluate(design);
        std::cout << "\n  예쁨 점수 " << e.score << "/100 · 1개 팔 때 +" << won(e.bonus) << "\n"
            << "  1개당 추가 재료: 크림 " << e.cream << ", 딸기 " << e.strawberry << "\n"
            << "\n  " << key("[1]") << " 크림 놓기   " << key("[2]") << " 딸기 놓기   " << key("[3]") << " 빼기\n"
            << "  " << key("[4]") << " 완성       " << key("[0]") << " 취소\n";
        coach({"줄 번호(1~3)와 칸 번호(1~5)를 차례로 써서 놓아요.", "가운데 줄에 딸기를 두면 점수가 높아요."});
        const int action = readNumber("  선택", 0, 4);
        if (action == 0) { std::cout << "  취소했어요. 재료는 쓰지 않았어요.\n"; return; }
        if (action == 4) {
            const int quantity = readNumber("  몇 개에 적용할까요? (0 취소)", 0, g.stock[1]);
            if (quantity == 0) continue;
            if (g.decorate(design, quantity)) {
                std::cout << "  " << good("장식 완성!") << " 재료를 썼어요. 꾸민 케이크가 팔리면 보너스를 받아요.\n"; return;
            }
            std::cout << "  " << warn("장식이 비었거나 재료가 부족해요.") << "\n"; pause();
            continue;
        }
        const int row = readNumber("  몇 번째 줄", 1, 3) - 1;
        const int col = readNumber("  몇 번째 칸", 1, 5) - 1;
        if (action == 3) design[row][col] = '.';
        else if (design[row][col] != '.') { std::cout << "  이미 놓인 자리예요. 먼저 빼 주세요.\n"; pause(); }
        else design[row][col] = action == 1 ? 'C' : 'S';
    }
}
void printReport(const Game& g, const Report& r) {
    bakery_audio::play(r.sold > 0 && r.waste == 0 && r.profit() > 0 ? bakery_audio::Cue::Clear : bakery_audio::Cue::Select);
    screen(std::to_string(r.day) + "일째 영업 · 마감");
    section("오늘 팔린 디저트");
    if (r.accepted)
        std::cout << "  " << pad("예약 손님", 14) << (r.delivered ? good("케이크 2개 납품  +" + won(3600)) : warn("케이크가 없어 납품 실패")) << "\n";
    if (r.special)
        std::cout << "  " << pad("사연 주문", 14) << (r.specialDelivered ? good(Recipes[r.specialMenu].name + " 1개 전달  +" + won(r.specialReward))
                                                            : warn(Recipes[r.specialMenu].name + "가 없어 전달 실패 (평판 -5)")) << "\n";
    for (int i = 0; i < MenuCount; ++i) {
        if (!r.madeBy[i]) continue;
        std::cout << "  " << pad(Recipes[i].name, 14) << bar(r.soldBy[i], r.madeBy[i], 18) << "  "
            << pad(std::to_string(r.soldBy[i]) + " / " + std::to_string(r.madeBy[i]) + "개", 10)
            << (r.madeBy[i] > r.soldBy[i] ? dim("남음 " + std::to_string(r.madeBy[i] - r.soldBy[i]) + "  ") : "      ")
            << good("+" + won(r.soldBy[i] * g.prices[i] + (i == 1 ? r.decoratedSold * r.decorationBonus : 0))) << "\n";
    }
    if (!r.sold) std::cout << "  " << dim("진열대가 비어서 아무것도 팔지 못했어요.") << "\n";
    // Grade: sold everything and made money = S, little waste = A, and so on.
    const int made = std::accumulate(r.madeBy.begin(), r.madeBy.end(), 0) + (r.delivered ? 2 : 0);
    const char* grade = r.profit() <= 0 ? "C" : r.waste == 0 ? "S" : r.waste * 4 <= made ? "A" : "B";
    const char* words = *grade == 'S' ? "완판! 손님들이 아주 행복해해요" : *grade == 'A' ? "거의 다 팔았어요" : *grade == 'B' ? "조금 많이 구웠어요" : "오늘은 손해예요. 내일은 적당히 구워 봐요";
    section("오늘의 결과");
    std::cout << "  " << pad("오늘 번 돈", 14) << (r.profit() >= 0 ? good(won(r.profit())) : warn(won(r.profit())))
        << dim("   매출 " + won(r.revenue) + " - 재료 " + won(r.purchases) + " - 운영비 " + won(r.overhead)
               + (r.eventIncome ? " + 이벤트 " + won(r.eventIncome) : "") + (r.eventSpend ? " - 이벤트 " + won(r.eventSpend) : "") + (r.wage ? " - 알바 " + won(r.wage) : "")) << "\n"
        << "  " << pad("지금 가진 돈", 14) << strong(won(r.closingCash)) << "\n"
        << "  " << pad("평판", 14) << g.reputation << "점 " << dim("(" + std::string(r.reputationChange >= 0 ? "+" : "") + std::to_string(r.reputationChange) + ")") << "\n"
        << "  " << pad("오늘의 평가", 14) << tint("1;48;2;255;226;150;38;2;150;70;30", std::string(" ") + grade + " ") << " " << words << "\n";
    std::cout << "  " << dim("총 판매 " + std::to_string(r.sold) + "개 / 버린 것 " + std::to_string(r.waste) + "개") << "\n";
    if (r.accepted) std::cout << "  예약: " << (r.delivered ? good("납품 완료") : warn("납품 실패")) << "\n";
    // Keep the plain totals line for records and tests.
    std::cout << "  " << dim("총매출 " + won(r.revenue)) << "\n";
    if (r.contest) {
        section("최종 대결");
        std::cout << "  " << pad("오늘 판매 점수", 16) << "우리 +" << r.score << "점   " << FranchiseName << " +" << r.rivalScore << "점\n"
            << "  " << pad("지금까지", 16) << strong("우리 " + std::to_string(g.finalTotal()) + "점")
            << "  vs  " << g.rivalTotal() << "점" << dim("  (판매 + 데코/2)") << "\n";
    }
    section("손님 한마디");
    if (r.accepted) std::cout << (r.delivered ? "  \"예약한 케이크를 잘 받았어요!\"\n" : "  \"예약한 케이크가 없어서 아쉬워요.\"\n");
    std::cout << (r.sold ? "  \"오늘도 맛있게 먹었어요.\"\n" : "  \"살 디저트가 없었어요...\"\n");
    if (r.fameChange) std::cout << "  \"케이크 장식이 너무 예뻐요!\"\n";
    if (practice)
        mocha(Mood::Cheer, "첫 영업 끝! 수고했어요", {"위의 막대는 메뉴별로 팔린 만큼 차올라요.", strong("오늘 번 돈") + " = 매출 - 재료값 - 운영비 500원",
              "남은 재료는 내일 그대로 쓸 수 있어요.", "", "> " + strong("Enter") + " 를 누르면 튜토리얼이 끝나요", "", tutorialSteps(4)});
    else if (r.waste) coach({"남은 디저트 " + std::to_string(r.waste) + "개는 버렸어요. 위의 '예상 손님' 수만큼 구워 봐요."});
}
bool prepareQuickDay(Game& g, bool withDecoration) {
    if (g.produced != 0) return false;
    Game prepared = g;
    const std::array<int, 4> required = {14, 10, withDecoration ? 6 : 4, withDecoration ? 2 : 0};
    for (int i = 0; i < 4; ++i) {
        const int missing = std::max(0, required[i] - prepared.ingredients[i]);
        if (missing && !prepared.buy(i, missing)) return false;
    }
    if (!prepared.produce(0, 6) || !prepared.produce(1, 4)) return false;
    if (withDecoration && !prepared.decorate({"..S..", "..C..", "....."}, 2)) return false;
    prepared.orderAccepted = true;
    for (int i = 0; i < MenuCount; ++i) prepared.prices[i] = Recipes[i].price;
    g = prepared;
    return true;
}
bool quickDay(Game& g) {
    screen("자동 준비");
    if (g.produced != 0) {
        std::cout << "  이미 구운 디저트가 있어요. [3] 영업 시작으로 진행하세요.\n";
        pause(); return false;
    }
    std::cout << "  쿠키 6개와 케이크 4개를 자동으로 준비하고 예약도 받아요.\n\n"
        << "  " << key("[1]") << " 기본 세트       재료비 최대 3,200원\n"
        << "  " << key("[2]") << " 딸기 장식 세트  재료비 최대 4,200원 (케이크 2개 장식)\n"
        << "  " << key("[0]") << " 돌아가기\n";
    const int choice = readNumber("  세트", 0, 2);
    if (!choice) return false;
    Game preview = g;
    if (!prepareQuickDay(preview, choice == 2)) {
        std::cout << "  재료를 살 돈이 부족해요. 직접 수량을 줄여 준비해 보세요.\n";
        pause(); return false;
    }
    std::cout << "\n  이번 준비 비용: " << won(g.cash - preview.cash) << "\n"
        << "  예약: 케이크 2개 / 3,600원\n";
    if (!readNumber("  1 구매하고 영업 시작 / 0 취소", 0, 1)) return false;
    g = preview;
    return true;
}
// Extra actions kept off the main screen so a day stays three steps long.
bool moreMenu(Game& g) {
    while (true) {
        screen("더보기");
        std::cout << "  " << key("[1]") << " 가격 바꾸기\n"
            << "  " << key("[2]") << " 케이크 꾸미기   " << dim("꾸민 케이크는 더 비싸게 팔려요") << "\n"
            << "  " << key("[3]") << (g.orderAccepted ? " 예약 주문 (받음)" : " 예약 주문 받기") << "   "
            << dim("케이크 2개를 3,600원에 미리 팔아요") << "\n"
            << "  " << key("[4]") << " 재고 자세히 보기\n"
            << "  " << key("[5]") << " 자동 준비       " << dim("추천 세트로 바로 영업해요") << "\n"
            << "  " << key("[6]") << " 효과음          " << (bakery_audio::enabled ? "켜짐" : "꺼짐") << "\n"
            << "  " << key("[0]") << " 돌아가기\n";
        const int action = readNumber("  선택", 0, 6);
        if (action == 0) return false;
        if (action == 6) { bakery_audio::setEnabled(!bakery_audio::enabled); bakery_audio::play(bakery_audio::Cue::Select); continue; }
        if (action == 5) { if (quickDay(g)) return true; continue; }
        screen("더보기");
        if (action == 1) {
            for (int i = 0; i < MenuCount; ++i)
                if (g.unlocked[i]) std::cout << "  " << key("[" + std::to_string(i + 1) + "]") << " " << Recipes[i].name << "  " << won(g.prices[i]) << "\n";
            const int menu = readNumber("  가격을 바꿀 메뉴 (0 취소)", 0, MenuCount);
            if (menu && g.unlocked[menu - 1]) {
                g.prices[menu - 1] = readNumber("  새 가격 (100~5000원). 기준가보다 비싸면 손님이 줄어요", 100, 5000);
                std::cout << "  " << Recipes[menu - 1].name << " 가격을 " << won(g.prices[menu - 1]) << "으로 바꿨어요.\n";
            } else if (menu) std::cout << "  아직 해금하지 않은 메뉴예요.\n";
        }
        if (action == 2) editCake(g);
        if (action == 3) {
            std::cout << "  예약 손님이 기본 케이크 2개를 기다려요.\n"
                << "  영업 시작 때 먼저 드리고 3,600원을 받아요. 못 드리면 평판이 3 내려가요.\n";
            g.orderAccepted = readNumber("  1 받기 / 0 안 받기", 0, 1) == 1;
            std::cout << (g.orderAccepted ? "  예약을 받았어요. 케이크 2개를 꼭 구워 두세요!\n" : "  예약을 받지 않았어요.\n");
        }
        if (action == 4) inventory(g);
        pause();
    }
}
// One preparation step on the status screen. Returns true when the shop opens.
bool prepareAction(Game& g, int action) {
    switch (action) {
    case 1: shop(g); return false;
    case 2: bake(g); return false;
    case 3:
        if (!totalStock(g)) {
            screen("영업 시작");
            std::cout << "  " << warn("진열된 디저트가 없어요! 이대로 열면 아무것도 못 팔아요.") << "\n";
            return readNumberOr("  1 그래도 문 열기 / 0 준비 계속 (Enter = 준비 계속)", 0, 1, 0) == 1;
        }
        return true;
    case 4: researchLab(g); return false;
    case 5: return moreMenu(g);
    }
    return false;
}


// ---- decoration contests (contest.h): draw a cake, then 쿠키봇 judges it ---------------------
void waitMs(int ms) { if (colorOn()) { std::cout << std::flush; std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
Design drawCake(Theme theme) {
    Design d = {".....", ".....", "....."};
    while (true) {
        screen(std::string("케이크 꾸미기 · 주제: ") + themeInfo(theme).title);
        std::cout << "  " << dim("장식:") << "  C 크림   S 딸기   B 블루베리   * 별사탕   . 빈칸\n"
                  << "  " << dim("힌트:") << "  " << themeInfo(theme).hint << "\n\n";
        const auto cake = bakery_ascii::decorated(d, colorOn());
        const auto reference = theme == Theme::Heart ? bakery_ascii::heart(colorOn()) : bakery_ascii::menu(theme == Theme::Strawberry ? 2 : 1, colorOn());
        for (size_t i = 0; i < cake.size(); ++i)
            std::cout << "  " << pad(cake[i], 36) << (i < reference.size() ? reference[i] : "") << '\n';
        std::cout << "\n  " << dim("미리보기: C = 크림(~), S = 딸기(@), B = 베리(o), * = 별사탕") << "\n";
        std::cout << "\n  " << dim("줄 번호를 고르고, 그 줄을 5글자로 써요. 예) .S.S.") << "\n";
        const int row = readNumber("  바꿀 줄 (1~3) / 0 = 다 됐어요", 0, 3);
        if (row == 0) return d;
        while (true) {
            std::cout << "\n  " << row << "번째 줄 5글자 > " << std::flush;
            std::string line = readLine(), clean;
            for (char c : line) if (c != ' ') clean += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
            Design trial = d; trial[row - 1] = clean;
            if (clean.size() == 5 && validDeco(trial)) { d = trial; break; }
            std::cout << "  " << warn("C S B * . 다섯 글자로 써 주세요. 예) .S.S.") << "\n";
        }
    }
}
int judgeShow(const Design& d, Theme theme, const std::string& rival, int rivalScore) {
    const auto j = judgeCake(d, theme);
    screen("AI 심사위원 쿠키봇");
    const auto bot = [](const std::string& t) { return tint("1;38;2;110;140;200", t); };
    std::cout << "  " << bot("[o_o] /|_|\\") << "  삐빅! 케이크 심사가 끝났어요.\n\n";
    const auto cake = theme == Theme::Heart ? bakery_ascii::heart(colorOn()) : bakery_ascii::decorated(d, colorOn());
    const std::vector<std::string> scores = {
        strong(themeInfo(theme).title), "",
        "균형    " + bar(j.balance,30,10) + "  " + std::to_string(j.balance) + "/30",
        "풍성함  " + bar(j.richness,30,10) + "  " + std::to_string(j.richness) + "/30",
        "다양함  " + bar(j.variety,15,10) + "  " + std::to_string(j.variety) + "/15",
        "주제    " + bar(j.theme,25,10) + "  " + std::to_string(j.theme) + "/25", "",
        tint("1;48;2;255;226;150;38;2;150;70;30", " 총점 " + std::to_string(j.total()) + "점 ")};
    for(size_t i=0;i<cake.size();++i)std::cout << "  " << pad(cake[i],36) << (i<scores.size()?scores[i]:"") << '\n';
    bakery_audio::play(j.total() >= (rival.empty() ? 60 : rivalScore) ? bakery_audio::Cue::Clear : bakery_audio::Cue::Error);
    if (!rival.empty()) {
        waitMs(400);
        std::cout << "  " << pad(rival, 10) << " " << rivalScore << "점   "
                  << (j.total() >= rivalScore ? good("우리 승리!") : warn("상대 승리…")) << "\n";
    }
    std::cout << "\n" << bot("  쿠키봇:") << "\n";
    for (const auto& c : j.comments) std::cout << "    - " << c << "\n";
    return j.total();
}
void runContest(Game& g, Contest c) {
    const Theme theme = c == Contest::Photo ? Theme::Photo : c == Contest::Local ? Theme::Strawberry
                      : c == Contest::Heart ? Theme::Heart : Theme::Signature;
    const Design d = drawCake(theme);
    const std::string rival = c == Contest::Local ? LocalRivalName : c == Contest::Final ? FranchiseName : "";
    const int rivalScore = c == Contest::Local ? g.localRivalDeco : c == Contest::Final ? g.finalRivalDeco : 0;
    const int score = judgeShow(d, theme, rival, rivalScore);
    notice = applyContest(g, c, score);
    std::cout << "\n  " << good(notice) << "\n";
    readNumberOr("  Enter 를 누르면 준비 화면으로", 0, 0, 0);
}

// ---- days that pass while baking ------------------------------------------------------------
// Returns false if the shop went bankrupt on the way.
bool skipDays(Game& g, int target) {
    screen("빵 굽는 중…");
    const auto oven = [](const std::string& t) { return tint("1;38;2;214;130;80", t); };
    std::cout << "\n" << oven("        .-~~~~~~~~-.") << "\n"
              << oven("       |  ") << tint("1;38;2;240;150;90", "( ~~~ )") << oven("   |") << "     " << g.day + 1 << "일째부터 " << target - 1 << "일째까지\n"
              << oven("       |__________|") << "     가게가 알아서 굽고 팔아요\n\n";
    if (!g.staff && liveConsole()) {
        std::cout << "  " << strong("알바생을 쓸까요?") << dim("  매일 800원, 하루 6개 더 구워요") << "\n";
        if (readNumberOr("  1 고용 / 0 괜찮아요 (Enter = 괜찮아요)", 0, 1, 0) == 1) { g.staff = true; g.wage = 800; g.extraCapacity = 6; }
        std::cout << "\n";
    }
    int total = 0;
    const int first = g.day + 1, count = target - first;
    while (g.day + 1 < target) {
        g.nextDay();
        g.eventDay = g.day;
        const AutoEvent* e = autoEventFor(g.day);
        if (e && e->apply) e->apply(g);
        g.autoBake();
        const Report r = g.closeDay();
        total += r.profit();
        std::cout << "  " << pad(std::to_string(g.day) + "일째", 8) << bar(g.day - first + 1, count, 12, "48;2;250;190;120") << "  "
                  << pad("판매 " + std::to_string(r.sold) + "개", 10) << pad((r.profit() >= 0 ? "+" : "") + won(r.profit()), 12)
                  << dim(e ? e->text : "") << "\n";
        waitMs(450);
        if (g.ending() == 1) return false;
    }
    std::cout << "\n  " << pad("모두 합쳐", 10) << (total >= 0 ? good("+" + won(total)) : warn(won(total))) << "   지금 가진 돈 " << strong(won(g.cash)) << "\n";
    g.nextDay();
    notice = std::to_string(g.day) + "일째예요! 다시 사장님 차례예요.";
    if (liveConsole()) readNumberOr("  Enter 를 누르면 " + std::to_string(g.day) + "일째 아침", 0, 0, 0);
    return true;
}
// ---- morning events (events.h) --------------------------------------------------------------
void runDayEvent(Game& g, const DayEvent& e) {
    screen(std::to_string(e.day) + "일째 아침 · " + e.title);
    std::vector<std::string> story = e.story(g);
    if (e.choices.empty()) {
        if (e.apply) e.apply(g);
        story.emplace_back("");
        story.push_back("> " + strong("Enter") + (e.contest != Contest::None ? " 를 누르면 케이크를 꾸며요" : " 를 누르면 준비를 시작해요"));
        mochaPanel(e.title.find("월세") != std::string::npos || e.title.find("비") == 0 ? Mood::Oops : Mood::Wow, e.title, story, true);
        readLine();
        if (e.contest != Contest::None) runContest(g, e.contest);
        return;
    }
    mochaPanel(Mood::Happy, e.title, story, true);
    std::cout << "\n";
    for (size_t i = 0; i < e.choices.size(); ++i)
        std::cout << "  " << key("[" + std::to_string(i + 1) + "]") << " " << pad(e.choices[i].label, 30)
                  << (e.choices[i].cost ? dim(won(e.choices[i].cost)) : dim("무료")) << "\n";
    while (true) {
        const int pick = readNumber("  고르기", 1, static_cast<int>(e.choices.size())) - 1;
        const auto& c = e.choices[pick];
        if (!g.spend(c.cost)) { std::cout << "  " << warn("돈이 " + won(c.cost - g.cash) + " 모자라요. 다른 걸 골라 주세요.") << "\n"; continue; }
        if (c.apply) c.apply(g);
        notice = c.result;
        return;
    }
}
void morningEvent(Game& g) {
    // Scripted (piped) runs skip the story so old input files keep working; --dev shows it anyway.
    if (practice || g.eventDay == g.day || (!liveConsole() && !devMode)) return;
    g.eventDay = g.day;
    if (const DayEvent* e = eventFor(g.day)) runDayEvent(g, *e);
}

// ---- endings ---------------------------------------------------------------------------------
void endingStats(const Game& g, bool finished) {
    section("나의 가게");
    std::cout << "  " << pad("버틴 날", 14) << (finished ? std::string("20일 완주!") : std::to_string(g.day) + "일") << "\n"
        << "  " << pad("최종 자금", 14) << strong(won(g.cash)) << "\n"
        << "  " << pad("총 판매", 14) << g.totalSold << "개\n"
        << "  " << pad("평판 / 유명세", 14) << g.reputation << "점 / " << g.fame << "점\n"
        << "  " << pad("데코 대결", 14) << (g.localResult > 0 ? good("승리") : g.localResult < 0 ? warn("패배") : dim("결과 없음"))
        << dim("  (쿠키봇 " + std::to_string(g.localDeco) + " : " + std::to_string(g.localRivalDeco) + ")") << "\n"
        << "  " << pad("최종 대결", 14) << g.finalTotal() << " : " << g.rivalTotal()
        << dim("  (판매 " + std::to_string(g.finalScore) + " + 데코 " + std::to_string(g.finalDeco) + "/2)") << "\n";
}
void showEnding(const Game& g, int kind) {
    bakery_audio::play(kind == 1 ? bakery_audio::Cue::Error : bakery_audio::Cue::Ending);
    const auto pink = [](const std::string& t) { return tint("1;38;2;214;96;136", t); };
    const auto gold = [](const std::string& t) { return tint("1;38;2;214;150;40", t); };
    const auto gray = [](const std::string& t) { return tint("1;38;2;150;140;150", t); };
    if (kind == 1) {
        screen("ENDING · 문을 닫는 날");
        std::cout << "\n"
            << gray("        ______________________________") << "\n"
            << gray("       |  ") << "L I T T L E   B A K E R Y" << gray("   |") << "\n"
            << gray("       |______________________________|") << "\n"
            << gray("       |   ____                ____   |") << "\n"
            << gray("       |  |    |  ") << warn("임시 휴업") << gray("   |    |  |") << "\n"
            << gray("       |  |____|  ~~~~~~~~~   |____|  |") << "\n"
            << gray("       |______________________________|") << "\n\n"
            << "  " << warn("파산 엔딩") << "  돈이 바닥나서 더 이상 디저트를 구울 수 없어요…\n";
        endingStats(g, kind != 1);
        mochaPanel(Mood::Oops, "괜찮아요, 사장님", {"이번엔 문을 닫았지만, 레시피는 머릿속에 남아 있어요.",
            "다음에는 예상 손님만큼만 굽고, 월세 날을 조심해요!", "", "> " + strong("Enter") + " 를 누르면 타이틀로"}, true);
    } else if (kind == 2) {
        screen("20일째 ENDING · 프랜차이즈 탄생!");
        std::cout << "\n"
            << gold("              *    .  +   *   .   +    *") << "\n"
            << pink("         ___________   ___________   ___________") << "\n"
            << pink("        |  1 호 점  | |  2 호 점  | |  3 호 점  |") << "\n"
            << pink("        |  [] <3 [] | |  [] <3 [] | |  [] <3 [] |") << "\n"
            << pink("        |____||_____| |____||_____| |____||_____|") << "\n\n"
            << "  " << gold("프랜차이즈 엔딩") << "  슈가킹을 이겼어요! 본사가 먼저 손을 내밀었어요.\n"
            << "  " << "LITTLE BAKERY 가 2호점, 3호점을 여는 프랜차이즈가 됐어요!\n";
        endingStats(g, kind != 1);
        mochaPanel(Mood::Cheer, "사장님 최고예요!", {"작은 오븐 하나로 시작해서 프랜차이즈까지!", "이제 저는 모카 '본부장' 이에요. 헤헤.", "",
            "> " + strong("Enter") + " 를 누르면 타이틀로"}, true);
    } else {
        screen("20일째 ENDING · 우리 동네 빵집");
        std::cout << "\n"
            << pink("              ________________") << "\n"
            << pink("             /  LITTLE BAKERY \\") << "\n"
            << pink("            |  []   <3    []  |") << "\n"
            << pink("            |_______||________|") << "\n\n"
            << "  " << good("동네 빵집 엔딩") << "  슈가킹에는 졌지만, 단골손님들이 계속 찾아와요.\n"
            << "  " << "내일도 작은 빵집은 문을 열어요.\n";
        endingStats(g, kind != 1);
        mochaPanel(Mood::Happy, "20일 동안 수고했어요!", {"최종 대결 점수가 " + std::to_string(g.rivalTotal() - g.finalTotal() + 1) + "점만 더 있었으면 이겼어요.",
            "다음엔 새 메뉴를 빨리 해금해서 더 많이 팔아 봐요!", "", "> " + strong("Enter") + " 를 누르면 타이틀로"}, true);
    }
}

// ---- developer menu: jump to any day, run any event, preview endings ------------------------
void devMenu(Game& g) {
    while (true) {
        screen("개발자 메뉴  [DEV]");
        std::cout << "  " << dim("지금: ") << g.day << "일째   돈 " << won(g.cash) << "   평판 " << g.reputation << "   유명세 " << g.fame << "\n"
            << "  " << dim("데코 대결 ") << g.localDeco << " : " << g.localRivalDeco << dim("   최종 대결 ") << g.finalTotal() << " : " << g.rivalTotal() << "\n\n"
            << "  " << key("[1]") << " 날짜 이동 (그날 아침 이벤트부터)\n"
            << "  " << key("[2]") << " 돈 +10,000원\n"
            << "  " << key("[3]") << " 돈 직접 정하기\n"
            << "  " << key("[4]") << " 재료 +20개씩, 모든 메뉴 해금\n"
            << "  " << key("[5]") << " 이벤트 바로 실행 (일차 고르기)\n"
            << "  " << key("[6]") << " 이벤트 목록 보기\n"
            << "  " << key("[7]") << " 엔딩 미리보기\n"
            << "  " << key("[8]") << " 데코 대결 해 보기 (쿠키봇 심사)\n"
            << "  " << key("[9]") << " 평판·유명세 바꾸기\n"
            << "  " << key("[0]") << " 게임으로 돌아가기\n";
        const int pick = readNumber("  선택", 0, 9);
        if (pick == 0) return;
        if (pick == 1) {
            const int day = readNumber("  몇 일째로? (1~19)", 1, FinalDay);
            g.day = day - 1; g.nextDay(); g.eventDay = 0;
            notice = std::to_string(day) + "일째로 이동했어요 (DEV)";
            return;                                          // back to the day loop: the morning event runs
        }
        if (pick == 2) g.cash += 10000;
        if (pick == 3) g.cash = readNumber("  돈 (원, -5000~999999)", -5000, 999999);
        if (pick == 4) { for (auto& v : g.ingredients) v += 20; g.unlocked.fill(true); }
        if (pick == 5) {
            const int day = readNumber("  몇 일째 이벤트? (1~20)", 1, TotalDays);
            if (const DayEvent* e = eventFor(day)) { runDayEvent(g, *e); g.eventDay = g.day; }
            else { std::cout << "  그날은 이벤트가 없어요.\n"; pause(); }
        }
        if (pick == 6) {
            screen("이벤트 목록  (events.h 에서 고쳐요)");
            for (const auto& e : dayEvents())
                std::cout << "  " << pad(std::to_string(e.day) + "일째", 8) << pad(e.title, 30)
                          << dim(e.contest != Contest::None ? "데코 대결" : e.choices.empty() ? "자동" : std::to_string(e.choices.size()) + "지 선택") << "\n";
            std::cout << "\n  " << dim("빵 굽는 동안 지나가는 날") << "\n";
            for (const auto& a : autoEvents()) std::cout << "  " << pad(std::to_string(a.day) + "일째", 8) << dim(a.text) << "\n";
            pause();
        }
        if (pick == 7) {
            const int kind = readNumber("  1 파산 / 2 프랜차이즈 / 3 동네 빵집", 1, 3);
            showEnding(g, kind); readLine();
        }
        if (pick == 8) {
            const int theme = readNumber("  주제: 1 사진 / 2 딸기 / 3 하트 / 4 시그니처", 1, 4);
            judgeShow(drawCake(static_cast<Theme>(theme - 1)), static_cast<Theme>(theme - 1), "", 0);
            pause();
        }
        if (pick == 9) {
            g.reputation = readNumber("  평판 (0~100)", 0, 100);
            g.fame = readNumber("  유명세 (0~100)", 0, 100);
        }
    }
}
// The preparation prompt: a number, Enter for the suggested step, or "dev".
int readPrepAction(int next) {
    while (true) {
        std::cout << "\n  번호를 쓰고 Enter" << (next ? " (그냥 Enter = [" + std::to_string(next) + "])" : "") << " > " << std::flush;
        const std::string line = readLine();
        std::string word; std::istringstream(line) >> word;
        if (word == "dev" || word == "DEV" || (devMode && word == "9")) { devMode = true; return 9; }
        if (blank(line) && next) return next;
        int value;
        if (parseNumber(line, 0, 5, value)) return value;
        std::cout << "  " << warn("0~5 사이의 정수 하나를 입력하세요.") << "\n";
    }
}
// The practice day: one guided step at a time, then a fresh game starts.
void runTutorial() {
    practice = true;
    Game g;
    if (liveConsole()) {                     // a short tour of the screen before the first step
        tourPage = 1; status(g); readLine();
        tourPage = 0;
    }
    while (true) {
        status(g);
        const int step = guideStep(g);
        const int action = readNumberOr("  번호를 쓰고 Enter (그냥 Enter = [" + std::to_string(step) + "] 바로 진행)", 0, 5, step);
        if (action == 0) { practice = false; notice = "튜토리얼을 건너뛰었어요. 본 게임을 시작해요!"; return; }
        // Steps open in order; a later step is allowed once its turn has come.
        const bool allowed = action == step || (action == 2 && step == 3) || (action == 3 && step == 2 && totalStock(g) > 0);
        if (!allowed) { notice = "!튜토리얼에서는 지금 [" + std::to_string(step) + "]을 눌러 주세요."; continue; }
        if (prepareAction(g, action)) break;
    }
    printReport(g, g.closeDay());
    pause();
    screen("튜토리얼 완료!");
    std::cout << "  " << good("잘했어요! 이제 본 게임이에요. 돈은 20,000원으로 다시 시작해요.") << "\n";
    mocha(Mood::Cheer, "튜토리얼 완료!", {"새 메뉴는 " + key("4") + " 레시피북, 꾸미기·가격은 " + key("5") + " 더보기!", "",
          "> " + strong("Enter") + " = 본 게임 1일째"});
    pause();
    practice = false;
    notice = "본 게임 시작! 1일째예요.";
}
void play() {
    configureGameConsole();
    practice = false; notice.clear();
    if (!devMode && askTutorial()) runTutorial();
    Game game;
    while (game.day <= FinalDay) {
        morningEvent(game);
        bool opened = false;
        while (!opened) {
            status(game);
            const int action = readPrepAction(displaySettings.showHints ? guideStep(game) : 0);
            if (action == 9) { devMenu(game); morningEvent(game); continue; }
            if (action == 0) { std::cout << "  타이틀로 돌아갑니다. 진행 내용은 저장하지 않아요.\n"; return; }
            opened = prepareAction(game, action);
        }
        const auto report = game.closeDay();
        printReport(game, report);
        if (const int ending = game.ending()) {
            readNumberOr("  Enter 를 누르면 엔딩을 봐요", 0, 1, 1);
            showEnding(game, ending);
            return;
        }
        const int next = Game::nextPlayed(game.day);
        if (!readNumberOr(next > game.day + 1 ? "  1 빵 굽는 시간 (" + std::to_string(next) + "일째로) / 0 그만하기 (Enter = 1)"
                                              : "  1 다음 날로 / 0 그만하기 (Enter = 다음 날)", 0, 1, 1)) return;
        if (next > game.day + 1) {
            if (!skipDays(game, next)) { showEnding(game, 1); return; }
            continue;
        }
        game.nextDay();
        notice = std::to_string(game.day) + "일째 아침이에요. 남은 재료는 그대로, 디저트는 새로 구워야 해요.";
    }
}
void run() {
    while (true) {
        const int action = chooseTitle();
        if (action == 0) {
            std::cout << "\n  오늘도 달콤한 하루 보내세요. 또 만나요!\n";
            return;
        }
        if (action == 2) settingsMenu();
        else {
            play();
            // Keep the final report readable before returning to the title.
            pause();
        }
    }
}
} // namespace dessert

#ifndef DESSERT_TEST
int main(int argc, char** argv) {
#ifdef _WIN32
    bakery_intro::enableDpiAwareness();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    SetConsoleTitleW(L"Little Bakery");
    DWORD mode = 0;
    const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleMode(output, &mode))
        dessert::virtualTerminalEnabled = SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    bakery_audio::active = dessert::liveConsole();
    dessert::paintConsoleBackground();
    if (argc > 1 && (std::string(argv[1]) == "--intro-export" || std::string(argv[1]) == "--intro-preview")) {
        try {
            if (std::string(argv[1]) == "--intro-export") {
                int count = 0;auto wideArgs = CommandLineToArgvW(GetCommandLineW(), &count);
                if (!wideArgs || count < 3) { if(wideArgs)LocalFree(wideArgs);return 1; }
                const std::wstring directory = wideArgs[2];LocalFree(wideArgs);
                bakery_intro::exportFrames(directory);
            } else bakery_intro::show(dessert::displaySettings.showHints,
                dessert::displaySettings.clearBetweenScreens,dessert::displaySettings.titleAnimation);
            return 0;
        } catch (const std::exception& error) { std::cerr << error.what() << '\n';return 1; }
    }
    if (argc > 1 && std::string(argv[1]) == "--research-preview") {
        dessert::Game preview; preview.ingredients = {40, 40, 40, 40};
        return dessert::recipe_window::show(preview) ? 0 : 1;
    }
    if (argc > 1 && std::string(argv[1]) == "--research-export") {
        int count = 0; auto wideArgs = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!wideArgs || count < 3) { if (wideArgs) LocalFree(wideArgs); return 1; }
        const std::wstring path = wideArgs[2]; LocalFree(wideArgs);
        dessert::Game preview; preview.ingredients = {10, 8, 6, 4};
        return dessert::recipe_window::exportImage(preview, path, argc > 3 && std::string(argv[3]) == "--index") ? 0 : 1;
    }
#endif
    if (argc > 1 && std::string(argv[1]) == "--ascii-preview") {
        for (int i=0;i<dessert::MenuCount;++i) {
            std::cout << "\n  " << dessert::Recipes[i].name << "\n";
            for(const auto& row:bakery_ascii::menu(i,dessert::colorOn()))std::cout << "  " << row << '\n';
        }
        std::cout << "\n  하트 케이크\n";
        for(const auto& row:bakery_ascii::heart(dessert::colorOn()))std::cout << "  " << row << '\n';
        return 0;
    }
    for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--dev") dessert::devMode = true;
    try { dessert::run(); }
    catch (const dessert::EndOfInput&) { std::cout << "\n입력이 끝나 게임을 종료합니다. 저장하지 않습니다.\n"; }
    if (dessert::liveConsole() && dessert::virtualTerminalEnabled) std::cout << "\033[0m" << std::flush;
    bakery_audio::stop();
#ifdef _WIN32
    dessert::restoreConsoleBackground();
#endif
    return 0;
}
#endif
