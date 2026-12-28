// SPDX-License-Identifier: GPL-3.0-or-later
// Interface: the core's interface service in C++, events of an extension's own and what runs around an interface load.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/Result.hpp"
#include "wxl/Script.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <tuple>
#include <type_traits>

namespace wxl
{
    namespace detail
    {
        /// What an event is raised with as a plain value: a number, a boolean, a C string or nullptr (nil).
        template <class T>
        concept InterfaceValue = std::is_arithmetic_v<T> || std::is_null_pointer_v<T> ||
                                 std::is_convertible_v<const T&, const char*>;

        /// The wxl.lua table, kept once found; null while the core does not publish it.
        inline const WXL_LuaApi* InterfaceLua()
        {
            static const WXL_LuaApi* lua = nullptr;
            if (!lua && Api())
                lua = static_cast<const WXL_LuaApi*>(Api()->GetInterface(WXL_LUA_API_NAME, WXL_LUA_API_VERSION));
            return lua;
        }

        template <InterfaceValue T>
        void PushInterfaceValue(const WXL_LuaApi& lua, void* state, const T& value)
        {
            if constexpr (std::is_null_pointer_v<T>) lua.PushNil(state);
            else if constexpr (std::is_same_v<T, bool>) lua.PushBoolean(state, value ? 1 : 0);
            else if constexpr (std::is_arithmetic_v<T>) lua.PushNumber(state, static_cast<double>(value));
            else if (const char* text = value) lua.PushString(state, text);
            else lua.PushNil(state);
        }

        inline Result<void> InterfaceStatus(int status)
        {
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }
    }

    /// An interface event an extension declared, from Interface::AddEvent. Frames register for it by name with
    /// RegisterEvent and get it in OnEvent. Main thread only.
    class InterfaceEvent
    {
    public:
        InterfaceEvent() = default;
        InterfaceEvent(const WXL_InterfaceApi* api, WXL_InterfaceEvent event) : m_api(api), m_event(event) {}

        /// Whether the event was declared.
        explicit operator bool() const { return m_event != 0; }

        /// The event's number, for the C table.
        WXL_InterfaceEvent Id() const { return m_event; }

        /// Whether the interface in place has the event: false on a screen it was not declared for, and until the
        /// next load when it was declared after the interface was built.
        bool Ready() const { return m_event && m_api->EventReady(m_event) != 0; }

        /// Raises the event with plain values, in order: numbers, booleans, C strings, nullptr for nil.
        ///     tick.Raise(3, "three", true);
        /// The values are pushed through the wxl.lua service: without it an event with values is not raised and
        /// the answer is Error::Unsupported; an event without values does not need it. Error::NotFound while the
        /// interface in place does not have the event.
        template <detail::InterfaceValue... A>
        Result<void> Raise(const A&... values) const
        {
            if (!m_event) return Error::InvalidArgument;
            if constexpr (sizeof...(A) == 0) return detail::InterfaceStatus(m_api->Signal(m_event, nullptr, nullptr));
            else
            {
                struct Pack
                {
                    const WXL_LuaApi*       lua;
                    std::tuple<const A&...> values;
                };
                Pack pack{ detail::InterfaceLua(), std::tuple<const A&...>(values...) };
                if (!pack.lua) return Error::Unsupported;
                return detail::InterfaceStatus(m_api->Signal(m_event, [](void* user, void* state) -> int {
                    detail::Boundary([user, state] {
                        const Pack& p = *static_cast<const Pack*>(user);
                        std::apply([&](const A&... value) { (detail::PushInterfaceValue(*p.lua, state, value), ...); },
                                   p.values);
                    });
                    return static_cast<int>(sizeof...(A));
                }, &pack));
            }
        }

        /// Raises the event with what push(state) pushes through the wxl.lua functions; it answers how many
        /// values. A push may leave the lambda without returning (wxl/abi/Lua.h): nothing with a destructor in it.
        /// Error::InvalidArgument when the push raised a script error.
        template <class F>
            requires std::is_invocable_r_v<int, F&, void*> && (!detail::InterfaceValue<F>)
        Result<void> Raise(F&& push) const
        {
            if (!m_event) return Error::InvalidArgument;
            using Fn = std::remove_reference_t<F>;
            return detail::InterfaceStatus(m_api->Signal(m_event, [](void* user, void* state) -> int {
                int pushed = 0;
                detail::Boundary([&] { pushed = (*static_cast<Fn*>(user))(state); });
                return pushed;
            }, const_cast<void*>(static_cast<const void*>(&push))));
        }

    private:
        const WXL_InterfaceApi* m_api   = nullptr;
        WXL_InterfaceEvent      m_event = 0;
    };

    /// The core's interface service ("wxl.interface"): `Service<Interface> ui;`. Main thread only.
    class Interface
    {
    public:
        /// Which interface, joined with |: the login and character screens, the game interface (each /reload
        /// included), one addon's files.
        static constexpr uint32_t Glue  = WXL_INTERFACE_GLUE;
        static constexpr uint32_t Game  = WXL_INTERFACE_GAME;
        static constexpr uint32_t Addon = WXL_INTERFACE_ADDON;

        /// When, around a load: its files have not run yet, or all of them have.
        static constexpr uint32_t BeforeLoad = WXL_INTERFACE_BEFORE_LOAD;
        static constexpr uint32_t AfterLoad  = WXL_INTERFACE_AFTER_LOAD;

        Interface() = default;
        explicit Interface(const WXL_InterfaceApi* api) : m_api(api) {}

        /// Declares an event for the interfaces of `where` (Glue, Game or both); an empty one, false, when the
        /// core refuses the name (none, or longer than WXL_INTERFACE_MAX_EVENT_NAME) or `where`. A name declared
        /// before, or one the client has already, gives that event. Declare from OnStart: an interface built before
        /// the call has the event from its next load on.
        InterfaceEvent AddEvent(const char* name, uint32_t where = Glue | Game) const
        {
            WXL_InterfaceEvent event = 0;
            if (m_api->AddEvent(name, where, &event) != WXL_OK) event = 0;
            return InterfaceEvent(m_api, event);
        }

        /// Runs the Lua `source` at each load of `where`, at the moment `when` says, as the client's own code;
        /// `name` is its chunk name in an error message. Both are copied. An interface already loaded does not
        /// run it.
        Result<void> AddScript(const char* name, const char* source, uint32_t where, uint32_t when = AfterLoad) const
        {
            return detail::InterfaceStatus(m_api->AddScript(name, source, where, when));
        }

        /// Calls handler(const WXL_InterfaceLoad&) before and after each load of `where`, before the scripts of
        /// that moment; `load.when` says which. The handler is a lambda without captures.
        template <class F>
        Result<void> OnLoad(uint32_t where, F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Interface: the load handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, const WXL_InterfaceLoad&>,
                          "Interface: the load handler takes the load, `const WXL_InterfaceLoad&`");
            return detail::InterfaceStatus(m_api->OnLoad(where, [](void*, const WXL_InterfaceLoad* load) {
                detail::Boundary([load] { F{}(*load); });
            }, nullptr));
        }

        /// Whether this core and this client have LoadFiles and OnClose: not a 32-bit client. The place decides too, and only a
        /// load tells: Error::Denied where the client loads none.
        bool CanLoadFiles() const
        {
            return m_api && m_api->structSize >= offsetof(WXL_InterfaceApi, OnClose) + sizeof m_api->OnClose;
        }

        /// Loads files of the interface at once, in this order, from the archives and the patch folders alone; with `addon` their
        /// scripts get ... = its name and one new table. Answers how many did not load. wxl/abi/Interface.h says where, and what
        /// a name must be. Error::Denied: nothing was loaded; Error::Unsupported: see CanLoadFiles.
        ///     ui->OnLoad(Interface::Glue, [](const WXL_InterfaceLoad& load) {
        ///         if (load.when == Interface::AfterLoad) ui->LoadFiles({ "Interface\\AddOns\\MyAddon\\Main.lua" }, "MyAddon");
        ///     });
        Result<uint32_t> LoadFiles(std::span<const char* const> files, const char* addon = nullptr) const
        {
            if (!CanLoadFiles()) return Error::Unsupported;
            uint32_t  failed = 0;
            const int status = m_api->LoadFiles(files.data(), static_cast<uint32_t>(files.size()), addon, &failed);
            if (status != WXL_OK) return static_cast<Error>(status);
            return failed;
        }
        Result<uint32_t> LoadFiles(std::initializer_list<const char*> files, const char* addon = nullptr) const
        {
            return LoadFiles(std::span<const char* const>(files.begin(), files.size()), addon);
        }

        /// Calls handler() each time the login and character screens are about to end, their frames and scripts still there; not
        /// when the client itself closes, which OnStop tells. The handler is a lambda without captures.
        template <class F>
        Result<void> OnClose(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Interface: the close handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F>, "Interface: the close handler takes nothing");
            if (!CanLoadFiles()) return Error::Unsupported;
            return detail::InterfaceStatus(m_api->OnClose(Glue, [](void*, uint32_t) { detail::Boundary([] { F{}(); }); }, nullptr));
        }

        /// Whether the login screens have the frame type GameTooltip, from their next load on: ask it in OnStart. They have it
        /// while one extension asks for it. Error::Unsupported on a client that has none to give, the 32-bit one included.
        Result<void> LoginTooltip(bool on) const
        {
            const WXL_ScriptApi* api = detail::ScriptApi();
            return detail::ScriptMouse(api) ? detail::InterfaceStatus(api->LoginTooltip(on ? 1 : 0)) : Result<void>(Error::Unsupported);
        }

        /// Calls handler(Widget) each time a tooltip has computed its size from its lines, before it is laid out: change the size,
        /// the points and the look of this tooltip and of its lines there, nothing else. The handler is a lambda without captures.
        /// Error::Unsupported on a client that does not tell it, the 32-bit one included.
        template <class F>
        Result<void> OnTooltipSized(F) const
        {
            CheckWidgetHandler<F>();
            const WXL_ScriptApi* api = detail::ScriptApi();
            if (!detail::ScriptTooltips(api)) return Error::Unsupported;
            return detail::InterfaceStatus(api->OnTooltipSized(&TellWidget<F>, nullptr));
        }

        /// Calls handler(Widget) for each widget that has ended, at the next frame and before a new interface is loaded: to drop
        /// what is kept beside one, by its Id. Not at the end of the extension, which OnStop tells. The handler is a lambda without
        /// captures. Error::Unsupported on a client that does not tell it, the 32-bit one included.
        template <class F>
        Result<void> OnWidgetEnd(F) const
        {
            CheckWidgetHandler<F>();
            const WXL_ScriptApi* api = detail::ScriptApi();
            if (!detail::ScriptEnds(api)) return Error::Unsupported;
            return detail::InterfaceStatus(api->OnWidgetEnd(&TellWidget<F>, nullptr));
        }

        /// Calls handler(Widget) for each model put in a PlayerModel or a DressUpModel from now on, by whoever, once it and what it wears
        /// can be drawn and before that picture: the place for a camera, or for showing a frame that was hidden and kept
        /// (Widget::KeepModel). Never for a model whose file is missing. The handler is a lambda without captures.
        /// Error::Unsupported on a client that does not tell it, the 32-bit one included.
        template <class F>
        Result<void> OnModelReady(F) const
        {
            CheckWidgetHandler<F>();
            const WXL_ScriptApi* api = detail::ScriptApi();
            if (!detail::ScriptTypes(api)) return Error::Unsupported;
            return detail::InterfaceStatus(api->OnModelReady(&TellWidget<F>, nullptr));
        }

        /// Calls handler(Widget frame, uint32_t button, bool down) for each press and release of a button of the mouse, before the frame
        /// gets it: 1 left, 2 right, 3 middle, 4 and 5; an empty widget for no frame. It is told, no more: it changes nothing of the press.
        /// It runs as the client's own code: signal an event there, and do nothing for an addon that the client refuses it.
        ///     ui->OnMouseButton([](Widget, uint32_t button, bool down) { if (down) pressed.Raise(button); }); // an InterfaceEvent
        /// The handler is a lambda without captures. Error::Unsupported on a client that does not tell it, the 32-bit one included.
        template <class F>
        Result<void> OnMouseButton(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Interface: the handler of the mouse captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, Widget, uint32_t, bool>,
                          "Interface: the handler of the mouse takes a Widget, a uint32_t and a bool");
            const WXL_ScriptApi* api = detail::ScriptApi();
            if (!detail::ScriptTypes(api)) return Error::Unsupported;
            return detail::InterfaceStatus(api->OnMouseButton(
                [](void*, WXL_Widget frame, uint32_t button, int down) {
                    detail::Boundary([=] { F{}(Widget(detail::ScriptApi(), frame), button, down != 0); });
                },
                nullptr));
        }

        /// Declares a script type that SetScript, HookScript, GetScript, HasScript and <Scripts> then take on the frames of `kind` and on
        /// those that come from it; Widget::RunScript runs it. In OnStart: later it is for the next load. `arguments` are the names an XML
        /// body has them by, the frame first. Another extension may add the same with the same arguments; with others it is Error::Denied,
        /// as is a name the client has there. Error::Unsupported on a client that takes none, the 32-bit one included.
        ///     ui->AddScriptType("Model", "OnModelLoaded");
        Result<void> AddScriptType(const char* kind, const char* name, const char* arguments = "self") const
        {
            const WXL_ScriptApi* api = detail::ScriptApi();
            if (!detail::ScriptTypes(api)) return Error::Unsupported;
            return detail::InterfaceStatus(api->DeclareScript(kind, name, arguments));
        }

        /// Adds a global script function to every script context, the one in place included: `f` is a lambda without
        /// captures that takes the call and returns what call.Return or call.Fail gave.
        ///     ui->AddFunction("MyAddon_IsWide", [](ScriptCall& call) {
        ///         Widget frame = call.Widget(1);
        ///         if (!frame) return call.Fail("a frame is expected");
        ///         auto box = frame.Rect();
        ///         return call.Return(box && box->width > 200);
        ///     });
        /// The name may be "Table.Name": a field of that global table, made when absent. A name is written once per
        /// script state: what an addon puts in its place stays. A name added before is replaced; there is no limit on
        /// their number. A fault or an exception in `f` disables this extension alone, and the script gets an error.
        /// Error::Unsupported on a core without the wxl.script service.
        template <class F>
        Result<void> AddFunction(const char* name, F f) const
        {
            return detail::AddScriptFunction(name, f);
        }

        /// Makes a type of objects for the scripts out of the C++ type `T`, once per C++ type: `name` is the word
        /// of its error messages, each method a lambda without captures.
        ///     struct Timer { bool cancelled = false; };
        ///     static const auto timers = ui->AddType<Timer>("timer",
        ///         ScriptMethod("Cancel", [](Timer& t, ScriptCall& call) { t.cancelled = true; return call.Return(); }));
        ///     ui->AddFunction("C_Timer.NewTimer", [](ScriptCall& call) { return call.Return(timers.New()); });
        /// A script sees a userdata with these methods. A method is entered only with a live object of the type as
        /// its argument 1; anything else is the script error "Usage: timer:Cancel()". The `T` of an object is destroyed
        /// by the core, from the frame, once neither a ScriptObject nor a script holds it, or the interface was reloaded.
        /// A fault or an exception in a method, or in the end of a `T`, disables this extension alone. A destructor is
        /// noexcept unless declared otherwise: an exception leaves one declared noexcept(false) only, any other ends the
        /// process where it is thrown.
        /// An empty type on a core, or a client, without script objects.
        template <class T, class... F>
        ScriptType<T> AddType(const char* name, const ScriptMethodOf<F>&... methods) const
        {
            return detail::AddScriptType<T>(name, methods...);
        }

    private:
        template <class F>
        static constexpr void CheckWidgetHandler()
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Interface: the widget handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, Widget>, "Interface: the widget handler takes a Widget");
        }
        template <class F>
        static void __cdecl TellWidget(void*, WXL_Widget widget)
        {
            detail::Boundary([widget] { F{}(Widget(detail::ScriptApi(), widget)); });
        }

        const WXL_InterfaceApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Interface>
    {
        using Table                           = WXL_InterfaceApi;
        static constexpr const char* kName    = ServiceTraits<WXL_InterfaceApi>::kName;
        static constexpr uint32_t    kVersion = ServiceTraits<WXL_InterfaceApi>::kVersion;
    };
}
