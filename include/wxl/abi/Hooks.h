// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.hooks service: a function of the extension in the place of one of the client, by its name. No address, no byte of code: the
// client has a place for a hook before nearly each of its functions, and the list of their names inside its program.
//
// Main thread only, but for Detach. A client that has it publishes it through the core. On a client that has it not, GetInterface answers
// null.
//
// A SERVICE FIRST. A service says what it promises, is guarded, and is the same on the next client. A hook has the name of a function,
// which the next client may rename, change, split or lose; it is then refused, with its reason, and the extension goes on without it. It
// asks for the permission "low_level" in wxl.json.
//
// WHAT CANNOT BE HOOKED: what draws the world, for each object of each frame, the mathematics, the memory, the mixing of the sound, what
// talks to the graphics card (WXL_HOOK_NO_PLACE), and what decides the rights of a script (WXL_HOOK_KEPT).
//
// IN A HOOK
//   - Nothing jumps out of it: no C++ exception, no script error of its own.
//   - The call of the next one may not come back: a function of the scripts raises script errors, and one jumps over the hook without a
//     destructor being run. Hold nothing across it there: no lock, no memory, no object whose end matters.
//   - It may run on any thread, on several at once: files, pictures and models are read on others than the main one, and units moved.
//     Most services are for the main thread. The headers mark the functions known to run on other threads; where that mark is missing it is
//     not known, which does not mean the main thread alone.
//   - It is not guarded: a fault in it is one of the client, which ends. The report of the client names the hooks that were on.
//   - The core does not know whose code runs there. WXL_Api::Run with the extension's own id tells it, and guards what is run so.
//   - An argument that is the taint of a script goes on unchanged.

#ifndef WXL_HOOKS_API_H
#define WXL_HOOKS_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_HOOKS_API_NAME    "wxl.hooks"
#define WXL_HOOKS_API_VERSION 1

/// What Find and Attach answer: WXL_HOOK_CAN, or why not. Those below 64 are the client's.
#define WXL_HOOK_CAN       1u  /* it can be hooked; for Attach: it is */
#define WXL_HOOK_NO_NAME   2u  /* no function of this name: gone, renamed, or called by nobody */
#define WXL_HOOK_CHANGED   3u  /* the function has another signature in this client */
#define WXL_HOOK_NO_PLACE  4u  /* it is in a part of the client without places for hooks */
#define WXL_HOOK_KEPT      5u  /* it decides the rights of a script, or draws the world */
#define WXL_HOOK_COPIED    6u  /* some of its callers may hold a copy of it, which a hook would not meet */
#define WXL_HOOK_SEVERAL   7u  /* functions of several files have this name and this signature: "File.cpp!name" tells which */
#define WXL_HOOK_VARIADIC  8u  /* a varying number of arguments, which a hook cannot pass on */
#define WXL_HOOK_NO_LIST   9u  /* the program holds no list of its functions, or not a whole one */
#define WXL_HOOK_NOT_NOW   10u /* another thread than the main one, an extension that ends, or a client that closes */
#define WXL_HOOK_ARGUMENT  11u /* a null pointer, a structSize too small, or too many hooks */
#define WXL_HOOK_ALTERED   12u /* its code is not as the client was built: another program may have hooked it */
#define WXL_HOOK_LAYOUT    64u /* a structure it names has other fields in this client, and the hook reads them */
#define WXL_HOOK_DENIED    65u /* wxl.json has not "permissions": { "low_level": true } */
#define WXL_HOOK_ABSENT    66u /* said by the SDK, not by the service: this client, or this core, has no hooks by name */
#define WXL_HOOK_ALREADY   67u /* said by the SDK, not by the service: this wxl::Hook is on already */

/// Of WXL_HookFunction::flags. A marked point: its name and its signature are kept from one client to the next.
#define WXL_HOOK_POINT 1u

/// Of WXL_HookRequest::flags. The hook reads fields of a structure behind a pointer: refused with WXL_HOOK_LAYOUT where `layout` is another.
/// What goes by its bytes needs it not: the signature has its fields. A class with a copy or a destructor of its own goes by its address.
#define WXL_HOOK_READS_FIELDS 1u

/// A function of whatever type, cast back before it is called.
typedef void(__cdecl* WXL_HookCode)(void);

/// What the client says of one of its functions. The texts stay good until the client ends. Members are only ever added at the end.
typedef struct WXL_HookFunction
{
    uint32_t     structSize; // in: sizeof(WXL_HookFunction) of the caller
    uint32_t     state;      // WXL_HOOK_CAN, or why not
    uint64_t     signature;  // of the result and the arguments: types by their names, the size of an enum, the fields of what goes by its bytes
    uint64_t     layout;     // of the structures they name, behind pointers too: their size and fields, one level deep
    const char*  name;       // that of the function, also when asked by the name of a point
    const char*  text;       // the signature as text: "int (CGUnit_C*, float)"
    const char*  file;
    uint32_t     line;
    uint32_t     flags;      // WXL_HOOK_POINT
    uint32_t     hooks;      // how many are on it now
    uint32_t     reserved;
    WXL_HookCode code;       // to call it as the client does, its hooks met; null unless `state` is WXL_HOOK_CAN
} WXL_HookFunction;

/// What Attach is asked. Members are only ever added at the end.
typedef struct WXL_HookRequest
{
    uint32_t     structSize; // sizeof(WXL_HookRequest) of the caller
    uint32_t     self;       // the extension's id, what WXL_Api::Self answers in WXL_Load
    const char*  name;       // copied
    uint64_t     signature;
    uint64_t     layout;     // compared with WXL_HOOK_READS_FIELDS alone
    int32_t      order;      // the lowest is called first; of the same, the one attached last. 0 is usual
    uint32_t     flags;      // WXL_HOOK_READS_FIELDS
    WXL_HookCode mine;       // a function of the very type of the client's, `this` being the first argument
} WXL_HookRequest;

/// Members are only ever added at the end.
typedef struct WXL_HooksApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Whether a function of this name and signature can be hooked: WXL_HOOK_CAN or the reason. Nothing is changed.
    uint32_t(__cdecl* Find)(const char* name, uint64_t signature);

    /// The function of this name, the `which`th from 0 when several have it. Nonzero, or 0 when there is none, or for a structSize too
    /// small. No more than structSize bytes are written; members this core does not know are 0.
    int(__cdecl* Describe)(const char* name, uint32_t which, WXL_HookFunction* out);

    /// Puts request->mine in the place of the function, in the name of the extension. WXL_HOOK_CAN with the number of the hook in `hook`,
    /// or the reason, which the log says as an error with the extension and the function. The number is written before `mine` can be
    /// called, and is never given again.
    ///
    /// `next` receives where the way on is written: call what is THERE, with the same arguments and result, each time anew. The core and the
    /// client write it again when the hooks of the function change. It is written before `mine` can be called, and what it points at stays
    /// readable until the process ends, whatever becomes of the hook.
    ///
    /// Every hook of an extension is taken away when it is stopped or disabled. A disabled one is not called again from that moment on, on
    /// any thread, and its DLL stays in memory until the client closes: a call inside it, or in a service of it, goes on. When the client
    /// closes, the hooks of all the extensions are taken away before the first OnStop, and the core waits a second at most for the calls
    /// that still run. Where one does not end in that time, or is the very call that closes the client, no DLL is freed, for it may go on
    /// into any of them: OnStop runs all the same (WXL_Stop), while that call still stands.
    uint32_t(__cdecl* Attach)(const WXL_HookRequest* request, uint32_t* hook, WXL_HookCode** next);

    /// Takes a hook of the extension `self` away. Any thread. `mine` is not called again once this has returned; a call that began before
    /// still runs to its end, on this thread or on another, and its way on stays good. The client itself is told on the main thread, now or
    /// at the next frame. Nonzero, or 0 for a number that is none of its own, or no longer: that hook is not on.
    int(__cdecl* Detach)(uint32_t self, uint32_t hook);
} WXL_HooksApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_HOOKS_API_H
