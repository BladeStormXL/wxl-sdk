// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.addons service: addons of the interface that an extension loads by itself and answers for. The client neither lists, sends nor
// loads them, and its scripts and the addons of the player find them all the same: LoadAddOn, IsAddOnLoaded, GetAddOnInfo and
// GetAddOnMetadata with their name, and the dependencies, needed or optional, and the LoadManagers of an addon of the player.
//
// Main thread only. A 64-bit client that has it publishes it through the core. On a 32-bit client, and on a 64-bit one that has it not,
// GetInterface answers null.
//
// BEFORE THE LOGIN. The client makes its list each time the server has accepted an account, before the characters are shown, from the
// folders of Interface\AddOns, in the archives and on the disk. A name added before that is left out of it. One added later is left out
// of the next: until then a folder of that name is the client's, which answers for it and never asks the extension.
//
// ONE NAME, ONE EXTENSION: the first that added it. Another is refused, and the log says who has it. When an extension ends its names
// are unknown at once, and free.
//
// NOT SERVED by the client: LoadWith on such a name, EnableAddOn and DisableAddOn, IsAddOnLoadOnDemand, GetAddOnDependencies,
// GetAddOnMemoryUsage and GetAddOnCPUUsage. The last value of GetAddOnInfo is "INSECURE" for each of them.

#ifndef WXL_ADDONS_API_H
#define WXL_ADDONS_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_ADDONS_API_NAME    "wxl.addons"
#define WXL_ADDONS_API_VERSION 1

/// The longest name of an addon, in bytes.
#define WXL_ADDON_MAX_NAME 127

/// What State answers.
#define WXL_ADDON_UNKNOWN    0u // there is none of this name now
#define WXL_ADDON_NOT_LOADED 1u
#define WXL_ADDON_LOADING    2u // good for an addon that depends on it, so a circle ends here. While Load runs the client says it by itself
#define WXL_ADDON_LOADED     3u

/// Why an addon cannot be loaded, the reasons of the client: its scripts get them as "MISSING", "DISABLED" and so on.
#define WXL_ADDON_NO_REASON         0u
#define WXL_ADDON_MISSING           1u
#define WXL_ADDON_DISABLED          2u
#define WXL_ADDON_BANNED            3u
#define WXL_ADDON_CORRUPT           4u
#define WXL_ADDON_INSECURE          5u
#define WXL_ADDON_DEMAND_LOADED     6u // it waits to be asked for, and `demand` is 0
#define WXL_ADDON_INTERFACE_VERSION 7u
#define WXL_ADDON_INCOMPATIBLE      8u

/// What an extension answers about one of its addons. `name` is the name as it was added, whatever the case it was asked with. Each
/// function may be null.
///
/// They run as the client's own code, whoever asks: do nothing in them that a script may not have. They must return, and let no
/// script error out: one that leaves State, Loadable or Metadata ends there and counts as no answer; one that leaves Load is told in the
/// log of the client, the addon counts as not loaded, and what the extension had begun stays as it was.
///
/// Nor may an answer ask for itself. A script run from State, Loadable or Metadata that has the client ask the same of the same addon
/// again gets none from the extension there. Its state is then loading while Load runs for it and not loaded at any other time, and unknown
/// on an older client; it can be loaded, as the client answers for one of its own that needs itself; and it has no such line.
typedef struct WXL_AddonAnswers
{
    uint32_t structSize; // set by the caller: sizeof(WXL_AddonAnswers)
    uint32_t reserved;   // 0

    /// WXL_ADDON_UNKNOWN to WXL_ADDON_LOADED, of the interface of the game: also when the login screens ask, and when the game asks
    /// before its own files are loaded, where nothing is loaded yet. A reload makes every addon not loaded again. Asked while Load runs for
    /// this name too: the addon is loaded for the scripts as soon as this says WXL_ADDON_LOADED, so say it before ADDON_LOADED is
    /// signalled, and loading for any other answer. An older client does not ask then, and has it loading until Load returns. Null: not
    /// loaded, always.
    uint32_t(__cdecl* State)(void* user, const char* name);

    /// Whether it can be loaded, now or in the game. `demand` 0: with the interface, by itself; 1: because a script or another addon asks.
    /// Nonzero for yes. 0 with why: `reason`, or `dependencyReason` when it is one of those it needs, the other left at 0; both are 0
    /// before. 0 without a reason, or with an unknown one, is WXL_ADDON_MISSING. Null: yes.
    int(__cdecl* Loadable)(void* user, const char* name, int demand, uint32_t* reason, uint32_t* dependencyReason);

    /// Loads it, with those it needs, for LoadAddOn or for an addon that depends on it: only when it is neither loading nor loaded and
    /// Loadable accepts. Nonzero once it is loaded. The extension signals ADDON_LOADED and keeps the saved variables: the client does
    /// neither. Null: it cannot be loaded so.
    ///
    /// LoadFiles OF wxl.interface IS TAKEN HERE even when an addon of the player asks, as the client does for its own addons. Directly in
    /// this function and as long as it runs: not inside FunctionCallOwn or a Signal, not in a script function, one that the files call
    /// included, nor in another function the client calls meanwhile. There the rules of LoadFiles hold as everywhere. The functions
    /// handed to Read or List of wxl.files from here are part of it. So are the redirects and the providers of wxl.storage that the
    /// client asks for a file meanwhile, those of other extensions too.
    int(__cdecl* Load)(void* user, const char* name);

    /// The text of a line of its table of contents, `key` being "Title", "Notes", "Version", "X-...", in any case; null without one. It is
    /// copied before the next call. Null: none has.
    const char*(__cdecl* Metadata)(void* user, const char* name, const char* key);
} WXL_AddonAnswers;

typedef struct WXL_AddonsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// From now on the extension answers for the addon `name`, a folder of Interface\AddOns or not: a second name for an addon is one more
    /// name. The name and `answers` are copied; `user` comes back in each call. A name is compared without case. One the extension has
    /// already gets the new answers.
    ///
    /// Add the names in WXL_Load or while the login screens load, and again when the list changes.
    ///
    /// WXL_OK. WXL_E_INVALID_ARGUMENT for a null pointer, a structSize too small, an empty name, one longer than WXL_ADDON_MAX_NAME or
    /// with a slash or a colon. WXL_E_DENIED: another extension has the name, another thread, a disabled extension.
    int(__cdecl* Add)(const char* name, const WXL_AddonAnswers* answers, void* user);

    /// The name is unknown from now on. What was loaded stays loaded: this is for a name whose folder is gone. WXL_OK, WXL_E_NOT_FOUND for
    /// a name the caller has not, or WXL_E_DENIED as above.
    int(__cdecl* Remove)(const char* name);
} WXL_AddonsApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_ADDONS_API_H
