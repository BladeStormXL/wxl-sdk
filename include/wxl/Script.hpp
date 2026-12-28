// SPDX-License-Identifier: GPL-3.0-or-later
// Script functions, widgets and kept script functions in C++, over the core's wxl.script service. The same source
// builds for the 32-bit and the 64-bit client: no address, no Lua stack, and no call that leaves a function without
// returning.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/LuaValues.hpp"
#include "wxl/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace wxl
{
    class Widget;
    class ScriptFunction;
    class ScriptCall;

    namespace detail
    {
        /// The wxl.script table, kept once found; null while the core does not publish it, or publishes one that ends
        /// before ObjectRelease. The members that came later are asked through ScriptForwards.
        inline const WXL_ScriptApi* ScriptApi()
        {
            static const WXL_ScriptApi* script = nullptr;
            if (!script && Api())
            {
                const auto* found =
                    static_cast<const WXL_ScriptApi*>(Api()->GetInterface(WXL_SCRIPT_API_NAME, WXL_SCRIPT_API_VERSION));
                if (found && found->structSize >= offsetof(WXL_ScriptApi, FunctionIs)) script = found;
            }
            return script;
        }

        /// Whether `api` has FunctionIs and FunctionForward: a core published before them has a shorter table.
        inline bool ScriptForwards(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, FunctionForward) + sizeof api->FunctionForward;
        }

        /// Whether `api` has GlobalText, and so takes WXL_SCRIPT_TABLE: a core from before both has a shorter table.
        inline bool ScriptTables(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, GlobalText) + sizeof api->GlobalText;
        }

        /// Whether `api` has FunctionCallOwn: a core published before it has a shorter table.
        inline bool ScriptOwns(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, FunctionCallOwn) + sizeof api->FunctionCallOwn;
        }

        /// Whether `api` has MouseFocus and LoginTooltip: a 32-bit client and a core from before them have a shorter table.
        inline bool ScriptMouse(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, LoginTooltip) + sizeof api->LoginTooltip;
        }

        /// Whether `api` has TooltipLine and OnTooltipSized, and whether it has OnWidgetEnd.
        inline bool ScriptTooltips(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, OnTooltipSized) + sizeof api->OnTooltipSized;
        }
        inline bool ScriptEnds(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, OnWidgetEnd) + sizeof api->OnWidgetEnd;
        }

        /// Whether `api` has ModelDisplay and ModelOutfit.
        inline bool ScriptModels(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, ModelOutfit) + sizeof api->ModelOutfit;
        }
        inline bool ScriptGiven(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, ModelGiven) + sizeof api->ModelGiven;
        }

        /// Whether `api` has ModelAnimation, ModelKeep, OnModelReady, OnMouseButton, SliderHeld, DeclareScript and RunScript.
        inline bool ScriptTypes(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, RunScript) + sizeof api->RunScript;
        }

        /// Whether `api` has MousePast.
        inline bool ScriptMousePast(const WXL_ScriptApi* api)
        {
            return api && api->structSize >= offsetof(WXL_ScriptApi, MousePast) + sizeof api->MousePast;
        }

        inline WXL_ScriptValue ScriptNil()
        {
            WXL_ScriptValue value{};
            return value;
        }
    }

    /// What a character in a window looks like, for Widget::Dress: wxl/abi/Script.h says what each member is. As made here: no clothes, the
    /// first look of the race.
    ///
    ///     portrait.ShowDisplay(display);
    ///     portrait.Dress(ModelOutfit(display, race, sex, classId).Look(skin, face, hair, colour, beard).Item(WXL_OUTFIT_CHEST, 1234));
    struct ModelOutfit : WXL_ModelOutfit
    {
        explicit ModelOutfit(uint32_t ofDisplay, uint32_t ofRace = 1, uint32_t ofSex = 0, uint32_t ofClass = 1)
            : WXL_ModelOutfit{ sizeof(WXL_ModelOutfit), ofDisplay, ofRace, ofSex, ofClass, 0, 0, 0, 0, 0, {} } {}

        ModelOutfit& Look(uint32_t ofSkin, uint32_t ofFace, uint32_t ofHair = 0, uint32_t ofColour = 0, uint32_t ofBeard = 0)
        {
            return skin = ofSkin, face = ofFace, hairStyle = ofHair, hairColour = ofColour, facialHair = ofBeard, *this;
        }
        /// A row of ItemDisplayInfo at WXL_OUTFIT_*; another place is left alone.
        ModelOutfit& Item(uint32_t place, uint32_t itemDisplay)
        {
            if (place < WXL_OUTFIT_ITEMS) items[place] = itemDisplay;
            return *this;
        }
    };

    /// What the extensions gave a model frame, by ShowDisplay and by Dress.
    struct GivenModel
    {
        uint32_t display    = 0;     ///< 0 for none
        bool     displayOwn = false; ///< given by this extension
        uint32_t outfit     = 0;     ///< the display it is for; 0 for none
        bool     outfitOwn  = false;
    };

    /// What Widget::LetMousePast answers; wxl/abi/Script.h says when. Refused and Blocked both changed nothing: Blocked alone may be
    /// asked again, after the combat.
    enum class MousePast : int
    {
        Blocked = WXL_MOUSE_BLOCKED,
        Refused = WXL_MOUSE_REFUSED,
        Done    = WXL_MOUSE_DONE,
    };

    /// A widget of the interface: a frame, a texture, a font string, any object a script holds. A handle: copy it,
    /// keep it as long as wanted. It is false once the client destroyed the object or reloaded the interface, and
    /// every read is then empty; it never answers for another object. Main thread only.
    ///
    /// A read runs the client's own code on the widget, and Rect its pending layout, which may run scripts: any widget
    /// may be changed or gone when a read returns, the one asked included.
    class Widget
    {
    public:
        /// A rectangle in the units of GetLeft.
        struct Box
        {
            float left = 0, bottom = 0, width = 0, height = 0;
        };

        Widget() = default;
        Widget(const WXL_ScriptApi* api, WXL_Widget id) : m_api(api), m_id(id) {}

        /// The frame under the mouse, on the login screens too; empty for none, and on a client that does not tell it
        /// (CanTellMouse), the 32-bit one included.
        static Widget UnderMouse()
        {
            const WXL_ScriptApi* api = detail::ScriptApi();
            return detail::ScriptMouse(api) ? Widget(api, api->MouseFocus()) : Widget();
        }
        static bool CanTellMouse() { return detail::ScriptMouse(detail::ScriptApi()); }

        /// Whether the object is still there.
        bool     Alive() const { return m_api && m_id && m_api->WidgetAlive(m_id) != 0; }
        explicit operator bool() const { return Alive(); }

        /// The handle's number, for the C table.
        WXL_Widget Id() const { return m_id; }

        /// The name, empty for a widget without one.
        std::string Name() const
        {
            char           buffer[256];
            const uint32_t length = Alive() ? m_api->WidgetName(m_id, buffer, sizeof buffer) : 0;
            if (length < sizeof buffer) return std::string(buffer, length);
            std::string whole(length, '\0');
            m_api->WidgetName(m_id, whole.data(), length + 1);
            return whole;
        }

        /// The name a script gets from GetObjectType ("Frame", "Button", "Texture"); empty for a widget that is gone.
        std::string_view Type() const
        {
            const char* type = m_api && m_id ? m_api->WidgetType(m_id) : nullptr;
            return type ? std::string_view(type) : std::string_view();
        }

        /// What a script gets from IsObjectType: this type or one it derives from.
        bool Is(const char* type) const { return m_api && m_id && type && m_api->WidgetIs(m_id, type) != 0; }

        /// Of a tooltip: the font string at the left of a line, or at its right. Lines are counted from 1. Empty for a line it has not, for
        /// another widget, and on a client that does not tell it, the 32-bit one included.
        Widget TooltipLine(uint32_t line, bool right = false) const
        {
            return m_id && detail::ScriptTooltips(m_api) ? Widget(m_api, m_api->TooltipLine(m_id, line, right ? 1 : 0)) : Widget();
        }

        /// Of a PlayerModel or a DressUpModel: shows a creature display, now or when it is next shown, with the clothes it has of its own;
        /// 0 empties it. Error::Unsupported on a client that cannot (CanDress), Error::Denied for another widget or an unknown display.
        Result<void> ShowDisplay(uint32_t display) const
        {
            return Model([&] { return m_api->ModelDisplay(m_id, display); });
        }
        /// The clothes and the face of the models of `outfit.display` in this frame, now and later, in place of those it had. They are
        /// never those of a unit's model. They come off when the extension ends, and the frame that showed them by ShowDisplay is emptied.
        Result<void> Dress(const ModelOutfit& outfit) const
        {
            return Model([&] { return m_api->ModelOutfit(m_id, &outfit); });
        }
        Result<void> Undress() const
        {
            return Model([&] { return m_api->ModelOutfit(m_id, nullptr); });
        }
        /// Whether this client has the three above; the 32-bit one has not.
        static bool CanDress() { return detail::ScriptModels(detail::ScriptApi()); }
        /// What this frame has by them, of any extension: ask before you change a frame that another may use. What a script of the client
        /// put there since (SetUnit, SetCreature) is not seen. Error::Unsupported also on a core that has the three above alone.
        Result<GivenModel> Given() const
        {
            if (!m_api) return Error::Denied; // an empty handle
            if (!detail::ScriptGiven(m_api)) return Error::Unsupported;
            WXL_ModelGiven given = { sizeof(WXL_ModelGiven), 0, 0, 0, 0 };
            if (const int status = m_api->ModelGiven(m_id, &given); status != WXL_OK) return static_cast<Error>(status);
            return GivenModel{ given.display, given.displayOwn != 0, given.outfit, given.outfitOwn != 0 };
        }

        /// Whether this client has the six below; the 32-bit one has not.
        static bool CanAnimate() { return detail::ScriptTypes(detail::ScriptApi()); }
        /// The model plays this animation, a row of AnimationData, from now on, and those the frame shows later too; one that plays once
        /// stays in its last pose. The last call holds, of any extension, and goes with its extension. Called again, it starts again.
        Result<void> Animate(int32_t animation, int32_t variation = -1) const
        {
            return More([&] { return m_api->ModelAnimation(m_id, animation, variation); });
        }
        /// The model stands again, whoever held an animation.
        Result<void> Stand() const { return Animate(-1); }
        /// The model stays while the frame is hidden, never that of a unit, and what is asked of a hidden frame is loaded at once.
        ///     portrait.KeepModel();
        ///     portrait.ShowDisplay(display);     // hidden: shown by the handler of Interface::OnModelReady
        Result<void> KeepModel(bool on = true) const
        {
            return More([&] { return m_api->ModelKeep(m_id, on ? 1 : 0); });
        }

        /// Of a slider: whether the player holds its thumb with the mouse. False on a client that does not tell it (CanAnimate).
        bool ThumbHeld() const { return m_id && detail::ScriptTypes(m_api) && m_api->SliderHeld(m_id) != 0; }

        /// Whether this client has LetMousePast; the 32-bit one has not.
        static bool CanLetMousePast() { return detail::ScriptMousePast(detail::ScriptApi()); }
        /// The frame, not those in it, lets a part of the mouse past it to what lies below: WXL_MOUSE_NO_MOTION, WXL_MOUSE_NO_CLICKS, and
        /// the buttons whose press it does not take, bit 0 for the left one. 0 and 0: as before. The last call holds, of any extension,
        /// and goes with its extension. MousePast::Blocked: a script of an addon asked in combat, and scripts have run inside.
        ///     hover.LetMousePast(WXL_MOUSE_NO_CLICKS); // its tooltip shows, the button below is clicked
        MousePast LetMousePast(uint32_t flags, uint32_t buttons = 0) const
        {
            return m_id && detail::ScriptMousePast(m_api) ? static_cast<MousePast>(m_api->MousePast(m_id, flags, buttons))
                                                          : MousePast::Refused;
        }

        /// Runs what the frame has for a script type of Interface::AddScriptType, the values after the frame itself: numbers, booleans,
        /// texts, nullptr, widgets, objects, tables. With the security of whoever set it; the values are made anew, as the client's own,
        /// so pass only what the script may be told by anybody. True when one ran. It may do anything, the end of this frame included.
        ///     model.RunScript("OnModelLoaded");
        template <class... A>
        bool RunScript(const char* name, const A&... values) const;

        /// The parent; an empty widget when there is none, or none a script can see.
        Widget Parent() const { return m_api && m_id ? Widget(m_api, m_api->WidgetParent(m_id)) : Widget(); }

        bool Shown() const { return m_api && m_id && m_api->WidgetShown(m_id) != 0; }
        bool Visible() const { return m_api && m_id && m_api->WidgetVisible(m_id) != 0; }

        /// The rectangle after the pending layout; none for a widget that has no rectangle, or is not placed. The
        /// layout may run scripts (OnSizeChanged).
        std::optional<Box> Rect() const
        {
            Box box;
            if (!m_api || !m_id || !m_api->WidgetRect(m_id, &box.left, &box.bottom, &box.width, &box.height)) return std::nullopt;
            return box;
        }

        float Scale() const { return m_api && m_id ? m_api->WidgetScale(m_id) : 0.0f; }
        float Alpha() const { return m_api && m_id ? m_api->WidgetAlpha(m_id) : 0.0f; }

        /// The same handle: the same object.
        friend bool operator==(const Widget& a, const Widget& b) { return a.m_id == b.m_id; }

    private:
        template <class F>
        Result<void> Ask(bool has, F&& call) const
        {
            if (!m_api) return Error::Denied; // an empty handle
            if (!has) return Error::Unsupported;
            const int status = call();
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }
        template <class F>
        Result<void> Model(F&& call) const
        {
            return Ask(detail::ScriptModels(m_api), call);
        }
        template <class F>
        Result<void> More(F&& call) const
        {
            return Ask(detail::ScriptTypes(m_api), call);
        }

        const WXL_ScriptApi* m_api = nullptr;
        WXL_Widget           m_id  = 0;
    };

    namespace detail
    {
        /// The script type made for the C++ type `T`: one per C++ type and per extension.
        template <class T>
        inline WXL_ObjectType g_scriptType = 0;
    }

    /// An object given to the scripts, of a type made with Interface::AddType: the scripts see a userdata with the
    /// type's methods. This handle holds the object: it lives while a handle or a script holds it, and until the
    /// interface is reloaded, which ends every object. Copy it to hold once more. Get answers the C++ object until
    /// the frame after its end, null for an empty handle. Main thread only.
    template <class T>
    class ScriptObject
    {
    public:
        ScriptObject() = default;
        /// Takes over one hold of `id`.
        ScriptObject(const WXL_ScriptApi* api, WXL_Object id) : m_api(api), m_id(id) {}
        ScriptObject(const ScriptObject& other) : m_api(other.m_api), m_id(other.m_id)
        {
            if (m_api && m_id && !m_api->ObjectHold(m_id)) m_id = 0;
        }
        ScriptObject(ScriptObject&& other) noexcept : m_api(other.m_api), m_id(std::exchange(other.m_id, 0)) {}
        ScriptObject& operator=(ScriptObject other) noexcept
        {
            std::swap(m_api, other.m_api);
            std::swap(m_id, other.m_id);
            return *this;
        }
        ~ScriptObject()
        {
            if (m_api && m_id) m_api->ObjectRelease(m_id);
        }

        /// Whether the object still answers to the scripts: false for an empty handle, and after a reload.
        bool     Alive() const { return m_api && m_id && m_api->ObjectAlive(m_id) != 0; }
        explicit operator bool() const { return Alive(); }
        /// The object's number, for the C table.
        WXL_Object Id() const { return m_id; }

        /// The C++ object: valid in the function that asked, also for an object that no longer answers; null for
        /// an empty handle and once the object was destroyed.
        T* Get() const
        {
            return m_api && m_id ? static_cast<T*>(m_api->ObjectSelf(m_id, detail::g_scriptType<T>)) : nullptr;
        }
        T* operator->() const { return Get(); }

        /// Lets go now.
        void Release() { *this = ScriptObject(); }

        friend bool operator==(const ScriptObject& a, const ScriptObject& b) { return a.m_id == b.m_id; }

    private:
        const WXL_ScriptApi* m_api = nullptr;
        WXL_Object           m_id  = 0;
    };

    namespace detail
    {
        template <class T>
        inline constexpr bool IsScriptObject = false;
        template <class T>
        inline constexpr bool IsScriptObject<ScriptObject<T>> = true;
    }

    namespace detail
    {
        /// What a result, or an argument of a kept function, may be: a number, a boolean, a text, nullptr (nil), a
        /// Widget, a ScriptObject, a LuaList (a table, with all it holds).
        template <class T>
        concept ScriptValue = std::is_arithmetic_v<T> || std::is_null_pointer_v<T> || std::is_same_v<T, Widget> ||
                              IsScriptObject<T> || std::is_same_v<T, LuaList> ||
                              std::is_convertible_v<const T&, std::string_view> ||
                              std::is_convertible_v<const T&, const char*>;

        template <ScriptValue T>
        WXL_ScriptValue ToScriptValue(const T& value)
        {
            WXL_ScriptValue out = ScriptNil();
            if constexpr (std::is_null_pointer_v<T>) {}
            else if constexpr (std::is_same_v<T, bool>)
            {
                out.type    = 1;
                out.boolean = value ? 1 : 0;
            }
            else if constexpr (std::is_arithmetic_v<T>)
            {
                out.type   = 3;
                out.number = static_cast<double>(value);
            }
            else if constexpr (std::is_same_v<T, Widget>)
            {
                out.type   = WXL_SCRIPT_WIDGET;
                out.handle = value.Id();
            }
            else if constexpr (IsScriptObject<T>)
            {
                out.type   = WXL_SCRIPT_OBJECT;
                out.handle = value.Id();
            }
            else if constexpr (std::is_same_v<T, LuaList>)
            {
                // A list that is not one whole value is nil.
                if (value.Complete())
                {
                    out.type  = WXL_SCRIPT_TABLE;
                    out.bytes = reinterpret_cast<const char*>(value.Data());
                    out.size  = value.Size();
                }
            }
            else if constexpr (std::is_convertible_v<const T&, const char*>)
            {
                // A null C string is nil.
                if (const char* text = value)
                {
                    const std::string_view view(text);
                    out.type  = 4;
                    out.bytes = view.data();
                    out.size  = static_cast<uint32_t>(view.size());
                }
            }
            else
            {
                const std::string_view view = value;
                out.type                    = 4;
                out.bytes                   = view.data() ? view.data() : "";
                out.size                    = static_cast<uint32_t>(view.size());
            }
            return out;
        }
    }

    /// A script function the core keeps alive, from ScriptCall::Function: a function, or a value that can be called
    /// (a table or a userdata whose metatable has `__call`). It moves and does not copy, and lets the function go when
    /// it is destroyed or assigned. Main thread only.
    class ScriptFunction
    {
    public:
        ScriptFunction() = default;
        ScriptFunction(const WXL_ScriptApi* api, WXL_KeptFunction id) : m_api(api), m_id(id) {}
        ScriptFunction(const ScriptFunction&)            = delete;
        ScriptFunction& operator=(const ScriptFunction&) = delete;
        ScriptFunction(ScriptFunction&& other) noexcept : m_api(other.m_api), m_id(std::exchange(other.m_id, 0)) {}
        ScriptFunction& operator=(ScriptFunction&& other) noexcept
        {
            if (this != &other)
            {
                // The one held is taken out first: letting go may run nothing, but the member is never half set.
                const ScriptFunction old(m_api, std::exchange(m_id, 0));
                m_api = other.m_api;
                m_id  = std::exchange(other.m_id, 0);
            }
            return *this;
        }
        ~ScriptFunction()
        {
            if (m_api && m_id) m_api->FunctionDrop(m_id);
        }

        /// Whether there is a function to call: false for an empty one, and after a reload of the interface it came
        /// from.
        bool     Alive() const { return m_api && m_id && m_api->FunctionAlive(m_id) != 0; }
        explicit operator bool() const { return Alive(); }

        /// Calls the function with the values as its arguments: numbers, booleans, texts, nullptr, widgets, objects,
        /// tables (a LuaList, see ScriptCall::Return). What an addon wrote or handed over runs as that addon's code; a
        /// function of the client's own code runs with the security in place at the call, and the caller's is put back
        /// afterwards. True when it returned; false for an empty function, and when it raised a script error, which goes
        /// where the client sends script errors. The function may do anything, a reload and the drop of this very object
        /// included: it then runs to its end.
        /// False, with nothing called, for more values than the script stack takes (about 2000 in a 32-bit client).
        template <detail::ScriptValue... A>
        bool Call(const A&... values) const
        {
            if (!m_api || !m_id) return false;
            if constexpr (sizeof...(A) == 0) return m_api->FunctionCall(m_id, nullptr, 0) != 0;
            else
            {
                const WXL_ScriptValue list[] = { detail::ToScriptValue(values)... };
                return m_api->FunctionCall(m_id, list, static_cast<uint32_t>(sizeof...(A))) != 0;
            }
        }

        /// Whether this core serves CallOwn. On a core published before it CallOwn answers false without calling: ask
        /// once at start.
        static bool CanCallOwn() { return detail::ScriptOwns(detail::ScriptApi()); }

        /// Call with the security of the caller set aside: a function kept from the client's own code runs as the client's
        /// own, also when an addon's code led here; one kept with an addon's security still runs as that addon's. The
        /// caller's security is put back afterwards, after an error or a fault too.
        ///     // kept at the load of the extension's own script, called from a function any addon may call
        ///     fill.CallOwn(call.Number(1));
        /// The values are made anew and carry nothing of whoever gave them: pass only what the function may be told by
        /// anybody. A widget is passed as itself, whoever made it: a field an addon wrote on it has the function go on as
        /// that addon's from where it reads it. False as for Call, and on a core without it.
        template <detail::ScriptValue... A>
        bool CallOwn(const A&... values) const
        {
            if (!m_id || !detail::ScriptOwns(m_api)) return false;
            if constexpr (sizeof...(A) == 0) return m_api->FunctionCallOwn(m_id, nullptr, 0) != 0;
            else
            {
                const WXL_ScriptValue list[] = { detail::ToScriptValue(values)... };
                return m_api->FunctionCallOwn(m_id, list, static_cast<uint32_t>(sizeof...(A))) != 0;
            }
        }

        /// Whether this core serves Is and Forward. On a core published before them, and on a client that keeps no
        /// script function, Is answers false and Forward answers false without calling: ask once at start, and keep
        /// another way for then.
        static bool CanForward() { return detail::ScriptForwards(detail::ScriptApi()); }

        /// Whether argument `index` of `call` is the very value kept: the same function, the same callable table.
        /// Two closures of one piece of code are two, and so are two tables that hold the same. The security of the
        /// caller is not changed, whoever made either value. False for an empty function.
        bool Is(const ScriptCall& call, int index) const;

        /// Call, with the arguments of `call` from `first` on passed after `values`, as they are: of any type, the
        /// same tables and functions. `first` counts from 1; one past the last argument passes none.
        ///     ui->AddFunction("MyAddon_Each", [](ScriptCall& call) {   // MyAddon_Each(event, ...)
        ///         for (const ScriptFunction& heard : listeners) heard.Forward(call, 2, nullptr);
        ///         return call.Return();
        ///     });
        /// The security is Call's, and an argument an addon made has the function run as that addon's unless it
        /// was kept with a security of its own. The arguments of `call` are not changed: Forward may be called again
        /// on it. A call made by a coroutine is served too; the function runs on the interface in place. False, with
        /// nothing called, for a `first` below 1, for more arguments than the script stack takes (about 2000 in a
        /// 32-bit client), and on a core without it (CanForward); false also when the function raised. A function
        /// that reloads the interface ends `call`: it then reads as a call without arguments, and Is and Forward
        /// answer false on it.
        template <detail::ScriptValue... A>
        bool Forward(const ScriptCall& call, int first, const A&... values) const;

        /// Lets the function go now.
        void Drop() { *this = ScriptFunction(); }

    private:
        const WXL_ScriptApi* m_api = nullptr;
        WXL_KeptFunction     m_id  = 0;
    };

    template <class... A>
    bool Widget::RunScript(const char* name, const A&... values) const
    {
        static_assert((detail::ScriptValue<A> && ...), "Widget::RunScript: numbers, booleans, texts, nullptr, widgets, objects or tables");
        if (!m_id || !detail::ScriptTypes(m_api)) return false;
        if constexpr (sizeof...(A) == 0) return m_api->RunScript(m_id, name, nullptr, 0) != 0;
        else
        {
            const WXL_ScriptValue list[] = { detail::ToScriptValue(values)... };
            return m_api->RunScript(m_id, name, list, static_cast<uint32_t>(sizeof...(A))) != 0;
        }
    }

    /// What a script function answers: made by ScriptCall::Return and ScriptCall::Fail only.
    class ScriptResult
    {
        friend class ScriptCall;
        ScriptResult() = default;
    };

    /// One call of a function added with Interface::AddFunction: its arguments, numbered from 1, and its result.
    /// A value of another type than the one asked reads as empty: 0, false, no text, an empty widget or function.
    /// Valid until the function returns, and it answers only while its function is the one that runs, innermost: used
    /// from another added function that was reached from it, it reads as a call without arguments and its Return and
    /// Fail are dropped. Return with more values than the script stack takes (about 2000 in a 32-bit client) is a
    /// script error of the call.
    class ScriptCall
    {
    public:
        ScriptCall(const WXL_ScriptApi* api, WXL_ScriptCall* call) : m_api(api), m_call(call) {}
        ScriptCall(const ScriptCall&)            = delete;
        ScriptCall& operator=(const ScriptCall&) = delete;

        /// How many arguments.
        int Count() const { return m_api->Count(m_call); }
        /// The Lua type of an argument: -1 none, 0 nil, 1 boolean, 3 number, 4 string, 5 table, 6 function.
        int Type(int index) const { return m_api->Type(m_call, index); }
        bool IsNil(int index) const { return Type(index) <= 0; }

        double Number(int index) const { return m_api->Number(m_call, index); }
        bool   Bool(int index) const { return m_api->Bool(m_call, index) != 0; }
        /// A string's bytes, valid until the function returns; empty for a number.
        std::string_view Text(int index) const
        {
            uint32_t    size  = 0;
            const char* bytes = m_api->Text(m_call, index, &size);
            return bytes ? std::string_view(bytes, size) : std::string_view();
        }
        /// The widget an argument is.
        wxl::Widget Widget(int index) const { return wxl::Widget(m_api, m_api->Widget(m_call, index)); }
        /// Keeps the script function an argument is, or the table or userdata that can be called (its metatable has
        /// a `__call` that is a function): alive until the object answered is destroyed. Empty for anything else.
        ScriptFunction Function(int index) const { return ScriptFunction(m_api, m_api->Function(m_call, index)); }
        /// The object of the C++ type `T` an argument is, held; empty for anything else.
        template <class T>
        ScriptObject<T> Object(int index) const
        {
            const WXL_Object id = m_api->Object(m_call, index, detail::g_scriptType<T>);
            return id && m_api->ObjectHold(id) ? ScriptObject<T>(m_api, id) : ScriptObject<T>();
        }

        /// Whether the script code that called is the client's own, and not an addon's or reached from one.
        bool Secure() const { return m_api->Secure(m_call) != 0; }
        /// The script state, for LuaValues::Read and LuaValues::Push. Raise a script error with Fail only: one raised
        /// by hand on this state leaves the function by a jump, and no destructor of its frames runs.
        void* State() const { return m_api->State(m_call); }

        /// The text of a global of the interface (LARGE_NUMBER_SEPERATOR, a text of GlobalStrings), an empty one
        /// included; nothing for a global that is absent or of another type, a number included, and on a core that does
        /// not serve it (CanReturnTables). It is read raw and raises no script error.
        /// The security is that of a script that reads the global itself: with a value an addon wrote, whatever its
        /// type, Secure answers false from here on, and the script that called goes on as that addon's code. So read the
        /// text at each call that uses it, and keep neither it nor what was made of it for another: kept, it has lost
        /// that security, and an addon's text would be handed to the client's own code as clean.
        std::optional<std::string> GlobalText(const char* name) const
        {
            char     buffer[256];
            uint32_t size = 0;
            if (!detail::ScriptTables(m_api) || !m_api->GlobalText(m_call, name, buffer, sizeof buffer, &size))
                return std::nullopt;
            if (size < sizeof buffer) return std::string(buffer, size);
            std::string whole(size, '\0');
            if (!m_api->GlobalText(m_call, name, whole.data(), size + 1, &size)) return std::nullopt;
            return whole;
        }

        /// Whether this core takes a LuaList in Return, ScriptFunction::Call and ScriptFunction::Forward, and has
        /// GlobalText. On a core published before them a LuaList is nil and GlobalText answers nothing: ask once at
        /// start, and keep another way for then. True does not say that GlobalText answers: on a client that cannot
        /// read a global it answers nothing, as for a global that is absent.
        static bool CanReturnTables() { return detail::ScriptTables(detail::ScriptApi()); }

        /// The call answers these values: numbers, booleans, texts, nullptr, widgets, objects, tables. They are copied
        /// now; the core gives them to the script once the function has returned.
        ///     return call.Return(frame.Name(), 3, true);
        /// A table is a LuaList, copied with its strings; several may be answered, beside other values:
        ///     LuaList list;
        ///     list.BeginTable().Key("name").String(name).Key("size").Number(4).EndTable();
        ///     return call.Return(list, 2);
        /// A list that is not one whole value (LuaList::Complete), or that LuaValues::Push would refuse, is nil. The
        /// table has the security of the code that called, with all it holds.
        template <detail::ScriptValue... A>
        ScriptResult Return(const A&... values)
        {
            if constexpr (sizeof...(A) == 0) m_api->Return(m_call, nullptr, 0);
            else
            {
                const WXL_ScriptValue list[] = { detail::ToScriptValue(values)... };
                m_api->Return(m_call, list, static_cast<uint32_t>(sizeof...(A)));
            }
            return {};
        }

        /// The call ends in a script error with `text`, after the place of the script that called. It only says so:
        /// the function goes on to its return, its destructors run, and the core raises the error afterwards.
        ScriptResult Fail(std::string_view text)
        {
            m_api->Fail(m_call, std::string(text).c_str());
            return {};
        }

    private:
        friend class ScriptFunction;
        const WXL_ScriptApi* m_api;
        WXL_ScriptCall*      m_call;
    };

    inline bool ScriptFunction::Is(const ScriptCall& call, int index) const
    {
        return m_id && detail::ScriptForwards(m_api) && m_api->FunctionIs(m_id, call.m_call, index) != 0;
    }

    template <detail::ScriptValue... A>
    bool ScriptFunction::Forward(const ScriptCall& call, int first, const A&... values) const
    {
        if (!m_id || !detail::ScriptForwards(m_api)) return false;
        if constexpr (sizeof...(A) == 0) return m_api->FunctionForward(m_id, nullptr, 0, call.m_call, first) != 0;
        else
        {
            const WXL_ScriptValue list[] = { detail::ToScriptValue(values)... };
            return m_api->FunctionForward(m_id, list, static_cast<uint32_t>(sizeof...(A)), call.m_call, first) != 0;
        }
    }

    /// One method of a type, for Interface::AddType: `f` is a lambda without captures, f(T&, ScriptCall&).
    template <class F>
    struct ScriptMethodOf
    {
        const char* name;
        F           f;
    };
    template <class F>
    ScriptMethodOf<F> ScriptMethod(const char* name, F f)
    {
        return { name, f };
    }

    /// A type of script objects, from Interface::AddType: false when the core refused it.
    template <class T>
    class ScriptType
    {
    public:
        ScriptType() = default;
        ScriptType(const WXL_ScriptApi* api, WXL_ObjectType id) : m_api(api), m_id(id) {}
        explicit operator bool() const { return m_api && m_id; }

        /// Makes an object: a `T` built from `args`, which the core has destroyed once the object ended, from the
        /// frame. Empty when there is no script state; nothing is then kept.
        /// A constructor that throws throws from New, in the code that called it: nothing is made then.
        template <class... A>
        ScriptObject<T> New(A&&... args) const
        {
            if (!m_api || !m_id) return {};
            T* const         self = new T{ std::forward<A>(args)... };
            const WXL_Object id   = m_api->ObjectNew(m_id, self);
            if (!id) delete self;
            return id ? ScriptObject<T>(m_api, id) : ScriptObject<T>();
        }

    private:
        const WXL_ScriptApi* m_api = nullptr;
        WXL_ObjectType       m_id  = 0;
    };

    namespace detail
    {
        template <class T, class F>
        WXL_ScriptMethod ToScriptMethod(const ScriptMethodOf<F>& method)
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "AddType: a method captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_r_v<ScriptResult, F, T&, ScriptCall&>,
                          "AddType: a method takes the object and the call, `T&, ScriptCall&`, and returns call.Return(...) "
                          "or call.Fail(...)");
            return { method.name, [](WXL_ScriptCall* raw) {
                        Boundary([raw] {
                            const WXL_ScriptApi* api = ScriptApi();
                            ScriptCall           call(api, raw);
                            // The core has checked argument 1: it is a live object of this type.
                            auto* const self =
                                static_cast<T*>(api->ObjectSelf(api->Object(raw, 1, g_scriptType<T>), g_scriptType<T>));
                            if (self) (void)F{}(*self, call);
                            else (void)call.Fail("the object is gone");
                        });
                    } };
        }

        /// Makes the script type of the C++ type `T`, once: a second call answers an empty type.
        template <class T, class... F>
        ScriptType<T> AddScriptType(const char* name, const ScriptMethodOf<F>&... methods)
        {
            const WXL_ScriptApi* api = ScriptApi();
            if (!api || g_scriptType<T>) return {};
            const WXL_ScriptMethod list[] = { ToScriptMethod<T>(methods)..., WXL_ScriptMethod{ nullptr, nullptr } };
            g_scriptType<T> = api->ObjectType(name, list, static_cast<uint32_t>(sizeof...(F)),
                                              [](void* self) { Boundary([self] { delete static_cast<T*>(self); }); });
            return ScriptType<T>(api, g_scriptType<T>);
        }
    }

    namespace detail
    {
        /// Adds `F`, a lambda without captures, as the global script function `name`.
        template <class F>
        Result<void> AddScriptFunction(const char* name, F)
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "AddFunction: the function captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_r_v<ScriptResult, F, ScriptCall&>,
                          "AddFunction: the function takes the call, `ScriptCall&`, and returns call.Return(...) or "
                          "call.Fail(...)");
            const WXL_ScriptApi* api = ScriptApi();
            if (!api) return Error::Unsupported;
            const int status = api->AddFunction(name, [](WXL_ScriptCall* raw) {
                Boundary([raw] {
                    ScriptCall call(ScriptApi(), raw);
                    (void)F{}(call);
                });
            });
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }
    }
}
