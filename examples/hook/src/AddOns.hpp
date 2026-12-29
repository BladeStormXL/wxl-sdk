// SPDX-License-Identifier: GPL-3.0-or-later
// WRITTEN BY HAND, as an example of the form and for the tests: one function of game/ui/addons/AddOns.cpp of the client. The headers of all
// its functions are made from its program, one for each of its source files, for one version of it, and are not part of the SDK.

#pragma once

#include <cstdint>

namespace wxl::hooks
{
    struct IsAddOnLoaded
    {
        using Function = bool(const char* name);
        static constexpr const char* Name      = "IsAddOnLoaded";
        static constexpr uint64_t    Signature = 0x3D31AA2B3AE3F315ull;
        static constexpr uint64_t    Layout    = 0xCBF29CE484222325ull;
    };
}
