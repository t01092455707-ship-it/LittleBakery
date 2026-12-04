#pragma once
#include <array>
#include <string>
#include <vector>

// Each cell is a printable ASCII character, never a stretched bitmap or emoji.
namespace bakery_ascii {
using Rows=std::vector<std::string>;
inline std::string paint(const std::string& row,bool color) {
    std::string out;
    for(char c:row) {
        const char* ink="38;2;126;83;76"; char glyph=c;
        switch(c) {
        case 'b':ink="38;2;194;133;76";glyph=':';break;
        case 'd':ink="38;2;161;102;61";glyph='=';break;
        case 'c':ink="38;2;196;157;128";glyph='~';break;
        case 'p':ink="38;2;222;123;160";glyph='~';break;
        case 's':ink="1;38;2;208;72;109";glyph='@';break;
        case 'g':ink="38;2;116;158;115";glyph='+';break;
        case 'o':ink="38;2;111;74;67";glyph='o';break;
        case 'B':ink="1;38;2;123;136;194";glyph='o';break;
        case '*':ink="1;38;2;213;165;65";break;
        }
        if(color && c!=' ')out+=std::string("\033[")+ink+"m"+glyph+"\033[0m\033[48;2;255;252;246m\033[38;2;40;34;34m";
        else out+=glyph;
    }
    return out;
}
inline Rows menu(int which,bool color) {
    static const std::array<Rows,6> sprites={{
        {"       .-ddddddd-.","     .'bbobbbbobbb'.","    /bbbbbbobbbbbbb\\","   |bboobbbbbbbbobb|","   |bbbbbbobbbbbbb|","    \\bbbobbbbbobbb/","     '-dddddddddd-'","    (_____________)"},
        {"          sgs","      .---sss---.","     /ccccccccccc\\","    |ccccccccccccc|","    |bbbbbbbbbbbbb|","    |ccccccccccccc|","    |ddddddddddddd|","   (_______________)"},
        {"      sg  sg  sg","     .ss--ss--ss.","    /cccccccccccc\\","   |pppppppppppppp|","   |bbbbbbbbbbbbbb|","   |pppppppppppppp|","   |dddddddddddddd|","  (________________)"},
        {"         .-cc-.","      .-cccccccc-.","     /cccccccccccc\\","     \\bbbbbbbbbbbb/","      |/|/|/|/|/|","      |/|/|/|/|/|","       'dddddddd'","     (____________)"},
        {"        .-cccc-.","     .-cccccccccc-.","    /cccccccccccccc\\","   (dddddddddddddddd)","    \\bbbbbbbbbbbbbb/","     'dddddddddddd'","   (________________)"},
        {"      sg   sg   sg","     .ss---ss---ss.","    /cccccccccccccc\\","   (dddddddddddddddd)","    \\bbbbbbbbbbbbbb/","     'dddddddddddd'","   (________________)"}
    }};
    Rows result;
    for(const auto& r:sprites[static_cast<size_t>(which>=0&&which<6?which:1)]) result.push_back(paint(r,color));
    return result;
}
inline Rows heart(bool color) {
    Rows result;
    for(const auto& row:Rows{"      .---.   .---.","    .'ppppp'.'ppppp'.","   /ppspccpppppccpspp\\","   |ppppppp<3pppppppp|","    \\ppppppppppppppp/","     '\\ppppppppppp/'","       '\\ppppppp/'","         '\\ppp/'","           'V'","     (_____________)"})result.push_back(paint(row,color));
    return result;
}
inline Rows decorated(const std::array<std::string,3>& design,bool color) {
    Rows result={"         1   2   3   4   5",paint("      .---------------------.",color)};
    for(int row=0;row<3;++row) {
        std::string toppings;
        for(char c:design[row])toppings+=std::string(" ")+(c=='S'?'s':c=='C'?'c':c=='B'?'B':c)+"  ";
        result.push_back("  "+std::to_string(row+1)+"   |"+paint(toppings,color)+paint(" |",color));
    }
    result.push_back(paint("      |ccccccccccccccccccccc|",color));
    result.push_back(paint("      |bbbbbbbbbbbbbbbbbbbbb|",color));
    result.push_back(paint("      |ppppppppppppppppppppp|",color));
    result.push_back(paint("      'ddddddddddddddddddddd'",color));
    result.push_back(paint("     (_______________________)",color));
    return result;
}
} // namespace bakery_ascii
