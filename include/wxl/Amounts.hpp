// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.amounts service: the numbers a 64-bit client shows by itself, multiplied by a factor for each kind.
//
//     Service<Amounts> amounts;
//     if (amounts && amounts->Serves())  // every part: nothing on the screen stays real
//         amounts->SetFactors(AmountFactors().All(100).Of(WXL_AMOUNT_RATING, 1).Short());

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Amounts.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace wxl
{
    /// A factor for each kind of number, 1 at first, and how a multiplied number is written.
    class AmountFactors
    {
    public:
        AmountFactors() { All(1.0); }

        /// `kind` is a WXL_AMOUNT_*; another changes nothing.
        AmountFactors& Of(uint32_t kind, double factor)
        {
            if (kind < m_factors.size()) m_factors[kind] = factor;
            return *this;
        }
        AmountFactors& All(double factor) { return m_factors.fill(factor), *this; }
        double         Of(uint32_t kind) const { return kind < m_factors.size() ? m_factors[kind] : 1.0; }

        /// Over the heads: "1.2K", "12K".
        AmountFactors& Short() { return m_flags |= WXL_AMOUNTS_SHORT, *this; }
        /// The digits by three, with `separator` between them.
        AmountFactors& Grouped(std::string separator = ",")
        {
            return m_flags |= WXL_AMOUNTS_GROUPED, m_thousands = std::move(separator), *this;
        }
        AmountFactors& Decimal(std::string separator) { return m_decimal = std::move(separator), *this; }

        /// The C structure, good as long as this one is and is not changed.
        WXL_AmountFactors Raw() const
        {
            const auto count = static_cast<uint32_t>(m_factors.size());
            return { sizeof(WXL_AmountFactors), m_flags, m_factors.data(), count, 0, m_thousands.c_str(), m_decimal.c_str() };
        }

    private:
        std::array<double, WXL_AMOUNT_KINDS> m_factors{};
        uint32_t                             m_flags     = 0;
        std::string                          m_thousands = ",", m_decimal = ".";
    };

    /// What a number of the text of a spell is made of: wxl/abi/Amounts.h says what each member is.
    struct EffectPoints : WXL_EffectPoints
    {
        /// A number about to be written, and not the points of one effect.
        bool Finished() const { return stage == WXL_POINTS_FINISHED; }
        bool OfAura() const { return slot != WXL_POINTS_NO_SLOT; }
        /// Whether it reads this effect, 0 to 2.
        bool Reads(uint32_t which) const { return which < 32 && (effects >> which & 1u) != 0; }
    };

    enum class PointsAnswer : int
    {
        Kept    = WXL_POINTS_KEPT,
        Changed = WXL_POINTS_CHANGED, ///< the stacks still multiply them
        Stacked = WXL_POINTS_STACKED, ///< they hold the stacks already
    };

    /// `Service<Amounts> amounts;`. Absent on a 32-bit client, and on a 64-bit one that has none of it. The functions are those of
    /// wxl/abi/Amounts.h, which says what each does. One extension at a time holds each of the three: Error::Denied for a second. Main
    /// thread only, but for Serves. A handler is a lambda without captures.
    class Amounts
    {
    public:
        Amounts() = default;
        explicit Amounts(const WXL_AmountsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_AmountsApi* Table() const { return m_api; }

        /// Whether this client serves all of `parts`, WXL_AMOUNTS_FIGHT and the others together; every one of them unless said.
        bool Serves(uint32_t parts = WXL_AMOUNTS_EVERY) const { return m_api && (m_api->Served() & parts) == parts; }

        /// In place of those given before.
        Result<void> SetFactors(const AmountFactors& factors) const
        {
            const WXL_AmountFactors raw = factors.Raw();
            return m_api ? Answer(m_api->SetFactors(&raw)) : Error::Unsupported;
        }
        /// The real numbers, and another extension may give its own.
        Result<void> NoFactors() const { return m_api ? Answer(m_api->SetFactors(nullptr)) : Error::Unsupported; }

        /// Calls handler(enchantment, name, value) for the name of an enchantment in the tooltip of an item: the name to write in its
        /// place, or none. It answers from what the extension keeps: the services refuse meanwhile, but for those wxl/abi/Amounts.h
        /// names. A name longer than the client's room is cut between two letters.
        template <class F>
        Result<void> SetEnchantmentText(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Amounts: the enchantment handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_convertible_v<std::invoke_result_t<F, uint32_t, const char*, int32_t>, std::optional<std::string>>,
                          "Amounts: the enchantment handler takes a number, a const char* and an int32_t, and answers a string or none");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->SetEnchantmentText(
                [](void*, uint32_t enchantment, const char* name, int32_t value, char* out, uint32_t size) -> int {
                    int there = 0;
                    detail::Boundary([&] {
                        const std::optional<std::string> text = F{}(enchantment, name, value);
                        if (!text || text->empty() || !size) return;
                        size_t length = text->size();
                        if (length >= size)
                            for (length = size - 1; length && (static_cast<unsigned char>((*text)[length]) & 0xC0) == 0x80;) --length;
                        text->copy(out, length);
                        out[length] = 0;
                        there       = 1;
                    });
                    return there;
                },
                nullptr));
        }
        Result<void> NoEnchantmentText() const { return m_api ? Answer(m_api->SetEnchantmentText(nullptr, nullptr)) : Error::Unsupported; }

        /// Calls handler(points) for each effect a text of a spell reads, and for each number it is about to write: it changes `lowest` and
        /// `highest`, and answers a PointsAnswer. The services refuse meanwhile, as above.
        template <class F>
        Result<void> SetEffectPoints(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Amounts: the points handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_same_v<std::invoke_result_t<F, EffectPoints&>, PointsAnswer>,
                          "Amounts: the points handler takes an EffectPoints&, and answers a PointsAnswer");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->SetEffectPoints(
                [](void*, WXL_EffectPoints* given) -> int {
                    int said = WXL_POINTS_KEPT;
                    detail::Boundary([&] {
                        EffectPoints points{ *given };
                        said           = static_cast<int>(F{}(points));
                        given->lowest  = points.lowest;
                        given->highest = points.highest;
                    });
                    return said;
                },
                nullptr));
        }
        Result<void> NoEffectPoints() const { return m_api ? Answer(m_api->SetEffectPoints(nullptr, nullptr)) : Error::Unsupported; }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        const WXL_AmountsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Amounts>
    {
        using Table                           = WXL_AmountsApi;
        static constexpr const char* kName    = WXL_AMOUNTS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_AMOUNTS_API_VERSION;
    };
}
