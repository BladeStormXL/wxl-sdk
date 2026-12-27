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

/// The names Can knows. A name it does not know is a thing this core or this client cannot do.
#define WXL_DRAWING_CLIPPING   "clipping"
#define WXL_DRAWING_LEVELS     "levels"
#define WXL_DRAWING_SUB_LEVELS "sub-levels"
/// The names of Picture and Turn.
#define WXL_DRAWING_PICTURES   "pictures"
#define WXL_DRAWING_TURNS      "turns"

/// Flags of Clip. CHILDREN: the child frames, at any depth, are cut to the rectangle of the frame. OWN: its own textures and
/// texts are cut too. MOUSE: what is cut away takes no mouse; alone it cuts nothing.
#define WXL_CLIP_CHILDREN 1u
#define WXL_CLIP_OWN      2u
#define WXL_CLIP_MOUSE    4u

/// Flags of Level: the level, or the strata, no longer follows that of the parent.
#define WXL_LEVEL_FIXED  1u
#define WXL_STRATA_FIXED 2u

/// Flags of WXL_DrawingPicture: what is repeated instead of stretched, from the left to the right and from the top down.
#define WXL_PICTURE_REPEAT_X 1u
#define WXL_PICTURE_REPEAT_Y 2u

/// What a texture shows of its file, for Picture: a part of it, with borders that do not stretch. Members are only ever added at
/// the end: what a caller older than this core leaves out is stock, and what a newer one adds is not looked at.
typedef struct WXL_DrawingPicture
{
    uint32_t structSize; ///< sizeof(WXL_DrawingPicture) of the caller
    uint32_t flags;      ///< WXL_PICTURE_*
    /// The part of the file, 0 to 1. A left above the right mirrors it, and so does a top above the bottom.
    float left, top, right, bottom;
    /// The borders, in pixels of the file, each by the side of the texture it is drawn on: marginLeft starts at `left`, in a
    /// mirrored part too. All four 0: no borders, the whole part is stretched or repeated.
    float marginLeft, marginTop, marginRight, marginBottom;
    /// Units of the interface for one pixel of the file, for the borders and for what is repeated; above 0.
    float    scale;
    uint32_t reserved; ///< 0
} WXL_DrawingPicture;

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
/// extension is disabled or ends: no clipping, sub-level 0, no picture, no turn, and for a level see Level. It does so at the next
/// frame, and for clipping and levels at the first frame outside of a combat. When two extensions set the same thing on one widget
/// the last one holds, and the end of the other changes nothing.
///
/// Code of the extension that the core did not call, a hook or a callback it installed by its own means, is not known for its own:
/// what it sets outside of any extension's call is never put back, and what another extension had set there no longer is either.
/// Have WXL_Api::Run call it.
///
/// Nothing here can be read back, and neither GetDrawLayer, GetTexCoord nor any other method of a script tells it: what an
/// extension set is its own to remember. The level alone is told, by GetFrameLevel. Everything goes with the widget, and with the
/// interface at a reload.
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

    // These members came after the others: read `structSize` before them.

    /// What `texture` shows of its file; null puts the stock state back. The struct is copied. REFUSED for anything but a texture,
    /// a part outside 0 to 1 or of no size, a negative border, borders wider than the part, a scale of 0 or less, a number that is
    /// not finite, a flag not named here, a `reserved` that is not 0, a structSize below that of the first version. The borders are
    /// measured against the file the texture has at the call, once the client has read it: give the file first. A file read later,
    /// or another one, that is too small for them has them made to fit. Never BLOCKED: it is a look.
    ///
    /// Slices. The four corners keep the size of their borders, at `scale`. The edges go along one side and the middle along both,
    /// stretched, or with WXL_PICTURE_REPEAT_* repeated whole from the left and from the top, the last piece cut. Without borders
    /// the whole part is repeated. On a texture too small for its borders all four shrink by one scale, and what is repeated with
    /// them. It is laid again at each new size of the texture. Above 1024 pieces nothing is repeated any more but stretched, and
    /// the client says so in a line of its log, once for a texture.
    ///
    /// No piece shows what is beside it in the file: half a pixel before its end it stands still. A file drawn much smaller than it
    /// is can still let a neighbour through, as in the stock client.
    ///
    /// The scripts. The picture is in place of their coordinates, and stays when they give the texture another file or a colour.
    /// SetTexCoord and SetRotation change nothing that shows until the picture is gone, and then all they set since is there;
    /// GetTexCoord tells theirs. The colours of a gradient go over the whole texture, not over each piece.
    int(__cdecl* Picture)(WXL_Widget texture, const WXL_DrawingPicture* picture);

    /// Turns the shape of `texture`, clockwise, in turns: 0.25 is a quarter. The point it turns around is one of its own rectangle,
    /// 0, 0 the upper left and 1, 1 the lower right; it may lie outside. 0 and every whole turn are the stock state. REFUSED for
    /// anything but a texture and a number that is not finite. Never BLOCKED: it is a look.
    ///
    /// It goes with every other thing here: a picture turns as a whole, and a frame that clips cuts the turned shape. It holds for
    /// each new size, place and file of the texture. What the texture shows turns with it, so that a part of a sheet stays that
    /// part, where SetRotation of a script turns the coordinates in a shape that stands still, and shows what is around the part.
    /// Both can be there at once, but on a texture with a picture, where SetRotation shows nothing. An animation of a script moves
    /// the turned shape, around a point of the rectangle that is not turned.
    ///
    /// The rectangle does not turn: what is anchored to the texture, its size and its place as scripts read them stay as they are.
    int(__cdecl* Turn)(WXL_Widget texture, float turns, float originX, float originY);
} WXL_DrawingApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_DRAWING_API_H */
