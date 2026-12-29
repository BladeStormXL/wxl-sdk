// SPDX-License-Identifier: GPL-3.0-or-later
// wxl::Hook: the wxl.hooks service in C++, a function of the client hooked by its name.
//
//     #include <wxl/Hook.hpp>
//     #include <wxl/hooks/AddOns.hpp>       // made from the client's program, for one version of it: not part of the SDK
//
//     Hook<hooks::IsAddOnLoaded> loaded;    // at namespace scope
//     loaded.Attach([](const char* name) -> bool {              // in OnStart
//         return !std::strcmp(name, "Mine") || loaded.Next(name);
//     });
//
// Before: do it, then `return hook.Next(...)`. After: call Next, do it, return its result or another. Instead: do not call Next.
// wxl.json needs "permissions": { "low_level": true }. When to hook, what cannot be, and the rules inside a hook: wxl/abi/Hooks.h.
//
// THE HEADERS fit one build of the client, and the structures behind their pointers are those of that build.
//   - Write hooks::Name in full: some of their names are also names of wxl, and `using namespace wxl::hooks` makes both ambiguous.
//   - This file includes <windows.h>. An extension that wants more of it than WIN32_LEAN_AND_MEAN leaves includes that before the headers
//     too: a few functions have the name of one of its macros, as PlaySound.
//   - A pointer to a class is not one to its base, and the compiler does not know the base: never cast from one type of the headers to
//     another. hooks::Base<hooks::types::CLayoutFrame>(frame) gives the frame as a CLayoutFrame, and the compiler refuses a class that it
//     is not made of. The place of a base is one of the fields: a hook that uses Base says ReadsFields.
//   - An overload has its arguments in the name of its struct: with another client that name may change, when the function gains or loses one.
//   - A class with a copy or a destructor of its own goes by its address, and is a pointer in the headers; they say so of the function.
//     As the result it is written R*(R* result, ...): the function builds it where the caller made room, and answers that address. Nothing
//     is there before Next. Call Next once at most, with the same `result`, and return it; without Next, build the result there yourself.
//     Its fields are not in the signature: a hook that reads or writes them says ReadsFields.

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Log.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Hooks.h"

#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <type_traits>

namespace wxl
{
    template <>
    struct ServiceTraits<WXL_HooksApi>
    {
        using Table                           = WXL_HooksApi;
        static constexpr const char* kName    = WXL_HOOKS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_HOOKS_API_VERSION;
    };

    /// A function of the client, as the headers made from its program describe it.
    ///     struct IsAddOnLoaded
    ///     {
    ///         using Function = bool(const char* name);              // `self` first for a member function
    ///         static constexpr const char* Name      = "IsAddOnLoaded";
    ///         static constexpr uint64_t    Signature = 0x...;       // changes with its result, an argument, or a field of one by value
    ///         static constexpr uint64_t    Layout    = 0x...;       // changes with the fields of the structures it names
    ///     };
    template <class T>
    concept HookedFunction = std::is_function_v<typename T::Function> && requires {
        { T::Name } -> std::convertible_to<const char*>;
        { T::Signature } -> std::convertible_to<uint64_t>;
        { T::Layout } -> std::convertible_to<uint64_t>;
    };

    /// Hook<hooks::Name, ReadsFields>: the hook reads or writes fields of a structure of the client behind a pointer, so a client where one has
    /// other fields refuses it; one that uses hooks::Base says it too. Without it a hook only passes the pointers on. A structure that is
    /// itself in the call, not a pointer to it, needs no word: the types and places of its fields are in the signature.
    struct ReadsFields
    {
    };

    /// WXL_HOOK_* in words.
    constexpr const char* HookReason(uint32_t why)
    {
        switch (why)
        {
        case WXL_HOOK_CAN:      return "it can be hooked";
        case WXL_HOOK_NO_NAME:  return "this client has no function of that name";
        case WXL_HOOK_CHANGED:  return "its result or an argument is another one in this client, or has other fields; take the headers of this version";
        case WXL_HOOK_NO_PLACE: return "it is in a part of the client that has no places for hooks: what draws the world, the mathematics, the memory";
        case WXL_HOOK_KEPT:     return "it decides the rights of a script, or draws the world: no hook";
        case WXL_HOOK_COPIED:   return "some of its callers may hold a copy of it, which a hook would not meet";
        case WXL_HOOK_SEVERAL:  return "functions of several files have that name; write \"File.cpp!name\"";
        case WXL_HOOK_VARIADIC: return "it takes a varying number of arguments, which a hook cannot pass on";
        case WXL_HOOK_NO_LIST:  return "this client's program holds no whole list of its functions";
        case WXL_HOOK_NOT_NOW:  return "not on this thread, not before OnStart, or not while the extension or the client ends";
        case WXL_HOOK_ARGUMENT: return "an argument is missing, or there are too many hooks";
        case WXL_HOOK_ALTERED:  return "its code is not as this client was built: another program may have hooked it";
        case WXL_HOOK_LAYOUT:   return "a structure it reads has other fields in this client; take the headers of this version";
        case WXL_HOOK_DENIED:   return "wxl.json needs \"permissions\": { \"low_level\": true }";
        case WXL_HOOK_ABSENT:   return "this client, or this core, has no hooks by name";
        case WXL_HOOK_ALREADY:  return "this Hook is on already";
        }
        return "a reason this SDK does not know";
    }

    /// What came of a hook: true once it is on, else why not. The log has the refusal already, so it may be ignored.
    class HookAnswer
    {
    public:
        constexpr explicit HookAnswer(uint32_t why) : m_why(why) {}

        constexpr explicit operator bool() const { return m_why == WXL_HOOK_CAN; }
        /// WXL_HOOK_*.
        constexpr uint32_t Code() const { return m_why; }
        /// In words.
        constexpr const char* Message() const { return HookReason(m_why); }

    private:
        uint32_t m_why;
    };

    namespace detail
    {
        /// The service, looked up until it is found. A plain pointer: a Hook may be destroyed after any other object of the DLL.
        inline const WXL_HooksApi* HooksTable()
        {
            static constinit const WXL_HooksApi* table = nullptr;
            if (!table && Api()) table = static_cast<const WXL_HooksApi*>(Api()->GetInterface(WXL_HOOKS_API_NAME, WXL_HOOKS_API_VERSION));
            return table;
        }

        /// A C++ exception came out of a hook: nothing of the client can take it. The extension and the function are named in the log, and
        /// the client ends here, with the hook on the stack its report shows.
        [[noreturn]] WXL_NOINLINE inline void LeftHook(const char* function)
        {
            Log::Error("a C++ exception left the hook of {}: the client cannot go on", function);
            RaiseException(seh::kCppException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
            std::abort();
        }

        /// fn(context), then last(context), however fn ends: a return, or a script error that jumps over it.
        WXL_NOINLINE inline void Finally(void (*fn)(void*), void (*last)(void*), void* context)
        {
            __try
            {
                seh::Called(fn, context);
            }
            __finally
            {
                last(context);
            }
        }

        /// A function as a type, for Hook::Attach<&Mine>().
        template <auto Mine>
        struct HookNamed
        {
            template <class... A>
            decltype(auto) operator()(A&&... args) const
            {
                return Mine(static_cast<A&&>(args)...);
            }
        };

        /// The half of a Hook that knows its arguments.
        template <class T, class Function>
        class HookCalls;

        template <class T, class R, class... A>
        class HookCalls<T, R(A...)>
        {
        public:
            using Pointer = R(WXL_CDECL*)(A...);

            /// Goes on: the next hook, or the client's function. Only from inside the hook. In a function of the scripts it may not come
            /// back (a script error jumps over the hook): nothing whose end matters may be held there, or NextFinally is for it.
            R Next(A... args) const { return Way()(static_cast<A&&>(args)...); }

            /// Next, then last(), also when a script error jumps over the hook: to release what is held across the call. Nothing else runs
            /// after such an error, no destructor either. `last` calls no function of the client and lets nothing out.
            template <class Last>
            R NextFinally(Last&& last, A... args) const
            {
                static_assert(std::is_invocable_v<Last&>, "NextFinally: the first argument is a function without arguments");
                if constexpr (std::is_void_v<R>)
                {
                    const auto go = [&] { Way()(static_cast<A&&>(args)...); };
                    Both(go, last);
                }
                else
                {
                    static_assert(std::is_trivially_destructible_v<R>);
                    union Room
                    {
                        char none;
                        R    result;
                        Room() : none(0) {}
                    } room;
                    const auto go = [&] { std::construct_at(&room.result, Way()(static_cast<A&&>(args)...)); };
                    Both(go, last);
                    return room.result;
                }
            }

        protected:
            /// What the client calls: the author's function, out of which no C++ exception goes. Without one it costs nothing.
            template <class F>
            static R WXL_CDECL Enter(A... args)
            {
#if defined(__cpp_exceptions)
                try
                {
                    return F{}(static_cast<A&&>(args)...);
                }
                catch (...)
                {
                }
                LeftHook(T::Name);
#else
                return F{}(static_cast<A&&>(args)...);
#endif
            }

            WXL_HookCode* m_next = nullptr; ///< where the way on is written; read at each call

        private:
            Pointer Way() const { return reinterpret_cast<Pointer>(__atomic_load_n(__atomic_load_n(&m_next, __ATOMIC_ACQUIRE), __ATOMIC_ACQUIRE)); }

            template <class Go, class Last>
            static void Both(const Go& go, Last& last)
            {
                struct Pair
                {
                    const Go& go;
                    Last&     last;
                } pair{ go, last };
                Finally([](void* p) { static_cast<Pair*>(p)->go(); }, [](void* p) { static_cast<Pair*>(p)->last(); }, &pair);
            }
        };
    }

    /// One hook on the function T of the client: a variable at namespace scope, which the function given to Attach names to go on. It takes
    /// itself away when it is destroyed; the core takes it away before OnStop, and when the extension is disabled. Main thread only, but
    /// for Next and Detach.
    ///
    /// It cannot be copied or moved: a call that runs on another thread goes on through it. For the same reason one that lives shorter than
    /// the extension must not be destroyed while a call may run.
    template <HookedFunction T, class Reads = void>
    class Hook : public detail::HookCalls<T, typename T::Function>
    {
        static_assert(std::is_void_v<Reads> || std::is_same_v<Reads, ReadsFields>, "Hook<Function> or Hook<Function, ReadsFields>");
        using Calls = detail::HookCalls<T, typename T::Function>;

    public:
        using typename Calls::Pointer;

        constexpr Hook() = default;
        Hook(const Hook&)            = delete;
        Hook& operator=(const Hook&) = delete;
        ~Hook() { Detach(); }

        /// Whether a client that has other fields in the structures behind the pointers of the function refuses the hook.
        static constexpr bool kReadsFields = !std::is_void_v<Reads>;

        /// Puts `mine` in the place of the function. A lambda without captures, its arguments and result those of T::Function:
        ///     hook.Attach([](Frame* self, float elapsed) { hook.Next(self, elapsed); });
        /// Several hooks on one function: the lowest `order` is called first; of the same, the one attached last.
        /// Refused: the log has an error with the function and the reason, the answer has the reason, and nothing is changed. Before the
        /// extension starts (in a constructor at namespace scope) there is no log yet: the answer alone says so.
        template <class F>
        HookAnswer Attach(F, int32_t order = 0)
        {
            // Each is said alone: the first that is wrong, and nothing from inside the hook.
            constexpr bool kItself = !std::is_pointer_v<F>;
            constexpr bool kPlain  = std::is_empty_v<F> && std::is_default_constructible_v<F>;
            constexpr bool kFits   = std::is_convertible_v<F, Pointer>;
            static_assert(kItself, "Hook::Attach: give the lambda itself, without the +, or Attach<Function>() for a function");
            static_assert(!kItself || kPlain, "Hook::Attach: a lambda without captures; what it needs is at namespace scope, as the Hook itself");
            static_assert(!kItself || !kPlain || kFits,
                          "Hook::Attach: the arguments and the result are not those of the function of the client (T::Function); say the "
                          "result with -> when it is not the same by itself");
            if constexpr (kItself && kPlain && kFits) return Put(&Calls::template Enter<F>, order);
            else return HookAnswer(WXL_HOOK_ARGUMENT);
        }

        /// The same with a function: hook.Attach<&Mine>().
        template <auto Mine>
        HookAnswer Attach(int32_t order = 0)
        {
            constexpr bool kFits = std::is_convertible_v<decltype(Mine), Pointer>;
            static_assert(kFits, "Hook::Attach: the arguments and the result are not those of the function of the client (T::Function)");
            if constexpr (kFits) return Put(&Calls::template Enter<detail::HookNamed<Mine>>, order);
            else return HookAnswer(WXL_HOOK_ARGUMENT);
        }

        /// Takes it away, on any thread and from inside the hook too: once this has returned, it is not called again. A call that began
        /// before still runs to its end, on this thread or on another, and its Next stays good.
        void Detach()
        {
            uint32_t hook = __atomic_load_n(&m_hook, __ATOMIC_ACQUIRE);
            if (!hook) return;
            const WXL_HooksApi* const api = detail::HooksTable();
            // 0 is for one that the core took away already. The number goes last: until then an Attach is refused, so that two never stand.
            if (api) api->Detach(ExtensionId(), hook);
            __atomic_compare_exchange_n(&m_hook, &hook, 0u, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
        }

        /// Whether it was put on and not taken away here. False: it is not on. Once the extension is disabled or stops, none is on whatever
        /// this says.
        explicit operator bool() const { return __atomic_load_n(&m_hook, __ATOMIC_ACQUIRE) != 0; }

        /// Whether the function can be hooked, without touching it nor a line of the log.
        static HookAnswer Can()
        {
            if (!Api()) return HookAnswer(WXL_HOOK_NOT_NOW);
            const WXL_HooksApi* const api = detail::HooksTable();
            return HookAnswer(api ? api->Find(T::Name, T::Signature) : WXL_HOOK_ABSENT);
        }

    private:
        HookAnswer Put(Pointer mine, int32_t order)
        {
            if (!Api()) return HookAnswer(WXL_HOOK_NOT_NOW);
            const WXL_HooksApi* const api = detail::HooksTable();
            const uint32_t            why = *this ? WXL_HOOK_ALREADY : !api ? WXL_HOOK_ABSENT : WXL_HOOK_CAN;
            if (why != WXL_HOOK_CAN)
            {
                Log::Error("no hook on {}: {}", static_cast<const char*>(T::Name), HookReason(why));
                return HookAnswer(why);
            }
            const WXL_HookRequest request{ sizeof(WXL_HookRequest), ExtensionId(), T::Name, T::Signature, T::Layout, order,
                                           kReadsFields ? WXL_HOOK_READS_FIELDS : 0u, reinterpret_cast<WXL_HookCode>(mine) };
            return HookAnswer(api->Attach(&request, &m_hook, &this->m_next));
        }

        uint32_t m_hook = 0; ///< the service's number; written by it before the first call
    };
}
