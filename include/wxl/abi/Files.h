// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.files service: a file read as the client itself would open it, and the number of a file.
//
// The client may take its files from a storage in place of the archives. "The archives" are then that storage, and "the patch folders" the
// loose folders it lays over it. A file the storage has for another language only is not there, by its name or by its number.
//
// A FILE BY ITS NUMBER. For a client that knows files by their numbers, digits alone are the file of that number everywhere a path is
// taken: by a service, by a function of the scripts, by an attribute of an .xml file. "12345": from 1 to 4294967295, no zero in front.
// Other digits, "0" or "007", are a name as any other, and so are all of them for a client that does not. Which one this is, wxl.files
// tells: the client knows them when structSize holds WXL_FilesApi::Number.
//   - From a storage the number is enough, whether the file has a name or not. From archives it stands for the name that the data's
//     tables of names (ModelFilePath, TextureFilePath, SoundFilePath) give it: a number they do not have is a file that is not there.
//   - The number of a file is that of the player's data, and whoever made a storage numbered the files that had none: ask Number, rather
//     than write one down for a file that has a name.
//   - A number says nothing of what the file is: no extension is put behind it, and a picture may be a .blp or a .tga.
//   - A loose file whose whole name is such a number cannot be reached by it.
//   - What tells a path tells the digits when it was given digits, as GetTexture of a texture.
//   - "fdid\<number>.<extension>" is the same file as the digits.

#ifndef WXL_FILES_API_H
#define WXL_FILES_API_H

#include <stdint.h>

#include "wxl/abi/ByteSink.h"
#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_FILES_API_NAME    "wxl.files"
#define WXL_FILES_API_VERSION 1

/// One name of a folder; `name` has no path and is valid during the call only.
typedef void(__cdecl* WXL_FileListFn)(void* user, const char* name, int isFolder);

/// Main thread only, but for Number (elsewhere, or from a disabled extension: WXL_E_DENIED). Before the "engine" stage the archives are
/// not open yet: WXL_E_NOT_FOUND. Members are only ever added at the end: read `structSize` before one that came after Read.
typedef struct WXL_FilesApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Reads the whole file `name` ("DBFilesClient\\Map.dbc"): the copy the client would open, patch archives and what
    /// extensions serve through wxl.storage included. `sink` gets it in one Write, none for an empty file. `maxSize`:
    /// the largest size handed over, in bytes; the client may still read a larger file to open it. Nothing is written unless
    /// it answers WXL_OK. WXL_E_NOT_FOUND: no such file; WXL_E_DENIED: larger than `maxSize`; WXL_E_MISMATCH: its size is
    /// unknown or it was not read whole; WXL_E_INVALID_ARGUMENT: a null argument or an empty name. The Write runs while
    /// the client holds the file: it copies the bytes and returns, raises no script error and calls no service.
    int(__cdecl* Read)(const char* name, uint32_t maxSize, const WXL_ByteSink* sink);

    // These two came after Read: read `structSize` before them. They are not there on a client that lists
    // no folder.

    /// The names right inside `folder` ("Interface\\AddOns", "" for the top one), files and folders, each once whatever its case
    /// and in the order of their lower case. `fn` gets them once the client is done: it may call any service, List included. They are
    /// those of the archives and of the patch folders. No loose file is among them, nothing an extension serves through wxl.storage,
    /// no name that is not ASCII, and nothing of an archive that has no list of its files. WXL_OK, also for a folder that is nowhere,
    /// without a call. WXL_E_INVALID_ARGUMENT: a null argument, or a folder that is not ASCII, holds .. or :, or starts with a
    /// separator. The client reads the list of every archive at each call: ask once and keep the answer.
    int(__cdecl* List)(const char* folder, WXL_FileListFn fn, void* user);
    /// Read, of the archives and the patch folders alone: a player's loose file is never found, whatever its name, as for
    /// WXL_InterfaceApi::LoadFiles. So the .toc file of an addon that List named is that addon's own. A name wxl.storage redirects is
    /// followed, a file it provides is not found. A name that is not ASCII, holds .. or :, or starts with a separator is
    /// WXL_E_NOT_FOUND. The other answers are Read's.
    int(__cdecl* ReadArchived)(const char* name, uint32_t maxSize, const WXL_ByteSink* sink);

    // This one came after those two: read `structSize` before it. It is not there on a client that does not know files by their numbers.

    /// The number of the file the client would open for this name, a redirect of wxl.storage followed. 0: no such file, or it has no
    /// number that is known: every file from the archives themselves, a loose one, one that an extension serves. Digits answer themselves when
    /// that file is there, from the archives too. Also 0: a null or an empty name, before the "engine" stage, once the client closes, and
    /// from inside a call of a disabled extension; on a thread of its own such an extension still gets its answer.
    ///
    /// From any thread, several at once. It may ask the redirects and the providers of wxl.storage, on the thread that calls; asked from
    /// inside one of them, it does not come back to any.
    uint32_t(__cdecl* Number)(const char* name);
} WXL_FilesApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_FILES_API_H */
