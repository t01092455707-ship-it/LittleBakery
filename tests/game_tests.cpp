#define DESSERT_TEST
#include "../11/11.cpp"

int checks = 0;
void check(bool value, const char* message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
int main() {
    using namespace dessert;
    try {
        Game g;
        check(!g.produce(0, 1), "production without ingredients");
        check(g.cash == 20000 && g.produced == 0, "failed production changed state");
        check(!g.buy(0, 0) && !g.buy(3, 99) && !g.buy(-1, 2), "invalid purchase");
        check(g.cash == 20000, "failed purchase charged money");
        check(g.buy(0, 20) && g.buy(1, 12) && g.buy(2, 6) && g.buy(3, 4), "buy");
        check(g.produce(0, 6) && g.produce(1, 4), "production");
        const auto before = g.ingredients;
        check(!g.produce(1, 9) && g.ingredients == before, "capacity atomicity");
        check(!g.produce(2, 1), "locked recipe");
        check(!g.decorate({".....", ".....", "....."}, 1), "empty decoration");
        check(!g.decorate({"S", ".....", "....."}, 1), "invalid design size");
        const Design design = {"..S..", "..C..", "....."};
        check(evaluate(design).score == 80 && evaluate(design).bonus == 400, "evaluation rule");
        check(!g.decorate(design, 5) && g.ingredients == before, "failed decoration changed inventory");
        check(g.decorate(design, 2) && !g.decorate(design, 1), "decoration repeated");
        check(g.ingredients[2] == before[2] - 2 && g.ingredients[3] == before[3] - 2, "decoration cost");
        g.orderAccepted = true;
        const auto r = g.closeDay();
        check(r.delivered && r.orderRevenue == 3600 && r.sold == 10 && r.waste == 0, "order inventory duplicated");
        check(r.revenue == 11800 && r.fameChange == 2, "sale or decoration revenue");
        check(r.closingCash == r.openingCash + r.profit(), "cash reconciliation");
        check(r.purchases == 5600, "expense reporting");
        const auto carried = g.ingredients;
        g.nextDay();
        check(g.day == 2 && g.stock[1] == 0 && g.ingredients == carried && !g.unlocked[2]
            && g.decorated == 0 && g.purchases == 0 && !g.orderAccepted, "next day reset");
        Game failed;
        failed.orderAccepted = true;
        const auto failure = failed.closeDay();
        check(!failure.delivered && failure.revenue == 0 && failure.reputationChange == -3, "order failure");
        Game overpriced;
        overpriced.ingredients = {10, 10, 0, 0};
        check(overpriced.produce(0, 3), "cookie production");
        overpriced.prices[0] = 5000;
        const auto waste = overpriced.closeDay();
        check(waste.sold == 0 && waste.waste == 3, "price demand or disposal");
        Game broke;
        broke.cash = 0; broke.ingredients = {1, 1, 0, 0};
        check(broke.canContinue(), "zero cash with usable ingredients");
        broke.ingredients[0] = 0;
        check(!broke.canContinue(), "bankruptcy condition");
        Game campaign;
        Game research;
        research.ingredients = {99, 99, 99, 99};
        const auto originalResearchIngredients = research.ingredients;
        check(research.research({8, 8, 8, 8}).status == ResearchStatus::Unknown
            && research.ingredients == originalResearchIngredients, "unknown mix consumes nothing");
        check(research.research({-1, 0, 0, 0}).status == ResearchStatus::Invalid, "invalid mix");
        for (int i = 2; i < MenuCount; ++i) {
            for (int j = 0; j < i; ++j) check(Recipes[i].needs != Recipes[j].needs, "recipe collision");
            check(!research.produce(i, 1), "locked recipe can be produced");
            const auto previous = research.ingredients;
            const auto discovery = research.research(Recipes[i].needs);
            check(discovery.status == ResearchStatus::Unlocked && discovery.menu == i
                && research.unlocked[i] && research.stock[i] == 1, "recipe discovery");
            for (int ingredient = 0; ingredient < 4; ++ingredient)
                check(research.ingredients[ingredient] == previous[ingredient] - Recipes[i].needs[ingredient], "prototype cost");
            const auto after = research.ingredients;
            check(research.research(Recipes[i].needs).status == ResearchStatus::Known
                && research.ingredients == after && research.stock[i] == 1, "repeat discovery consumes nothing");
            check(research.produce(i, 1), "unlocked recipe production");
        }
        check(research.produced == 2 * (MenuCount - 2) && research.cash == 20000, "prototype capacity and cash");
        const auto researchReport = research.closeDay();
        check(researchReport.sold == 2 * (MenuCount - 2) && researchReport.revenue > 0
            && researchReport.closingCash == researchReport.openingCash + researchReport.profit(), "all recipes sell");
        research.nextDay();
        check(std::count(research.unlocked.begin(), research.unlocked.end(), true) == MenuCount
            && research.stock[MenuCount - 1] == 0, "recipe unlock persists across days");
        Game noResearchStock;
        check(noResearchStock.research(Recipes[2].needs).status == ResearchStatus::Insufficient
            && !noResearchStock.unlocked[2], "research shortage");
        noResearchStock.ingredients = {10, 10, 10, 10}; noResearchStock.produced = 18;
        check(noResearchStock.research(Recipes[2].needs).status == ResearchStatus::Capacity
            && noResearchStock.ingredients[0] == 10, "research capacity");
#ifdef _WIN32
        // Exercise our own hidden native controls, without driving the user's desktop.
        Game bookGame; bookGame.ingredients = {99, 99, 99, 99};
        {
            recipe_window::Window book(bookGame);
            check(book.open(false), "recipe book native controls");
            check(!(GetWindowLongPtrW(book.tabs[0], GWL_STYLE) & WS_VISIBLE), "catalog hidden on recipe page");
            SendMessageW(book.handle, WM_COMMAND, recipe_window::IndexButton, 0);
            check(book.catalog && (GetWindowLongPtrW(book.tabs[0], GWL_STYLE) & WS_VISIBLE)
                && !(GetWindowLongPtrW(GetDlgItem(book.handle, recipe_window::MakeButton), GWL_STYLE) & WS_VISIBLE),
                "catalog separates make button");
            SendMessageW(book.handle, WM_COMMAND, recipe_window::NextButton, 0);
            check(book.selected == 3 && !book.catalog, "next recipe navigation");
            SendMessageW(book.handle, WM_COMMAND, recipe_window::PrevButton, 0);
            check(book.selected == 2, "previous recipe navigation");
            for (int i = 2; i < MenuCount; ++i) {
                SendMessageW(book.handle, WM_COMMAND, recipe_window::CardButton + i, 0);
                check(book.selected == i && IsWindowEnabled(GetDlgItem(book.handle, recipe_window::MakeButton)), "card opens recipe");
                SendMessageW(book.handle, WM_COMMAND, recipe_window::MakeButton, 0);
                check(bookGame.unlocked[i] && bookGame.stock[i] == 1 && book.selected == i, "book unlock button");
                check(!IsWindowEnabled(GetDlgItem(book.handle, recipe_window::MakeButton)), "unlocked recipe disables button");
            }
            const auto used = bookGame.ingredients;
            SendMessageW(book.handle, WM_COMMAND, recipe_window::MakeButton, 0);
            check(bookGame.ingredients == used && bookGame.stock[MenuCount - 1] == 1, "book duplicate protection");
            check(bookGame.cash == 20000 && bookGame.produced == MenuCount - 2, "book cash and production");
        }
        Game poorBook;
        {
            recipe_window::Window book(poorBook);
            check(book.open(false), "second recipe book");
            SendMessageW(book.handle, WM_COMMAND, recipe_window::MakeButton, 0);
            check(!poorBook.unlocked[2] && poorBook.ingredients == std::array<int, 4>{0, 0, 0, 0}
                && book.message.find(L"부족") != std::wstring::npos, "book shortage keeps ingredients");
        }
#endif
        Game basket;
        check(basket.buyBasket({20, 12, 6, 4}), "batch purchase");
        check(basket.cash == 14400 && basket.purchases == 5600
            && basket.ingredients == std::array<int, 4>{20, 12, 6, 4}, "batch quantities and cost");
        check(!basket.buyBasket({0, 0, 0, 0}) && !basket.buyBasket({1, -1, 0, 0})
            && !basket.buyBasket({100, 0, 0, 0}), "invalid batch quantities");
        check(!basket.buyBasket({99, 99, 99, 99}) && basket.cash == 14400
            && basket.ingredients == std::array<int, 4>{20, 12, 6, 4}, "batch failure atomicity");
        check(basket.buyBasket({0, 1, 0, 2}) && basket.cash == 13700
            && basket.ingredients[1] == 13 && basket.ingredients[3] == 6, "sparse batch purchase");
        Game quick;
        check(prepareQuickDay(quick, true), "quick preparation");
        check(quick.cash == 15800 && quick.stock[0] == 6 && quick.stock[1] == 4
            && quick.decorated == 2 && quick.orderAccepted, "quick stock and cost");
        check(!prepareQuickDay(quick, false), "quick preparation duplicated");
        const auto quickReport = quick.closeDay();
        check(quickReport.revenue == 11800 && quickReport.closingCash == 27100, "quick settlement");
        Game poor;
        poor.cash = 3000;
        check(!prepareQuickDay(poor, true) && poor.cash == 3000 && poor.ingredients[0] == 0
            && poor.stock[0] == 0, "quick failure atomicity");
        Game reusable;
        reusable.ingredients = {14, 10, 6, 2};
        check(prepareQuickDay(reusable, true) && reusable.cash == 20000, "quick reuses ingredients");
        for (int day = 1; day <= TotalDays; ++day) {
            check(campaign.day == day, "campaign day");
            check(campaign.buy(0, 7) && campaign.buy(1, 7) && campaign.produce(0, 7), "campaign production");
            const auto daily = campaign.closeDay();
            check(daily.closingCash == daily.openingCash + daily.profit(), "campaign accounting");
            check(campaign.canContinue(), "campaign unexpectedly bankrupt");
            if (day != TotalDays) campaign.nextDay();
        }

        // ---- events, contests, skipped days and endings ----------------------------------
        for (int day = 1; day <= FinalDay; ++day) {
            const DayEvent* e = eventFor(day);
            check(Game::played(day) == (e != nullptr), "an event on every played day only");
            if (!e) { check(autoEventFor(day) || day == 20, "skipped days have a line"); continue; }
            bool freeChoice = e->choices.empty();
            for (const auto& c : e->choices) if (c.cost == 0) freeChoice = true;
            check(freeChoice, "event always has a free way out");
        }
        check(Game::nextPlayed(7) == 14 && Game::nextPlayed(14) == 18 && Game::nextPlayed(18) == 19 && Game::nextPlayed(3) == 4, "played days");
        Game rainy; rainy.day = 3; eventFor(3)->apply(rainy);
        check(rainy.demand(0) == Game().demand(0) - 1 && !rainy.todayNews.empty(), "rain lowers demand");
        Game pricey; pricey.day = 5; eventFor(5)->apply(pricey);
        check(pricey.buy(0, 10) && pricey.cash == 20000 - 1500, "markup raises ingredient price");
        pricey.nextDay();
        check(pricey.ingredientPrice(0) == 100, "markup lasts one day");
        Game renter; renter.day = RentDayA; eventFor(RentDayA)->apply(renter);
        const auto rentDay = renter.closeDay();
        check(renter.cash == 20000 - Rent - OperatingCost && rentDay.closingCash == rentDay.openingCash + rentDay.profit(), "rent accounting");
        Game costly; costly.cash = 500;
        check(!costly.spend(1000) && costly.cash == 500 && costly.spend(500) && costly.cash == 0, "event payment");
        // 쿠키봇 judge.
        check(judgeCake({".....", ".....", "....."}, Theme::Photo).total() == 0, "empty cake scores 0");
        check(!validDeco({"..X..", ".....", "....."}) && judgeCake({"..X..", ".....", "....."}, Theme::Photo).total() == 0, "unknown decoration");
        const auto heart = judgeCake({".S.S.", "SSSSS", "..S.."}, Theme::Heart);
        check(heart.theme == 25 && heart.balance == 30 && heart.total() <= 100, "heart template");
        const auto lopsided = judgeCake({"SS...", "SS...", "....."}, Theme::Heart);
        check(lopsided.total() < heart.total() && lopsided.balance == 0, "lopsided cake scores lower");
        const auto signature = judgeCake({"*.C.*", "BSSSB", ".CSC."}, Theme::Signature);
        check(signature.total() >= 85 && signature.variety == 15, "signature cake");
        for (const Design& d : {Design{"CCCCC", "CCCCC", "CCCCC"}, Design{"S....", ".....", "....."}, Design{"*B*B*", "SCSCS", "BSBSB"}})
            for (int t = 0; t < 4; ++t) { const int v = judgeCake(d, static_cast<Theme>(t)).total(); check(v >= 0 && v <= 100, "judge range"); }
        // Contest effects.
        Game photo; const int before0 = photo.demand(0);
        check(applyContest(photo, Contest::Photo, 70).size() && photo.demand(0) >= before0 + 2 && photo.fame == 5, "photo contest");
        Game local; applyContest(local, Contest::Local, 80);
        const auto localDay = local.closeDay();
        check(local.localResult == 1 && localDay.eventIncome == 3000 && local.ingredientPrice(3, false) == 200
            && localDay.closingCash == localDay.openingCash + localDay.profit(), "local contest win");
        Game localLost; applyContest(localLost, Contest::Local, 10);
        check(localLost.localResult == -1 && localLost.demandSteady == -1 && localLost.steadyUntil == 13, "local contest loss");
        Game order; order.day = 14; applyContest(order, Contest::Heart, 90);
        const auto orderDay = order.closeDay();
        check(orderDay.eventIncome == 5400 && orderDay.closingCash == orderDay.openingCash + orderDay.profit(), "heart order reward");
        Game finale; finale.day = FinalDay; applyContest(finale, Contest::Final, 80);
        check(finale.finalDeco == 80 && finale.finalTotal() == 40, "final decoration counts half");
        // Skipped days: the shop bakes and sells by itself, money stays consistent.
        Game pantry; pantry.cash = 0; pantry.ingredients = {3, 2, 1, 0};
        pantry.autoBake();
        check(pantry.stock[0] == 1 && pantry.stock[1] == 1 && pantry.purchases == 0,
            "auto bake uses stock with no cash");
        Game budget; budget.cash = 350; budget.ingredients = {1, 0, 0, 0};
        budget.autoBake();
        check(budget.stock[0] == 2 && budget.stock[1] == 0 && budget.purchases == 300 && budget.cash == 50,
            "auto bake retries smaller batches without charging for failed purchases");
        Game skip; skip.day = 7;
        for (int d = 8; d < 14; ++d) {
            skip.nextDay();
            if (const AutoEvent* e = autoEventFor(d)) if (e->apply) e->apply(skip);
            skip.autoBake();
            check(skip.produced > 0 && skip.produced <= skip.capacity(), "auto bake");
            const auto r = skip.closeDay();
            check(r.closingCash == r.openingCash + r.profit(), "auto day accounting");
        }
        check(skip.cash > 20000 - 2 * Rent, "auto days earn money");
        // Endings.
        Game broke2; broke2.cash = 50;
        check(broke2.ending() == 1, "bankrupt ending");
        Game debt; debt.cash = -100; debt.ingredients = {10, 10, 10, 10};
        check(debt.ending() == 1, "debt ends the game");
        Game survivor; survivor.ingredients = {1, 1, 0, 0}; survivor.cash = 0;
        check(survivor.ending() == 0, "zero cash with ingredients is not bankrupt");
        Game last; last.day = FinalDay; last.finalScore = 60; last.finalDeco = 80; last.finalRival = 54;
        check(last.finalTotal() == 100 && last.rivalTotal() == 90 && last.ending() == 2, "franchise ending");
        last.finalDeco = 0;
        check(last.ending() == 3, "neighbourhood ending");
        check(Game().ending() == 0 && [] { Game g; g.day = 18; return g.ending(); }() == 0, "no ending before the final day");
        // A whole run: played days by hand (bake to demand), skipped days automatically.
        for (int deco : {20, 95}) {
            Game run;
            int end = 0;
            while (!end) {
                if (const DayEvent* e = eventFor(run.day)) {
                    if (!e->choices.empty()) { const auto& c = e->choices.back(); run.spend(c.cost); c.apply(run); }
                    else if (e->apply) e->apply(run);
                    if (e->contest != Contest::None) applyContest(run, e->contest, deco);
                }
                run.autoBake();
                const auto day = run.closeDay();
                check(day.closingCash == day.openingCash + day.profit(), "run accounting");
                end = run.ending();
                if (end) break;
                const int next = Game::nextPlayed(run.day);
                while (run.day + 1 < next && !end) {
                    run.nextDay();
                    if (const AutoEvent* e = autoEventFor(run.day)) if (e->apply) e->apply(run);
                    run.autoBake(); run.closeDay();
                    if (run.ending() == 1) end = 1;
                }
                if (!end) run.nextDay();
            }
            check(end == 1 || run.day == FinalDay, "run ends on the final day");
            check(deco < 50 ? end != 2 || run.finalScore > run.rivalTotal() : end >= 1, "decoration matters");
        }
        std::cout << "PASS: " << checks << " checks (inventory, cash, decoration, orders, events, contests, endings)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n'; return 1;
    }
}
