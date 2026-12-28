// SPDX-License-Identifier: GPL-3.0-or-later
// Variables: the wxl.variables service in C++, settings the client keeps among its own.
//
//     Service<Variables> variables;
//     if (!variables) return; // a 32-bit client
//     variables->Declare("myAddonScale", "1", Variables::Account); // in OnStart, each time
//     variables->OnChange([](const VariableChange& change) { if (change.Is("myAddonScale")) Log::Info("now {}", change.value); });

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Variables.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

namespace wxl
{
    /// One change, valid during the call that tells it.
    struct VariableChange
    {
        const char* name;
        const char* value;
        uint32_t    why; ///< WXL_VARIABLE_SET, _READ or _ENDED; 0 from OnAnyChange, which does not tell it

        /// Whether it is the setting `other`; the case of the letters does not count.
        bool Is(const char* other) const
        {
            const auto  small = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
            const char* a     = name;
            for (; *a && small(*a) == small(*other); ++a) ++other;
            return !*a && !*other;
        }
    };

    /// `Service<Variables> variables;`. Absent on a 32-bit client, and on a 64-bit one that keeps none. The functions are those of
    /// wxl/abi/Variables.h, which says when a value counts; main thread only.
    class Variables
    {
    public:
        /// Where a setting is kept.
        static constexpr uint32_t Machine = WXL_VARIABLE_MACHINE, Account = WXL_VARIABLE_ACCOUNT, Character = WXL_VARIABLE_CHARACTER;

        Variables() = default;
        explicit Variables(const WXL_VariablesApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_VariablesApi* Table() const { return m_api; }

        /// Declares a setting with its default: in OnStart, each time. Error::InvalidArgument for what can never be one,
        /// Error::Denied for a name that is taken, or declared otherwise.
        Result<void> Declare(const char* name, const char* value, uint32_t scope) const
        {
            return m_api ? Answer(m_api->Declare(name, value, scope)) : Error::Unsupported;
        }

        /// The value of any setting GetCVar finds; empty for an unknown name.
        std::string Get(const char* name) const
        {
            if (!m_api) return {};
            char           buffer[256];
            const uint32_t length = m_api->Get(name, buffer, sizeof buffer);
            if (length < sizeof buffer) return std::string(buffer, length);
            std::string whole(length, '\0');
            m_api->Get(name, whole.data(), length + 1);
            return whole;
        }

        /// Sets a declared setting. Error::Denied for another one, and for the one a change is being told of.
        Result<void> Set(const char* name, const char* value) const { return m_api ? Answer(m_api->Set(name, value)) : Error::Unsupported; }

        /// Calls handler(const VariableChange&) after each change of any declared setting. The handler is a lambda without captures.
        template <class F>
        Result<void> OnChange(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Variables: the change handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, const VariableChange&>, "Variables: the change handler takes `const VariableChange&`");
            if (!m_api) return Error::Unsupported;
            return Answer(m_api->OnChange([](void*, const char* name, const char* value, uint32_t why) {
                detail::Boundary([&] { F{}(VariableChange{ name, value, why }); });
            }, nullptr));
        }

        /// Whether this core and this client have OnAnyChange.
        bool CanTellAny() const { return m_api && m_api->structSize >= offsetof(WXL_VariablesApi, OnAnyChange) + sizeof m_api->OnAnyChange; }

        /// Calls handler(const VariableChange&) at the next frame for each setting of the client, declared or not, that has another value,
        /// whoever gave it; what a file gives is not told. The handler is a lambda without captures. Error::Unsupported: see CanTellAny.
        template <class F>
        Result<void> OnAnyChange(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Variables: the change handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, const VariableChange&>, "Variables: the change handler takes `const VariableChange&`");
            if (!CanTellAny()) return Error::Unsupported;
            return Answer(m_api->OnAnyChange([](void*, const char* name, const char* value) {
                detail::Boundary([&] { F{}(VariableChange{ name, value, 0 }); });
            }, nullptr));
        }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        const WXL_VariablesApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Variables>
    {
        using Table                           = WXL_VariablesApi;
        static constexpr const char* kName    = WXL_VARIABLES_API_NAME;
        static constexpr uint32_t    kVersion = WXL_VARIABLES_API_VERSION;
    };
}
