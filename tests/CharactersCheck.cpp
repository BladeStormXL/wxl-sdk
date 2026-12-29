// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-characters-check.exe: wxl::Characters over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Characters.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int                                       g_answer = WXL_OK;
    std::string                               g_asked;
    WXL_CharacterListFn                       g_list    = nullptr;
    WXL_CharacterAnswerFn                     g_answers = nullptr;
    std::string                               g_heard;

    int __cdecl OnList(WXL_CharacterListFn fn, void*) { return g_list = fn, g_answer; }
    int __cdecl SetOrder(const uint64_t* guids, uint32_t count)
    {
        g_asked = "order";
        for (uint32_t i = 0; i < count; ++i) g_asked += " " + std::to_string(guids[i]);
        return g_answer;
    }
    int __cdecl SetLimit(uint32_t most) { return g_asked = "limit " + std::to_string(most), g_answer; }
    int __cdecl OnAnswer(WXL_CharacterAnswerFn fn, void*) { return g_answers = fn, g_answer; }
    int __cdecl SetCreationLook(const uint8_t* look, uint32_t mask)
    {
        g_asked = "look " + std::to_string(mask);
        for (int i = 0; look && i < 5; ++i) g_asked += " " + std::to_string(look[i]);
        return g_answer;
    }
    int __cdecl CheckName(const char* name, uint32_t* code, const char** token)
    {
        if (g_answer != WXL_OK) return g_answer;
        *code  = std::strcmp(name, "Good") ? 88 : WXL_CHARACTER_NAME_GOOD;
        *token = std::strcmp(name, "Good") ? "CHAR_NAME_NO_NAME" : nullptr;
        return WXL_OK;
    }
    int __cdecl EndConnection() { return g_asked = "end", g_answer; }
    WXL_CharactersApi g_characters = { sizeof(WXL_CharactersApi), WXL_CHARACTERS_API_VERSION, &OnList, &SetOrder, &SetLimit, &OnAnswer,
                                       &SetCreationLook, &CheckName, &EndConnection };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }

    /// A character of a later core: longer than the one known here.
    struct Longer
    {
        WXL_Character known;
        uint64_t      later[3];
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // Absent, as on a client without it: nothing is asked.
    Service<Characters> characters;
    CHECK(!characters);
    const Characters none;
    CHECK(!none && !none.Table() && Code(none.OnList([](const CharacterList&) {})) == Error::Unsupported);
    CHECK(Code(none.OnAnswer([](const WXL_CharacterAnswer&) { return true; })) == Error::Unsupported && Code(none.SetOrder({ 1 })) == Error::Unsupported);
    CHECK(Code(none.SetLimit(20)) == Error::Unsupported && Code(none.SetCreationLook({})) == Error::Unsupported);
    CHECK(Code(none.ClearCreationLook()) == Error::Unsupported && none.CheckName("Good").Code() == Error::Unsupported && g_asked.empty());

    fake::g_services.push_back({ WXL_CHARACTERS_API_NAME, WXL_CHARACTERS_API_VERSION, &g_characters });
    CHECK(characters && characters->Table() == &g_characters);

    // Each request as it is asked, and its answer as it is given.
    CHECK(characters->SetOrder({ 7, 0x700000002ull }) && g_asked == "order 7 30064771074");
    const std::vector<uint64_t> kept = { 3 };
    CHECK(characters->SetOrder(kept) && g_asked == "order 3" && characters->SetOrder({}) && g_asked == "order");
    CHECK(characters->SetLimit(60) && g_asked == "limit 60");
    CHECK(characters->SetCreationLook({ 1, 2, 3, 4, 5 }, 6) && g_asked == "look 6 1 2 3 4 5" && characters->SetCreationLook({}) && g_asked == "look 31 0 0 0 0 0");
    CHECK(characters->ClearCreationLook() && g_asked == "look 0");
    auto name = characters->CheckName("Good");
    CHECK(name && name->Good() && !name->token);
    name = characters->CheckName("");
    CHECK(name && !name->Good() && name->code == 88 && !std::strcmp(name->token, "CHAR_NAME_NO_NAME"));
    g_answer = WXL_E_NOT_FOUND;
    CHECK(characters->CheckName("Good").Code() == Error::NotFound && Code(characters->SetLimit(9)) == Error::NotFound);
    g_answer = WXL_OK;

    // The end of the login: a table that ends before the member is not asked.
    CHECK(!none.CanEndConnection() && Code(none.EndConnection()) == Error::Unsupported);
    g_asked.clear();
    g_characters.structSize = offsetof(WXL_CharactersApi, EndConnection);
    CHECK(!characters->CanEndConnection() && Code(characters->EndConnection()) == Error::Unsupported && g_asked.empty() && characters->SetLimit(60));
    g_characters.structSize = sizeof g_characters;
    CHECK(characters->CanEndConnection() && characters->EndConnection() && g_asked == "end");
    g_answer = WXL_E_DENIED;
    CHECK(Code(characters->EndConnection()) == Error::Denied);
    g_answer = WXL_OK;

    // A list is walked by the size the core gives.
    CHECK(characters->OnList([](const CharacterList& list) {
        g_heard = std::to_string(list.State()) + " " + std::to_string(list->code) + " " + list->account;
        for (const WXL_Character& one : list) g_heard += std::string(" ") + one.name + std::to_string(one.level);
        g_heard += " " + std::to_string(list.PlaceOf(12)) + std::to_string(list.PlaceOf(13));
    }) && g_list);
    Longer some[2] = {};
    for (int i = 0; i < 2; ++i) some[i].known.structSize = sizeof(Longer), some[i].known.guid = 11 + i, some[i].known.name = i ? "b" : "a", some[i].known.level = 5;
    WXL_CharacterList list = { sizeof list, WXL_CHARACTERS_SHOWN, &some[0].known, 2, sizeof(Longer), 0, 1, 2, 3, "ME" };
    g_list(nullptr, &list);
    CHECK(g_heard == "6 0 ME a5 b5 20");
    list = { sizeof list, WXL_CHARACTERS_FAILED, nullptr, 0, sizeof(Longer), WXL_CHARACTERS_WRONG_LIST, 0, 0, 0, "" };
    g_list(nullptr, &list);
    CHECK(g_heard == "3 45  00");

    // Whether a refusal is shown goes back.
    CHECK(characters->OnAnswer([](const WXL_CharacterAnswer& answer) { return answer.what == WXL_CHARACTER_CREATION && answer.token; }) && g_answers);
    WXL_CharacterAnswer refused = { sizeof refused, WXL_CHARACTER_CREATION, 0, "CHAR_CREATE_NAME_IN_USE", 50, WXL_CHARACTER_REFUSED };
    CHECK(g_answers(nullptr, &refused) == 1);
    refused.what = WXL_CHARACTER_DELETION;
    CHECK(g_answers(nullptr, &refused) == 0);
    CHECK(fake::g_refused.empty());

    std::printf("characters-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
