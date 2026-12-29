// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-variables-check.exe: wxl::Variables over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Variables.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int            g_answer = WXL_OK;
    std::string    g_asked, g_value, g_heard;
    WXL_VariableFn g_change = nullptr;

    int __cdecl Declare(const char* name, const char* value, uint32_t scope)
    {
        g_asked = std::string(name) + "=" + value + " " + std::to_string(scope);
        return g_answer;
    }
    uint32_t __cdecl Get(const char*, char* out, uint32_t size)
    {
        if (out && size) out[g_value.copy(out, size - 1)] = 0;
        return static_cast<uint32_t>(g_value.size());
    }
    int __cdecl Set(const char* name, const char* value) { return g_asked = std::string(name) + "=" + value, g_answer; }
    int __cdecl OnChange(WXL_VariableFn fn, void*) { return g_change = fn, g_answer; }
    WXL_AnyVariableFn g_any = nullptr;
    int __cdecl OnAnyChange(WXL_AnyVariableFn fn, void*) { return g_any = fn, g_answer; }
    WXL_VariablesApi g_variables = { sizeof(WXL_VariablesApi), WXL_VARIABLES_API_VERSION, &Declare, &Get, &Set, &OnChange, &OnAnyChange };

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // Absent, as on a client without it: nothing is asked.
    Service<Variables> variables;
    CHECK(!variables);
    const Variables none;
    CHECK(!none && !none.Table() && Code(none.Declare("a", "1", Variables::Machine)) == Error::Unsupported && none.Get("a").empty());
    CHECK(Code(none.Set("a", "1")) == Error::Unsupported && Code(none.OnChange([](const VariableChange&) {})) == Error::Unsupported && g_asked.empty());

    fake::g_services.push_back({ WXL_VARIABLES_API_NAME, WXL_VARIABLES_API_VERSION, &g_variables });
    CHECK(variables && variables->Table() == &g_variables);
    CHECK(variables->Declare("tryScale", "1", Variables::Character) && g_asked == "tryScale=1 3" && variables->Set("tryScale", "2") && g_asked == "tryScale=2");
    g_answer = WXL_E_DENIED;
    CHECK(Code(variables->Set("tryScale", "2")) == Error::Denied && Code(variables->Declare("tryScale", "2", Variables::Account)) == Error::Denied);
    g_answer = WXL_OK;
    // A value of the client's own may be longer than any declared here.
    for (const size_t length : { 0u, 1u, 255u, 256u, 2000u })
    {
        g_value.assign(length, 'v');
        CHECK(variables->Get("tryScale") == g_value);
    }
    CHECK(variables->OnChange([](const VariableChange& change) {
        g_heard = std::string(change.name) + "=" + change.value + " " + std::to_string(change.why) + (change.Is("TRYsCALE") ? " it" : "") +
                  (change.Is("tryScal") || change.Is("tryScales") || change.Is("") ? " WRONG" : "");
    }) && g_change);
    g_change(nullptr, "tryScale", "3", WXL_VARIABLE_READ);
    CHECK(g_heard == "tryScale=3 2 it");

    // Every setting: a table that ends before the member is not asked.
    const auto any = [](const VariableChange& change) { g_heard = std::string(change.name) + "=" + change.value + " any" + std::to_string(change.why); };
    CHECK(!none.CanTellAny() && Code(none.OnAnyChange(any)) == Error::Unsupported);
    g_variables.structSize = offsetof(WXL_VariablesApi, OnAnyChange);
    CHECK(!variables->CanTellAny() && Code(variables->OnAnyChange(any)) == Error::Unsupported && !g_any && variables->Set("tryScale", "2"));
    g_variables.structSize = sizeof g_variables;
    CHECK(variables->CanTellAny() && variables->OnAnyChange(any) && g_any);
    g_any(nullptr, "clientOwn", "4");
    CHECK(g_heard == "clientOwn=4 any0");
    g_answer = WXL_E_UNSUPPORTED;
    CHECK(Code(variables->OnAnyChange(any)) == Error::Unsupported);
    g_answer = WXL_OK;
    CHECK(fake::g_refused.empty());

    // A refusal is one of a place or a moment as well as one of a permission.
    CHECK(std::string_view(Message(Error::Denied)).find("not allowed") == 0 && std::string_view(Message(Error::Denied)).find("wxl.json") != std::string_view::npos);

    std::printf("variables-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
