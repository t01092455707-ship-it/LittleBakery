#define DESSERT_TEST
#include "../11/11.cpp"
#include <filesystem>
#include <fstream>

void require(bool ok,const char* why) { if(!ok)throw std::runtime_error(why); }
unsigned little32(const std::vector<unsigned char>& v,size_t p) {
    return unsigned(v[p])|(unsigned(v[p+1])<<8)|(unsigned(v[p+2])<<16)|(unsigned(v[p+3])<<24);
}
int main(int argc,char** argv) {
    try {
        const auto folder=std::filesystem::path(argc>1?argv[1]:"build/ascii-audio-preview");
        std::filesystem::create_directories(folder);
        const std::array<const char*,7> names={"select","purchase","bake","unlock","clear","error","ending"};
        for(size_t i=0;i<names.size();++i) {
            auto wav=bakery_audio::synthesize(static_cast<bakery_audio::Cue>(i));
            require(wav.size()>44,"empty PCM sound");
            require(std::string(wav.begin(),wav.begin()+4)=="RIFF" && std::string(wav.begin()+8,wav.begin()+12)=="WAVE","invalid WAV header");
            require(little32(wav,4)+8==wav.size() && little32(wav,40)+44==wav.size(),"invalid WAV size");
            require(little32(wav,24)==22050 && wav[22]==1 && wav[34]==16,"invalid PCM format");
            require(wav.size()<44+22050*2,"sound longer than a second");
            int peak=0;
            for(size_t p=44;p+1<wav.size();p+=2) {
                auto sample=static_cast<std::int16_t>(unsigned(wav[p])|(unsigned(wav[p+1])<<8));
                peak=std::max(peak,std::abs(int(sample)));
            }
            require(peak>100 && peak<10000,"silent or excessively loud sound");
            std::ofstream f(folder/(std::string(names[i])+".wav"),std::ios::binary);f.write(reinterpret_cast<const char*>(wav.data()),wav.size());
        }
        for(int i=0;i<6;++i) {
            const auto plain=bakery_ascii::menu(i,false), color=bakery_ascii::menu(i,true);
            require(!plain.empty()&&plain.size()==color.size(),"missing sprite");
            for(const auto& row:plain)for(unsigned char c:row)require(c>=32&&c<=126,"non-ASCII sprite cell");
            std::ofstream art(folder/("menu-"+std::to_string(i)+".ansi"),std::ios::binary);
            for(const auto& row:color)art<<row<<'\n';
        }
        std::ofstream heart(folder/"heart.ansi",std::ios::binary);
        for(const auto& row:bakery_ascii::heart(true))heart<<row<<'\n';
        const dessert::Design d={".S.S.","SSSSS","C.S.C"};
        const auto before=dessert::judgeCake(d,dessert::Theme::Heart).total();
        const auto decorated=bakery_ascii::decorated(d,true);
        require(decorated.size()==10 && before==95,"decoration presentation changed scoring");
        std::ostringstream judged;
        auto old=std::cout.rdbuf(judged.rdbuf());
        const int shownScore=dessert::judgeShow(d,dessert::Theme::Heart,"",0);
        std::cout.rdbuf(old);
        const auto shown=judged.str();
        require(shownScore==95 && shown.find("<3")!=std::string::npos,"heart judging screen missing cake or score");
        require(std::count(shown.begin(),shown.end(),'\n')<=30,"judging screen taller than the console");
#ifdef _WIN32
        bool hints=true,clean=true,motion=false;
        bakery_intro::App intro(hints,clean,motion);intro.settings=true;
        require(intro.count()==6,"sound toggle missing from title settings");
        intro.activate(3);require(!bakery_audio::enabled,"title sound toggle failed");
        intro.activate(4);require(bakery_audio::enabled,"title settings reset did not restore sound");
#endif
        bakery_audio::setEnabled(false); require(!bakery_audio::enabled,"mute setting failed");
        bakery_audio::play(bakery_audio::Cue::Clear); // inactive/muted must not play or fail.
        bakery_audio::setEnabled(true);
#ifdef _WIN32
        if(argc>2 && std::string(argv[2])=="--play") {
            const auto wave=bakery_audio::synthesize(bakery_audio::Cue::Clear);
            const auto start=GetTickCount64();
            require(PlaySoundW(reinterpret_cast<LPCWSTR>(wave.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT)!=FALSE,"Windows could not start sound playback");
            require(GetTickCount64()-start<250,"audio blocked the game thread");
            Sleep(450);PlaySoundW(nullptr,nullptr,0);
            std::cout<<"PASS: Windows asynchronous sound playback.\n";
        }
#endif
        std::cout<<"PASS: 7 WAV cues, 6 ASCII desserts, heart cake, scoring unchanged, mute.\n";
        return 0;
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
