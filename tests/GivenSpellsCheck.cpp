// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-given-spells-check.exe: wxl::GivenSpells over a table that notes what it was given.

#include "FakeCore.hpp"

#include "wxl/GivenSpells.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int                         g_answer = WXL_OK, g_heard = 0;
    uint32_t                    g_taken = 0, g_calls = 0;
    std::vector<WXL_GivenSpell> g_given;
    std::vector<int32_t>        g_effects; ///< the `effect` of each effect given
    void(__cdecl* g_give)(void*) = nullptr;

    int __cdecl      OnGive(void(__cdecl* fn)(void*), void*) { return g_give = fn, g_answer; }
    uint32_t __cdecl Give(const WXL_GivenSpell* spells, uint32_t count)
    {
        ++g_calls;
        g_given.assign(spells, spells + count);
        g_effects.clear();
        for (const WXL_GivenSpell& spell : g_given)
            for (uint32_t i = 0; i < spell.effectCount; ++i) g_effects.push_back(spell.effects[i].effect);
        return g_taken;
    }
    WXL_GivenSpellsApi g_table = { sizeof(WXL_GivenSpellsApi), WXL_GIVEN_SPELLS_API_VERSION, &OnGive, &Give };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }

    template <class List>
    concept Lists = requires(GivenSpell spell, List&& list) { spell.SetEffects(std::forward<List>(list)); };

    // A list that outlives the call alone.
    static_assert(Lists<std::vector<GivenSpellEffect>&> && Lists<const std::vector<GivenSpellEffect>&> && Lists<GivenSpellEffect (&)[3]> &&
                  Lists<std::span<GivenSpellEffect>> && Lists<std::span<const GivenSpellEffect>>);
    static_assert(!Lists<std::vector<GivenSpellEffect>> && !Lists<std::array<GivenSpellEffect, 2>> && !Lists<std::vector<int>&>);

    /// The bytes of a C struct whose members are all 0 but its size, and -1 at one place.
    template <class Struct>
    std::array<unsigned char, sizeof(Struct)> Bytes(const Struct& one)
    {
        std::array<unsigned char, sizeof(Struct)> bytes;
        std::memcpy(bytes.data(), &one, sizeof one);
        return bytes;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // The defaults say "none": 0 everywhere but the size and the class of an item.
    WXL_GivenSpell nothing;
    std::memset(&nothing, 0, sizeof nothing);
    nothing.structSize        = 496;
    nothing.equippedItemClass = -1;
    CHECK(Bytes<WXL_GivenSpell>(GivenSpell{}) == Bytes(nothing));
    WXL_GivenSpellEffect still;
    std::memset(&still, 0, sizeof still);
    still.structSize = 112;
    CHECK(Bytes<WXL_GivenSpellEffect>(GivenSpellEffect{}) == Bytes(still));

    // Absent, as on a client without it.
    Service<GivenSpells> given;
    CHECK(!given);
    const GivenSpells none;
    const GivenSpell  one[1];
    CHECK(!none && !none.Table() && Code(none.OnGive([] {})) == Error::Unsupported && none.Give(one) == 0 && !g_give && !g_calls);

    fake::g_services.push_back({ WXL_GIVEN_SPELLS_API_NAME, WXL_GIVEN_SPELLS_API_VERSION, &g_table });
    CHECK(given && given->Table() == &g_table);
    CHECK(given->OnGive([] { ++g_heard; }) && g_give);
    g_give(nullptr);
    CHECK(g_heard == 1);
    g_answer = WXL_E_DENIED; // too late
    CHECK(Code(given->OnGive([] {})) == Error::Denied);

    // Two spells and their effects, by the C structs.
    std::vector<GivenSpellEffect> effects(3);
    for (uint32_t i = 0; i < 3; ++i) effects[i].index = i, effects[i].effect = static_cast<int32_t>(10 + i);
    std::vector<GivenSpell> spells(2);
    spells[0].id = 7, spells[0].name = "Seven", spells[0].has = GivenSpell::CastTime | GivenSpell::Range;
    spells[0].SetEffects(effects);
    spells[1].id = 8;
    spells[1].SetEffects(std::span(effects).first(1));
    g_taken = 1; // the client refuses one
    CHECK(given->Give(spells) == 1 && g_given.size() == 2 && g_given[0].id == 7 && !std::strcmp(g_given[0].name, "Seven") && g_given[0].has == 5);
    CHECK(g_given[1].id == 8 && g_given[1].structSize == sizeof(WXL_GivenSpell) && g_effects == std::vector<int32_t>({ 10, 11, 12, 10 }));
    spells[0].SetEffects(std::span<const GivenSpellEffect>{});
    CHECK(!spells[0].effects && !spells[0].effectCount);
    CHECK(fake::g_refused.empty());

    std::printf("given-spells-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
