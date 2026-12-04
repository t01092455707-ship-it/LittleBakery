// events.h - the story: days you play, days that pass while "빵 굽는 중…", contests, endings.
//
// 진행 순서
//   1~7일째   직접 플레이 (매일 아침 이벤트)
//   8~13일째  빵 굽는 중… (자동 영업, 아래 autoEvents 가 한 줄씩 나와요)
//   14일째    직접 플레이 (사연 주문: 하트 케이크 데코)
//   15~17일째 빵 굽는 중…
//   18~19일째 직접 플레이 (슈가킹과 최종 대결, 19일째 아침 최종 데코 대결)
//   20일째    엔딩
//
// HOW TO EDIT (개발자용 메모)
//   * dayEvents(): 직접 플레이하는 날의 아침 이벤트. 문구·선택지·비용·효과를 고쳐요.
//       story    모카가 하는 말 (줄 단위)
//       choices  [1] [2] [3] 선택지. cost 는 고르면 바로 빠지는 돈. 비어 있으면 apply 만 실행.
//       contest  데코 대결 종류 (아래 Contest). 이야기 다음에 케이크를 꾸미고 쿠키봇이 심사해요.
//   * autoEvents(): 빵 굽는 동안 지나가는 날의 한 줄 소식과 효과.
//   * 효과로 바꿀 수 있는 Game 값:
//       demandToday, menuDemandToday[m], demandSteady/steadyUntil, markupToday, discountToday,
//       priceDelta[i], fame, reputation, finalRivalDaily, finalRivalDeco, localRivalDeco,
//       staff/wage/extraCapacity, special/specialMenu/specialReward/specialRep, mysteryShopper
//   * 개발자 메뉴: 준비 화면에서 dev (또는 --dev 실행 후 9).
//
// Included from 11.cpp inside namespace dessert, after struct Game and contest.h.

enum class Contest { None, Photo, Local, Heart, Final };
struct EventChoice {
    std::string label;                         // [n] 뒤에 보이는 말
    int cost = 0;                              // 고르면 바로 내는 돈
    std::string result;                        // 고른 뒤 다음 화면 위에 뜨는 한 줄
    void (*apply)(Game&) = nullptr;
};
struct DayEvent {
    int day;
    std::string title;
    std::vector<std::string> (*story)(const Game&);
    std::vector<EventChoice> choices;          // 비어 있으면 apply 만 실행
    void (*apply)(Game&) = nullptr;
    Contest contest = Contest::None;
};
struct AutoEvent { int day; std::string text; void (*apply)(Game&) = nullptr; };
inline int clampStat(int v) { return std::clamp(v, 0, 100); }
inline std::vector<std::string> lines(std::initializer_list<std::string> l) { return l; }

constexpr int RentDayA = 6, RentDayB = 12, Rent = 5000;      // 월세 (날짜, 금액) - 12일째는 자동 영업 중
inline const char* LocalRivalName = "달빛 베이커리";
inline const char* FranchiseName = "슈가킹";

inline const std::vector<DayEvent>& dayEvents() {
    static const std::vector<DayEvent> events = {
    {1, "작은 빵집 오픈!",
        [](const Game&) { return lines({
            "드디어 LITTLE BAKERY 가 문을 열어요!",
            "1~7일째는 사장님이 직접 장사해요.",
            "그다음엔 빵 굽는 동안 며칠이 휙 지나가요.",
            "14일째와 18~19일째에 다시 사장님 차례!",
            "19일째에는 프랜차이즈 '슈가킹' 과 최종 대결!",
            "20일째에 엔딩이 나와요.",
            "돈이 바닥나서 더 구울 수 없으면 파산이에요.",
            "월세는 6일째와 12일째에 5,000원씩 나가요."}); },
        {}, [](Game& g) { g.todayNews = "개업 첫날! 목표: 19일째 슈가킹을 이기기"; }},
    {2, "단골 할머니",
        [](const Game&) { return lines({"\"매일 쿠키 사러 와도 될까요?\"", "동네 할머니가 쿠키를 아주 좋아하신대요."}); },
        {{"시식 쿠키 대접하기", 200, "할머니가 기뻐하셨어요! 평판 +3, 쿠키 손님 +1",
            [](Game& g) { g.reputation = clampStat(g.reputation + 3); g.menuDemandToday[0] += 1; g.todayNews = "할머니 단골: 쿠키 손님 +1"; }},
         {"인사만 하기", 0, "할머니가 웃으며 가셨어요.", [](Game& g) { g.todayNews = "할머니가 구경하고 가셨어요"; }}}, nullptr},
    {3, "비 오는 날",
        [](const Game&) { return lines({"아침부터 비가 주룩주룩…", "오늘은 손님이 조금 덜 올 거예요. 적게 굽는 게 좋아요."}); },
        {}, [](Game& g) { g.demandToday -= 1; g.todayNews = "비 오는 날: 모든 메뉴 손님 -1"; }},
    {4, "SNS 사진 콘테스트",
        [](const Game&) { return lines({"동네 SNS 에서 '예쁜 케이크 사진' 콘테스트가 열렸어요!",
            "케이크를 꾸미면 AI 심사위원 쿠키봇이 점수를 매겨요.",
            "60점 넘으면 사진이 퍼져서 오늘 손님 +2, 유명세 +5!"}); },
        {}, nullptr, Contest::Photo},
    {5, "재료값 상승",
        [](const Game&) { return lines({"도매 시장에 물건이 부족하대요.", "오늘만 재료값이 1.5배예요.", "어제 남은 재료를 잘 써 봐요."}); },
        {}, [](Game& g) { g.markupToday = 50; g.todayNews = "재료값 상승: 오늘 재료 1.5배"; }},
    {RentDayA, "월세 내는 날",
        [](const Game&) { return lines({"건물 주인 아저씨가 오셨어요.", "월세 5,000원을 냈어요. 돈 관리 잘 해요!"}); },
        {}, [](Game& g) { g.cash -= Rent; g.eventSpend += Rent; g.todayNews = "월세 5,000원을 냈어요"; }},
    {7, "달빛 베이커리와 데코 대결!",
        [](const Game& g) { return lines({"길 건너에 '달빛 베이커리' 가 문을 열었어요!",
            "달빛 사장님이 데코 대결을 신청했어요!",
            "주제는 '딸기 듬뿍 케이크'.",
            "달빛 케이크는 쿠키봇 " + std::to_string(g.localRivalDeco) + "점.",
            "이기면 상금 3,000원, 유명세 +10, 딸기 할인!",
            "지면 13일째까지 손님이 1명씩 줄어요."}); },
        {}, nullptr, Contest::Local},
    {14, "사연 주문: 하트 케이크",
        [](const Game&) { return lines({"빵 굽는 동안 시간이 많이 흘렀어요!",
            "\"할머니 생신이라 딸기 하트 케이크가 필요해요!\"",
            "하트에 가까울수록 쿠키봇 점수가 높아요.", "받는 돈 = 점수 x 60원"}); },
        {}, nullptr, Contest::Heart},
    {18, "슈가킹 등장! 1+1 행사",
        [](const Game& g) { return lines({"큰길에 대형 프랜차이즈 '슈가킹' 이 생겼어요!",
            "최종 대결 = 18~19일째 판매 점수",
            "         + 19일째 데코 점수의 절반",
            "판매 점수 = 판매 개수 + 이익 1,000원당 1점",
            "슈가킹은 하루 " + std::to_string(g.finalRivalDaily) + "점쯤 벌어요.",
            "오늘 슈가킹이 1+1 행사를 해요. 어떻게 할까요?"}); },
        {{"맞불 세일 (오늘 20% 할인)", 0, "우리도 세일! 손님은 지키고 값은 20% 내려요.",
            [](Game& g) { g.discountToday = 20; g.todayNews = "최종 대결 1일차 · 맞불 세일 20%"; }},
         {"우리 스타일대로", 0, "단골을 믿어요!",
            [](Game& g) {
                if (g.reputation >= 60) g.todayNews = "최종 대결 1일차 · 평판 덕분에 단골이 남았어요";
                else { g.demandToday -= 2; g.todayNews = "최종 대결 1일차 · 1+1 행사로 손님 -2"; }
            }}}, nullptr},
    {FinalDay, "최종 대결: 시그니처 케이크",
        [](const Game& g) { return lines({"드디어 마지막 영업일이에요!",
            "판매 점수  우리 " + std::to_string(g.finalScore) + "점 vs 슈가킹 " + std::to_string(g.finalRival) + "점",
            "아침에 시그니처 케이크 데코 대결!",
            "슈가킹 케이크는 쿠키봇 " + std::to_string(g.finalRivalDeco) + "점.",
            "오늘 남김없이 다 팔면 판매 점수 +10 이에요."}); },
        {}, [](Game& g) { g.mysteryShopper = true; g.todayNews = "최종 대결 2일차 · 완판하면 +10점"; }, Contest::Final},
    };
    return events;
}
inline const DayEvent* eventFor(int day) {
    for (const auto& e : dayEvents()) if (e.day == day) return &e;
    return nullptr;
}
// One line for each day that passes while baking.
inline const std::vector<AutoEvent>& autoEvents() {
    static const std::vector<AutoEvent> events = {
        {8, "달빛과의 대결 소문이 났어요", [](Game& g) { if (g.localResult > 0) g.demandToday += 1; }},
        {9, "평범하게 장사했어요", nullptr},
        {10, "동네 축제! 손님이 몰려왔어요 (+3)", [](Game& g) { g.demandToday += 3; }},
        {11, "단골손님이 친구를 데려왔어요", [](Game& g) { g.reputation = clampStat(g.reputation + 2); }},
        {RentDayB, "월세 5,000원을 냈어요", [](Game& g) { g.cash -= Rent; g.eventSpend += Rent; }},
        {13, "비가 와서 손님이 조금 적었어요 (-1)", [](Game& g) { g.demandToday -= 1; }},
        {15, "방송국 맛집 코너에 나왔어요 (유명세 +5)", [](Game& g) { g.fame = clampStat(g.fame + 5); }},
        {16, "큰길에 커다란 공사 현수막이 붙었어요", nullptr},
        {17, "'슈가킹 곧 오픈!' 소문이 돌아요", nullptr},
    };
    return events;
}
inline const AutoEvent* autoEventFor(int day) {
    for (const auto& e : autoEvents()) if (e.day == day) return &e;
    return nullptr;
}
// What a decoration contest changes (score = 쿠키봇 total, 0~100).
inline std::string applyContest(Game& g, Contest c, int score) {
    switch (c) {
    case Contest::Photo:
        if (score >= 60) { g.demandToday += 2; g.fame = clampStat(g.fame + 5); g.todayNews = "사진이 퍼졌어요: 손님 +2"; return "사진 콘테스트 성공! 오늘 손님 +2, 유명세 +5"; }
        g.fame = clampStat(g.fame + 1); g.todayNews = "사진 콘테스트 참가"; return "아쉽지만 참가상! 유명세 +1";
    case Contest::Local:
        g.localDeco = score; g.winLocal(score >= g.localRivalDeco);
        g.todayNews = g.localResult > 0 ? "데코 대결 승리!" : "데코 대결 패배…";
        return g.localResult > 0 ? "달빛에 이겼어요! 상금 3,000원, 유명세 +10, 딸기 -100원" : "아쉽게 졌어요… 13일째까지 손님 -1";
    case Contest::Heart: {
        const int reward = score * 60;
        g.cash += reward; g.eventIncome += reward; g.reputation = clampStat(g.reputation + score / 20);
        g.todayNews = "하트 케이크 전달: +" + std::to_string(reward) + "원";
        return "할머니가 감동하셨어요! " + std::to_string(reward) + "원, 평판 +" + std::to_string(score / 20);
    }
    case Contest::Final:
        g.finalDeco = score;
        return "시그니처 케이크 " + std::to_string(score) + "점! 최종 점수에 " + std::to_string(score / 2) + "점이 더해져요";
    case Contest::None: break;
    }
    return "";
}
