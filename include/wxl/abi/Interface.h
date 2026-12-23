// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.interface service: interface events of an extension's own, and what runs around an interface load.

#ifndef WXL_INTERFACE_API_H
#define WXL_INTERFACE_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_INTERFACE_API_NAME    "wxl.interface"
#define WXL_INTERFACE_API_VERSION 1

/// Which interface: bits, joined with |. A load is of one of them.
#define WXL_INTERFACE_GLUE  1 ///< the login and character screens
#define WXL_INTERFACE_GAME  2 ///< the game interface, each /reload included
#define WXL_INTERFACE_ADDON 4 ///< one addon's files, loaded into the game interface; not for an event

/// When something runs around a load.
#define WXL_INTERFACE_BEFORE_LOAD 1 ///< the script context is built, none of the load's files has run
#define WXL_INTERFACE_AFTER_LOAD  2 ///< every file of the load has run

/// The longest event name, in characters.
#define WXL_INTERFACE_MAX_EVENT_NAME 63

/// An interface event an extension declared; 0 is none. The same number for the whole session, whatever the
/// interface in place.
typedef uint32_t WXL_InterfaceEvent;

/// Pushes an event's arguments with the wxl.lua functions and answers how many. The event's name is not one of them.
typedef int(__cdecl* WXL_PushArguments)(void* user, void* state);

/// An interface load is about to start, or is over.
typedef struct WXL_InterfaceLoad
{
    uint32_t    structSize;
    uint32_t    where; ///< one WXL_INTERFACE_GLUE, _GAME or _ADDON
    uint32_t    when;  ///< WXL_INTERFACE_BEFORE_LOAD or _AFTER_LOAD
    const char* toc;   ///< the .toc being loaded, valid during the call
    const char* addon; ///< the addon's name; null when `where` is not _ADDON
} WXL_InterfaceLoad;

typedef void(__cdecl* WXL_InterfaceLoadFn)(void* user, const WXL_InterfaceLoad* load);

/// Main thread only. From another thread, or from an extension that is disabled, a call answers WXL_E_DENIED (EventReady
/// 0 from another thread). What an extension declared here is taken back when it is disabled, its events excepted: a
/// frame may still be registered for them, and they are no longer raised.
///
/// Call AddEvent, AddScript and OnLoad while the extension loads (WXL_Load, OnStart), or from a handler the core calls,
/// not from inside a script function (wxl.lua): in the 32-bit client the core does not know which extension runs there,
/// and what is declared is then the core's own. It stays when the extension is disabled, and Signal answers
/// WXL_E_INVALID_ARGUMENT for such an event when the extension calls it from one of its handlers.
typedef struct WXL_InterfaceApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Declares an event frames register with RegisterEvent, in the interfaces of `where` (_GLUE, _GAME or both).
    /// The name is copied. A name the client has already is that event; a name declared before answers the same number,
    /// its interfaces joined. An interface built before the call has it from its next load on. WXL_OK, or
    /// WXL_E_INVALID_ARGUMENT (no name, one too long, no interface in `where`, null `out`).
    int(__cdecl* AddEvent)(const char* name, uint32_t where, WXL_InterfaceEvent* out);

    /// Nonzero while the interface in place has the event.
    int(__cdecl* EventReady)(WXL_InterfaceEvent event);

    /// Raises the event, one the caller declared: every frame registered for it gets its OnEvent, with what `push` pushed
    /// (null: nothing). It runs as the client's own code, not as the addon's that may be running. WXL_OK;
    /// WXL_E_NOT_FOUND, `push` not called, while the interface in place has no such event; WXL_E_INVALID_ARGUMENT for an
    /// event the caller did not declare, and when `push` raised a script error or a fault in it disabled the extension;
    /// WXL_E_DENIED once every extension that declared it is disabled.
    int(__cdecl* Signal)(WXL_InterfaceEvent event, WXL_PushArguments push, void* user);

    /// Runs `source` at each load of `where`, at the moments of `when` (_BEFORE_LOAD, _AFTER_LOAD or both), as the client's
    /// own code; `name` is its chunk name. Both are copied. Each call adds a script, a name used before included; they
    /// run in the order they were added. Not run on an interface already loaded. WXL_OK or WXL_E_INVALID_ARGUMENT.
    int(__cdecl* AddScript)(const char* name, const char* source, uint32_t where, uint32_t when);

    /// Calls `handler` before and after each load of `where`: before the scripts of that moment. Each call adds one.
    /// WXL_OK or WXL_E_INVALID_ARGUMENT.
    int(__cdecl* OnLoad)(uint32_t where, WXL_InterfaceLoadFn handler, void* user);
} WXL_InterfaceApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_INTERFACE_API_H */
