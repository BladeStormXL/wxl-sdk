// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-spells-check.exe: wxl::Spells over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Spells.hpp"

#include <cstdio>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int         g_answer = WXL_OK, g_heard = 0;
    std::string g_asked, g_text;
    uint32_t    g_other = 0;
    void(__cdecl* g_told)(void*) = nullptr;

    uint32_t __cdecl Description(uint32_t, char* out, uint32_t size)
    {
        CHECK(size == WXL_SPELL_TEXT);
        out[g_text.copy(out, size - 1)] = 0;
        return static_cast<uint32_t>(g_text.size());
    }
    int __cdecl SetHeldTools(const uint32_t* categories, uint32_t count)
    {
        g_asked = "tools";
        for (uint32_t i = 0; i < count; ++i) g_asked += " " + std::to_string(categories[i]);
        return g_answer;
    }
    int __cdecl      SetReplacements(int on) { return g_asked = "replacements " + std::to_string(on), g_answer; }
    uint32_t __cdecl Replacement(uint32_t) { return g_other; }
    int __cdecl      OnReplacements(void(__cdecl* fn)(void*), void*) { return g_told = fn, g_answer; }
    int __cdecl      SetAttackPolicy(uint32_t flags) { return g_asked = "attack " + std::to_string(flags), g_answer; }
    WXL_SpellsApi    g_spells = { sizeof(WXL_SpellsApi), WXL_SPELLS_API_VERSION, &Description, &SetHeldTools, &SetReplacements,
                                  &Replacement, &OnReplacements, &SetAttackPolicy };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // Absent, as on a client without it: nothing is asked, and nothing replaces a spell.
    Service<Spells> spells;
    CHECK(!spells);
    const Spells none;
    CHECK(!none && !none.Table() && none.Description(133).empty() && none.Replacement(133) == 133);
    CHECK(Code(none.SetHeldTools({ 1, 2 })) == Error::Unsupported && Code(none.SetReplacements(true)) == Error::Unsupported);
    CHECK(Code(none.OnReplacements([] {})) == Error::Unsupported && Code(none.SetAttackPolicy(Spells::KeepAsked)) == Error::Unsupported && g_asked.empty());

    fake::g_services.push_back({ WXL_SPELLS_API_NAME, WXL_SPELLS_API_VERSION, &g_spells });
    CHECK(spells && spells->Table() == &g_spells);
    CHECK(spells->SetHeldTools({ 2, 14 }) && g_asked == "tools 2 14" && spells->SetHeldTools({}) && g_asked == "tools");
    CHECK(spells->SetReplacements(true) && g_asked == "replacements 1" && spells->SetReplacements(false) && g_asked == "replacements 0");
    CHECK(spells->SetAttackPolicy(Spells::KeepAsked | Spells::ShootMoving) && g_asked == "attack 3");
    CHECK(spells->SetAttackPolicy(Spells::KeepAsked | Spells::ShootMoving | Spells::ShotsFirst) && g_asked == "attack 7");
    CHECK(spells->Description(133).empty());
    g_text.assign(WXL_SPELL_TEXT - 1, 't');
    CHECK(spells->Description(133) == g_text);
    CHECK(spells->Replacement(133) == 133); // a core that answers nothing
    g_other = 134;
    CHECK(spells->Replacement(133) == 134);
    CHECK(spells->OnReplacements([] { ++g_heard; }) && g_told);
    g_told(nullptr);
    CHECK(g_heard == 1);
    g_answer = WXL_E_DENIED;
    CHECK(Code(spells->SetReplacements(true)) == Error::Denied && Code(spells->SetHeldTools({ 1 })) == Error::Denied);
    CHECK(Code(spells->SetAttackPolicy(Spells::KeepAsked)) == Error::Denied && Code(spells->OnReplacements([] {})) == Error::Denied);
    g_answer = WXL_E_UNSUPPORTED; // a client that does not know a flag
    CHECK(Code(spells->SetAttackPolicy(Spells::KeepAsked | Spells::ShotsFirst)) == Error::Unsupported && g_asked == "attack 5");
    CHECK(fake::g_refused.empty());

    std::printf("spells-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
