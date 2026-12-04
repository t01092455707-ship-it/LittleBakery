#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <vector>

// The big "LITTLE BAKERY" letters (also used by the intro window) and the plain text
// title shown only when the intro window cannot open.
namespace bakery_menu {
using Lines=std::vector<std::string>;
inline int textWidth(const std::string& text) {
    int width=0;
    for(size_t i=0;i<text.size();) {
        const auto c=static_cast<unsigned char>(text[i]);
        if(c<128){++width;++i;}else{width+=2;i+=c<224?2:c<240?3:4;}
    }
    return width;
}
inline std::string centered(const std::string& text,int width) {
    const int left=std::max(0,(width-textWidth(text))/2);
    return std::string(left,' ')+text+std::string(std::max(0,width-left-textWidth(text)),' ');
}
inline Lines logo() {
    const std::array<std::string,5> L={"#    ","#    ","#    ","#    ","#####"};
    const std::array<std::string,5> I={"#####","  #  ","  #  ","  #  ","#####"};
    const std::array<std::string,5> T={"#####","  #  ","  #  ","  #  ","  #  "};
    const std::array<std::string,5> E={"#####","#    ","#### ","#    ","#####"};
    const std::array<std::string,5> B={"#### ","#   #","#### ","#   #","#### "};
    const std::array<std::string,5> A={" ### ","#   #","#####","#   #","#   #"};
    const std::array<std::string,5> K={"#   #","#  # ","###  ","#  # ","#   #"};
    const std::array<std::string,5> R={"#### ","#   #","#### ","#  # ","#   #"};
    const std::array<std::string,5> Y={"#   #"," # # ","  #  ","  #  ","  #  "};
    Lines result(5);
    for(char c:std::string("LITTLE BAKERY")) {
        if(c==' '){for(auto& row:result)row+="   ";continue;}
        const auto& glyph=c=='L'?L:c=='I'?I:c=='T'?T:c=='E'?E:c=='B'?B:c=='A'?A:c=='K'?K:c=='R'?R:Y;
        for(int row=0;row<5;++row)result[row]+=glyph[row]+' ';
    }
    return result;
}
// Text-only storefront for consoles where the intro window cannot open.
inline const Lines& miniShop() {
    static const Lines art={
        R"(                      .--.  )",
        R"(    __________________|##|_ )",
        R"(   /_|__|__ .-. _|__|_|##|_\ )",
        R"(  /|__|__|_ |#| __|__|__|__|\ )",
        R"( /_|__|__|__|_|_|__|__|__|__|\)",
        R"( |  .--.     .--.     .--.   |)",
        R"( |  |++|     |++|     |++|   |)",
        R"( | [*@*@]   [*@*@]   [*@*@]  |)",
        R"(%@%%*%@%%%*@%%%@%*%%@%%%*%@%%@%)",
        R"( |~ L I T T L E  B A K E R Y~|)",
        R"(/\/\/\/\/\/\/\/\/\/\/\/\/\/\/\/)",
        R"( | .------. .----. .------.  |)",
        R"( | |o(@)o@| |OPEN| |@o(=)o|  |)",
        R"( | |_@__o_| |   o| |_o__@_|  |)",
        R"( |_|______|_|____|_|______|__|)",
        R"([__|__|__|__|__|__|__|__|__|__])",
    };
    return art;
}
// Logo, storefront on the left and the three buttons on the right (80 columns).
inline Lines content() {
    constexpr int width=80,paneX=45,paneWidth=32,buttonWidth=30;
    Lines out;
    for(const auto& row:logo())out.push_back(centered(row,width));
    out.push_back(centered("작은 빵집에서 시작하는 달콤한 20일",width));
    out.push_back("");
    Lines left(20),right(20);
    const auto& shop=miniShop();
    for(size_t y=0;y<shop.size();++y)left[y+2]="    "+shop[y];
    const std::array<std::string,3> labels={"[1]  플레이","[2]  설정","[0]  나가기"};
    for(int i=0;i<3;++i) {
        const int y=2+i*5;
        const std::string border="+"+std::string(buttonWidth-2,'-')+"+";
        right[y]=right[y+2]=centered(border,paneWidth);
        right[y+1]=centered("|"+centered(labels[i],buttonWidth-2)+"|",paneWidth);
    }
    for(int y=0;y<20;++y)
        out.push_back(left[y]+std::string(std::max(0,paneX-textWidth(left[y])),' ')+right[y]);
    out.push_back("");
    out.push_back(centered("번호를 쓰고 Enter",width));
    return out;
}
} // namespace bakery_menu
