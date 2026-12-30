// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.drawing service: what the client can draw for the interface beside what its own methods and files ask for, on the
// widgets that are there. The core publishes it on a client that can; it is absent on one
// that draws nothing more: an extension then draws by its own means, or does without.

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
/// told the interface, as when a script calls a protected method of a frame (ADDON_ACTION_BLOCKED). Clip, Level and Scale answer it,
/// and Look when WXL_LOOK_FLAT would change; to put the stock state back too. For Scale the frame of the region counts, and so does
/// a protected frame that is anchored to the region itself, whatever the region's own frame is. Outside of a combat nothing is
/// blocked.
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
/// The names of Masks and Effect. They need programs of newer game files, which the player may not have, and which the client
/// reads shortly after its start: Can answers for the moment it is asked. See Effect for when to ask, and what shows without them.
#define WXL_DRAWING_MASKS      "masks"
#define WXL_DRAWING_EFFECTS    "effects"
/// The name of OwnDrawing, which needs no file.
#define WXL_DRAWING_OWN_DRAWING "own-drawing"
/// The name of Animation and GroupEnd. ANGLES, and what an animation does to a mask, need the programs of WXL_DRAWING_EFFECTS as well.
#define WXL_DRAWING_ANIMATIONS "animations"
/// The name of WXL_ANIMATION_HOLD_START and PlayFrom. Without it a call with that flag is REFUSED.
#define WXL_DRAWING_ANIMATION_STARTS "animation-starts"
/// The names of Text, Look and Scale, which need no file.
#define WXL_DRAWING_TEXT  "text"
#define WXL_DRAWING_LOOKS "looks"
#define WXL_DRAWING_SCALE "scale"
/// The name of Corners, which needs no file.
#define WXL_DRAWING_CORNERS "corners"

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

/// The most masks a texture can have.
#define WXL_MASKS_MAX 3u

/// What holds beside the rectangle of a mask, on each axis. LAST_PIXEL: its last pixel goes on. REPEATS: the mask comes again.
/// ALL_SHOWS: it hides nothing there. NOTHING_SHOWS: it hides all there.
#define WXL_MASK_LAST_PIXEL    0u
#define WXL_MASK_REPEATS       1u
#define WXL_MASK_ALL_SHOWS     2u
#define WXL_MASK_NOTHING_SHOWS 3u

/// One mask of a texture, for Masks. At the corners outsideX wins when it is ALL_SHOWS or NOTHING_SHOWS, but outsideY does on a
/// mask whose coordinates a script has turned by a quarter. In an array the next one starts `structSize` after this one, and all of
/// them have the same.
typedef struct WXL_DrawingMask
{
    uint32_t   structSize; ///< sizeof(WXL_DrawingMask) of the caller
    uint32_t   outsideX;   ///< WXL_MASK_*, to the left and the right of it
    uint32_t   outsideY;   ///< WXL_MASK_*, above and below it
    uint32_t   reserved;   ///< 0
    WXL_Widget texture;    ///< the mask, itself a texture
} WXL_DrawingMask;

/// How a texture is drawn, for Effect. All 0 but angleTo, which is 1: nothing changes. Members are only ever added at the end.
typedef struct WXL_DrawingEffect
{
    uint32_t structSize; ///< sizeof(WXL_DrawingEffect) of the caller
    uint32_t flags;      ///< 0: none has a name yet
    float    grey;       ///< 0 its colours to 1 all grey, before the colour a script gives it; SetDesaturated makes it all grey
    float    sharp;      ///< 0 smooth to 1 each pixel of the file a clean square; it shows on a texture larger than its part of the file
    /// The sweep: the part that is drawn, in turns, clockwise from the first angle to the second. 0 is the top, 0.25 the right, 0.125
    /// the upper right corner whatever the shape. A second below the first goes on across the top. 0 and 1: all. Twice the same: nothing.
    float    angleFrom, angleTo;
    float    angleSoft;  ///< the width of the fade at both ends of the sweep, in turns, half of it on each side of the angle
    uint32_t reserved;   ///< 0
    /// Soft edges: from nothing at each side to all of it this far inside, in units of the interface.
    float    softLeft, softTop, softRight, softBottom;
} WXL_DrawingEffect;

/// What an animation changes on its target, for WXL_DrawingAnimation, and the numbers of `from` and `to` it goes through. A texture
/// has all of them, a text ALPHA, MOVE and COLOUR, a frame, with all that is below it, ALPHA, SCALE, MOVE and TURN.
///
/// ALPHA: the alpha, 0 to 1. SCALE: how many times as wide, how many times as high. MOVE: to the right, up, in units of the
/// interface. TURN: turns, clockwise. COORDINATES: how far the coordinates go to the right in the file, and down. FRAMES: the cells of
/// a sheet, one after the other; no numbers. ANGLES: angleFrom and angleTo of WXL_DrawingEffect. COLOUR: the colour of SetVertexColor,
/// red, green, blue and alpha, 0 to 1.
#define WXL_ANIMATE_ALPHA       1u
#define WXL_ANIMATE_SCALE       2u
#define WXL_ANIMATE_MOVE        3u
#define WXL_ANIMATE_TURN        4u
#define WXL_ANIMATE_COORDINATES 5u
#define WXL_ANIMATE_FRAMES      6u
#define WXL_ANIMATE_ANGLES      7u
#define WXL_ANIMATE_COLOUR      8u

/// Flag of WXL_DrawingAnimation: it adds to what the target has. Without it, it replaces that. It says nothing for FRAMES.
#define WXL_ANIMATION_ADD 1u
/// Flag of WXL_DrawingAnimation, for ALPHA alone: while the animation waits for its start its target has the alpha of `from`. Without it,
/// what fades in after two seconds is seen until then. A client without WXL_DRAWING_ANIMATION_STARTS refuses it.
#define WXL_ANIMATION_HOLD_START 2u

/// What an animation does in place of what its class does, for Animation. Members are only ever added at the end.
typedef struct WXL_DrawingAnimation
{
    uint32_t   structSize; ///< sizeof(WXL_DrawingAnimation) of the caller
    uint32_t   property;   ///< WXL_ANIMATE_*
    WXL_Widget target;     ///< a frame, a texture or a text, of any parent; 0: what the group is on
    float      from[4];    ///< at the start; what the property does not use is not looked at
    float      to[4];      ///< at the end
    /// For SCALE and TURN, the point that stays in place, in the rectangle of the target: 0, 0 its upper left, 1, 1 its lower right.
    float      originX, originY;
    uint32_t   flags;      ///< WXL_ANIMATION_*
    /// For FRAMES: the sheet has columns by rows equal cells, read by rows from the top, each from left to right, and `frames` of them
    /// are used, 1 to all. Each has the same time, and the last one holds at the end.
    uint32_t   columns, rows, frames;
} WXL_DrawingAnimation;

/// Flags of GroupEnd. ALPHA: what the alpha animations of the group change keeps the last alpha. FRAMES: the targets of its FRAMES still
/// show the last cell; a client from before it refuses every call that has it, see GroupEnd.
#define WXL_GROUP_KEEP_ALPHA  1u
#define WXL_GROUP_KEEP_FRAMES 2u

/// How a text is laid out, for Text. No lines at most, a scale of 1 and no fade: as a stock one, but for the lines its XML file limits.
/// Members are only ever added at the end.
typedef struct WXL_DrawingText
{
    uint32_t structSize; ///< sizeof(WXL_DrawingText) of the caller
    uint32_t maxLines;   ///< 0: no limit, in place of a maxLines of its XML file too
    float    scale;      ///< times the height of the font, 0.01 to 100; 1 is the stock size
    int32_t  fadeStart;  ///< the first letter that fades, from 0; -1: no fade
    int32_t  fadeLength; ///< from it to nothing, in letters, 1 or more; 0 is right only without a fade
    uint32_t flags;      ///< 0: none has a name yet
} WXL_DrawingText;

/// Flags of Look. OWN_ALPHA, for a frame, a texture or a text: the alpha of what it is in does not fade it. FLAT, for a frame: it is
/// drawn as one piece with the frames below it. WHOLE_PIXELS, for a texture or a text: its edges are drawn on whole pixels.
#define WXL_LOOK_OWN_ALPHA    1u
#define WXL_LOOK_FLAT         2u
#define WXL_LOOK_WHOLE_PIXELS 4u

/// The corners of a texture, in the order of Corners. The two numbers of a corner are at twice its own, x first.
#define WXL_CORNER_UPPER_LEFT  0u
#define WXL_CORNER_LOWER_LEFT  1u
#define WXL_CORNER_UPPER_RIGHT 2u
#define WXL_CORNER_LOWER_RIGHT 3u

/// Main thread only. Members are only ever added at the end: read `structSize` before a member that came after the first
/// version, or ask Can. No call raises a script error. One that is BLOCKED runs scripts: the client tells the interface before the
/// call returns (ADDON_ACTION_BLOCKED, MACRO_ACTION_BLOCKED for a macro), and a handler of that event may call the extension, and
/// this service, again in the middle of it. DONE and REFUSED run none, but for PlayFrom, which plays a group as a script does.
///
/// Scripts and protected frames. A call made from a script function is the script's request: the security of the script decides
/// for Clip, Level, Scale and WXL_LOOK_FLAT. A call with no script behind it (OnUpdate, a message of the server) carries no addon's
/// security and is never BLOCKED: that DONE does not say that a script may ask the same. So a request that a script made and that was
/// BLOCKED must not be made again during the combat by the extension on its own, later or in another form. Wait for the end of the
/// combat (PLAYER_REGEN_ENABLED). The core never makes it again.
///
/// Who set what. The core knows which extension set each thing on each widget, and puts the stock state back when that
/// extension is disabled or ends: no clipping, sub-level 0, no picture, no turn, no mask, no effect, a frame that draws its own
/// again, an animation that does what its class does, a group with the stock end, a text as its font and its file have it, no look, a
/// scale of 1, corners at rest, and for a level see Level. It does so at the next frame, and for clipping, levels, WXL_LOOK_FLAT and
/// scales at the first frame outside of a combat. When two extensions set the same thing on one widget the last one holds, and the end
/// of the other changes nothing. The first is not told, and the end of the last gives the stock state, not what the first
/// had set. The flags of Look are one thing.
///
/// Code of the extension that the core did not call, a hook or a callback it installed by its own means, is not known for its own:
/// what it sets outside of any extension's call is never put back, and what another extension had set there no longer is either.
/// Have WXL_Api::Run call it.
///
/// The client copies every struct and keeps no pointer of the extension: when the extension is gone, nothing of it is left there.
///
/// Nothing here can be read back, and neither GetDrawLayer, GetTexCoord nor any other method of a script tells it: what an
/// extension set is its own to remember. Told are the level, by GetFrameLevel, an alpha that a group kept, by GetAlpha, and
/// what Text and Scale make of a size, by GetWidth and GetHeight. Everything goes with the widget, and with the interface at a reload.
typedef struct WXL_DrawingApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Nonzero when this client can do the thing of that name now, one of WXL_DRAWING_CLIPPING and the others. The answer for
    /// WXL_DRAWING_MASKS and WXL_DRAWING_EFFECTS can turn from 0 to nonzero after the start; it reads no file and may be asked often.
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
    /// not finite, a flag not named here, a `reserved` that is not 0, a structSize below that of the first version, and borders or
    /// repeats on a texture that has a sweep (Effect); a part alone goes with one. The borders are
    /// measured against the file the texture has at the call, once the client has read it: give the file first. A file read later,
    /// or another one, that is too small for them has them made to fit. Never BLOCKED: it is a look.
    ///
    /// Slices. The four corners keep the size of their borders, at `scale`. The edges go along one side and the middle along both,
    /// stretched, or with WXL_PICTURE_REPEAT_* repeated whole from the left and from the top, the last piece cut. Without borders
    /// the whole part is repeated. On a texture too small for its borders all four shrink by one scale, and what is repeated with
    /// them. It is laid again at each new size of the texture. A texture that would take more than 1024 pieces is repeated where
    /// WXL_DRAWING_EFFECTS can be, and stretched elsewhere, with a line in the log of the client, once for a texture.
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
    /// anything but a texture, a number that is not finite, and a point further than 10000 either way. Never BLOCKED: it is a look.
    ///
    /// It goes with every other thing here: a picture turns as a whole, and a frame that clips cuts the turned shape. It holds for
    /// each new size, place and file of the texture. What the texture shows turns with it, so that a part of a sheet stays that
    /// part, where SetRotation of a script turns the coordinates in a shape that stands still, and shows what is around the part.
    /// Both can be there at once, but on a texture with a picture, where SetRotation shows nothing. An animation of a script moves
    /// the turned shape, around a point of the rectangle that is not turned.
    ///
    /// The rectangle does not turn: what is anchored to the texture, its size and its place as scripts read them stay as they are.
    int(__cdecl* Turn)(WXL_Widget texture, float turns, float originX, float originY);

    // As the two above: read `structSize` before each of these.

    /// The masks of `texture`, up to WXL_MASKS_MAX, in place of those it had; a count of 0 takes them away. The array is copied. The
    /// alpha of each mask multiplies that of the texture, where the two lie on the screen. The order does not matter. REFUSED for
    /// anything but a texture, more masks than that, no array, a mask that is not a texture or is the texture itself, an outside that
    /// is not a WXL_MASK_*, a `reserved` that is not 0, a structSize below that of the first version: the masks it had stay. Never
    /// BLOCKED: it is a look, and a round button still takes the mouse in its corners.
    ///
    /// The mask is an ordinary texture, of any frame, and it stays one: its file, place, size, picture, turn and animations are read at
    /// each draw, so a change of it shows at once on every texture it masks. One texture can be the mask of many. The same one given
    /// twice takes two places of the list, and its alpha counts twice. The colour and the alpha a script gives it do not count, nor do
    /// masks or an effect set on it. Hidden, by itself or with a frame above it, without a file, or while its file is read, it hides
    /// nothing: the texture shows whole. A mask that ends leaves the lists it is in, and the other masks stay.
    ///
    /// While it is in a list a mask is not drawn itself, on a client without the programs too. Out of all lists it is an ordinary
    /// texture again, and drawn: also when the extension that set it ends. Give it an alpha of 0, and it never shows as itself.
    ///
    /// Only a texture of the blend modes "BLEND" and "ADD" is masked, and one of "DISABLE" or "ALPHAKEY" that has a colour or an alpha
    /// other than the stock ones. With another mode, and without the programs, it is drawn as if it had no mask.
    int(__cdecl* Masks)(WXL_Widget texture, const WXL_DrawingMask* masks, uint32_t count);

    /// Grey, sharp pixels, a sweep and soft edges of `texture`; null puts the stock state back. The struct is copied. REFUSED for
    /// anything but a texture, a grey, a sharp or an angle outside 0 to 1, a soft edge below 0 or above 10000, a flag, a `reserved` that
    /// is not 0, a structSize below that of the first version, and a sweep on a texture whose picture has borders or repeats. Never
    /// BLOCKED: it is a look.
    ///
    /// When to ask. Without the programs of the newer files a grey of 0.5 or more is all of it, as SetDesaturated, less is none, and
    /// the rest is not drawn: A SWEEP SHOWS THE WHOLE TEXTURE. Ask Can(WXL_DRAWING_EFFECTS), and Can(WXL_DRAWING_MASKS) for masks, when
    /// a window is made, not when the extension starts: the client has the programs shortly after its start, then keeps them. Can tells
    /// that they are there, not that each way of drawing with them is made: for a few frames after they come, and after the client
    /// makes its graphics device again, a sweep can still show the whole texture. A player without the files never has them. While
    /// Can answers 0 keep the stock look: the stock cooldown and square pictures.
    /// What was set before is kept, and is drawn from the moment the programs are there. The end of the extension takes the sweep away
    /// too, and a texture it made to be swept then shows whole, for as long as its frame is there. A script that moves the sweep learns
    /// of the end by the error: a script function of an extension that ended raises "its extension is disabled" at each call. Let the
    /// script catch it, hide that texture and stop, as the example "drawing" does.
    ///
    /// The sweep goes around the middle of the whole texture, also of one a frame cuts, and turns with Turn. Soft edges are drawn on an
    /// upright texture alone, not on one that is turned. Sharp does nothing on a texture one of whose masks has borders or repeats.
    /// It goes with masks, and with the blend modes of Masks.
    int(__cdecl* Effect)(WXL_Widget texture, const WXL_DrawingEffect* effect);

    /// With `on` 0 a Cooldown or a StatusBar no longer draws what its kind draws by itself: the shade, the edge and the flash at the
    /// end of the first, the bar of the second. Any other value is the stock state. REFUSED for any other frame. Never BLOCKED.
    ///
    /// Its other textures, its texts and its child frames are drawn, and nothing else changes: values, scripts, the texture of the bar and
    /// its place. A cooldown keeps its time, stays shown for the second its flash takes, and hides with all it holds. Nothing of
    /// the extension is called to draw in its place: give the frame a texture, with Effect or Masks. Those need the programs and this
    /// does not, so turn a cooldown off only where Can(WXL_DRAWING_EFFECTS), or nothing tells its time.
    int(__cdecl* OwnDrawing)(WXL_Widget frame, int on);

    // These two came together, after the others: read `structSize` before them.

    /// What `animation` does, whatever its class, in place of what the class does; null gives that back. The struct is copied. Its
    /// time, delays, order, smoothing, loops and scripts stay its own. REFUSED for anything but an animation, a property not named here
    /// or one the target does not have, a target that is gone, a flag not named here, HOLD_START with another property than ALPHA, an
    /// alpha or a colour outside 0 to 1 (-1 to 1 with WXL_ANIMATION_ADD), any other number further than 10000 either way, a sheet
    /// without cells or with more frames than cells, ANGLES on a texture whose picture has borders or repeats, a structSize below that
    /// of the first version: what it did before stays.
    /// Never BLOCKED, a protected frame as the target included: it is a look.
    ///
    /// Only the drawing changes. The scripts read the alpha, the size and the coordinates the target has without the animation, the
    /// mouse finds it where it was, and what is anchored to it stays.
    ///
    /// When. It plays with its group. In its start delay it changes nothing, but with WXL_ANIMATION_HOLD_START; once through it holds
    /// its last numbers until the group ends, loops or is stopped, and then the target is as before, at once. Paused, or while the
    /// frame of the group is hidden, it holds. A hidden target is changed as well. A group whose animations take no time at all changes
    /// nothing and, as in the stock client, never ends. When the target ends the animation goes on in time
    /// and changes nothing, until another call for it.
    ///
    /// WXL_ANIMATION_HOLD_START. From the start of the group to its own, and once it is back there in a loop that bounces, the animation
    /// holds `from`. It does not while another changed animation of the alpha of the same target, in the same order, has begun: of a fade
    /// in at 0 seconds and a fade out at 3, the second waits as without the flag. Of several that wait the first to start holds. In a
    /// later order it holds from the moment that order comes. A group that ends on its way back with WXL_GROUP_KEEP_ALPHA keeps that
    /// first alpha.
    ///
    /// In the middle of a play. A call holds from the next picture on, at the point the animation has reached. Given back there, by a
    /// call or by the end of the extension, its target is as before and the class goes on from that point; the class "Animation" does
    /// nothing. The group plays on, and its scripts run.
    ///
    /// Several on one target work together, of several groups too. Of those that replace a property the one that began last holds; what
    /// the others add goes on top, and a scale multiplies. A turn that replaces stands in place of that of Turn. The client's own
    /// animations of the same target go on below: a move adds to theirs, an alpha that replaces hides theirs.
    ///
    /// A frame that is scaled, moved or turned is one piece: its textures, texts and child frames go around the one origin, and what
    /// Clip cuts is cut where it is drawn. Models, films, the minimap, the areas of quests and what a ScrollFrame shows follow in place
    /// and size but do not turn. Texts are stretched, not made again, and a little rough meanwhile. Soft edges (Effect) are not drawn on
    /// what a frame turns.
    ///
    /// COORDINATES and FRAMES stay inside the part of the file in use: that of Picture, else the coordinates of the scripts. For the
    /// first 1 is the whole width or height of the part, without its borders, and the picture goes to the left and up as the numbers
    /// grow. What repeats comes in again on the other side; else the last pixel goes on. Beside a mask that is moved, what Masks said
    /// of its outside holds instead. COORDINATES do not move on a texture with a sweep, on a mask with borders or repeats, on a texture
    /// of more than 1024 pieces, or 500 with masks or an effect. Where a script turned the coordinates by another angle than a quarter
    /// both do nothing.
    ///
    /// ANGLES needs what a sweep needs, see Effect, and does nothing while the picture has borders or repeats.
    int(__cdecl* Animation)(WXL_Widget animation, const WXL_DrawingAnimation* change);

    /// What `group`, a group of animations, does each time it ends by itself or by Finish: WXL_GROUP_* flags, 0 for the stock end.
    /// The flags of a call take the place of those before it. REFUSED for anything but a group, for a flag not named here and for one
    /// the client or the core does not know: what the group did before stays. Never BLOCKED.
    ///
    /// With WXL_GROUP_KEEP_ALPHA what its alpha animations changed, those of the client included, keeps the last alpha, as if a script
    /// had called SetAlpha with it just before OnFinished: GetAlpha tells it, the next SetAlpha changes it, and the group starts from it
    /// when it plays again. A gradient stays one, and there GetAlpha still answers 1. Stop keeps nothing, and the alpha of COLOUR is not
    /// kept. What another group of the client adds to the same alpha at that moment is kept with it.
    ///
    /// An alpha that is kept already stays when the flag is taken back and when the extension ends. A group that plays then has the
    /// stock end: what its alpha animations changed is as before the play.
    ///
    /// With WXL_GROUP_KEEP_FRAMES the target of a FRAMES animation still shows the cell it had at the end, in place of the whole sheet.
    /// Only the drawing: GetTexCoord tells what a script gave. The whole sheet is back when the group plays again or is asked to stop,
    /// after its end too; when the texture gets other coordinates, another file or another Picture; and when the animation, the flag
    /// or the extension goes. A sheet of another group shows its own cells over it while it plays.
    ///
    /// No name of Can tells whether the client knows WXL_GROUP_KEEP_FRAMES: it is not known when a call with it is REFUSED and the same
    /// call without it is DONE. Ask that second call then, for the first one changed nothing, the alpha included.
    int(__cdecl* GroupEnd)(WXL_Widget group, uint32_t flags);

    // As the others: read `structSize` before each of these.

    /// The lines, the size and the fade of `string`, a text; null puts the stock state back. The struct is copied and stays with another
    /// text, font or width. REFUSED for anything but a text, a scale outside 0.01 to 100, a fadeStart below -1 or above 100000, a
    /// fadeLength below 0, or of 0 with a fade, a flag, a structSize below that of the first version, and any scale but 1 for the text an
    /// EditBox writes in. That box does not know of lines that are cut either: give its text none. Never BLOCKED.
    ///
    /// Lines. A text with more of them ends with "..." in the last one. No code is cut in two: an icon is there or not, a colour holds for
    /// the points, a link that is cut can still be clicked. A text with a height shows no more than fits in it. One without a width has
    /// the lines its text was given. A word longer than its line ends the text there, as in the stock client, but for a text with
    /// SetNonSpaceWrap.
    ///
    /// Size. The letters are made anew for it, and above 32 pixels they are stretched, as the client's own are. The icons grow with them;
    /// the shadow and the spacing between two lines stay as they were. GetWidth, GetHeight and GetStringHeight are those of the lines
    /// shown, at their size; GetStringWidth is that of the shown text on one line, and GetFont and GetText answer what they did.
    ///
    /// Fade. It counts what is drawn, letters and spaces, no codes, and may be changed at each frame. It takes the place of
    /// SetAlphaGradient of the scripts. Up to about 20 letters it ends near its length; above there are only 21, 26, 32, 43, 64 and 128,
    /// half of that on a text of half the alpha. Icons fade with the letters beside them. A text that fades is drawn without its shadow.
    int(__cdecl* Text)(WXL_Widget string, const WXL_DrawingText* text);

    /// How `widget` is drawn, WXL_LOOK_* flags; 0 puts the stock state back. The flags of a call replace all of those before, those of
    /// another extension too: the last one holds the whole look. The other is not told that its flags are gone, and the end of the
    /// last one gives the stock look, not the other's. REFUSED for FLAT on a texture or a text, WHOLE_PIXELS on a frame, a flag not
    /// named here, and what is none of these. BLOCKED only when FLAT would change, on or off, and then nothing of the call is done:
    /// so a call that does not name FLAT can be blocked, when another extension had made the frame flat.
    ///
    /// OWN_ALPHA. Neither the alphas of the frames above count, nor what animations make of them. On a frame all below it starts from its
    /// alpha. Hidden with its parent it is hidden all the same. GetEffectiveAlpha still answers with the alphas above in it. Set it on
    /// a frame while no alpha animation of the client plays there: at its end the frame would take the alpha the other state gave it.
    ///
    /// FLAT. The frame is drawn at its level with all the frames below it, whatever their levels: nothing of another frame comes between
    /// them. In it they are ordered as before. The flat frames of a level are drawn above its other frames, in the order they were
    /// shown. A flat frame in a flat one is one piece at its level there. A frame below it of another strata is no part of it, one with
    /// WXL_LEVEL_FIXED is. In a ScrollFrame it changes nothing. It costs draws: a flat frame shares none with other
    /// frames. ANY CHANGE IN IT BUILDS ALL OF IT AGAIN: keep what changes at each frame, a time or a sweep, out of a large one.
    /// THE MOUSE STILL GOES BY THE LEVELS: a button under a flat frame, at a higher level than the window drawn over it, takes the
    /// click. Give two windows that may overlap levels further apart than their buttons go.
    ///
    /// WHOLE_PIXELS. Only the drawing changes, at each draw, also while an animation moves it. Each edge goes to the nearest pixel, so
    /// that two textures side by side still meet. A side of less than three pixels has the same number of them everywhere, at least
    /// one, and can leave a pixel free to the texture beside it or cover one of it. A texture turned by another angle than a quarter
    /// stays as it is, and so does the place of a mask on what it masks: the two can part by a fraction of a pixel. The letters of a
    /// text are on whole pixels already: there the flag only keeps them so while an animation moves their frame, not while one scales
    /// or turns it.
    int(__cdecl* Look)(WXL_Widget widget, uint32_t flags);

    /// The scale of `region`, a texture or a text, 0.01 to 100, times that of its frame; 1 is the stock state. REFUSED for anything else,
    /// a scale out of range, and any but 1 for the text an EditBox writes in. BLOCKED when the frame of the region is protected, or
    /// when a protected frame is anchored to the region itself, its own frame protected or not.
    ///
    /// As SetScale of a frame it works on the size and on the offsets of the anchors, and the units a script gives and reads on the
    /// region are its own: GetWidth of a size that was set stays the same number. A size that comes from two anchors does not grow, and
    /// GetWidth reads it divided by the scale. The letters of a text are made anew for the size. What is anchored to the region follows.
    int(__cdecl* Scale)(WXL_Widget region, float scale);

    // As the others: read `structSize` before it.

    /// Plays `group` from the middle: Play of the scripts, then the first update of the group counts `seconds` more, 0 to 86400, as after
    /// one slow frame. The orders pass one after the other, and the scripts are told once of each end that was passed.
    ///
    /// Of a group that loops the whole loops are left out first, there and back for one that bounces, so that OnLoop is told once
    /// at most. Past the end of one that does not loop the group ends at that update, with OnFinished. The picture of this frame can still
    /// show the start, as after Play. While the frame of the group is hidden, or the group is paused, the seconds wait. A Stop before
    /// that update forgets them, in OnPlay too: the answer is DONE all the same.
    ///
    /// REFUSED for anything but a group, seconds out of range, a group without animations or without a length, and one that plays or is
    /// paused, its OnFinished and its OnStop included: stop it first, which runs its scripts. Never BLOCKED, as Play. Its OnPlay runs
    /// inside the call, and may lead back here or end the extension. Nothing of it is taken back when the extension ends: the group plays
    /// on.
    int(__cdecl* PlayFrom)(WXL_Widget group, float seconds);

    // As the others: read `structSize` before it.

    /// Moves the corners of `texture` from their places: eight numbers, x then y for each corner in the order of WXL_CORNER_*, in the
    /// units of the texture as SetWidth has them, x to the right and y UP. A call gives all eight, in place of those before: to move one
    /// corner alone give the others again. Null, or eight zeros, is the stock shape. They hold for each new size and place.
    ///
    /// The corners move first, then Turn and the animations take the whole, around the point they had. The rectangle stays, for GetRect
    /// and for what is anchored to it. A frame that clips cuts the shape as it is drawn.
    ///
    /// The shape is made of triangles: with uneven corners a picture bends along their sides. Flat colours, and a gradient along a side
    /// that is not bent, look right.
    ///
    /// With borders or a repeated piece (Picture), a sweep or soft edges (Effect), and as the mask of another texture, the corners stay
    /// at rest; the numbers are kept, and hold again once the other thing is taken off. WXL_LOOK_WHOLE_PIXELS does nothing to a
    /// texture whose corners are moved, and the sharpness of Effect is that of the rectangle at rest. An animated sweep shows the moved
    /// shape only in a picture where it is a whole circle: do not use both.
    ///
    /// REFUSED for anything but a texture, a number that is none, or one further than 10000 either way. Never BLOCKED: it is a look.
    int(__cdecl* Corners)(WXL_Widget texture, const float* offsets);
} WXL_DrawingApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_DRAWING_API_H */
