// SPDX-License-Identifier: GPL-3.0-or-later
// Items: the wxl.items service in C++, the answers of the server about items, items that are not kept on disk, a line under the name.
//
//     Service<Items> items;
//     if (!items) return; // a 32-bit client
//     items->OnAnswer([](const ItemAnswer& answer) { return Note(answer.id, answer.Tail()); }); // true: not on the disk
//     items->OnNameLine([](uint32_t id) -> std::optional<ItemLine> {
//         if (const char* const word = WordOf(id)) return ItemLine{ word, 0xFF1EFF00 };
//         return std::nullopt;
//     });

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Items.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>

namespace wxl
{
    /// One answer of the server about an item, for the call only: wxl/abi/Items.h says what each member is.
    struct ItemAnswer : WXL_ItemAnswer
    {
        /// The server knows no such item, or no longer.
        bool Refused() const { return what == WXL_ITEM_REFUSED; }
        /// What the client did not read of the message; empty for none.
        std::span<const uint8_t> Tail() const { return { tail, tail ? size : 0u }; }
    };

    /// A line under the name of an item.
    struct ItemLine
    {
        std::string text; ///< cut between two letters to WXL_ITEM_LINE_TEXT - 1 bytes
        uint32_t    argb = 0xFFFFFFFFu;
    };

    /// `Service<Items> items;`. Absent on a 32-bit client, and on a 64-bit one that has none of it. The functions are those of
    /// wxl/abi/Items.h, which says what each does and how several extensions share it; main thread only. A handler is a lambda
    /// without captures.
    class Items
    {
    public:
        Items() = default;
        explicit Items(const WXL_ItemsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_ItemsApi* Table() const { return m_api; }

        /// Calls handler(answer) for each answer about an item, before those who wait for it. It answers true for an item that is not to
        /// be kept on disk: every one it notes something of, since an item read from the disk is not told.
        template <class F>
        Result<void> OnAnswer(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Items: the answer handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_same_v<std::invoke_result_t<F, const ItemAnswer&>, bool>,
                          "Items: the answer handler takes an ItemAnswer, and answers whether the item stays off the disk");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnAnswer(
                [](void*, const WXL_ItemAnswer* given) -> int {
                    int off = 0;
                    detail::Boundary([&] { off = F{}(ItemAnswer{ *given }) ? 1 : 0; });
                    return off;
                },
                nullptr));
        }

        /// The numbers of the items the server makes and takes back while it runs, both included. In OnStart, before the client reads its
        /// file. Error::Denied when there would be a gap with the ranges of other extensions.
        Result<void> SetVolatile(uint32_t first, uint32_t last) const
        {
            return m_api ? Answer(m_api->SetVolatile(first, last)) : Error::Unsupported;
        }
        Result<void> NoVolatile() const { return SetVolatile(0, 0); }

        /// Calls handler(id) for each tooltip of an item: an ItemLine, or none. It answers from what the extension keeps: the
        /// services refuse meanwhile, but for those wxl/abi/Items.h names.
        template <class F>
        Result<void> OnNameLine(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Items: the line handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_convertible_v<std::invoke_result_t<F, uint32_t>, std::optional<ItemLine>>,
                          "Items: the line handler takes the number of an item, and answers an ItemLine or none");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnNameLine(
                [](void*, uint32_t id, char* text, uint32_t size, uint32_t* argb) -> int {
                    int there = 0;
                    detail::Boundary([&] {
                        const std::optional<ItemLine> line = F{}(id);
                        if (!line || line->text.empty() || !size) return;
                        size_t length = line->text.size();
                        if (length >= size)
                            for (length = size - 1; length && (static_cast<unsigned char>(line->text[length]) & 0xC0) == 0x80;) --length;
                        line->text.copy(text, length);
                        text[length] = 0;
                        *argb        = line->argb;
                        there        = 1;
                    });
                    return there;
                },
                nullptr));
        }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        const WXL_ItemsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Items>
    {
        using Table                           = WXL_ItemsApi;
        static constexpr const char* kName    = WXL_ITEMS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_ITEMS_API_VERSION;
    };
}
