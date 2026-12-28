// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.variables service: settings the client keeps among its own, for the machine, the account or the character. GetCVar, SetCVar
// and GetCVarDefault of the scripts find them, on the login screens too. The settings a player changes for the extension itself,
// in its .ini file and its window, are those of wxl.settings, another service.
//
// A 64-bit client that keeps them publishes it through the core. ON A 32-BIT CLIENT, and on a 64-bit one that does not, there is no
// such service: GetInterface answers null.
//
// WHERE A SETTING IS KEPT, AND WHEN ITS VALUE COUNTS
//   WXL_VARIABLE_MACHINE    in Config.wtf. From the start for an extension of the stage "before-archives" or "engine". One of the
//                           stage "startup" starts before the client has read that file: there Get answers the default, Set
//                           answers WXL_E_DENIED, and OnChange is told of the file's value as WXL_VARIABLE_READ.
//   WXL_VARIABLE_ACCOUNT    in the file of the account. In the game, from VARIABLES_LOADED on; after a logout it keeps the last value
//                           until the next login; before the first one it is the default.
//   WXL_VARIABLE_CHARACTER  in the file of the character. In the game, from VARIABLES_LOADED on; elsewhere it is the default.
//   The last two are written when the player leaves the game or reloads the interface, and go to the server with the client's own
//   when those do. Their file is read for each character that enters and after a reload: what was set before that moment is lost.
//   A login screen that needs a value wants WXL_VARIABLE_MACHINE.
//   A setting is in its file while it differs from its default, whatever the case of its letters; one of the machine also at its
//   default once a file or a set gave it a value.
//
// DECLARE AT YOUR START, EACH TIME. What a file holds under a name nobody declared becomes a setting of the machine, so after one session
// in the game without the extension the values of the account and of the character are gone from their files.
//
// ANY ADDON CAN CHANGE SUCH A SETTING with SetCVar, in combat too. Let none decide something the client refuses to scripts, and call
// nothing protected when one changes.
//
// SEVERAL EXTENSIONS share the settings by name: two that declare the same one, with the same default and scope, have one value. Every
// function given to OnChange is told of every declared setting, and one given to OnAnyChange of every setting, so look at the name. A
// fault in one stops its extension, a script error in one ends there with a line in the log, and the others are told all the same.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_VARIABLES_API_NAME    "wxl.variables"
#define WXL_VARIABLES_API_VERSION 1

#define WXL_VARIABLE_MACHINE   1u
#define WXL_VARIABLE_ACCOUNT   2u
#define WXL_VARIABLE_CHARACTER 3u

/// Why a value changed. Set by this service, a script or the console.
#define WXL_VARIABLE_SET 1u
/// A file was read, or its setting is not in the file.
#define WXL_VARIABLE_READ 2u
/// Back to the default: its account or its character has gone, for a reload of the interface too.
#define WXL_VARIABLE_ENDED 3u

/// The most settings of all the extensions together, bytes of a name, bytes of a name and its value together, their zeros not counted. The
/// last one is for a 32-bit client that shares Config.wtf: it writes a line into 260 bytes, and a longer one spoils the next.
#define WXL_VARIABLES_MAX               512u
#define WXL_VARIABLE_MAX_NAME           63u
#define WXL_VARIABLE_MAX_NAME_AND_VALUE 251u

/// The two texts are valid during the call only.
typedef void(__cdecl* WXL_VariableFn)(void* user, const char* name, const char* value, uint32_t why);
typedef void(__cdecl* WXL_AnyVariableFn)(void* user, const char* name, const char* value);

/// Main thread only: elsewhere, or from an extension that is disabled, WXL_E_DENIED (Get: 0). Members are only ever added at the end: read
/// `structSize` before one that comes after OnChange. Names are the same in any case.
typedef struct WXL_VariablesApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Declares a setting with its default. A value its file already gave is kept, and OnChange is not told of it; one the file gives
    /// later, for a setting declared before the file was read, is told as WXL_VARIABLE_READ. A declaration stays until the client
    /// closes, also when the extension ends first: the value is still written. RegisterCVar of a script changes nothing.
    ///
    /// WXL_OK, also for the same declaration again. WXL_E_INVALID_ARGUMENT: a null argument, another scope, a name that is not 1 to
    /// WXL_VARIABLE_MAX_NAME letters, digits, '_' and '.', a value with a '"' or a line end, or both longer than
    /// WXL_VARIABLE_MAX_NAME_AND_VALUE together. WXL_E_DENIED: declared before with another scope or default, a name of the client's, a
    /// setting or a console command, or more than WXL_VARIABLES_MAX.
    ///
    /// GIVE YOUR NAMES A PREFIX. The client registers some of its settings late: a name declared before that becomes the client's then,
    /// with a line in its log, and this service no longer sets it nor tells of it.
    /// The lines of the account, and those of the character, may take 32768 bytes together, 8 more for each than its name and its value;
    /// beyond, those declared last are not written, with a line in the client's log.
    int(__cdecl* Declare)(const char* name, const char* value, uint32_t scope);

    /// The value of any setting GetCVar finds, one of the client's included; a declared one has its default before its file is read.
    /// Answers its length and copies it to `out`, cut to `size` bytes with the zero at its end; `out` may be null. 0 for an empty
    /// value and for an unknown name, `out` being empty then.
    uint32_t(__cdecl* Get)(const char* name, char* out, uint32_t size);

    /// Sets a declared setting, whoever declared it, as SetCVar does. WXL_OK, also when it has this value already.
    /// WXL_E_INVALID_ARGUMENT for a name or a value Declare refuses so. WXL_E_DENIED, and the old value stays: a setting nobody declared,
    /// one that OnChange is telling of now, or any before the client has read Config.wtf.
    int(__cdecl* Set)(const char* name, const char* value);

    /// Calls `fn` after each change of a declared setting, whoever made it. Each call adds one; an extension's own go when it ends.
    /// WXL_OK, or WXL_E_INVALID_ARGUMENT for a null one.
    ///
    /// Another case of the same letters is written and is no change. Of a file it is told once all its lines are read, before
    /// VARIABLES_LOADED. Of the end of an account it is told at the next frame, when the value may already have been read as the default.
    /// `fn` may set and declare others: those changes are told inside the call, to all, before this one is told to the next extension.
    /// It runs as the client's own code, with no taint in place.
    int(__cdecl* OnChange)(WXL_VariableFn fn, void* user);

    // ---- added later: read `structSize` before this one. The table ends before it on a client that does not tell it. ----

    /// Calls `fn` for each setting GetCVar finds that has another value than before, whoever gave it: a script, the console, a key, the
    /// client itself, an extension; a declared one too, which OnChange tells besides. Each call adds one; an extension's own go when it
    /// ends. WXL_OK; WXL_E_INVALID_ARGUMENT for a null one; WXL_E_UNSUPPORTED on a client that does not tell it.
    ///
    /// It is told at the next frame, on the login screens too, whatever thread made the change: once for each setting, in the order they
    /// first changed, with the value it has then, already in place. Of three changes in one frame the last is told, and one that is back
    /// at its value is not; another case of the same letters is no change. A setting the client only takes at the next start of its
    /// graphics is told then.
    ///
    /// NOT TOLD: the first value of a setting, and what a file gives or the end of an account or a character takes back. Read what you
    /// follow with Get at your start, and again at VARIABLES_LOADED. Nor a setting that GetCVar does not answer. One changed in the very
    /// frame of this call may be told or not.
    ///
    /// The name is written as the setting was made: compare it without regard to case. `fn` may set any setting, the one it is told of
    /// included: that is told at the frame after, so two that answer each other go on for ever, one step a frame. It runs as the
    /// client's own code, with no taint in place.
    int(__cdecl* OnAnyChange)(WXL_AnyVariableFn fn, void* user);
} WXL_VariablesApi;

#ifdef __cplusplus
}
#endif
