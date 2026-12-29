// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.storage service: serve or redirect the files the client opens.
//
// The core publishes it when its client can be asked about file names:
//   - No transform: the client reads its files as they are. RegisterClientTransform registers nothing and logs one
//     error for each extension that calls it.
//   - Registering is for the main thread, from the extension's own running code, outside any redirect and provider;
//     elsewhere it is refused with a line in the log.
//   - A redirect and a provider are called on any thread of the client, two at once: they touch what is theirs with
//     that in mind, and they do not block, since the thread that asks waits for the file.
//   - A provider is also asked when the client only wants to know whether a file exists: it writes as usual and the
//     bytes are dropped. All it wrote is handed to the client in one piece once it has returned; a file larger than
//     memory or than a size on 32 bits holds is taken as a decline.
//   - Neither is asked for a file opened in a named archive, nor for what a redirect or a provider opens itself.
//   - For the code of the interface (a name under Interface\FrameXML or Interface\GlueXML) a redirect is asked, and
//     its answer is taken only when it is another such name. A provider is never asked for such a name: not for the
//     one the client asked, not for the one a redirect gave.
//   - Both see the textures, models, sounds, movies, tables, maps and buildings the client opens, and the Lua and XML of
//     AddOns. A provided file is not seen by the search for AddOns, which lists the disk, nor by the shader pack, which
//     is mapped, the bug report and the downloads of the client.
//   - A name comes as the client writes it: either case, either slash.
//   - A client that knows files by their numbers (wxl/abi/Files.h, which says how to ask it) may ask for digits alone, "12345", in
//     place of a name: the models, textures, sounds, buildings and tiles that newer data names by a number. When its files come from
//     a storage it asks for the digits; when they come from archives, for the name its tables of names give, and for the digits only
//     when they have none. A redirect may answer digits too. It asks for its tables (DBFilesClient) and for the files of the interface
//     (.lua, .xml, .toc) by name. Whoever takes the place of a file of the client compares with its name and with its number, which
//     Number of wxl.files tells: ask before registering, since Number follows the redirects and has none for a file that is provided.
//   - wxl.files stays a service of the main thread, but for Number: a redirect or a provider may read through it only when it
//     runs there, and is answered WXL_E_DENIED on another thread.
//   - A fault or an exception in a redirect or a provider is a decline, and disables its extension at once, on
//     whatever thread: no call into it starts from then on, and a thread already on its way into one of its callbacks
//     may still finish that call. What the extension holds is taken back on the main thread, at the next frame at
//     the latest.
//   - When the extensions stop, the redirects and the providers are no longer asked and a registration is refused:
//     an extension that stops (OnStop, the end of its DLL) cannot count on a file of its own being served.
//   - A client of before may take redirects and no provider: a provider is then refused with an error in the log.

#ifndef WXL_STORAGE_API_H
#define WXL_STORAGE_API_H

#include <stdint.h>

#include "wxl/abi/ByteSink.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_STORAGE_API_VERSION 1

/// Supplies the whole file `name` (as the client spelled it, digits for one by its number) into `sink`; nonzero to claim it.
/// The name is the one a redirect answered, when one did.
typedef int(__cdecl* WXL_ProvideFn)(const char* name, const WXL_ByteSink* sink);

/// Reshapes the bytes an archive read produced for `name` into `sink`; nonzero to claim them.
typedef int(__cdecl* WXL_TransformFn)(const char* name, const uint8_t* raw, uint32_t rawLen, const WXL_ByteSink* sink);

/// Answers `name` with another file name written to `out` (outCap bytes, terminator included); nonzero to claim. Either may be the
/// digits of a number, on a client that knows files by them.
typedef int(__cdecl* WXL_RedirectFn)(const char* name, char* out, uint32_t outCap);

typedef struct WXL_StorageApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Adds a provider, asked before any archive read; in registration order, the first claim wins.
    void(__cdecl* RegisterClientProvider)(WXL_ProvideFn fn);

    /// Adds a transform offered the bytes of every name ending in `suffix` (lowercase, e.g. ".blp";
    /// case-insensitive match), after the archive read. Refused: the client reads its files as they are.
    void(__cdecl* RegisterClientTransform)(const char* suffix, WXL_TransformFn fn);

    /// Adds a name redirect, asked before providers; in registration order, the first claim wins. It
    /// must decline the names it produces itself. A claim with an empty name is a decline.
    void(__cdecl* RegisterClientRedirect)(WXL_RedirectFn fn);
} WXL_StorageApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_STORAGE_API_H
