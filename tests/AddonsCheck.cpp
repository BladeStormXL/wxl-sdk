// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-addons-check.exe: wxl::Addons over a table that notes the names it was given, whose answers the check then asks for.

#include "FakeCore.hpp"

#include "wxl/Addons.hpp"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    struct Added
    {
        WXL_AddonAnswers answers;
        void*            user;
    };
    std::map<std::string, Added> g_added;
    int                          g_answer = WXL_OK;

    int __cdecl Add(const char* name, const WXL_AddonAnswers* answers, void* user)
    {
        if (g_answer == WXL_OK) g_added[name] = { *answers, user };
        return g_answer;
    }
    int __cdecl   Remove(const char* name) { return g_added.erase(name) ? WXL_OK : WXL_E_NOT_FOUND; }
    WXL_AddonsApi g_addons = { sizeof(WXL_AddonsApi), WXL_ADDONS_API_VERSION, &Add, &Remove };

    template <class T>
    Error Code(const Result<T>& result) { return result ? Error{} : result.Code(); }

    /// What an extension must say, and nothing more.
    struct Least final : AddonSource
    {
        uint32_t State(const char*) override { return WXL_ADDON_NOT_LOADED; }
        bool     Load(const char*) override { return false; }
    };
    struct Whole final : AddonSource
    {
        std::string   loaded;
        AddonLoadable loadable;

        uint32_t      State(const char* name) override { return loaded == name ? WXL_ADDON_LOADED : WXL_ADDON_NOT_LOADED; }
        AddonLoadable Loadable(const char*, bool demand) override { return demand ? loadable : AddonLoadable{ WXL_ADDON_DEMAND_LOADED }; }
        bool          Load(const char* name) override { return loaded = name, true; }
        std::optional<std::string> Metadata(const char* name, const char* key) override
        {
            if (std::strcmp(key, "Title")) return std::nullopt;
            return std::string("The addon ") + name;
        }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    static Least least;
    static Whole whole;

    // Absent, as on a client without it.
    Service<Addons> addons;
    const Addons    none;
    CHECK(!addons && !none && !none.Table() && Code(none.Add("One", whole)) == Error::Unsupported &&
          Code(none.Remove("One")) == Error::Unsupported);

    fake::g_services.push_back({ WXL_ADDONS_API_NAME, WXL_ADDONS_API_VERSION, &g_addons });
    CHECK(addons && addons->Table() == &g_addons && addons->Add("One", whole) && addons->Add("Two", whole) && addons->Add("Three", least));
    CHECK(g_added.size() == 3 && g_added["Two"].user == g_added["One"].user && g_added["Three"].user != g_added["One"].user);
    const Added&                  one = g_added["One"];
    const WXL_AddonAnswers&       a   = one.answers;
    uint32_t                      why = 7, dependency = 7;
    CHECK(a.structSize == sizeof a && !a.reserved && a.State(one.user, "One") == WXL_ADDON_NOT_LOADED);
    CHECK(a.Load(one.user, "One") == 1 && a.State(one.user, "One") == WXL_ADDON_LOADED && a.State(one.user, "Two") == WXL_ADDON_NOT_LOADED);
    CHECK(a.Loadable(one.user, "One", 1, &why, &dependency) == 1 && !why && !dependency);
    CHECK(a.Loadable(one.user, "One", 0, &why, &dependency) == 0 && why == WXL_ADDON_DEMAND_LOADED && !dependency);
    whole.loadable = { WXL_ADDON_NO_REASON, WXL_ADDON_DISABLED };
    CHECK(a.Loadable(one.user, "One", 1, &why, &dependency) == 0 && !why && dependency == WXL_ADDON_DISABLED);
    const char* const title = a.Metadata(one.user, "One", "Title");
    CHECK(title && !std::strcmp(title, "The addon One") && !a.Metadata(one.user, "One", "Notes"));

    // What a source leaves out.
    const Added& three = g_added["Three"];
    CHECK(three.answers.Loadable(three.user, "Three", 0, &why, &dependency) == 1 && !why && !dependency &&
          !three.answers.Load(three.user, "Three") && !three.answers.Metadata(three.user, "Three", "Title"));

    CHECK(addons->Remove("Three") && Code(addons->Remove("Three")) == Error::NotFound && g_added.size() == 2);
    g_answer = WXL_E_DENIED;
    CHECK(Code(addons->Add("Four", whole)) == Error::Denied && g_added.size() == 2);

    for (const std::string& why : fake::g_refused)
    {
        std::printf("FAIL refused: %s\n", why.c_str());
        ++g_failures;
    }
    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
