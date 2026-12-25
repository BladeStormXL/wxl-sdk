// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.net service: server messages past the client's handler table, client messages of any opcode, and the moment
// before the client asks for a new character.

#ifndef WXL_NET_API_H
#define WXL_NET_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_NET_API_NAME    "wxl.net"
#define WXL_NET_API_VERSION 1

/// The highest opcode a server message header carries (two bytes).
#define WXL_NET_MAX_SERVER_OPCODE 0xFFFF

/// A server message: `data` is its body after the opcode, `size` bytes, valid during the call. Runs on the
/// main thread, inside the client's message dispatch; `timeReceived` is the client's receive time stamp.
typedef void(__cdecl* WXL_NetHandler)(void* user, uint32_t opcode, uint32_t timeReceived, const uint8_t* data,
                                      uint32_t size);

/// The client is about to ask its server for a new character. Runs on the main thread.
typedef void(__cdecl* WXL_NetCreateHandler)(void* user);

typedef struct WXL_NetApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The first server opcode past the client's handler table: the bound its dispatch checks (0x51F in
    /// 12340). The stock client drops every message from there on, unread.
    uint32_t(__cdecl* FirstOpcode)(void);

    /// Gives the calling extension the server messages of `opcode`, FirstOpcode() to
    /// WXL_NET_MAX_SERVER_OPCODE; taken back when it is disabled. WXL_OK, WXL_E_INVALID_ARGUMENT (no
    /// handler, or an opcode out of that range), WXL_E_DENIED (another extension holds it). Again: replaces
    /// the caller's own.
    int(__cdecl* SetHandler)(uint32_t opcode, WXL_NetHandler handler, void* user);

    /// Gives `opcode` back. WXL_OK, WXL_E_NOT_FOUND when the caller holds no handler for it.
    int(__cdecl* ClearHandler)(uint32_t opcode);

    /// Nonzero while the client is connected to a world server (from the character list on).
    int(__cdecl* Connected)(void);

    /// Sends a client message: `opcode` (four bytes) then `size` bytes of `data`, through the client's own
    /// send. Main thread only. WXL_OK, WXL_E_INVALID_ARGUMENT (data null with a size; in a 64-bit client also a body
    /// over 0x7FFB bytes, the most a size on two bytes can say with the opcode), WXL_E_NOT_FOUND (no
    /// world server connection).
    int(__cdecl* Send)(uint32_t opcode, const void* data, uint32_t size);

    // This member came after the others: read `structSize` before it.

    /// Calls `handler` each time the client is about to ask the server for a new character, on the main thread, before
    /// the client builds and sends its own message (CMSG_CHAR_CREATE): what `handler` sends goes first. It says that
    /// the request is made, not that it leaves: the client gives up right after when it is not connected, so Connected
    /// may answer 0 in `handler`. Every extension may have one, called in the order they first asked; again: replaces
    /// the caller's own, in its place; null: gives it back. Taken back when the extension is disabled or unloaded. A
    /// fault or an exception in one disables its extension alone: the others are still called, and the client goes on.
    /// WXL_OK, or WXL_E_NOT_FOUND for a null `handler` when the caller has none.
    int(__cdecl* SetCharacterCreate)(WXL_NetCreateHandler handler, void* user);
} WXL_NetApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_NET_API_H */
