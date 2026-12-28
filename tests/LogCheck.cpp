// SPDX-License-Identifier: GPL-3.0-or-later
// Log and WXL_LOG in a build that has every line and in one that has the errors alone. Built three times: as the build
// type or the option says (LOG_EXPECTED is what that must be), and with each value (LOG_FORCED).

#if defined(LOG_FORCED)
#undef WXL_LOG_VERBOSE
#define WXL_LOG_VERBOSE LOG_FORCED
#define LOG_EXPECTED LOG_FORCED
#endif

#include "FakeCore.hpp"

#include "wxl/Log.hpp"

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using wxl::Log;

    static_assert(Log::kVerbose == (LOG_EXPECTED != 0));
    static_assert(Log::Compiled(WXL_LOG_ERROR) && Log::Compiled(WXL_LOG_WARN) == Log::kVerbose && Log::Compiled(WXL_LOG_TRACE) == Log::kVerbose);

    int g_counted = 0;
    WXL_NOINLINE int Count() { return ++g_counted; }

    size_t Lines() { return fake::g_log.size(); }

    /// Whether this program's file holds `first` and `second` in a row, which its code never writes so.
    bool Holds(const std::string& first, const std::string& second)
    {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        std::ifstream     file(path, std::ios::binary);
        const std::string bytes{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
        return bytes.find(first + second) != std::string::npos;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    constexpr size_t kLine = Log::kVerbose ? 1 : 0;

    // Before the core's table: nothing is written, and nothing counted.
    WXL_LOG(Error, "{}", Count());
    CHECK(g_counted == 0 && !Log::Enabled(WXL_LOG_ERROR));

    static WXL_Api api = fake::MakeApi();
    CHECK(wxl::Bind(&api, "log-check"));
    wxl::detail::g_link.level = WXL_LOG_TRACE;

    // Each line below an error is there or is nothing; an error is always there.
    size_t before = Lines();
    Log::Trace("a trace {}", 1);
    Log::Debug("a debug {}", 2);
    Log::Info("kept-or-not-by-the-function {}", 3);
    Log::Warn("a warning {}", 4);
    CHECK(Lines() == before + 4 * kLine && fake::Logged("log-check: a warning 4") == Log::kVerbose);
    Log::Error("an error {}", 5);
    CHECK(Lines() == before + 4 * kLine + 1 && fake::Logged("log-check: an error 5"));

    // The arguments of WXL_LOG are evaluated for a line that is written, and for no other.
    before = Lines();
    WXL_LOG(Info, "kept-or-not-by-the-macro {}", Count());
    WXL_LOG(Warn, "no argument");
    CHECK(g_counted == int(kLine) && Lines() == before + 2 * kLine);
    WXL_LOG(Error, "an error {}", Count());
    CHECK(g_counted == int(kLine) + 1 && Lines() == before + 2 * kLine + 1);
    wxl::detail::g_link.level = WXL_LOG_ERROR + 1;
    WXL_LOG(Info, "{}", Count());
    WXL_LOG(Error, "{}", Count());
    CHECK(g_counted == int(kLine) + 1 && Lines() == before + 2 * kLine + 1);
    wxl::detail::g_link.level = WXL_LOG_TRACE;

    // One statement, whatever follows.
    if (g_counted < 0) WXL_LOG(Info, "never");
    else ++g_counted;

    // Those of the functions are a function's: what they do is done in both builds.
    g_counted = 0;
    Log::Info("{}", Count());
    CHECK(g_counted == 1);

    // A level known only at run time, and what is counted under Enabled.
    before = Lines();
    for (int level = WXL_LOG_TRACE; level <= WXL_LOG_ERROR; ++level) Log::Write(level, "level {}", level);
    CHECK(Lines() == before + 4 * kLine + 1 && fake::Logged("log-check: level 4"));
    CHECK(Log::Enabled(WXL_LOG_INFO) == Log::kVerbose && Log::Enabled(WXL_LOG_ERROR));

    // Not compiled: the text is not in the program. The function's needs the optimiser for that.
    CHECK(Holds("an error", " {}"));
    CHECK(Holds("kept-or-not", "-by-the-macro") == Log::kVerbose);
#if defined(__OPTIMIZE__)
    CHECK(Holds("kept-or-not", "-by-the-function") == Log::kVerbose);
#endif

    std::printf("%s: %d failure(s)\n", Log::kVerbose ? "every line" : "the errors alone", g_failures);
    return g_failures == 0 ? 0 : 1;
}
