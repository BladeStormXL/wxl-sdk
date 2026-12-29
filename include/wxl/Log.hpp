// SPDX-License-Identifier: GPL-3.0-or-later
// Log::Info("loaded {} tables", n): std::format syntax, formatted on the stack, under the extension's name.

#pragma once

#include "wxl/Core.hpp"

#include <cstddef>
#include <format>
#include <utility>

// Which lines are compiled: 1, all of them; 0, the errors alone. The build type says it (NDEBUG: 0), and the CMake
// option WXL_LOG_VERBOSE, ON or OFF, says otherwise for a whole build. One value for all that goes into one DLL.
#if !defined(WXL_LOG_VERBOSE)
#if defined(NDEBUG)
#define WXL_LOG_VERBOSE 0
#else
#define WXL_LOG_VERBOSE 1
#endif
#endif

namespace wxl
{
    /// One line in the core's log, tagged with the extension's name. Nothing is formatted below the
    /// core's threshold (WXL_LOG_LEVEL); a line longer than kLineSize - 1 bytes is cut, never inside a character.
    ///
    /// In a build without kVerbose, Trace, Debug, Info and Warn are nothing: no call, no format, no text in the DLL. Their
    /// arguments are those of a function, though: one that calls something is still evaluated. WXL_LOG evaluates none.
    class Log
    {
    public:
        static constexpr std::size_t kLineSize = 1024;

        /// Whether the lines below Error are compiled. `if constexpr (Log::kVerbose)` around what is counted for a line only.
        static constexpr bool kVerbose = WXL_LOG_VERBOSE != 0;

        static constexpr int kTrace = WXL_LOG_TRACE;
        static constexpr int kDebug = WXL_LOG_DEBUG;
        static constexpr int kInfo  = WXL_LOG_INFO;
        static constexpr int kWarn  = WXL_LOG_WARN;
        static constexpr int kError = WXL_LOG_ERROR;

        /// Whether this build has the lines at `level` (WXL_LOG_*).
        static constexpr bool Compiled(int level) { return kVerbose || level >= WXL_LOG_ERROR; }

        template <class... A>
        WXL_FORCEINLINE static void Trace(std::format_string<A...> format, A&&... args)
        {
            if constexpr (kVerbose) Put(WXL_LOG_TRACE, format, std::forward<A>(args)...);
        }
        template <class... A>
        WXL_FORCEINLINE static void Debug(std::format_string<A...> format, A&&... args)
        {
            if constexpr (kVerbose) Put(WXL_LOG_DEBUG, format, std::forward<A>(args)...);
        }
        template <class... A>
        WXL_FORCEINLINE static void Info(std::format_string<A...> format, A&&... args)
        {
            if constexpr (kVerbose) Put(WXL_LOG_INFO, format, std::forward<A>(args)...);
        }
        template <class... A>
        WXL_FORCEINLINE static void Warn(std::format_string<A...> format, A&&... args)
        {
            if constexpr (kVerbose) Put(WXL_LOG_WARN, format, std::forward<A>(args)...);
        }
        template <class... A>
        static void Error(std::format_string<A...> format, A&&... args)
        {
            Put(WXL_LOG_ERROR, format, std::forward<A>(args)...);
        }

        /// Whether a line at `level` (WXL_LOG_*) reaches the log.
        WXL_FORCEINLINE static bool Enabled(int level) { return Compiled(level) && Reaches(level); }

        /// A line at a level known only at run time.
        template <class... A>
        WXL_FORCEINLINE static void Write(int level, std::format_string<A...> format, A&&... args)
        {
            if (Compiled(level)) Put(level, format, std::forward<A>(args)...);
        }

    private:
        static bool Reaches(int level) { return Api() && level >= detail::g_link.level; }

        template <class... A>
        static void Put(int level, std::format_string<A...> format, A&&... args)
        {
            if (!Reaches(level)) return;
            char line[kLineSize];
            const auto end = std::format_to_n(line, kLineSize - 1, format, std::forward<A>(args)...);
            const std::size_t length = end.size < 0 ? 0 : static_cast<std::size_t>(end.size);
            line[length < kLineSize ? length : WholeCharacters(line, kLineSize - 1)] = '\0';
            Api()->Log(level, ExtensionName(), "%s", line);
        }
    };
}

/// WXL_LOG(Info, "{} rows", Count()): Log::Info, with arguments evaluated only when the line is written, in any build.
/// The first word is Trace, Debug, Info, Warn or Error.
#define WXL_LOG(Severity, ...)                                                                                        \
    do                                                                                                                \
    {                                                                                                                 \
        if constexpr (::wxl::Log::Compiled(::wxl::Log::k##Severity))                                                  \
        {                                                                                                             \
            if (::wxl::Log::Enabled(::wxl::Log::k##Severity)) ::wxl::Log::Severity(__VA_ARGS__);                      \
        }                                                                                                             \
    } while (0)
