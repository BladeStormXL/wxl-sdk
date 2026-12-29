// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-held-sounds-check.exe: wxl::HeldSounds over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/HeldSounds.hpp"

#include <cstdio>
#include <cstring>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int           g_answer = WXL_OK;
    WXL_SoundPlay g_asked  = {};
    std::string   g_said;
    HeldSound     g_heard;
    void(__cdecl* g_told)(void*, WXL_HeldSound) = nullptr;

    int __cdecl Play(const WXL_SoundPlay* what, WXL_HeldSound* sound)
    { return g_asked = *what, *sound = g_answer == WXL_OK ? 9 : 0, g_answer; }
    int __cdecl Stop(WXL_HeldSound sound, float fade)
    { return g_said = "stop " + std::to_string(sound) + " " + std::to_string(int(fade * 10)), g_answer; }
    int __cdecl Playing(WXL_HeldSound sound) { return sound == 9; }
    int __cdecl SetVolume(WXL_HeldSound sound, float volume)
    {
        return g_said = "volume " + std::to_string(sound) + " " + std::to_string(int(volume * 10)), g_answer;
    }
    int __cdecl       OnEnded(void(__cdecl* fn)(void*, WXL_HeldSound), void*) { return g_told = fn, g_answer; }
    WXL_HeldSoundsApi g_sounds = { sizeof(WXL_HeldSoundsApi), WXL_HELD_SOUNDS_API_VERSION, &Play, &Stop, &Playing, &SetVolume, &OnEnded };

    template <class T>
    Error Code(const Result<T>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    const auto note = [](HeldSound sound) { g_heard = sound; };

    // Absent, as on a client without it.
    Service<HeldSounds> sounds;
    const HeldSounds    none;
    const HeldSound     empty;
    CHECK(!sounds && !none && !none.Table() && Code(none.Play(SoundToPlay("a.ogg"))) == Error::Unsupported &&
          Code(none.OnEnded(note)) == Error::Unsupported);
    CHECK(!empty && !empty.Id() && Code(empty.Stop()) == Error::Denied && Code(empty.SetVolume(1)) == Error::Denied);

    fake::g_services.push_back({ WXL_HELD_SOUNDS_API_NAME, WXL_HELD_SOUNDS_API_VERSION, &g_sounds });
    CHECK(sounds && sounds->Table() == &g_sounds);
    auto wind = sounds->Play(SoundToPlay("wind.ogg").Loop().On(WXL_SOUND_CHANNEL_AMBIENCE).Volume(0.5f).FadeIn(2));
    CHECK(wind && wind->Id() == 9 && wind->Playing() && g_asked.structSize == sizeof g_asked && !std::strcmp(g_asked.file, "wind.ogg") &&
          !g_asked.fileId && g_asked.channel == WXL_SOUND_CHANNEL_AMBIENCE && g_asked.flags == WXL_SOUND_PLAY_LOOP &&
          g_asked.volume == 0.5f && g_asked.fadeIn == 2);
    CHECK(sounds->Play(SoundToPlay(567u)) && !g_asked.file && g_asked.fileId == 567 && g_asked.channel == WXL_SOUND_CHANNEL_EFFECTS &&
          !g_asked.flags && g_asked.volume == 1 && g_asked.fadeIn == 0);
    CHECK(wind->Stop() && g_said == "stop 9 0" && wind->Stop(1.5f) && g_said == "stop 9 15" && wind->SetVolume(0.3f) &&
          g_said == "volume 9 3");
    CHECK(sounds->OnEnded(note) && g_told);
    g_told(nullptr, 9);
    CHECK(g_heard == *wind && g_heard.Playing());
    g_told(nullptr, 10);
    CHECK(!(g_heard == *wind) && !g_heard);

    g_answer = WXL_E_DENIED;
    CHECK(Code(sounds->Play(SoundToPlay("a.ogg"))) == Error::Denied && Code(wind->Stop()) == Error::Denied &&
          Code(wind->SetVolume(1)) == Error::Denied && Code(sounds->OnEnded(note)) == Error::Denied);

    std::printf("held-sounds-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
