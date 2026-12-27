// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.ecs service: the table a 64-bit client gives an extension over its world of entities. The objects of the
// world (players, creatures, items, game objects) are entities; an extension is told when they come and go, reads
// their fields and position, keeps data of its own on them and runs systems at named points of the frame. Nothing
// here acts on the game.
//
// A 64-bit host only: in an x86 build this header declares nothing, and the 32-bit core publishes no such service.

#ifndef WXL_ECS_API_H
#define WXL_ECS_API_H

#include <stddef.h>
#include <stdint.h>

#include "wxl/abi/Plugin.h"

#if defined(WXL_ARCH_X64)

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_ECS_API_NAME    "wxl.ecs"
#define WXL_ECS_API_VERSION 1

/// The layout of WXL_EcsTable: it changes only when something existing changes. What is added goes to the end of the
/// table and of the structures given to callbacks, and their structSize says how far they go.
#define WXL_ECS_ABI 1u

/// An entity, a component, a phase of the frame: 0 is none. An entity's number is for the session: once the entity
/// has left, its number may come to name another object, so it is dropped at the leave and the GUID is kept.
typedef uint64_t WXL_EcsEntity;
typedef uint64_t WXL_EcsComponent;
typedef uint64_t WXL_EcsPhase;

typedef struct WXL_EcsTable WXL_EcsTable;

/// What a function of the table answers when it answers a status. A refused call changes nothing, and LastError
/// says why.
#define WXL_ECS_OK           0
#define WXL_ECS_E_ARGUMENT (-1) ///< a pointer, a size, a name or a flag is wrong
#define WXL_ECS_E_STATE    (-2) ///< not allowed at this moment
#define WXL_ECS_E_ENTITY   (-3) ///< no such entity
#define WXL_ECS_E_ACCESS   (-4) ///< not the caller's, or read only

/// The kind of an entity, exact: a player is _PLAYER and not _UNIT. Joined with | where kinds are asked.
#define WXL_ECS_KIND_ITEM           (1u << 1)
#define WXL_ECS_KIND_CONTAINER      (1u << 2)
#define WXL_ECS_KIND_UNIT           (1u << 3)
#define WXL_ECS_KIND_PLAYER         (1u << 4)
#define WXL_ECS_KIND_GAME_OBJECT    (1u << 5)
#define WXL_ECS_KIND_DYNAMIC_OBJECT (1u << 6)
#define WXL_ECS_KIND_CORPSE         (1u << 7)

/// The components the client publishes, read only, found by name with FindComponent.
#define WXL_ECS_GUID_NAME      "client.Guid.1"      ///< WXL_EcsGuid, every entity
#define WXL_ECS_KIND_NAME      "client.Kind.1"      ///< WXL_EcsKind, every entity
#define WXL_ECS_TRANSFORM_NAME "client.Transform.1" ///< WXL_EcsTransform, every kind but items and containers

typedef struct WXL_EcsGuid
{
    uint64_t guid;
} WXL_EcsGuid;

#define WXL_ECS_KIND_FLAG_SELF 1u ///< the player of this client

typedef struct WXL_EcsKind
{
    uint32_t kind;  ///< one WXL_ECS_KIND_*
    uint32_t flags; ///< WXL_ECS_KIND_FLAG_*
} WXL_EcsKind;

typedef struct WXL_EcsTransform
{
    float    x, y, z;   ///< in the world, a transport and a seat counted in
    float    facing;    ///< radians
    float    scale;
    uint32_t reserved;
    uint64_t transport; ///< the GUID of the transport, 0 for none
} WXL_EcsTransform;

/// How a system uses the component of a term.
#define WXL_ECS_READ     0u
#define WXL_ECS_WRITE    1u ///< the caller's own components only
#define WXL_ECS_OPTIONAL 2u ///< added to one of the two above: rows without the component come too, their column null
#define WXL_ECS_NOT      4u ///< alone: only the rows without the component

typedef struct WXL_EcsTerm
{
    WXL_EcsComponent component;
    uint32_t         access; ///< WXL_ECS_READ, _WRITE, either with _OPTIONAL, or _NOT
    uint32_t         reserved; ///< 0
} WXL_EcsTerm;

/// One component over a batch of rows. The value of row i is at base + stride * i, or, when stride is 0, at the
/// pointer base[i]: base is then an array of pointers. Never indexed another way.
typedef struct WXL_EcsColumn
{
    void*    base;   ///< null: these rows do not have the component
    uint32_t stride;
    uint32_t size;   ///< of one value
} WXL_EcsColumn;

/// One batch of rows given to a system.
typedef struct WXL_EcsRows
{
    uint32_t             structSize;
    uint32_t             count;
    const WXL_EcsEntity* entities;
    const WXL_EcsColumn* columns;     ///< one for each term, in the order of the terms
    uint32_t             columnCount;
    float                delta;       ///< seconds since the phase last ran, 0 the first time; not capped
    void*                user;
    const WXL_EcsTable*  table;
} WXL_EcsRows;

typedef void(__cdecl* WXL_EcsSystemFn)(const WXL_EcsRows* rows);

/// What a life handler is told.
#define WXL_ECS_LIFE_WORLD_ENTER 1u ///< a world exists; no entity
#define WXL_ECS_LIFE_ENTER       2u ///< entities are complete: fields and position can be read
#define WXL_ECS_LIFE_LEAVE       3u ///< entities are out of sight or destroyed; readable for the last time
#define WXL_ECS_LIFE_WORLD_LEAVE 4u ///< the world goes, after the leave of every entity; no entity

typedef struct WXL_EcsLife
{
    uint32_t             structSize;
    uint32_t             event; ///< one WXL_ECS_LIFE_*
    uint32_t             count;
    uint32_t             mapId;
    const WXL_EcsEntity* entities;
    void*                user;
    const WXL_EcsTable*  table;
} WXL_EcsLife;

typedef void(__cdecl* WXL_EcsLifeFn)(const WXL_EcsLife* life);

/// One word of an object's fields that packets changed during the frame.
typedef struct WXL_EcsFieldChange
{
    WXL_EcsEntity entity;
    uint32_t      field;    ///< counted from the first word of the object
    uint32_t      before;   ///< the value before the first change of the frame
    uint32_t      now;
    uint32_t      reserved;
} WXL_EcsFieldChange;

typedef struct WXL_EcsFieldChanges
{
    uint32_t                  structSize;
    uint32_t                  count;
    const WXL_EcsFieldChange* changes;
    void*                     user;
    const WXL_EcsTable*       table;
} WXL_EcsFieldChanges;

typedef void(__cdecl* WXL_EcsFieldFn)(const WXL_EcsFieldChanges* changes);

#define WXL_ECS_LOG_INFO    0
#define WXL_ECS_LOG_WARNING 1
#define WXL_ECS_LOG_ERROR   2

/// The table of one extension, the client's own: every function takes the table itself as its first argument, and
/// never another extension's. Main thread only, Log excepted: from another thread a function refuses and changes
/// nothing. Names and values given are copied; only handlers and their `user` are kept. What a callback is given
/// dies when it returns. No exception and no jump crosses a call, either way.
///
/// The frame has seven phases, found by name: "BeginFrame", "AfterNetwork", "AfterMove", "BeforeCamera", "Update",
/// "AfterEntities", "AfterAnimate". Systems run only inside a world, and the last four phases may not run for
/// minutes (a minimised window). In "AfterNetwork" the order is: leaves, the world entered, enters, field changes,
/// systems. A leave and a world leave may also come outside the phases, when a map change destroys the world.
///
/// A fault inside a callback disables the extension: its table is closed and answers nothing more. A fault inside a
/// function of the table is the client's own and ends it.
struct WXL_EcsTable
{
    uint32_t abi;        ///< WXL_ECS_ABI
    uint32_t structSize; ///< how far this table goes
    void*    host;       ///< the client's

    // Setup: outside the callbacks of the table, and not while a system of any extension runs.

    /// A component of the caller's own: plain data moved by copy, `size` 1 to 4096, `align` a power of two up to 16.
    /// `name` starts with the name the table was opened under and a dot ("mine.Hits"), then letters, digits, _, - or
    /// ., 63 characters at most, not used before. Every entity of `kinds` gets one filled with zeros before its
    /// enter; 0: only by Set. 0 when refused.
    WXL_EcsComponent(__cdecl* RegisterComponent)(const WXL_EcsTable* table, const char* name, uint32_t size,
                                                 uint32_t align, uint32_t kinds);
    /// A component of the client ("client.*") or of the caller, by name; 0 for none, another extension's included.
    WXL_EcsComponent(__cdecl* FindComponent)(const WXL_EcsTable* table, const char* name);
    /// A phase of the frame by name; 0 when unknown.
    WXL_EcsPhase(__cdecl* Phase)(const WXL_EcsTable* table, const char* name);
    /// A system: `fn` gets, at each run of `phase`, the rows that match the 1 to 16 terms, one batch at a call. At
    /// least one term is neither _NOT nor _OPTIONAL. The systems of one phase run in the order they were created.
    int32_t(__cdecl* CreateSystem)(const WXL_EcsTable* table, const char* name, WXL_EcsPhase phase,
                                   const WXL_EcsTerm* terms, uint32_t termCount, WXL_EcsSystemFn fn, void* user);
    /// `fn` is told the entities of `kinds` that enter and leave, and every world entered and left, from now on:
    /// nothing is told again.
    int32_t(__cdecl* OnLife)(const WXL_EcsTable* table, uint32_t kinds, WXL_EcsLifeFn fn, void* user);
    /// `fn` is told, once a frame, the words `first` to `first + count - 1` that packets changed on entities of
    /// `kinds`. A word the client writes itself is not told.
    int32_t(__cdecl* OnField)(const WXL_EcsTable* table, uint32_t kinds, uint32_t first, uint32_t count,
                              WXL_EcsFieldFn fn, void* user);

    // Reading: in every callback, and outside them. Outside a world nothing is known: 0 or null.

    /// The player of this client; 0 before its enter.
    WXL_EcsEntity(__cdecl* Self)(const WXL_EcsTable* table);
    /// 0 for a GUID the client does not know, or whose entity was not told to the caller yet.
    WXL_EcsEntity(__cdecl* EntityOf)(const WXL_EcsTable* table, uint64_t guid);
    uint64_t(__cdecl* GuidOf)(const WXL_EcsTable* table, WXL_EcsEntity entity);
    /// One WXL_ECS_KIND_*, 0 for no such entity.
    uint32_t(__cdecl* KindOf)(const WXL_EcsTable* table, WXL_EcsEntity entity);
    /// 1 between the enter of the entity and its leave.
    int32_t(__cdecl* IsAlive)(const WXL_EcsTable* table, WXL_EcsEntity entity);
    /// The component of an entity, null when it has none. A client component is worked out at the call. The pointer
    /// is valid until the callback returns, the next Get of the same component, or a Set or Unset.
    const void*(__cdecl* Get)(const WXL_EcsTable* table, WXL_EcsEntity entity, WXL_EcsComponent component);
    /// How many words of fields the entity has.
    uint32_t(__cdecl* FieldCount)(const WXL_EcsTable* table, WXL_EcsEntity entity);
    /// One word of the entity's fields, as it is now; 0 past the end.
    uint32_t(__cdecl* Field)(const WXL_EcsTable* table, WXL_EcsEntity entity, uint32_t field);
    /// Copies `count` words from `first` on; answers how many were copied.
    uint32_t(__cdecl* CopyFields)(const WXL_EcsTable* table, WXL_EcsEntity entity, uint32_t first, uint32_t count,
                                  uint32_t* out);

    // The caller's components: in the enter, world enter, field and system callbacks only.

    /// Adds or replaces; `value` is copied, null gives zeros. Inside a system the others see it once the callback
    /// has returned.
    int32_t(__cdecl* Set)(const WXL_EcsTable* table, WXL_EcsEntity entity, WXL_EcsComponent component,
                          const void* value);
    /// The component, to write in; null when absent. Valid until the callback returns or a Set or Unset.
    void*(__cdecl* Edit)(const WXL_EcsTable* table, WXL_EcsEntity entity, WXL_EcsComponent component);
    int32_t(__cdecl* Unset)(const WXL_EcsTable* table, WXL_EcsEntity entity, WXL_EcsComponent component);

    /// One line of UTF-8 text, 511 bytes at most, copied, under the name of the table. Any thread; a line for a
    /// table that is closed is dropped.
    void(__cdecl* Log)(const WXL_EcsTable* table, int32_t level, const char* text);
    /// Why the last call of the main thread was refused; never null, valid until the next call.
    const char*(__cdecl* LastError)(const WXL_EcsTable* table);
    /// A reserved slot: a table of the client for another subject, by name and version. Null for every name today.
    const void*(__cdecl* FindTable)(const WXL_EcsTable* table, const char* name, uint32_t version);
};

/// The service. Main thread only.
typedef struct WXL_EcsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The caller's table, in `out`: opened at the first call under the extension's name, the same one at each
    /// later call. It is the client's own table, called directly. It is closed when the extension is disabled and
    /// when it is unloaded, once its DLL has stopped: an extension that stops may still read through it. When the
    /// client closes from inside a world the extensions are unloaded first, so no leave reaches a table: what is to
    /// be saved is saved at OnWorldLeave or when the extension stops.
    /// WXL_OK; WXL_E_DENIED from another thread, from the core's own code or from a disabled extension;
    /// WXL_E_INVALID_ARGUMENT for a null `out`, or when the extension's name is not one the client takes ([a-z0-9_-],
    /// 1 to 31 characters); WXL_E_NOT_FOUND when the client opens no table under that name (it is taken);
    /// WXL_E_MISMATCH for a table of another WXL_ECS_ABI or shorter than this header's. WXL_E_DENIED is the answer to
    /// that call alone: nothing is opened, logged or kept, and a later call made as it should be is answered anew.
    /// Any other refusal is logged once and answered again at each later call.
    int(__cdecl* Open)(const WXL_EcsTable** out);
} WXL_EcsApi;

#ifdef __cplusplus
}
#endif

/// The layouts are the client's: a packing option that moves one stops the build here.
#define WXL_ECS_LAYOUT(type, size, member, offset) \
    typedef char type##_layout[(sizeof(type) == (size) && offsetof(type, member) == (offset)) ? 1 : -1]

WXL_ECS_LAYOUT(WXL_EcsTransform, 32, transport, 24);
WXL_ECS_LAYOUT(WXL_EcsTerm, 16, access, 8);
WXL_ECS_LAYOUT(WXL_EcsColumn, 16, size, 12);
WXL_ECS_LAYOUT(WXL_EcsRows, 48, table, 40);
WXL_ECS_LAYOUT(WXL_EcsLife, 40, table, 32);
WXL_ECS_LAYOUT(WXL_EcsFieldChange, 24, now, 16);
WXL_ECS_LAYOUT(WXL_EcsFieldChanges, 32, table, 24);
WXL_ECS_LAYOUT(WXL_EcsTable, 184, FindTable, 176);

#undef WXL_ECS_LAYOUT

#endif /* WXL_ARCH_X64 */

#endif /* WXL_ECS_API_H */
