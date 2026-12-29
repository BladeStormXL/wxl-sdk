// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-amounts-check.exe: wxl::Amounts over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Amounts.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using TextFn   = int(__cdecl*)(void*, uint32_t, const char*, int32_t, char*, uint32_t);
    using PointsFn = int(__cdecl*)(void*, WXL_EffectPoints*);

    int                 g_answer = WXL_OK;
    uint32_t            g_served = WXL_AMOUNTS_EVERY, g_flags = 9;
    std::vector<double> g_factors;
    std::string         g_separators, g_long;
    TextFn              g_text   = nullptr;
    PointsFn            g_points = nullptr;

    uint32_t __cdecl Served() { return g_served; }
    int __cdecl      SetFactors(const WXL_AmountFactors* given)
    {
        g_factors.clear();
        if (!given) return g_flags = 9, g_answer;
        CHECK(given->structSize == sizeof *given && given->reserved == 0);
        g_factors.assign(given->factors, given->factors + given->count);
        g_flags      = given->flags;
        g_separators = std::string(given->thousands) + "|" + given->decimal;
        return g_answer;
    }
    int __cdecl          SetText(TextFn fn, void*) { return g_text = fn, g_answer; }
    int __cdecl          SetPoints(PointsFn fn, void*) { return g_points = fn, g_answer; }
    const WXL_AmountsApi g_amounts = { sizeof(WXL_AmountsApi), WXL_AMOUNTS_API_VERSION, &Served, &SetFactors, &SetText, &SetPoints };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    const auto name = [](uint32_t enchantment, const char* given, int32_t value) -> std::optional<std::string> {
        if (enchantment == 0) return std::nullopt;
        if (enchantment == 1) return "";
        if (enchantment == 2) return g_long;
        return std::string(given) + " of " + std::to_string(value);
    };
    const auto points = [](EffectPoints& each) {
        if (each.spell == 1) return PointsAnswer::Kept;
        each.lowest *= 2, each.highest = each.Finished() ? 1.f : 2.f;
        each.unit = 0;
        return each.OfAura() && each.Reads(1) && !each.Reads(0) && !each.Reads(40) ? PointsAnswer::Stacked : PointsAnswer::Changed;
    };

    // Absent, as on a client without it.
    Service<Amounts> amounts;
    const Amounts    none;
    CHECK(!amounts && !none && !none.Table() && !none.Serves() && !none.Serves(WXL_AMOUNTS_FIGHT));
    CHECK(Code(none.SetFactors(AmountFactors())) == Error::Unsupported && Code(none.NoFactors()) == Error::Unsupported &&
          Code(none.SetEnchantmentText(name)) == Error::Unsupported && Code(none.NoEnchantmentText()) == Error::Unsupported &&
          Code(none.SetEffectPoints(points)) == Error::Unsupported && Code(none.NoEffectPoints()) == Error::Unsupported);

    fake::g_services.push_back({ WXL_AMOUNTS_API_NAME, WXL_AMOUNTS_API_VERSION, const_cast<WXL_AmountsApi*>(&g_amounts) });
    CHECK(amounts && amounts->Table() == &g_amounts);

    // All of them in one question; a client that serves more serves them too.
    CHECK(amounts->Serves());
    g_served |= 1u << 31;
    CHECK(amounts->Serves());
    for (const uint32_t part : { WXL_AMOUNTS_FIGHT, WXL_AMOUNTS_SPELLS, WXL_AMOUNTS_ITEMS, WXL_AMOUNTS_ENCHANTMENTS, WXL_AMOUNTS_POINTS })
    {
        g_served = WXL_AMOUNTS_EVERY & ~part;
        CHECK(!amounts->Serves() && !amounts->Serves(part) && amounts->Serves(WXL_AMOUNTS_EVERY & ~part));
    }

    CHECK(amounts->SetFactors(AmountFactors()) && g_factors == std::vector<double>(WXL_AMOUNT_KINDS, 1.0) && g_flags == 0 &&
          g_separators == ",|.");
    const AmountFactors some = AmountFactors().All(100).Of(WXL_AMOUNT_RATING, 1).Of(WXL_AMOUNT_KINDS, 7).Short().Grouped(" ").Decimal(",");
    CHECK(amounts->SetFactors(some) && g_flags == (WXL_AMOUNTS_SHORT | WXL_AMOUNTS_GROUPED) && g_separators == " |," &&
          g_factors.size() == WXL_AMOUNT_KINDS);
    CHECK(g_factors[WXL_AMOUNT_RATING] == 1.0 && std::count(g_factors.begin(), g_factors.end(), 100.0) == WXL_AMOUNT_KINDS - 1);
    CHECK(some.Of(WXL_AMOUNT_RATING) == 1.0 && some.Of(WXL_AMOUNT_MANA) == 100.0 && some.Of(WXL_AMOUNT_KINDS) == 1.0);
    CHECK(amounts->NoFactors() && g_factors.empty() && g_flags == 9);

    CHECK(amounts->SetEnchantmentText(name) && g_text);
    char out[64];
    std::memset(out, '?', sizeof out);
    CHECK(g_text(nullptr, 3, "Strength", -5, out, 32) == 1 && !std::strcmp(out, "Strength of -5"));
    out[0] = '?';
    CHECK(g_text(nullptr, 0, "Strength", 5, out, 32) == 0 && g_text(nullptr, 1, "Strength", 5, out, 32) == 0 && out[0] == '?');
    g_long = std::string(30, 'x') + "\xC3\xA9 and more"; // its second byte would be the last one
    CHECK(g_text(nullptr, 2, "", 0, out, 32) == 1 && std::strlen(out) == 30 && out[32] == '?');
    CHECK(amounts->NoEnchantmentText() && !g_text);

    CHECK(amounts->SetEffectPoints(points) && g_points);
    WXL_EffectPoints given{ sizeof(WXL_EffectPoints), 17, WXL_POINTS_READ, 1, 2, 3, 0, 4, 99, 10.f, 20.f };
    CHECK(g_points(nullptr, &given) == WXL_POINTS_STACKED && given.lowest == 20.f && given.highest == 2.f && given.unit == 99);
    given.stage = WXL_POINTS_FINISHED, given.slot = WXL_POINTS_NO_SLOT;
    CHECK(g_points(nullptr, &given) == WXL_POINTS_CHANGED && given.lowest == 40.f && given.highest == 1.f);
    given.spell = 1;
    CHECK(g_points(nullptr, &given) == WXL_POINTS_KEPT && given.lowest == 40.f);
    CHECK(amounts->NoEffectPoints() && !g_points);

    g_answer = WXL_E_DENIED;
    CHECK(Code(amounts->SetFactors(some)) == Error::Denied && Code(amounts->NoFactors()) == Error::Denied &&
          Code(amounts->SetEnchantmentText(name)) == Error::Denied && Code(amounts->SetEffectPoints(points)) == Error::Denied);

    std::printf("amounts-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
