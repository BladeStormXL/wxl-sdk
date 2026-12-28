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

/// The interface `where` (one WXL_INTERFACE_*) is about to end.
typedef void(__cdecl* WXL_InterfaceCloseFn)(void* user, uint32_t where);

/// The most files of one LoadFiles.
#define WXL_INTERFACE_MAX_FILES 1024

/// Main thread only. From another thread, or from an extension that is disabled, a call answers WXL_E_DENIED (EventReady
/// 0 from another thread). What an extension declared here is taken back when it is disabled, its events excepted: a
/// frame may still be registered for them, and they are no longer raised.
///
/// Call AddEvent, AddScript and OnLoad while the extension loads (WXL_Load, OnStart), or from a handler the core calls,
/// not from inside a script function (wxl.lua): in the 32-bit client the core does not know which extension runs there,
/// and what is declared is then the core's own. It stays when the extension is disabled, and Signal answers
/// WXL_E_INVALID_ARGUMENT for such an event when the extension calls it from one of its handlers.
///
/// Members are only ever added at the end: read `structSize` before a member that came after the first version.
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

    // ---- files of the interface ---------------------------------------------------------------------------------
    // These two came after the others: read `structSize` before them. They are not there on a 32-bit client, nor on a 64-bit one
    // that loads no file for an extension.

    /// Loads files of the interface, .lua and .xml, in this order and at once, as the client loads those of a .toc file. The names,
    /// "Interface\\AddOns\\MyAddon\\Main.lua", and `addon` are copied. With `addon` each script, those an XML names included, gets
    /// ... = the addon's name and one new table for the whole call; with null it gets nothing. They run as the client's own code.
    /// Every file, and all it includes, comes from the archives and the patch folders, never from a loose file. The frames, the
    /// functions and the globals they make last as long as the interface: load them again at each of its loads (OnLoad).
    ///
    /// WXL_OK: the files were gone through, and `failed`, which may be null, says how many did not load: a file that is not there, an
    /// XML that cannot be parsed, a script that does not compile or stops on an error. Those after it load all the same. A script
    /// error goes to the error handler of the interface. A file that an XML names is not counted, only told in the client's log.
    /// The core's log names those that could not be read, and the client's, Logs\Extensions.log, each one with its reason.
    /// WXL_E_INVALID_ARGUMENT: a null name, a null list with a `count`, or more than WXL_INTERFACE_MAX_FILES.
    /// WXL_E_DENIED: nothing was loaded and `failed` is not written; the client cannot do it here and now. Where it can is the
    /// client's to say, so go by the answer: one that loads none in the game answers this for each load there. Otherwise:
    ///   - on the login and character screens, once their first file is about to load;
    ///   - in the game, once the files of its interface are loaded, until a reload or a logout begins, PLAYER_LOGOUT included.
    /// In both an OnLoad handler at _AFTER_LOAD, for WXL_INTERFACE_GLUE or WXL_INTERFACE_GAME, is the first place and the one for what
    /// every load needs; in the game it comes before the addons of the player. Later: a script function, an event, OnUpdate. Not in
    /// a handler at _BEFORE_LOAD, in one of wxl.xml or of OnClose, while an addon's code runs, nor in a load that is eight deep. Also
    /// for a name that is not ASCII, does not start with Interface\, holds .. or :, has 260 characters or more, or ends with neither
    /// .lua nor .xml: then no file of the list is loaded.
    ///
    /// NEVER LOAD IN A NOTICE WHAT A SCRIPT ASKED FOR. An addon's code is refused by its taint, which is set aside in a notice, in what
    /// Signal raises and in what FunctionCallOwn runs. The core refuses a load inside a Signal or a FunctionCallOwn that an addon's
    /// code led to; inside a notice of the client that such code led to (a tooltip it shows, a setting it changes) not every client
    /// does. The one place for what an addon asks is the Load of wxl.addons (wxl/abi/Addons.h).
    ///
    /// A script may ask for more files while it runs: loads nest. A load asked from the OnLoad of a frame makes the frames that
    /// inherit a template still being read at that moment without it. The handlers of OnLoad and the scripts of AddScript do not run for
    /// these files, those of wxl.xml do; tell their end with an event of your own.
    int(__cdecl* LoadFiles)(const char* const* files, uint32_t count, const char* addon, uint32_t* failed);

    /// Calls `handler` each time an interface of `where` is about to end, for the game or for a reload, while its frames and its
    /// scripts are still there: the moment to write what a player changed. Today the client tells it of WXL_INTERFACE_GLUE alone,
    /// and any other `where` answers WXL_E_INVALID_ARGUMENT. Each call adds one; they are called in the order they were added, as
    /// the client's own code. A handler loads no file. When the client itself closes it is not called: the extension ends then, with
    /// the screens still there, so do the same in WXL_Unload (OnStop). WXL_OK, WXL_E_INVALID_ARGUMENT or WXL_E_DENIED.
    int(__cdecl* OnClose)(uint32_t where, WXL_InterfaceCloseFn handler, void* user);
} WXL_InterfaceApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_INTERFACE_API_H */
