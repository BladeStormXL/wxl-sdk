// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-items-check.exe: wxl::Items over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Items.hpp"

#include <cstdio>
#include <cstring>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int         g_answer = WXL_OK;
    uint32_t    g_first = 1, g_last = 1;
    std::string g_heard;
    ItemLine    g_line;
    int(__cdecl* g_told)(void*, const WXL_ItemAnswer*)                        = nullptr;
    int(__cdecl* g_asked)(void*, uint32_t, char*, uint32_t, uint32_t*) = nullptr;

    int __cdecl  OnAnswer(int(__cdecl* fn)(void*, const WXL_ItemAnswer*), void*) { return g_told = fn, g_answer; }
    int __cdecl  SetVolatile(uint32_t first, uint32_t last) { return g_first = first, g_last = last, g_answer; }
    int __cdecl  OnNameLine(int(__cdecl* fn)(void*, uint32_t, char*, uint32_t, uint32_t*), void*) { return g_asked = fn, g_answer; }
    WXL_ItemsApi g_items = { sizeof(WXL_ItemsApi), WXL_ITEMS_API_VERSION, &OnAnswer, &SetVolatile, &OnNameLine };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    const auto note = [](const ItemAnswer& answer) {
        g_heard = std::to_string(answer.id) + (answer.Refused() ? " refused" : "") + " " + std::to_string(answer.flags);
        for (const uint8_t byte : answer.Tail()) g_heard += " " + std::to_string(byte);
        return !answer.Tail().empty();
    };
    const auto line = [](uint32_t id) -> std::optional<ItemLine> {
        if (id == 0) return std::nullopt;
        return g_line;
    };

    // Absent, as on a client without it.
    Service<Items> items;
    const Items    none;
    CHECK(!items && !none && !none.Table());
    CHECK(Code(none.OnAnswer(note)) == Error::Unsupported && Code(none.SetVolatile(1, 2)) == Error::Unsupported &&
          Code(none.NoVolatile()) == Error::Unsupported && Code(none.OnNameLine(line)) == Error::Unsupported);

    fake::g_services.push_back({ WXL_ITEMS_API_NAME, WXL_ITEMS_API_VERSION, &g_items });
    CHECK(items && items->Table() == &g_items);
    CHECK(items->SetVolatile(2000000, 2999999) && g_first == 2000000 && g_last == 2999999 && items->NoVolatile() && g_first == 0 &&
          g_last == 0);

    // The answers.
    CHECK(items->OnAnswer(note) && g_told);
    const uint8_t  tail[] = { 7, 0, 255 };
    WXL_ItemAnswer answer = { sizeof answer, 25, WXL_ITEM_ANSWERED, 8, tail, sizeof tail, 0 };
    CHECK(g_told(nullptr, &answer) == 1 && g_heard == "25 8 7 0 255");
    answer = { sizeof answer, 26, WXL_ITEM_REFUSED, 0, nullptr, 0, 0 };
    CHECK(g_told(nullptr, &answer) == 0 && g_heard == "26 refused 0");

    // A line: whole, cut between two letters, none.
    CHECK(items->OnNameLine(line) && g_asked);
    char     text[WXL_ITEM_LINE_TEXT + 1];
    uint32_t argb = 1;
    std::memset(text, '?', sizeof text);
    g_line = { "Rare", 0xFF1EFF00u };
    CHECK(g_asked(nullptr, 25, text, WXL_ITEM_LINE_TEXT, &argb) == 1 && !std::strcmp(text, "Rare") && argb == 0xFF1EFF00u);
    argb = 1;
    CHECK(g_asked(nullptr, 0, text, WXL_ITEM_LINE_TEXT, &argb) == 0 && argb == 1);
    g_line = {};
    CHECK(g_line.argb == 0xFFFFFFFFu && g_asked(nullptr, 25, text, WXL_ITEM_LINE_TEXT, &argb) == 0);
    g_line.text.assign(WXL_ITEM_LINE_TEXT - 1, 'x');
    CHECK(g_asked(nullptr, 25, text, WXL_ITEM_LINE_TEXT, &argb) == 1 && std::strlen(text) == WXL_ITEM_LINE_TEXT - 1);
    g_line.text.assign(WXL_ITEM_LINE_TEXT - 2, 'x');
    g_line.text += "\xC3\xA9 and more"; // its second byte would be the last one
    CHECK(g_asked(nullptr, 25, text, WXL_ITEM_LINE_TEXT, &argb) == 1 && std::strlen(text) == WXL_ITEM_LINE_TEXT - 2 &&
          text[WXL_ITEM_LINE_TEXT] == '?');

    g_answer = WXL_E_DENIED;
    CHECK(Code(items->SetVolatile(5, 6)) == Error::Denied && Code(items->OnAnswer(note)) == Error::Denied &&
          Code(items->OnNameLine(line)) == Error::Denied);

    std::printf("items-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
