// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.items service: the answers of the server about items, items the client keeps for as long as it runs only, and a line under
// the name of an item.
//
// A 64-bit client that has them publishes it through the core. ON A 32-BIT CLIENT, and on a 64-bit one that has them not, there is
// no such service: GetInterface answers null.
//
// The service says what the client does with any item. What the bytes at the end of an answer mean, which numbers are of items that
// come and go, and what a line says are the extension's own.
//
// SEVERAL EXTENSIONS share the client's one of each:
//   OnAnswer     each function is told, whatever the one before did; the item stays off the disk when one of them asks it.
//   SetVolatile  one range for each extension. The client has one range alone, so all of them together have to make one without a gap:
//                a range that would leave a gap is refused.
//   OnNameLine   each function may give a line, and all of them are shown, in the order the functions were added.
// A fault in a function stops its extension alone. What an extension asked goes when it ends, at the next frame.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_ITEMS_API_NAME    "wxl.items"
#define WXL_ITEMS_API_VERSION 1

/// WXL_ItemAnswer::what. ANSWERED: the server described the item. REFUSED: it knows no such item, or no longer.
#define WXL_ITEM_ANSWERED 1u
#define WXL_ITEM_REFUSED  2u

/// Room for the text of a line, its zero included; all the lines of one item together have no more.
#define WXL_ITEM_LINE_TEXT 1024u

/// One answer of the server about an item, for the call only. Members are only ever added at the end.
typedef struct WXL_ItemAnswer
{
    uint32_t structSize; ///< sizeof(WXL_ItemAnswer) of the core
    uint32_t id;
    uint32_t what;       ///< WXL_ITEM_ANSWERED or WXL_ITEM_REFUSED
    uint32_t flags;      ///< the Flags field of the item; 0 for a refusal
    /// The bytes of SMSG_ITEM_QUERY_SINGLE_RESPONSE (0x058) after the last one the client reads, whole, `size` of them: a server may put
    /// there what the client has no field for. NEVER TRUST THEIR LENGTH: read `size` first. Null with a size of 0 when there are
    /// none: a refusal, a message cut short, an answer to several items at once, each of which is told by itself.
    const uint8_t* tail;
    uint32_t       size;
    uint32_t       reserved;
} WXL_ItemAnswer;

/// Main thread only: elsewhere, from an extension that is disabled, or from inside a function of OnNameLine or one of wxl.amounts,
/// WXL_E_DENIED. WXL_OK when done, WXL_E_INVALID_ARGUMENT for a null function. Members are only ever added at the end: read `structSize`
/// before one that comes after OnNameLine.
typedef struct WXL_ItemsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Calls `fn` for each answer of the server about an item, once the client has stored it and before those who wait for it are told: a
    /// tooltip that opens with the answer finds what `fn` noted. An item may be answered again, also when nobody asked: the server
    /// changed it. Each call adds one. It runs as the client's own code, with no taint in place.
    ///
    /// THE DISK. `fn` answers nonzero for an item that is not to be kept in the client's file, else 0. An item read from that file is not
    /// told, so what `fn` noted of it when it was answered is missing in the next run of the client: answer nonzero for every item it
    /// notes something of. It then stays off the disk until the client closes, whatever is answered later.
    int(__cdecl* OnAnswer)(int(__cdecl* fn)(void* user, const WXL_ItemAnswer* answer), void* user);

    /// The numbers `first` to `last`, both included, are of items the server makes and takes back while it runs: the caller's range, in
    /// place of the one it asked before; 0, 0 for none. The client then neither writes these items to its file nor takes them from
    /// it, and a refusal takes away the one it holds, where any other item stays as it was.
    ///
    /// ASK WHEN THE EXTENSION STARTS, before the client reads its file; asked later, what came from the file goes then.
    ///
    /// A refused item goes between two frames, within a quarter of a second, and not while the client knows an item of this number, in
    /// a bag for instance: it goes after the last one. An answer that comes before keeps it. A piece another player wears stays drawn
    /// until its item is answered again.
    ///
    /// WXL_E_INVALID_ARGUMENT: `first` is above `last`. WXL_E_DENIED: with the ranges of the other extensions there would be a gap, and the
    /// log names the caller; what it asked before holds. When the end of an extension leaves a gap between two others, the client's
    /// range goes on over it.
    int(__cdecl* SetVolatile)(uint32_t first, uint32_t last);

    /// Calls `fn` each time the tooltip of an item is written, those of a comparison and of the item of a recipe too, for a line under its
    /// name and "Heroic", above how it binds. Not for a tooltip of the name alone. Each call adds one. `fn` answers nonzero to add its
    /// line; 0, or an empty text, adds nothing.
    ///   id     the item
    ///   text   where the line goes, UTF-8, `size` bytes with its zero: WXL_ITEM_LINE_TEXT. It comes in empty, and the core ends it.
    ///   argb   its colour, 0xAARRGGBB; white when it comes in. The colour codes of a text work in it, "|cAARRGGBB" and "|r".
    ///
    /// THE TOOLTIP IS HALF WRITTEN: `fn` answers from what the extension keeps, and calls nothing of the client. Until it returns every
    /// service refuses as from another thread, but for wxl.dbc, wxl.progress, a table of wxl.ecs opened before, Get and Visit of
    /// wxl.settings, Served of wxl.amounts and FirstOpcode of wxl.net. FunctionDrop and ObjectRelease of wxl.script let go at the next
    /// frame. Emit no event there: the extensions that hear it are refused too. It must return.
    ///
    /// The lines of several functions are one text for the client, a row for each: "|r" in any but the first goes back to the colour of
    /// the first. One that has no more room in WXL_ITEM_LINE_TEXT is left out whole. To change a line that is shown, have the tooltip
    /// written again.
    int(__cdecl* OnNameLine)(int(__cdecl* fn)(void* user, uint32_t id, char* text, uint32_t size, uint32_t* argb), void* user);
} WXL_ItemsApi;

#ifdef __cplusplus
}
#endif
