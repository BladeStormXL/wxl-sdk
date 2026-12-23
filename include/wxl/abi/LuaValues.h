// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.lua-values service: whole Lua values, tables in tables included, read and pushed as one flat list.

#ifndef WXL_LUA_VALUES_API_H
#define WXL_LUA_VALUES_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_LUA_VALUES_API_NAME    "wxl.lua-values"
#define WXL_LUA_VALUES_API_VERSION 1

/// The deepest table either call takes: a table is of depth 1, a table in it of depth 2.
#define WXL_LUA_VALUES_MAX_DEPTH 64

/// One value of the list. A table is followed by its pairs, each a key then its value; a value that is a table is
/// followed by its own pairs before the next key. A table that is a key is never opened: it comes with `cut`.
typedef struct WXL_LuaValue
{
    int32_t     type;    ///< 0 nil, 1 boolean, 3 number, 4 string, 5 table; read only: 2, 6, 7 or 8, a kind with no
                         ///< content here
    int32_t     boolean; ///< a boolean: 0 or 1
    double      number;  ///< a number
    const char* bytes;   ///< a string's bytes; a zero byte is one of them
    uint32_t    size;    ///< a string's length in bytes
    uint32_t    pairs;   ///< a table: how many pairs follow
    uint32_t    cut;     ///< read only, a table: 1 when it lies deeper than asked; its pairs are left out and `pairs` is 0
    uint32_t    reserved;
} WXL_LuaValue;

/// Inside a script function or the push of an event's arguments, with its state. From another thread or a disabled
/// extension: WXL_E_DENIED (IsSecure 0). Unlike the calls of wxl.lua, none of these raises a script error: each returns to
/// its caller, whose objects with a destructor may be alive. Each leaves the stack as it found it, the value of PushValue
/// excepted.
typedef struct WXL_LuaValuesApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Reads the value at `index` (one-based, or from the top when negative) into a list of the core's, given in `out`
    /// and `count`. A table's keys 1 to n come first, in order, then the others in no order; no metamethod runs.
    /// `maxDepth` (0 or more than WXL_LUA_VALUES_MAX_DEPTH: that) says how deep tables are opened, `maxValues` (0: no
    /// limit) how long the list may be, keys and tables counted. Give a limit for a value an addon may have made: a table
    /// held in several places is read at each. The list is valid until the next call of the service, its strings while the
    /// value stays on the stack unchanged. It may be given to PushValue as it is, whole or from one of its values on, and
    /// is then valid until that PushValue returns, whatever is called from inside it. Any other call of the service ends
    /// it, a call made by another script function included: a push of wxl.lua may run a collection step, a finalizer may
    /// call a script function, and that function may read. So copy what is kept, or give the list to PushValue, before
    /// any other push. WXL_OK; WXL_E_INVALID_ARGUMENT when there is no value at `index` or for a null
    /// argument; WXL_E_DENIED when the list would be longer than `maxValues`, or with no room left for it.
    int(__cdecl* ReadValue)(void* state, int index, uint32_t maxValues, uint32_t maxDepth, const WXL_LuaValue** out,
                            uint32_t* count);

    /// Pushes the one value a list of `count` describes. A pair whose value is nil is left out; of a key given twice the
    /// last value stays. WXL_OK, or WXL_E_INVALID_ARGUMENT with nothing pushed: a list that is not exactly one value, a
    /// type that cannot be pushed, a key that is nil, NaN or a table, a table with `cut`, one deeper than
    /// WXL_LUA_VALUES_MAX_DEPTH, or no memory for it. A push may be made from inside another (a finalizer run by the
    /// first calls a script function that pushes): each is whole, and the list of the first is not touched.
    int(__cdecl* PushValue)(void* state, const WXL_LuaValue* values, uint32_t count);

    /// Nonzero while the script code that runs is the client's own; 0 when it is an addon's, or was reached from one.
    int(__cdecl* IsSecure)(void* state);
} WXL_LuaValuesApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_LUA_VALUES_API_H */
