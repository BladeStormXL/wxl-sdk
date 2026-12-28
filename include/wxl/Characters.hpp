// SPDX-License-Identifier: GPL-3.0-or-later
// Characters: the wxl.characters service in C++, the character screens' list, its order and the server's answers.
//
//     Service<Characters> characters;
//     if (!characters) return; // a 32-bit client
//     characters->SetLimit(60);
//     characters->OnList([](const CharacterList& list) {
//         if (list.State() == WXL_CHARACTERS_SHOWN) for (const WXL_Character& one : list) Log::Info("{}: {}", one.guid, one.name);
//     });

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Characters.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <span>
#include <type_traits>

namespace wxl
{
    /// A state of the list, with its characters in the order of the scripts. Valid during the call that gave it.
    class CharacterList
    {
    public:
        class Iterator
        {
        public:
            using iterator_category = std::forward_iterator_tag;
            using value_type        = WXL_Character;
            using difference_type   = std::ptrdiff_t;
            using pointer           = const WXL_Character*;
            using reference         = const WXL_Character&;

            Iterator() = default;
            Iterator(const CharacterList* list, uint32_t at) : m_list(list), m_at(at) {}
            reference operator*() const { return (*m_list)[m_at]; }
            pointer   operator->() const { return &(*m_list)[m_at]; }
            Iterator& operator++() { return ++m_at, *this; }
            Iterator  operator++(int) { return Iterator(m_list, m_at++); }
            bool      operator==(const Iterator&) const = default;

        private:
            const CharacterList* m_list = nullptr;
            uint32_t             m_at   = 0;
        };

        explicit CharacterList(const WXL_CharacterList& list) : m_list(list) {}

        /// WXL_CHARACTERS_ASKED to WXL_CHARACTERS_SHOWN.
        uint32_t State() const { return m_list.state; }
        /// The rest of what was told: the code of a failure, the realm, the account.
        const WXL_CharacterList* operator->() const { return &m_list; }

        uint32_t size() const { return m_list.characters ? m_list.count : 0; }
        bool     empty() const { return size() == 0; }
        /// The character of GetCharacterInfo(i + 1), for an `i` below size().
        const WXL_Character& operator[](uint32_t i) const
        {
            return *reinterpret_cast<const WXL_Character*>(reinterpret_cast<const char*>(m_list.characters) + size_t(i) * m_list.characterSize);
        }
        Iterator begin() const { return Iterator(this, 0); }
        Iterator end() const { return Iterator(this, size()); }

        /// The place of a character for the scripts' functions, from 1; 0 when it is not in this list.
        uint32_t PlaceOf(uint64_t guid) const
        {
            for (uint32_t i = 0; i < size(); ++i)
                if ((*this)[i].guid == guid) return i + 1;
            return 0;
        }

    private:
        const WXL_CharacterList& m_list;
    };

    /// What the client says of a name.
    struct CharacterName
    {
        uint32_t    code;
        const char* token; ///< the global that holds the text of `code`, or null

        bool Good() const { return code == WXL_CHARACTER_NAME_GOOD; }
    };

    /// `Service<Characters> characters;`. Absent on a 32-bit client, and on a 64-bit one that tells none of it. The functions are those
    /// of wxl/abi/Characters.h, which says what each may do and when; main thread only.
    class Characters
    {
    public:
        Characters() = default;
        explicit Characters(const WXL_CharactersApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_CharactersApi* Table() const { return m_api; }

        /// Calls handler(const CharacterList&) at each state of the list. The handler is a lambda without captures.
        template <class F>
        Result<void> OnList(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Characters: the list handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, const CharacterList&>, "Characters: the list handler takes `const CharacterList&`");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnList([](void*, const WXL_CharacterList* list) {
                detail::Boundary([list] { F{}(CharacterList(*list)); });
            }, nullptr));
        }

        /// Calls handler(const WXL_CharacterAnswer&) at the end of each request: true, of a refusal, when this extension shows it, and
        /// the stock box stays closed. Start no request from it. The handler is a lambda without captures.
        template <class F>
        Result<void> OnAnswer(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Characters: the answer handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_same_v<std::invoke_result_t<F, const WXL_CharacterAnswer&>, bool>,
                          "Characters: the answer handler takes `const WXL_CharacterAnswer&` and returns a bool, whether it shows a refusal");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnAnswer([](void*, const WXL_CharacterAnswer* answer) -> int {
                bool shown = false;
                detail::Boundary([&] { shown = F{}(*answer); });
                return shown ? 1 : 0;
            }, nullptr));
        }

        /// These characters first, in this order, from the next list on; none: the server's order.
        Result<void> SetOrder(std::span<const uint64_t> guids) const
        {
            return m_api ? Answer(m_api->SetOrder(guids.data(), static_cast<uint32_t>(guids.size()))) : Error::Unsupported;
        }
        Result<void> SetOrder(std::initializer_list<uint64_t> guids) const { return SetOrder(std::span<const uint64_t>(guids.begin(), guids.size())); }

        /// The most characters a list may hold, 10 to 255.
        Result<void> SetLimit(uint32_t most) const { return m_api ? Answer(m_api->SetLimit(most)) : Error::Unsupported; }

        /// Skin, face, hair style, hair colour and facial hair of every creation from now on; bit i of `mask` for the byte i.
        Result<void> SetCreationLook(const std::array<uint8_t, 5>& look, uint32_t mask = 31) const
        {
            return m_api ? Answer(m_api->SetCreationLook(look.data(), mask)) : Error::Unsupported;
        }
        /// Takes back what this extension set: when the creation screen closes.
        Result<void> ClearCreationLook() const { return m_api ? Answer(m_api->SetCreationLook(nullptr, 0)) : Error::Unsupported; }

        /// What the client says of a name. Error::NotFound before the first login to a realm.
        Result<CharacterName> CheckName(const char* name) const
        {
            if (!m_api) return Error::Unsupported;
            CharacterName out{ 0, nullptr };
            const int     status = m_api->CheckName(name, &out.code, &out.token);
            if (status != WXL_OK) return static_cast<Error>(status);
            return out;
        }

        /// Whether this core and this client have EndConnection.
        bool CanEndConnection() const
        {
            return m_api && m_api->structSize >= offsetof(WXL_CharactersApi, EndConnection) + sizeof m_api->EndConnection;
        }

        /// Ends the login and the connection to the realm, made or being made, and shows the login screen; scripts and the handlers above
        /// run inside it. Asked from one of those, or from the handler of a script event, it is done at the start of the next frame.
        /// Error::Denied, with nothing changed: no login begun, or in the world. Error::Unsupported: see CanEndConnection.
        Result<void> EndConnection() const { return CanEndConnection() ? Answer(m_api->EndConnection()) : Error::Unsupported; }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        const WXL_CharactersApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Characters>
    {
        using Table                           = WXL_CharactersApi;
        static constexpr const char* kName    = WXL_CHARACTERS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_CHARACTERS_API_VERSION;
    };
}
