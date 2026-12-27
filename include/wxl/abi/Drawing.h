// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.drawing service: what the client can draw for the interface beside what its own methods and files ask for, on the
// widgets that are there. The core publishes it on a 64-bit client that can; it is absent on a 32-bit client, always, and on a
// 64-bit one that draws nothing more: an extension then draws by its own means, or does without.

#ifndef WXL_DRAWING_API_H
#define WXL_DRAWING_API_H

#include <stdint.h>

#include "wxl/abi/Script.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_DRAWING_API_NAME    "wxl.drawing"
#define WXL_DRAWING_API_VERSION 1

/// What a call answers.
///
/// DONE: it holds from the next picture on.
/// REFUSED: nothing changed, for a reason no combat ends. The widget is gone or of another kind, a value or a flag
/// is not one of those below, the client is closing, the call came from another thread than the main one or from a disabled
/// extension, or this client cannot do it (Can).
/// BLOCKED: nothing changed. The frame is protected, a combat runs, and the script that led to the call is an addon's. The client
/// told the interface, as when a script calls a protected method of a frame (ADDON_ACTION_BLOCKED). Clip and Level alone
/// answer it, to put the stock state back too. Outside of a combat nothing is blocked.
#define WXL_DRAWING_REFUSED 0
#define WXL_DRAWING_DONE    1
#define WXL_DRAWING_BLOCKED (-1)

/// The names Can knows, of Clip, Level and SubLevel. A name it does not know is a thing this core or this client cannot do.
#define WXL_DRAWING_CLIPPING   "clipping"
#define WXL_DRAWING_LEVELS     "levels"
#define WXL_DRAWING_SUB_LEVELS "sub-levels"

/// Flags of Clip. CHILDREN: the child frames, at any depth, are cut to the rectangle of the frame. OWN: its own textures and
/// texts are cut too. MOUSE: what is cut away takes no mouse; alone it cuts nothing.
#define WXL_CLIP_CHILDREN 1u
#define WXL_CLIP_OWN      2u
#define WXL_CLIP_MOUSE    4u

/// Flags of Level: the level, or the strata, no longer follows that of the parent.
#define WXL_LEVEL_FIXED  1u
#define WXL_STRATA_FIXED 2u

/// Main thread only. Members are only ever added at the end: read `structSize` before a member that came after the first
/// version, or ask Can. No call raises a script error. One that is BLOCKED runs scripts: the client tells the interface before the
/// call returns (ADDON_ACTION_BLOCKED, MACRO_ACTION_BLOCKED for a macro), and a handler of that event may call the extension, and
/// this service, again in the middle of it. DONE and REFUSED run none.
///
/// Scripts and protected frames. A call made from a script function is the script's request: the security of the script decides
/// for Clip and Level. A call with no script behind it (OnUpdate, a message of the server) carries no addon's security and is
/// never BLOCKED: that DONE does not say that a script may ask the same. So a request that a script made and that was BLOCKED
/// must not be made again during the combat by the extension on its own, later or in another form. Wait for the end of the
/// combat (PLAYER_REGEN_ENABLED). The core never makes it again.
///
/// Who set what. The core knows which extension set each thing on each widget, and puts the stock state back when that
/// extension is disabled or ends: no clipping, sub-level 0, and for a level see Level. It does so at the next frame, and for
/// clipping and levels at the first frame outside of a combat. When two extensions set the same thing on one widget the last
/// one holds, and the end of the other changes nothing.
///
/// Code of the extension that the core did not call, a hook or a callback it installed by its own means, is not known for its own:
/// what it sets outside of any extension's call is never put back, and what another extension had set there no longer is either.
/// Have WXL_Api::Run call it.
///
/// Nothing here can be read back, and neither GetDrawLayer nor any other method of a script tells it: what an extension set is
/// its own to remember. The level alone is told, by GetFrameLevel. Everything goes with the widget, and with the interface at a
/// reload.
typedef struct WXL_DrawingApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Nonzero when this client can do the thing of that name, one of WXL_DRAWING_CLIPPING and the others.
    int(__cdecl* Can)(const char* what);

    /// Cuts what `frame` holds to its rectangle, WXL_CLIP_* flags; 0 puts the stock state back. The flags of a call replace those
    /// of the call before. A frame that clips inside another one is cut by both. A frame without a size or a place hides all it cuts.
    /// REFUSED for anything but a frame.
    int(__cdecl* Clip)(WXL_Widget frame, uint32_t flags);

    /// The level of `frame` in its strata, 0 to 10000. Its child frames move by the same step, but for those that have
    /// WXL_LEVEL_FIXED and those of another strata: these stay, with all they hold.
    ///
    /// WXL_LEVEL_FIXED and WXL_STRATA_FIXED hold until the next call for this frame, and 0 ties both to the parent again. The strata
    /// does not come back with its tie: it stays what it is until that of the parent changes, or the parent itself.
    ///
    /// A level out of range is REFUSED and not cut to it, as is anything but a frame. To have the level of the parent, give that
    /// level without a flag.
    ///
    /// The client may renumber the levels of a strata when it raises a frame, but for those that are fixed: read the level before
    /// adding to it. The frame that is itself raised can change its number, fixed or not: a toplevel one that is clicked, or one
    /// a script raises.
    ///
    /// The client's own methods add 128 at most to a level in one call, and this one all that is asked. Under a parent at level
    /// 128 or more theirs do too: a frame made there, or moved there, is above its parent.
    ///
    /// In the strata "WORLD", the one the world itself is drawn in, give level 1 or more: at level 0 what the frame has in its
    /// BACKGROUND layer is drawn under the world.
    ///
    /// There is no stock level to go back to. When the extension ends, a frame whose ties it cut follows its parent again, from the
    /// next change of the parent on: its strata stays what it is until then. Its level stays the one it has at the end: other frames
    /// were placed around it since, and the one it had before could put it under them. A frame whose ties were not cut is left alone.
    int(__cdecl* Level)(WXL_Widget frame, int32_t level, uint32_t flags);

    /// The order of a texture or a text inside its draw layer, -128 to 127; 0 is the stock state. The higher is in front. Two of the
    /// same sub-level have no order between textures, as in the stock client, and a text is in front of a texture. A script that
    /// calls SetDrawLayer puts the sub-level back to 0. Never BLOCKED: it moves nothing that takes the mouse.
    int(__cdecl* SubLevel)(WXL_Widget region, int32_t subLevel);
} WXL_DrawingApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_DRAWING_API_H */
