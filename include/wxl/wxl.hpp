// SPDX-License-Identifier: GPL-3.0-or-later
// Everything an extension usually needs, for `#include <wxl/wxl.hpp>` and `using namespace wxl;`. Hooks, interceptors
// and patches are the 32-bit client's: an x86-64 build gets the rest.

#pragma once

#include "wxl/AllSettings.hpp"
#include "wxl/Core.hpp"
#include "wxl/CoreServices.hpp"
#include "wxl/Ecs.hpp"
#include "wxl/Events.hpp"
#include "wxl/Export.hpp"
#include "wxl/Extension.hpp"
#include "wxl/Files.hpp"
#include "wxl/Interface.hpp"
#include "wxl/Listener.hpp"
#include "wxl/Log.hpp"
#include "wxl/LuaValues.hpp"
#include "wxl/Profiles.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/Settings.hpp"
#include "wxl/Signal.hpp"
#include "wxl/Storage.hpp"

#if defined(WXL_ARCH_X86)
#include "wxl/Hook.hpp"
#include "wxl/Intercept.hpp"
#include "wxl/Patch.hpp"
#endif
