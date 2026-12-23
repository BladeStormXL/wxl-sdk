// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.files service: a file read as the client itself would open it.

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

/// Main thread only (elsewhere, or from a disabled extension: WXL_E_DENIED). Before the "engine" stage the archives are not
/// open yet: WXL_E_NOT_FOUND.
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
} WXL_FilesApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_FILES_API_H */
