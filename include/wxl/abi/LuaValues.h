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
/// followed by its own pairs before the next key.
typedef struct WXL_LuaValue
{
    int32_t     type;    ///< 0 nil, 1 boolean, 3 number, 4 string, 5 table; read only: 2, 6, 7 or 8, a kind with no content here
    int32_t     boolean; ///< a boolean: 0 or 1
    double      number;  ///< a number
    const char* bytes;   ///< a string's bytes; a zero byte is one of them
    uint32_t    size;    ///< a string's length in bytes
    uint32_t    pairs;   ///< a table: how many pairs follow
    uint32_t    cut;     ///< read only, a table: 1 when it lies deeper than asked; its pairs are left out and `pairs` is 0
    uint32_t    reserved;
} WXL_LuaValue;

/// Main thread only, inside a script function or the push of an event's arguments (elsewhere: WXL_E_DENIED). Unlike the
/// calls of wxl.lua, none of these raises a script error: each returns to its caller, whose objects with a destructor
/// may be alive. Each leaves the stack as it found it, the value of PushValue excepted.
typedef struct WXL_LuaValuesApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Reads the value at `index` (one-based, or from the top when negative) into a list of the core's, given in `out`
    /// and `count`. A table's keys 1 to n come first, in order, then the others in no order; no metamethod runs.
    /// `maxDepth` (0: WXL_LUA_VALUES_MAX_DEPTH) says how deep tables are opened, `maxValues` (0: no limit) how long the
    /// list may be, keys and tables counted. The list is valid until the next call of the service, its strings while the
    /// value stays on the stack unchanged. WXL_OK; WXL_E_INVALID_ARGUMENT when there is no value at `index` or for a null
    /// argument; WXL_E_DENIED when the list would be longer than `maxValues`.
    int(__cdecl* ReadValue)(void* state, int index, uint32_t maxValues, uint32_t maxDepth, const WXL_LuaValue** out,
                            uint32_t* count);

    /// Pushes the one value a list of `count` describes. A pair whose value is nil is left out. WXL_OK, or
    /// WXL_E_INVALID_ARGUMENT with nothing pushed: a list that is not exactly one value, a type that cannot be pushed, a
    /// key that is nil or not a number, a table deeper than WXL_LUA_VALUES_MAX_DEPTH, or no memory for it.
    int(__cdecl* PushValue)(void* state, const WXL_LuaValue* values, uint32_t count);

    /// Nonzero while the script code that runs is the client's own; 0 when it is an addon's, or was reached from one.
    int(__cdecl* IsSecure)(void* state);
} WXL_LuaValuesApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_LUA_VALUES_API_H */
