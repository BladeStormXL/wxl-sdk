// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-fake-host: loads one extension as the core would, without a client, and reports what it asked for.

#include "FakeCore.hpp"
#include "FakeFiles.hpp"
#include "FakeHooks.hpp"
#include "FakeInterface.hpp"
#include "FakeLuaValues.hpp"
#include "FakeScript.hpp"

#include "wxl/Events.hpp"
#include "wxl/Log.hpp"
#include "wxl/abi/Plugin.h"
#include "wxl/abi/Settings.h"
#include "wxl/abi/Storage.h"
#include "wxl/detail/Manifest.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    // --- wxl.settings: the declared settings, at their defaults until set ---------------------------
    struct Setting
    {
        WXL_SettingDecl decl;
        std::string     section, key, value, doc, ui;
    };
    std::vector<Setting>* g_settings = new std::vector<Setting>; // left to the process exit

    Setting* FindSetting(const char* key)
    {
        for (Setting& s : *g_settings)
            if (key && s.key == key) return &s;
        return nullptr;
    }

    int __cdecl SettingsDeclare(const WXL_SettingDecl* decls, uint32_t count)
    {
        if (!decls && count) return WXL_E_INVALID_ARGUMENT;
        g_settings->clear();
        for (uint32_t i = 0; i < count; ++i)
        {
            const WXL_SettingDecl& d = decls[i];
            if (!d.key || !d.value || d.kind > WXL_SETTING_KIND_TEXT)
            {
                fake::g_refused.push_back("wxl.settings: a declaration without a key, a default or a known kind");
                return WXL_E_INVALID_ARGUMENT;
            }
            g_settings->push_back(Setting{ d, d.section ? d.section : "", d.key, d.value, d.doc ? d.doc : "",
                                           d.ui ? d.ui : "" });
        }
        std::printf("settings: %u declared\n", count);
        return WXL_OK;
    }

    int __cdecl SettingsGet(const char* key, char* buffer, uint32_t capacity, uint32_t* length)
    {
        const Setting* s = FindSetting(key);
        if (!s) return WXL_E_NOT_FOUND;
        if (!length) return WXL_E_INVALID_ARGUMENT;
        *length = uint32_t(s->value.size());
        if (!buffer || capacity <= s->value.size()) return WXL_E_INVALID_ARGUMENT;
        std::memcpy(buffer, s->value.c_str(), s->value.size() + 1);
        return WXL_OK;
    }

    int __cdecl SettingsSet(const char* key, const char* value)
    {
        Setting* s = FindSetting(key);
        if (!s) return WXL_E_NOT_FOUND;
        if (!value) return WXL_E_INVALID_ARGUMENT;
        s->value = value;
        const wxl::events::SettingChangedArgs args{ "extension", s->key.c_str(), s->value.c_str() };
        fake::Raise<wxl::events::Event::OnSettingChanged>(args);
        return WXL_OK;
    }

    int __cdecl SettingsVisit(WXL_SettingVisitFn fn, void* user)
    {
        if (!fn) return WXL_E_INVALID_ARGUMENT;
        for (const Setting& s : *g_settings)
        {
            WXL_SettingDecl d = s.decl;
            d.section = s.section.c_str();
            d.key     = s.key.c_str();
            d.value   = s.value.c_str();
            d.doc     = s.doc.c_str();
            d.ui      = s.ui.c_str();
            fn(user, "extension", &d);
        }
        return WXL_OK;
    }

    int __cdecl SettingsSetOf(const char*, const char* key, const char* value) { return SettingsSet(key, value); }

    const WXL_SettingsApi g_settingsApi = { sizeof(WXL_SettingsApi), WXL_SETTINGS_API_VERSION, &SettingsDeclare,
                                            &SettingsGet, &SettingsSet, &SettingsVisit, &SettingsSetOf };

    // --- wxl.storage: registrations, reported; a read through wxl.files asks the redirects, then the providers ---
    std::vector<WXL_RedirectFn>* g_redirects = new std::vector<WXL_RedirectFn>; // left to the process exit
    std::vector<WXL_ProvideFn>*  g_providers = new std::vector<WXL_ProvideFn>;

    void __cdecl StorageProvider(WXL_ProvideFn fn)
    {
        CHECK(fn != nullptr);
        if (fn) g_providers->push_back(fn);
        std::printf("storage: a provider\n");
    }

    void __cdecl StorageTransform(const char* suffix, WXL_TransformFn fn)
    {
        CHECK(suffix && *suffix && fn);
        std::printf("storage: a transform for '%s': refused, the core has none\n", suffix ? suffix : "?");
    }

    void __cdecl StorageRedirect(WXL_RedirectFn fn)
    {
        CHECK(fn != nullptr);
        if (fn) g_redirects->push_back(fn);
        std::printf("storage: a redirect\n");
    }

    bool StorageServed(std::string& name, std::vector<uint8_t>& bytes)
    {
        // What a redirect or a provider reads itself is not offered to them again.
        static bool asking = false;
        if (asking) return false;
        struct Asking
        {
            Asking() { asking = true; }
            ~Asking() { asking = false; }
        } scope;
        for (const WXL_RedirectFn redirect : *g_redirects)
        {
            char other[260] = {};
            if (!redirect(name.c_str(), other, sizeof other)) continue;
            other[sizeof other - 1] = 0;
            if (!other[0]) continue; // a claim with an empty name is a decline
            name = other;
            break;
        }
        const WXL_ByteSink sink{ &bytes, [](void* ctx, const void* data, unsigned int size) {
                                    auto&      out  = *static_cast<std::vector<uint8_t>*>(ctx);
                                    const auto from = static_cast<const uint8_t*>(data);
                                    out.insert(out.end(), from, from + size);
                                } };
        for (const WXL_ProvideFn provide : *g_providers)
        {
            bytes.clear();
            if (provide(name.c_str(), &sink)) return true;
        }
        bytes.clear();
        return false;
    }

    const WXL_StorageApi g_storageApi = { sizeof(WXL_StorageApi), WXL_STORAGE_API_VERSION, &StorageProvider,
                                          &StorageTransform, &StorageRedirect };

    // --- the manifest --------------------------------------------------------------------------------
    std::string StringMember(const std::string& json, const char* name)
    {
        const std::regex re(std::string("\"") + name + "\"\\s*:\\s*\"([^\"]*)\"");
        std::smatch m;
        return std::regex_search(json, m, re) ? m[1].str() : std::string();
    }

    void List(const char* what, const std::vector<std::string>& items)
    {
        for (const std::string& item : items) std::printf("%s: %s\n", what, item.c_str());
    }

    // --- what is played once the extension has started, in the order of the command line ------------
    struct Step
    {
        std::string what, value; // "--load", "--update", "--call", "--call-addon" or "--call-hookable", and its argument
    };

    /// "glue", "game", "reload" (the game interface again) or "addon:<name>".
    bool PlayLoad(const std::string& which)
    {
        // A glue or a game load is a new interface: the widgets and the kept functions of the one before end.
        if (which == "glue" || which == "game" || which == "reload") fake::script::Reload();
        if (which == "glue") fake::ui::Load(WXL_INTERFACE_GLUE);
        else if (which == "game" || which == "reload") fake::ui::Load(WXL_INTERFACE_GAME);
        else if (which.rfind("addon:", 0) == 0 && which.size() > 6) fake::ui::Load(WXL_INTERFACE_ADDON, which.c_str() + 6);
        else return false;
        return true;
    }

    /// "Name", or "Name 3 text true nil {1, 2, key=value}": the arguments are split at spaces, a number, true, false,
    /// nil, a string or a table (FakeLuaValues.hpp has the whole form). `secure` false: called by an addon's code.
    bool PlayCall(const std::string& text, bool secure)
    {
        const size_t                 from = text.find_first_not_of(" \t");
        const size_t                 to   = text.find_first_of(" \t", from);
        std::vector<fake::ui::Value> args;
        if (from == std::string::npos || (to != std::string::npos && !fake::ui::ReadArguments(text.substr(to), args)))
            return false;
        const std::string name = text.substr(from, to == std::string::npos ? to : to - from);
        if (!fake::script::Has(name))
        {
            fake::ui::Call(name, args, nullptr, secure);
            return true;
        }
        // For a function of wxl.script, a word that starts with @ is a widget, made at its first use (@Name or
        // @Name:Type), and one that starts with & a script function that logs its arguments: &name is the client's
        // own, &Addon/name an addon's, and one named "raise" raises a script error.
        // A word #N is the script object of that number, and a name "type:method" calls a method of an object.
        for (fake::ui::Value& arg : args)
        {
            if (arg.type != 4 || arg.text.size() < 2) continue;
            const std::string word = arg.text.substr(1);
            if (arg.text[0] == '@')
            {
                const size_t      colon  = word.find(':');
                const std::string widget = word.substr(0, colon);
                WXL_Widget        handle = 0;
                for (size_t i = 0; i < fake::script::g_objects.size(); ++i)
                    if (fake::script::g_objects[i].alive && fake::script::g_objects[i].name == widget) handle = i + 1;
                if (!handle) handle = fake::script::Make(widget, colon == std::string::npos ? "Frame" : word.substr(colon + 1));
                arg = fake::script::WidgetValue(handle);
            }
            else if (arg.text[0] == '#')
                arg = fake::script::ObjectValue(WXL_Object(std::atoll(word.c_str()))); // #N: the object of that number
            else if (arg.text[0] == '&')
            {
                const size_t      slash = word.find('/');
                const std::string fn    = slash == std::string::npos ? word : word.substr(slash + 1);
                arg = fake::script::FunctionValue(
                    fn,
                    [fn](const std::vector<fake::ui::Value>& given) {
                        fake::script::Trace("%s got %s", fn.c_str(), given.empty() ? "nothing" : fake::ui::Show(given).c_str());
                        return fn != "raise";
                    },
                    slash == std::string::npos ? "" : word.substr(0, slash));
            }
        }
        fake::script::Run(name, args, nullptr, secure ? "" : "AnAddon");
        return true;
    }
}

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3)
    {
        std::printf("usage: wxl-fake-host <extension.dll> <wxl.json> [--world <mapId>] [--expect-log \"<line>\"]...\n"
                    "       [--load glue|game|reload|addon:<name>]... [--update <ms>]... [--call \"<function> [argument]...\"]...\n"
                    "       [--call-addon \"<function> [argument]...\"]... [--files <folder>] [--language <frFR>]\n"
                    "       [--hookable \"<function>[=<answer>]\"]... [--call-hookable \"<function> [argument]...\"]...\n"
                    "  --load, --update, --call and --call-addon are played in their order, after the first three\n"
                    "  frames: an interface load, one frame <ms> later, a call of a global function the extension added,\n"
                    "  by the client's own code or by an addon's. What the interface service and the script functions\n"
                    "  did is logged under \"interface\" and \"lua\".\n"
                    "  An argument is nil, true, false, a number, a word, \"a string\" (\\\" \\\\ \\n, \\0 a zero byte) or\n"
                    "  a table: {1, two, name=3, [4]=five, [\"a key\"]=true, in={x=1}}.\n"
                    "  For a function added through wxl.script, @Name or @Name:Type is a widget, made at its first use,\n"
                    "  &name a script function of the client's own code and &Addon/name one of an addon; each logs what\n"
                    "  it is called with under \"script\", and one named raise raises a script error. A glue or game\n"
                    "  load ends every widget and every kept function.\n"
                    "  --expect-log: the line must be logged; one of the extension's own (\"<name>: ...\") is not checked in a\n"
                    "  build that logs errors alone (WXL_LOG_VERBOSE).\n"
                    "  --hookable: a made-up function of the client that wxl.hooks can hook, and what it answers: a number, true or\n"
                    "  false. --call-hookable calls it as the client would, its hooks met, with four numbers or words at most;\n"
                    "  the answer is logged under \"hooks\". Without a --hookable there is no wxl.hooks, as on a client without it.\n"
                    "  --language: the language of the client, none unless said.\n"
                    "  --files: the folder wxl.files reads from, \"DBFilesClient\\Map.dbc\" being the file\n"
                    "  <folder>/dbfilesclient/map.dbc (lowercase); each read is logged under \"files\".\n");
        return 2;
    }
    int                      world = -1;
    std::vector<std::string> expected;
    std::vector<Step>        steps;
    for (int i = 3; i < argc; ++i)
    {
        if (!std::strcmp(argv[i], "--world") && i + 1 < argc) world = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--expect-log") && i + 1 < argc) expected.push_back(argv[++i]);
        else if (!std::strcmp(argv[i], "--files") && i + 1 < argc) fake::files::g_folder = argv[++i];
        else if (!std::strcmp(argv[i], "--language") && i + 1 < argc) fake::g_language = argv[++i];
        else if (!std::strcmp(argv[i], "--hookable") && i + 1 < argc)
        {
            if (fake::hooks::g_functions.empty()) fake::hooks::Publish();
            if (!fake::hooks::Add(argv[++i]))
            {
                std::printf("--hookable %s: <function>[=<number>|=true|=false], %zu at most\n", argv[i], fake::hooks::kMost);
                return 2;
            }
        }
        else if ((!std::strcmp(argv[i], "--load") || !std::strcmp(argv[i], "--update") ||
                  !std::strcmp(argv[i], "--call") || !std::strcmp(argv[i], "--call-addon") ||
                  !std::strcmp(argv[i], "--call-hookable")) &&
                 i + 1 < argc)
        {
            steps.push_back({ argv[i], argv[i + 1] });
            ++i;
        }
        else
        {
            std::printf("unknown argument: %s\n", argv[i]);
            return 2;
        }
    }

    // The manifest, as the core reads it before loading the DLL.
    std::ifstream     file(argv[2], std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    const std::string manifest = text.str();
    CHECK(!manifest.empty());
    char abi[32];
    std::snprintf(abi, sizeof abi, "%d.%d", WXL_SDK_VERSION_MAJOR, WXL_SDK_VERSION_MINOR);
    CHECK(StringMember(manifest, "abi") == abi);
    // The DLL's architecture, which the core reads before it loads it: it refuses one that is absent.
    CHECK(StringMember(manifest, "arch") == wxl::kArch);
    const std::string id      = StringMember(manifest, "id");
    const std::string version = StringMember(manifest, "version");
    const std::string load = StringMember(manifest, "load");
    fake::g_lowLevel = std::regex_search(manifest, std::regex("\"low_level\"\\s*:\\s*true"));
    CHECK(load.empty() || load == "engine" || load == "before-archives" || load == "startup");

    HMODULE module = LoadLibraryA(argv[1]);
    CHECK(module != nullptr);
    if (!module) return 1;

    const auto query = reinterpret_cast<WXL_QueryFn>(GetProcAddress(module, "WXL_Query"));
    const auto entry = reinterpret_cast<WXL_LoadFn>(GetProcAddress(module, "WXL_Load"));
    CHECK(query && entry);
    if (!query || !entry) return 1;

    const WXL_PluginInfo* info = query();
    CHECK(info != nullptr);
    if (!info) return 1;
    CHECK(info->structSize == sizeof(WXL_PluginInfo));
    CHECK(info->apiVersion == WXL_API_VERSION);
    CHECK(info->clientBuild == WXL_CLIENT_BUILD);
    CHECK(info->sdkVersion == WXL_SDK_VERSION);
    CHECK(info->name && *info->name);
    if (!id.empty() && info->name) CHECK(id == info->name);
    if (!version.empty()) CHECK(info->pluginVersion == wxl::detail::PackVersion(version.c_str()));
    std::printf("extension: %s %s, load %s\n", info->name ? info->name : "?",
                version.empty() ? "(no version)" : version.c_str(), load.empty() ? "engine" : load.c_str());

    fake::Publish(WXL_SETTINGS_API_NAME, WXL_SETTINGS_API_VERSION, const_cast<WXL_SettingsApi*>(&g_settingsApi));
    fake::Publish("wxl.storage", WXL_STORAGE_API_VERSION, const_cast<WXL_StorageApi*>(&g_storageApi));
    fake::ui::PublishServices();
    fake::ui::PublishLuaValues();
    fake::script::Publish();
    fake::files::g_served = &StorageServed;
    fake::files::PublishFiles();
    const size_t ours = fake::g_services.size();

    const std::string name = info->name ? info->name : "?";
    const WXL_Api api    = fake::MakeApi();
    const int     loaded = entry(&api);
    CHECK(loaded != 0);
    std::printf("WXL_Load: %d\n", loaded);

    fake::Raise<wxl::events::Event::OnExtensionsLoaded>({ 1 });
    for (uint32_t i = 0; i < 3; ++i) fake::Raise<wxl::events::Event::OnUpdate>({ 0.016f, 100 + 16 * i });
    uint32_t timeMs = 100 + 16 * 2;
    for (const Step& step : steps)
    {
        if (step.what == "--load")
        {
            if (!PlayLoad(step.value))
            {
                std::printf("FAIL --load %s: glue, game, reload or addon:<name>\n", step.value.c_str());
                ++g_failures;
            }
        }
        else if (step.what == "--update")
        {
            const uint32_t ms = uint32_t(std::atoi(step.value.c_str()));
            timeMs += ms;
            // No script variable outlives a call here: what the extension does not hold is collected, and ends.
            fake::script::Collect();
            fake::script::Frame();
            fake::Raise<wxl::events::Event::OnUpdate>({ float(ms) / 1000.0f, timeMs });
        }
        else if (step.what == "--call-hookable")
        {
            if (fake::hooks::Call(step.value)) continue;
            std::printf("FAIL --call-hookable %s: a function of --hookable, and four arguments at most\n", step.value.c_str());
            ++g_failures;
        }
        else if (!PlayCall(step.value, step.what == "--call"))
        {
            std::printf("FAIL %s %s: the arguments are not in the form the usage gives\n", step.what.c_str(),
                        step.value.c_str());
            ++g_failures;
        }
    }
    if (world >= 0) fake::Raise<wxl::events::Event::OnWorldEnter>({ uint32_t(world) });

    for (const fake::Entry* e : fake::g_entries)
        if (e && !e->ended && e->event < uint32_t(wxl::events::Event::Count))
            std::printf("connects: %s\n", wxl::events::Name(wxl::events::Event(e->event)));
    for (size_t i = ours; i < fake::g_services.size(); ++i)
        std::printf("publishes: %s v%u\n", fake::g_services[i].name.c_str(), fake::g_services[i].version);
    List("asks", fake::g_lookups);

    // Unloading stops the extension: OnStop runs, and every connection it made ends.
    const size_t logged = fake::g_log.size();
    FreeLibrary(module);
    List("log", fake::g_log);
    if (fake::g_log.size() > logged) std::printf("stop: %zu line(s) logged\n", fake::g_log.size() - logged);
    for (const fake::Entry* e : fake::g_entries)
        if (e && !e->ended && e->event < uint32_t(wxl::events::Event::Count))
        {
            std::printf("FAIL still connected once unloaded: %s\n", wxl::events::Name(wxl::events::Event(e->event)));
            ++g_failures;
        }
    for (const std::string& line : expected)
    {
        if (fake::Logged(line)) continue;
        // This host is built as the extension is: with the errors alone, what is missing may be a line they do not have.
        if (!wxl::Log::kVerbose && line.starts_with(name + ": "))
        {
            std::printf("not checked, this build logs errors alone: %s\n", line.c_str());
            continue;
        }
        std::printf("FAIL not logged: %s\n", line.c_str());
        ++g_failures;
    }

    std::printf("%d failure(s)\n", g_failures);
    // Without this process's static destructors: the fake core outlives anything the extension left.
    ExitProcess(g_failures == 0 ? 0 : 1);
}
