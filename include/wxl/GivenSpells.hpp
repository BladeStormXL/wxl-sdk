// SPDX-License-Identifier: GPL-3.0-or-later
// GivenSpells: the wxl.given-spells service in C++, whole spells given to the client in the place of those of Spell.dbc.
//
//     Service<GivenSpells> given;
//     if (!given) return; // a client without it
//     given->OnGive([] {  // in OnStart
//         GivenSpellEffect heal;
//         heal.effect     = 10;
//         heal.basePoints = 99;
//         heal.dieSides   = 1;
//         heal.targetA    = 21;
//         GivenSpell spell;
//         spell.id   = 900001;
//         spell.name = "Mend";
//         spell.SetEffects(std::span(&heal, 1));
//         Service<GivenSpells>()->Give(std::span(&spell, 1));
//     });

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/GivenSpells.h"

#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>

namespace wxl
{
    /// An effect that does nothing yet: set what it has. The members are those of WXL_GivenSpellEffect (wxl/abi/GivenSpells.h).
    struct GivenSpellEffect : WXL_GivenSpellEffect
    {
        /// The flag of `has`.
        static constexpr uint32_t Radius = WXL_GIVEN_EFFECT_RADIUS;

        constexpr GivenSpellEffect() : WXL_GivenSpellEffect{} { structSize = sizeof(WXL_GivenSpellEffect); }
    };

    /// A spell that has nothing yet, and asks for no item: set what it has. The members are those of WXL_GivenSpell
    /// (wxl/abi/GivenSpells.h). Its texts and its effects are pointed to: they stay where they are until Give has returned.
    struct GivenSpell : WXL_GivenSpell
    {
        /// The flags of `has`.
        static constexpr uint32_t CastTime = WXL_GIVEN_SPELL_CAST_TIME, Duration = WXL_GIVEN_SPELL_DURATION, Range = WXL_GIVEN_SPELL_RANGE;

        constexpr GivenSpell() : WXL_GivenSpell{}
        {
            structSize        = sizeof(WXL_GivenSpell);
            equippedItemClass = -1;
        }

        /// The effects, in the place of those set before: a vector or an array of the caller's own, or a std::span of one. A list that
        /// ends with the call does not compile.
        template <class List>
            requires std::ranges::borrowed_range<List> && std::is_constructible_v<std::span<const GivenSpellEffect>, List&>
        constexpr void SetEffects(List&& list)
        {
            const std::span<const GivenSpellEffect> all(list);
            effects     = all.data();
            effectCount = static_cast<uint32_t>(all.size());
        }
    };

    static_assert(sizeof(GivenSpellEffect) == sizeof(WXL_GivenSpellEffect) && sizeof(GivenSpell) == sizeof(WXL_GivenSpell),
                  "an array of them is an array of the C structs");

    /// `Service<GivenSpells> given;`. Absent on a client that takes no spell from an extension. The functions are those of
    /// wxl/abi/GivenSpells.h, which says when each works and how several extensions share it; main thread only.
    class GivenSpells
    {
    public:
        GivenSpells() = default;
        explicit GivenSpells(const WXL_GivenSpellsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_GivenSpellsApi* Table() const { return m_api; }

        /// Calls handler() once, when the client takes the spells: ask in OnStart. The handler is a lambda without captures.
        /// Error::Denied when it is too late: the client has begun to read its tables, and the handler will not be called.
        template <class F>
        Result<void> OnGive(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "GivenSpells: the handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F>, "GivenSpells: the handler takes nothing");
            if (!m_api) return Error::Unsupported;
            const int status = m_api->OnGive([](void*) { detail::Boundary([] { F{}(); }); }, nullptr);
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }

        /// Gives the spells, inside the handler of OnGive only; how many the client took. It copies them, and names those it refuses in its
        /// own log.
        uint32_t Give(std::span<const GivenSpell> spells) const
        {
            return m_api ? m_api->Give(spells.data(), static_cast<uint32_t>(spells.size())) : 0;
        }

    private:
        const WXL_GivenSpellsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<GivenSpells>
    {
        using Table                           = WXL_GivenSpellsApi;
        static constexpr const char* kName    = WXL_GIVEN_SPELLS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_GIVEN_SPELLS_API_VERSION;
    };
}
