#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#endif

namespace bakery_audio {
enum class Cue { Select, Purchase, Bake, Unlock, Clear, Error, Ending, Count };
inline bool enabled = true;
inline bool active = false; // Only an interactive game enables playback; tests stay silent.
struct Note { double hz; int ms; };
inline std::vector<unsigned char> synthesize(Cue cue) {
    std::vector<Note> notes;
    switch (cue) {
    case Cue::Select: notes={{880,35}}; break;
    case Cue::Purchase: notes={{1046.5,65},{1318.5,100}}; break;
    case Cue::Bake: notes={{523.25,65},{659.25,65},{783.99,130}}; break;
    case Cue::Unlock: notes={{659.25,80},{783.99,80},{1046.5,180}}; break;
    case Cue::Clear: notes={{783.99,75},{987.77,75},{1174.66,75},{1567.98,180}}; break;
    case Cue::Error: notes={{392,65},{329.63,100}}; break;
    case Cue::Ending: notes={{523.25,90},{659.25,90},{783.99,100},{1046.5,260}}; break;
    default: return {};
    }
    constexpr int rate=22050;
    std::vector<std::int16_t> pcm;
    for (const auto& note : notes) {
        const int count=rate*note.ms/1000;
        for(int i=0;i<count;++i) {
            const double t=double(i)/rate, duration=double(count)/rate;
            const double envelope=std::min(1.0,t/.006)*std::min(1.0,(duration-t)/.025)*std::exp(-2.0*t/duration);
            const double phase=6.283185307179586*note.hz*t;
            pcm.push_back(static_cast<std::int16_t>(5200*envelope*(std::sin(phase)+.18*std::sin(phase*2))));
        }
    }
    std::vector<unsigned char> wav;
    auto word=[&](unsigned v,int bytes){for(int i=0;i<bytes;++i)wav.push_back(static_cast<unsigned char>(v>>(i*8)));};
    auto tag=[&](const char* p){for(int i=0;i<4;++i)wav.push_back(static_cast<unsigned char>(p[i]));};
    const auto size=static_cast<unsigned>(pcm.size()*2);
    tag("RIFF");word(36+size,4);tag("WAVE");tag("fmt ");word(16,4);word(1,2);word(1,2);
    word(rate,4);word(rate*2,4);word(2,2);word(16,2);tag("data");word(size,4);
    for(auto sample:pcm)word(static_cast<std::uint16_t>(sample),2);
    return wav;
}
inline void stop() {
#ifdef _WIN32
    if(active) PlaySoundW(nullptr,nullptr,0);
#endif
}
inline void setEnabled(bool value) { enabled=value; if(!enabled)stop(); }
inline void play(Cue cue) {
#ifdef _WIN32
    if(!active || !enabled) return;
    // Immutable process-lifetime buffers are required for SND_MEMORY | SND_ASYNC.
    static const auto bank=[] {
        std::array<std::vector<unsigned char>,static_cast<size_t>(Cue::Count)> sounds;
        for(size_t i=0;i<sounds.size();++i)sounds[i]=synthesize(static_cast<Cue>(i));
        return sounds;
    }();
    const auto index=static_cast<size_t>(cue);
    if(index>=bank.size())return;
    // A quiet navigation click must not cut off an unlock or victory jingle.
    PlaySoundW(reinterpret_cast<LPCWSTR>(bank[index].data()),nullptr,
        SND_MEMORY|SND_ASYNC|SND_NODEFAULT|(cue==Cue::Select?SND_NOSTOP:0));
#else
    (void)cue;
#endif
}
} // namespace bakery_audio
