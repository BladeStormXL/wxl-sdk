// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.storage service: serve, reshape or redirect the files the client opens.
//
// A 64-bit host publishes the same table when its client can be asked about file names, and differs in this:
//   - No transform: the client reads its files as they are. RegisterClientTransform registers nothing and logs one
//     error for each extension that calls it.
//   - Registering is for the main thread, from the extension's own running code, outside any redirect and provider;
//     elsewhere it is refused with a line in the log.
//   - A redirect and a provider are called on any thread of the client, two at once: they touch what is theirs with
//     that in mind, and they do not block, since the thread that asks waits for the file.
//   - A provider is also asked when the client only wants to know whether a file exists: it writes as usual and the
//     bytes are dropped. All it wrote is handed to the client in one piece once it has returned; a file larger than
//     memory or than a size on 32 bits holds is taken as a decline.
//   - Neither is asked for the code of the interface (Interface\FrameXML, Interface\GlueXML), nor for a file opened in
//     a named archive, nor for what a redirect or a provider opens itself.
//   - Both see the textures, models, sounds, movies, tables, maps and buildings the client opens, and the Lua and XML of
//     AddOns. A provided file is not seen by the search for AddOns, which lists the disk, nor by the shader pack, which
//     is mapped, the bug report and the downloads of the client.
//   - A name comes as the client writes it: either case, either slash.
//   - wxl.files stays a service of the main thread: a redirect or a provider may read through it only when it runs
//     there, and is answered WXL_E_DENIED on another thread.
//   - A fault or an exception in a redirect or a provider is a decline, and disables its extension at once, on
//     whatever thread; what the extension holds is taken back on the main thread, at the next frame at the latest.
//   - A client of before may take redirects and no provider: a provider is then refused with an error in the log.

#ifndef WXL_STORAGE_API_H
#define WXL_STORAGE_API_H

#include <stdint.h>

#include "wxl/abi/ByteSink.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_STORAGE_API_VERSION 1

/// Supplies the whole file `name` (as the client spelled it) into `sink`; nonzero to claim it. In 64 bits the name
/// is the one a redirect answered, when one did.
typedef int(__cdecl* WXL_ProvideFn)(const char* name, const WXL_ByteSink* sink);

/// Reshapes the bytes an archive read produced for `name` into `sink`; nonzero to claim them.
typedef int(__cdecl* WXL_TransformFn)(const char* name, const uint8_t* raw, uint32_t rawLen, const WXL_ByteSink* sink);

/// Answers `name` with another file name written to `out` (outCap bytes, terminator included); nonzero to claim.
typedef int(__cdecl* WXL_RedirectFn)(const char* name, char* out, uint32_t outCap);

typedef struct WXL_StorageApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Adds a provider, asked before any archive read; in registration order, the first claim wins.
    void(__cdecl* RegisterClientProvider)(WXL_ProvideFn fn);

    /// Adds a transform offered the bytes of every name ending in `suffix` (lowercase, e.g. ".blp";
    /// case-insensitive match), after the archive read. Refused by a 64-bit host.
    void(__cdecl* RegisterClientTransform)(const char* suffix, WXL_TransformFn fn);

    /// Adds a name redirect, asked before providers; in registration order, the first claim wins. It
    /// must decline the names it produces itself. A claim with an empty name is a decline.
    void(__cdecl* RegisterClientRedirect)(WXL_RedirectFn fn);
} WXL_StorageApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_STORAGE_API_H
