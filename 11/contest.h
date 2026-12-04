// contest.h - cake decoration contests judged by "쿠키봇", the AI judge character.
//
// 쿠키봇은 게임 속 심사위원 캐릭터예요. 실제 외부 AI 서비스에 연결하지 않고,
// 아래 규칙으로 점수를 매겨요(인터넷·API 키 없이 항상 같은 결과).
//   균형   30점  왼쪽과 오른쪽이 거울처럼 같을수록
//   풍성함 30점  장식 6~10칸이 가장 좋고, 너무 비거나 꽉 차면 감점
//   다양함 15점  장식 종류가 많을수록 (크림·딸기·블루베리·별사탕)
//   주제   25점  대회마다 다른 주제에 맞을수록
// Included from 11.cpp inside namespace dessert (uses Design).

enum class Theme { Photo, Strawberry, Heart, Signature };
struct ThemeInfo { const char* title; const char* hint; };
inline ThemeInfo themeInfo(Theme t) {
    switch (t) {
    case Theme::Photo: return {"사진발 받는 케이크", "가운데 세로줄을 꾸미고 양쪽을 똑같이!"};
    case Theme::Strawberry: return {"딸기 듬뿍 케이크", "딸기(S)를 5개 이상 올려요"};
    case Theme::Heart: return {"하트 케이크", "딸기로 하트 모양:  .S.S. / SSSSS / ..S.."};
    case Theme::Signature: return {"우리 가게 시그니처", "세 가지 이상 장식 + 좌우 대칭"};
    }
    return {"", ""};
}
inline bool decoCell(char c) { return c == 'C' || c == 'S' || c == 'B' || c == '*'; }
inline bool validDeco(const Design& d) {
    for (const auto& row : d) {
        if (row.size() != 5) return false;
        for (char c : row) if (c != '.' && !decoCell(c)) return false;
    }
    return true;
}
struct Judgement {
    int balance = 0, richness = 0, variety = 0, theme = 0;
    int total() const { return balance + richness + variety + theme; }
    std::vector<std::string> comments;
};
inline Judgement judgeCake(const Design& d, Theme t) {
    Judgement j;
    if (!validDeco(d)) { j.comments.push_back("삐빅! 알 수 없는 장식이에요."); return j; }
    int filled = 0, mirrored = 0, pairs = 0, count[128] = {};
    for (const auto& row : d) {
        for (char c : row) if (decoCell(c)) { ++filled; ++count[static_cast<int>(c)]; }
        for (int col = 0; col < 2; ++col) {
            if (row[col] == '.' && row[4 - col] == '.') continue;
            ++pairs; if (row[col] == row[4 - col]) ++mirrored;
        }
    }
    const int kinds = (count['C'] > 0) + (count['S'] > 0) + (count['B'] > 0) + (count['*'] > 0);
    if (!filled) { j.comments.push_back("삐빅… 케이크가 텅 비었어요."); return j; }
    j.balance = pairs ? 30 * mirrored / pairs : 30;
    j.richness = filled >= 6 && filled <= 10 ? 30 : filled < 6 ? filled * 5 : std::max(10, 30 - (filled - 10) * 5);
    j.variety = std::min(15, kinds * 5);
    switch (t) {
    case Theme::Photo: {
        int centre = 0;
        for (const auto& row : d) if (decoCell(row[2])) ++centre;
        j.theme = centre * 5 + (j.balance == 30 ? 10 : 0);
        break;
    }
    case Theme::Strawberry: j.theme = std::min(25, count['S'] * 5); break;
    case Theme::Heart: {
        static const Design heart = {".S.S.", "SSSSS", "..S.."};
        int same = 0;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 5; ++c) if ((heart[r][c] == 'S') == (d[r][c] == 'S')) ++same;
        j.theme = std::max(0, (same - 5) * 25 / 10);          // 15 cells: 5 free, then 2.5 points each
        break;
    }
    case Theme::Signature: j.theme = (kinds >= 3 ? 15 : kinds * 4) + (j.balance == 30 ? 10 : 0); break;
    }
    j.theme = std::clamp(j.theme, 0, 25);
    j.comments.push_back(j.balance >= 25 ? "좌우가 거울처럼 반듯해요!" : j.balance >= 15 ? "조금만 더 대칭이면 좋겠어요." : "한쪽으로 기울어 보여요.");
    j.comments.push_back(j.richness == 30 ? "장식 양이 딱 좋아요." : filled < 6 ? "조금 허전해요. 장식을 더 올려 봐요." : "너무 빽빽해요!");
    j.comments.push_back(kinds >= 3 ? "색이 알록달록 예뻐요." : "다른 장식도 섞어 보면 어때요?");
    j.comments.push_back(j.theme >= 20 ? std::string("주제 '") + themeInfo(t).title + "' 에 딱 맞아요!" : std::string("주제 힌트: ") + themeInfo(t).hint);
    return j;
}
