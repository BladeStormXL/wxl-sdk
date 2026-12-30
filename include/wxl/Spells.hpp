// SPDX-License-Identifier: GPL-3.0-or-later
// Spells: the wxl.spells service in C++, the text of a spell, held tools, replaced spells and the attack that goes on by itself.
//
//     Service<Spells> spells;
//     if (!spells) return; // a client without it
//     spells->SetReplacements(true); // in OnStart
//     const std::string text = spells->Description(133);

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Spells.h"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <type_traits>

namespace wxl
{
    /// `Service<Spells> spells;`. Absent on a client that has none of it. The functions are those of
    /// wxl/abi/Spells.h, which says what each does and how several extensions share it; main thread only.
    class Spells
    {
    public:
        /// The flags of SetAttackPolicy.
        static constexpr uint32_t KeepAsked = WXL_ATTACK_KEEP_ASKED, ShootMoving = WXL_ATTACK_SHOOT_MOVING, ShotsFirst = WXL_ATTACK_SHOTS_FIRST;

        Spells() = default;
        explicit Spells(const WXL_SpellsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_SpellsApi* Table() const { return m_api; }

        /// The description of a spell for the player as they are now; empty for none.
        std::string Description(uint32_t spell) const
        {
            char           buffer[WXL_SPELL_TEXT];
            const uint32_t length = m_api ? m_api->Description(spell, buffer, sizeof buffer) : 0;
            return std::string(buffer, length);
        }

        /// The categories of tools the player holds without an item, in place of those asked before. From the login screens on:
        /// Error::InvalidArgument in OnStart.
        Result<void> SetHeldTools(std::span<const uint32_t> categories) const
        {
            return m_api ? Answer(m_api->SetHeldTools(categories.data(), static_cast<uint32_t>(categories.size()))) : Error::Unsupported;
        }
        Result<void> SetHeldTools(std::initializer_list<uint32_t> categories) const
        {
            return SetHeldTools(std::span<const uint32_t>(categories.begin(), categories.size()));
        }

        /// Whether auras may put a spell in the place of another. Error::Denied while a fight keeps the client from changing it.
        Result<void> SetReplacements(bool on) const { return m_api ? Answer(m_api->SetReplacements(on ? 1 : 0)) : Error::Unsupported; }

        /// The spell a press on `spell` casts now, `spell` itself when nothing replaces it, also where the service is absent.
        uint32_t Replacement(uint32_t spell) const
        {
            const uint32_t now = m_api ? m_api->Replacement(spell) : 0;
            return now ? now : spell;
        }

        /// Calls handler() when what replaces what may have changed. The handler is a lambda without captures.
        template <class F>
        Result<void> OnReplacements(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Spells: the replacement handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F>, "Spells: the replacement handler takes nothing");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnReplacements([](void*) { detail::Boundary([] { F{}(); }); }, nullptr));
        }

        /// KeepAsked, ShootMoving, ShotsFirst, joined with |, in place of those asked before. A client or a core that does not know ShotsFirst
        /// refuses the whole call, Error::Unsupported or Error::InvalidArgument, and keeps those asked before: ask again without it.
        Result<void> SetAttackPolicy(uint32_t flags) const { return m_api ? Answer(m_api->SetAttackPolicy(flags)) : Error::Unsupported; }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        const WXL_SpellsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Spells>
    {
        using Table                           = WXL_SpellsApi;
        static constexpr const char* kName    = WXL_SPELLS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_SPELLS_API_VERSION;
    };
}
