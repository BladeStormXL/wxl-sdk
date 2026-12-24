// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.script service: global script functions whose result is described and not pushed, the widgets of the
// interface as handles, and script functions kept to be called later. The same table in a 32-bit and a 64-bit core.

#ifndef WXL_SCRIPT_API_H
#define WXL_SCRIPT_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SCRIPT_API_NAME    "wxl.script"
#define WXL_SCRIPT_API_VERSION 1

/// The longest name of a function, in characters.
#define WXL_SCRIPT_MAX_NAME 63

/// The type of a WXL_ScriptValue that is a widget; the others are Lua's: 0 nil, 1 boolean, 3 number, 4 string.
#define WXL_SCRIPT_WIDGET 100

/// A widget of the interface (a frame, a texture, a font string, any object a script holds); 0 is none. A handle
/// is a number and nothing more: it may be copied and kept for the whole session. It stops answering when the client
/// destroys the object or reloads the interface, and never answers for another object, one made at the same address
/// included.
typedef uint64_t WXL_Widget;

/// A script function the core keeps alive for an extension; 0 is none.
typedef uint64_t WXL_KeptFunction;

/// One call of a function added with AddFunction: valid until the function returns. The core's own record of the
/// call follows these members.
typedef struct WXL_ScriptCall
{
    uint32_t structSize;
    uint32_t reserved;
    void*    state; ///< the script state of the call, what State answers
} WXL_ScriptCall;

/// A function added with AddFunction. It reads its arguments, then describes its result with Return or Fail, and
/// returns: the core pushes the values or raises the error afterwards. No call of this table leaves the function
/// without returning, so objects with a destructor may be alive anywhere in it.
typedef void(__cdecl* WXL_ScriptFn)(WXL_ScriptCall* call);

/// One value of a result, or one argument of a kept function.
typedef struct WXL_ScriptValue
{
    int32_t     type;    ///< 0 nil, 1 boolean, 3 number, 4 string, WXL_SCRIPT_WIDGET
    int32_t     boolean; ///< a boolean: 0 or 1
    double      number;  ///< a number
    const char* bytes;   ///< a string's bytes; a zero byte is one of them
    uint32_t    size;    ///< a string's length in bytes
    uint32_t    reserved;
    WXL_Widget  widget;  ///< a widget; one that no longer answers is passed as nil
} WXL_ScriptValue;

/// Main thread only. From another thread, or from an extension that is disabled, AddFunction answers WXL_E_DENIED and
/// every other call answers 0, null or nothing. Members are only ever added at the end: read `structSize` before a
/// member that came after the first version.
typedef struct WXL_ScriptApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Adds a global function to every script context, the one in place included. The name (WXL_SCRIPT_MAX_NAME
    /// characters at most) is copied. A name added before, here or with wxl.lua, is replaced. There is no limit on
    /// their number. A fault or an exception in `fn` disables the calling extension alone, and the script that called
    /// gets an error. WXL_OK, WXL_E_INVALID_ARGUMENT, or WXL_E_DENIED.
    int(__cdecl* AddFunction)(const char* name, WXL_ScriptFn fn);

    // ---- inside a function, on its call -------------------------------------------------------------------------

    /// How many arguments the call has. They are numbered from 1.
    int(__cdecl* Count)(WXL_ScriptCall* call);
    /// The Lua type of an argument: -1 none, 0 nil, 1 boolean, 2 light userdata, 3 number, 4 string, 5 table,
    /// 6 function, 7 userdata, 8 thread.
    int(__cdecl* Type)(WXL_ScriptCall* call, int index);
    /// A number; 0 for an argument of another type: a string is not read as a number.
    double(__cdecl* Number)(WXL_ScriptCall* call, int index);
    /// A boolean, 0 or 1; 0 for an argument of another type.
    int(__cdecl* Bool)(WXL_ScriptCall* call, int index);
    /// A string's bytes, valid until the function returns, its length in `size` (may be null); null for an argument
    /// of another type: a number is not read as a string.
    const char*(__cdecl* Text)(WXL_ScriptCall* call, int index, uint32_t* size);
    /// The widget an argument is; 0 for anything else.
    WXL_Widget(__cdecl* Widget)(WXL_ScriptCall* call, int index);
    /// Keeps the script function an argument is, for the calling extension, until FunctionDrop; 0 for anything else.
    /// Each call answers a new one; there is no limit on their number.
    WXL_KeptFunction(__cdecl* Function)(WXL_ScriptCall* call, int index);
    /// Nonzero while the script code that called is the client's own; 0 when it is an addon's, or was reached from
    /// one.
    int(__cdecl* Secure)(WXL_ScriptCall* call);
    /// The script state of the call, for the wxl.lua-values service (a table read, a table given back). A function
    /// raises a script error with Fail only: one raised by hand on this state (wxl.lua's Error, a push that fails)
    /// leaves the function by a jump, and what its frames held is lost.
    void*(__cdecl* State)(WXL_ScriptCall* call);

    /// The call answers `count` values, copied now. The last Return or Fail of a call is the one that counts; a call
    /// with neither answers nothing. A widget that no longer answers, and a value of an unknown type, are passed as
    /// nil.
    void(__cdecl* Return)(WXL_ScriptCall* call, const WXL_ScriptValue* values, uint32_t count);
    /// The call ends in a script error, with `text` (copied now) after the place of the script that called.
    void(__cdecl* Fail)(WXL_ScriptCall* call, const char* text);

    // ---- widgets ------------------------------------------------------------------------------------------------
    // Every read answers 0, null or nothing for a handle that no longer answers. A read runs the client's own code
    // on the widget, and WidgetRect its pending layout, which may run scripts (OnSizeChanged): any widget may be
    // changed or destroyed when one returns, the one asked included.

    /// Nonzero while the handle answers.
    int(__cdecl* WidgetAlive)(WXL_Widget widget);
    /// The name a script gets from GetObjectType ("Frame", "Button", "Texture"), valid for the whole session; null
    /// for a handle that no longer answers.
    const char*(__cdecl* WidgetType)(WXL_Widget widget);
    /// What a script gets from IsObjectType: the widget's own type or one it derives from, without case.
    int(__cdecl* WidgetIs)(WXL_Widget widget, const char* type);
    /// Copies the widget's name, cut to `capacity` - 1 bytes and ended by a zero, and answers its whole length; 0,
    /// and an empty string, for a widget without a name.
    uint32_t(__cdecl* WidgetName)(WXL_Widget widget, char* buffer, uint32_t capacity);
    /// The parent; 0 for a widget without one, or whose parent no script can see.
    WXL_Widget(__cdecl* WidgetParent)(WXL_Widget widget);
    /// What IsShown and IsVisible answer; 0 for a widget that has no such method.
    int(__cdecl* WidgetShown)(WXL_Widget widget);
    int(__cdecl* WidgetVisible)(WXL_Widget widget);
    /// The rectangle after the pending layout, in the units of GetLeft; nonzero when the widget has one (a frame, a
    /// texture, a font string that is placed). An output may be null.
    int(__cdecl* WidgetRect)(WXL_Widget widget, float* left, float* bottom, float* width, float* height);
    /// What GetScale and GetAlpha answer; 0 for a widget that has no such method.
    float(__cdecl* WidgetScale)(WXL_Widget widget);
    float(__cdecl* WidgetAlpha)(WXL_Widget widget);

    // ---- kept functions -----------------------------------------------------------------------------------------

    /// Nonzero while the function can be called: 0 once dropped, and once the interface it came from was reloaded.
    int(__cdecl* FunctionAlive)(WXL_KeptFunction function);
    /// Calls the function with `count` values as its arguments, on the interface in place. Its results are dropped.
    /// A function an addon wrote, or handed over, runs as that addon's code. One that was kept from the client's own
    /// code runs with the security in place at the call: as the client's own from a handler the core calls outside
    /// any script, as an addon's when an addon's code led to the call. The security of the caller is put back when
    /// the call returns, after an error too. A script error in it goes where the client sends script errors, and the
    /// answer is 0; nonzero when the function returned. It may run anything: a reload, the drop of this very function,
    /// the end of any widget.
    int(__cdecl* FunctionCall)(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count);
    /// Lets go of the function. One that is running goes on to its end. A value that is not a kept function of the
    /// caller does nothing.
    void(__cdecl* FunctionDrop)(WXL_KeptFunction function);
} WXL_ScriptApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_SCRIPT_API_H */
