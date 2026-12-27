// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-drawing-check.exe: wxl::Drawing over a table that notes what it was asked and answers what the check says.

#include "FakeCore.hpp"

#include "wxl/Drawing.hpp"

#include <cstdio>
#include <cstring>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    struct Asked
    {
        char       what   = 0;
        WXL_Widget widget = 0;
        int32_t    number = 0;
        uint32_t   flags  = 0;
        bool operator==(const Asked&) const = default;
    };
    Asked g_asked;
    int   g_answer = WXL_DRAWING_DONE;

    int __cdecl Can(const char* what) { return !std::strcmp(what, WXL_DRAWING_CLIPPING) ? 4 : 0; }
    int __cdecl Clip(WXL_Widget frame, uint32_t flags) { return g_asked = Asked{ 'c', frame, 0, flags }, g_answer; }
    int __cdecl Level(WXL_Widget frame, int32_t level, uint32_t flags) { return g_asked = Asked{ 'l', frame, level, flags }, g_answer; }
    int __cdecl SubLevel(WXL_Widget region, int32_t subLevel) { return g_asked = Asked{ 's', region, subLevel, 0 }, g_answer; }

    WXL_DrawingApi g_drawing = { sizeof(WXL_DrawingApi), WXL_DRAWING_API_VERSION, &Can, &Clip, &Level, &SubLevel };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    const Widget frame(nullptr, 0x100000007ull); // a handle takes 64 bits on both clients

    // Absent, as on a 32-bit client: nothing can be done, and nothing is asked.
    Service<Drawing> drawing;
    CHECK(!drawing);
    const Drawing none;
    CHECK(!none && !none.Table() && !none.Can(WXL_DRAWING_CLIPPING));
    CHECK(none.Clip(frame, Drawing::Children) == Drawn::Refused && none.Level(frame, 3) == Drawn::Refused && none.SubLevel(frame, 1) == Drawn::Refused);
    CHECK(g_asked == Asked{});

    api.PublishInterface(WXL_DRAWING_API_NAME, WXL_DRAWING_API_VERSION, &g_drawing);
    CHECK(drawing && drawing->Table() == &g_drawing);
    if (!drawing) return 1;
    CHECK(drawing->Can(WXL_DRAWING_CLIPPING) && !drawing->Can(WXL_DRAWING_SUB_LEVELS) && !drawing->Can("newer"));

    // Each goes to its own function with its values, and the three answers stay apart.
    struct Case
    {
        int   answer;
        Drawn drawn;
    };
    for (const Case one : { Case{ 1, Drawn::Done }, Case{ 0, Drawn::Refused }, Case{ -1, Drawn::Blocked } })
    {
        g_answer = one.answer;
        CHECK(drawing->Clip(frame, Drawing::Children | Drawing::Own | Drawing::Mouse) == one.drawn && g_asked == (Asked{ 'c', frame.Id(), 0, 7 }));
        CHECK(drawing->Level(frame, 9000, Drawing::LevelFixed | Drawing::StrataFixed) == one.drawn && g_asked == (Asked{ 'l', frame.Id(), 9000, 3 }));
        CHECK(drawing->Level(frame, 5) == one.drawn && g_asked == (Asked{ 'l', frame.Id(), 5, 0 }));
        CHECK(drawing->SubLevel(frame, -128) == one.drawn && g_asked == (Asked{ 's', frame.Id(), -128, 0 }));
    }

    std::printf("drawing-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
