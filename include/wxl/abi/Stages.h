// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.stages service: several models in one frame, seen by one camera, each with its place and its animations. The models of a shop,
// the trophies of a shelf, a rider and what is ridden, the character that is being made.
//
// A client that has them publishes it through the core. On a client that has them not, there is no
// such service: GetInterface answers null.
//
// A STAGE is shown by a frame of the type Model. Its models share one depth, so that what stands behind is hidden, one camera, and the
// light and the fog the scripts give to the frame: SetLight lights all of them, by a direction or from a point of the stage. Its space is
// that of the models: z is up, a model looks along x with y on its left, and a unit is a yard of the world. It moves, sizes and shows no
// frame, and nothing of the world is on it, no unit: all of it works in combat.
//
// Known limits of the client. Two large see-through models that cross may be drawn in the wrong order. What bends the picture behind it
// draws nothing in a window. A model in a format newer than 3.3.5 has its particles and its ribbons, but for a client of before
// WXL_StagePoint::scale, which draws the model without them.
//
// THE SCREEN WHERE A CHARACTER IS MADE can be a stage too, beside the background and the character the client has there: Open takes its
// frame, ClientModel gives the two. It is what is seen that changes, never what the server is told. The client has one such screen: THE
// FIRST EXTENSION THAT OPENS ITS STAGE HOLDS IT, another is refused, and the log says once who has it. It is free again when that one
// closes it, when that one has ended, from the next frame on, and when the screen is left.
//
// EACH ITS OWN. An extension reaches its own stages, and is told of their models alone; the number of another's is one there is not. A
// frame has one stage: the second to open one there is refused. The stages of an extension that ends, by a fault or not, are closed at
// the next frame; all of them end with their frame, and with the interface: a reload, the way from the login screens to the game and
// back.
//
// SHARED BY ALL: the client has so many stages, and so many models for all the stages together, those hidden or not read yet included.
// One extension holds half of each at most, and the last eighth is for those that hold none. How many there are is the client's to say,
// and changes: count on a few dozen models for everybody, and have something to show for a refusal. A stage that is closed gives its
// places back: close it with its window, open it again with it.
//
// Main thread only.

#ifndef WXL_STAGES_API_H
#define WXL_STAGES_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"
#include "wxl/abi/Script.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_STAGES_API_NAME    "wxl.stages"
#define WXL_STAGES_API_VERSION 1

/// The farthest a coordinate may be from 0, and the smallest and the largest scale.
#define WXL_STAGE_FARTHEST 100000.0f
#define WXL_STAGE_SMALLEST 0.0001f
#define WXL_STAGE_LARGEST  1000.0f

/// Numbers and nothing more, 0 for none: one is never given to another.
typedef uint64_t WXL_Stage;
typedef uint64_t WXL_StageModel;

/// `structSize` of each is set by the caller, for what it asks and for what it is answered: sizeof of the type.
typedef struct WXL_StageCamera
{
    uint32_t structSize;
    float    x, y, z;                   // the eye
    float    targetX, targetY, targetZ; // what it looks at: 0.1 away at least, and not straight above or below the eye
    float    roll;                      // in radians
    float    fieldOfView;               // of the DIAGONAL of the frame, as in the files of the models, in radians: 0.01 to 3
    float    nearClip;                  // nothing is drawn nearer than this, above 0, nor beyond farClip
    float    farClip;
} WXL_StageCamera;

/// What to put on a stage: a display, else a file, else the number of a file. The first that is not 0 counts.
typedef struct WXL_StageAdd
{
    uint32_t               structSize;
    uint32_t               fileId;   // the data number of the file
    const char*            file;     // its path, 259 bytes at most, or its number in digits (wxl/abi/Files.h)
    const WXL_ModelOutfit* outfit;   // the clothes and the face for this display, or null for those it has of its own
    uint32_t               display;  // of CreatureDisplayInfo
    uint32_t               reserved; // 0
} WXL_StageAdd;

/// WXL_StagePlace::flags
#define WXL_STAGE_HIDDEN 1u // not drawn, nor what stands on it; it is read and counts all the same

/// Where a model stands. It is turned by `yaw`, to its left, then `pitch`, its front down, then `roll`, its left side up, in radians, then
/// sized by `scale`.
typedef struct WXL_StagePlace
{
    uint32_t       structSize;
    uint32_t       flags;
    WXL_StageModel parent; // a model of the same stage: x to scale are then from its `point`; 0 for the stage
    uint32_t       point;  // the number of an attachment of the parent, as 1 for the right hand
    float          x, y, z;
    float          yaw, pitch, roll;
    float          scale;    // WXL_STAGE_SMALLEST to WXL_STAGE_LARGEST
    float          alpha;    // 0 to 1, cut to these. That of the frame counts too, and what stands on a model fades with it
    uint32_t       reserved; // 0
} WXL_StagePlace;

/// The places of WXL_StageClothes::weapons. A later one takes the place of an earlier one in the same hand.
#define WXL_STAGE_MAIN_HAND 0u
#define WXL_STAGE_OFF_HAND  1u
#define WXL_STAGE_RANGED    2u
#define WXL_STAGE_WEAPONS   3u

typedef struct WXL_StageWeapon
{
    uint32_t display;       // of ItemDisplayInfo, not an item; 0 for an empty hand
    uint32_t inventoryType; // of the item: 14 is a shield, in the off hand alone; 25 and 26, what is thrown, guns, crossbows and wands,
                            // are held in the right hand
} WXL_StageWeapon;

/// All that a character wears and holds: what is 0 is not worn, and all at 0 is bare.
typedef struct WXL_StageClothes
{
    uint32_t        structSize;
    uint32_t        items[WXL_OUTFIT_ITEMS]; // of ItemDisplayInfo, at WXL_OUTFIT_* of wxl.script
    WXL_StageWeapon weapons[WXL_STAGE_WEAPONS];
} WXL_StageClothes;

/// `which` of ClientModel
#define WXL_STAGE_BACKGROUND 1u
#define WXL_STAGE_CHARACTER  2u

/// WXL_StageAnimation::flags
#define WXL_STAGE_BLEND 1u // it goes over from the pose of before instead of jumping
#define WXL_STAGE_ONCE  2u // one that loops plays once too, and stays in its last pose

typedef struct WXL_StageAnimation
{
    uint32_t structSize;
    int32_t  animation; // of AnimationData; -1: the part of `keyBone` does again what the body does
    int32_t  variation; // from 0; -1, or one the model has not, for any
    int32_t  keyBone;   // the part of the body a key bone moves; -1 for the whole. Key bones that lie on one bone are one part
    uint32_t start;     // where it starts, in ms of the animation
    float    speed;     // 1 as in the file, 0.01 to 100; 0: it stays in the pose at `start`
    uint32_t flags;
} WXL_StageAnimation;

/// A point of a model, in the space of the stage, and two directions of length 1.
typedef struct WXL_StagePoint
{
    uint32_t structSize;
    float    x, y, z;
    float    forwardX, forwardY, forwardZ;
    float    upX, upY, upZ;
    /// How large what stands there with a scale of 1 is drawn, times its file. All is counted: the size of the point in its model, the
    /// places of that model and of those it stands on, and the size the frame or the background of the screen gives them, so it changes
    /// with the shape of the window. Added later: 0 where the client does not tell it, and left as it was by an older core, so set it to
    /// 0 before.
    float scale;
} WXL_StagePoint;

/// `flags` of Remove
#define WXL_STAGE_LET_END 1u // its particles and ribbons end first

/// `what` of the function of OnTold
#define WXL_STAGE_READY 1u // the model and what it wears can be drawn, and is from now on
#define WXL_STAGE_NEVER 2u // its file is not there, or cannot be read. It keeps its number, and its place, until it is removed
#define WXL_STAGE_ENDED 3u // the animation of a part is over, and the part in its last pose

/// Open to OnTold and ClientModel to SetBlur answer WXL_OK; WXL_E_INVALID_ARGUMENT for a null pointer, the clothes of Wear and an empty
/// list of SetBlur aside, and for a structSize below that of the first version; WXL_E_DENIED for all the rest, with nothing changed: what
/// each says, a number that is over or another's, another thread, a disabled extension.
typedef struct WXL_StagesApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Has a frame show a new stage, empty; `stage` gets its number, 0 when refused. Of the type Model itself: no PlayerModel, nor any
    /// other kind made from it. The frame shows no model of its own; one that a script gives it later is shown in place of the stage,
    /// which waits until ClearModel.
    ///
    /// The frame of the screen where a character is made is taken too, whatever its type, while it is shown. Its stage is seen by the
    /// camera of the background until SetCamera, and what is added is lit as the character. IT IS OVER AS SOON AS THE SCREEN IS LEFT, all
    /// its numbers with it, without a notice: open another when the frame is shown again. The two models of the client are then as if
    /// nothing had been asked of them, as they are after Close. Left and shown again before a frame has passed, the screen has no stage
    /// either, but the one that is over still counts in the share of its extension, until that one opens a stage or the screen
    /// is left again.
    ///
    /// Denied: a frame that is gone, another kind, one with a model or a stage, that screen while it is hidden, no place for one more.
    int(__cdecl* Open)(WXL_Widget frame, WXL_Stage* stage);

    /// Takes the stage away with all its models, of which nothing more is told.
    int(__cdecl* Close)(WXL_Stage stage);

    /// The camera, copied. The client never moves it. Until the first call nothing is drawn, but for the screen above. Denied: numbers
    /// other than WXL_StageCamera says.
    int(__cdecl* SetCamera)(WXL_Stage stage, const WXL_StageCamera* camera);

    /// Puts a model on the stage: at 0, 0, 0, of its own size, doing what it does by itself. `model` gets its number, 0 when refused, good
    /// until it leaves. It is read meanwhile, and drawn once it is told ready: it may be placed and animated before. A display has the
    /// colours and the clothes it has in the world, not the size: that is `scale`.
    ///
    /// Denied: nothing to put, a name that is too long, a `fileId` that no file has, a display no file has, an outfit that ModelOutfit
    /// of wxl.script would refuse or that is for another display, a reserved number that is not 0, no place for one more. A `file` that is
    /// not there, digits included, is no reason to refuse: it is added, and told as WXL_STAGE_NEVER.
    int(__cdecl* Add)(WXL_Stage stage, const WXL_StageAdd* what, WXL_StageModel* model);

    /// Where a model stands from now on. A stage costs least when this is called for what moves alone.
    ///
    /// Denied: numbers other than WXL_StagePlace says, a parent that is of another stage, is the model itself or stands on it, or is read
    /// and has no such point. When the parent is read later and lacks the point the model is not drawn.
    int(__cdecl* Place)(WXL_StageModel model, const WXL_StagePlace* place);

    /// Has a part of a model play an animation from its `start`, from now on. The whole of the model goes on in the parts that were given
    /// none. One the model lacks becomes the one the client falls back to, as in the world: ask Sequence before. An animation in a file
    /// of its own starts once that file is read. One the file does not mark as a loop, or with WXL_STAGE_ONCE, ends, and is told; one
    /// held at a speed of 0 is not. One whose file is not there ends at once.
    ///
    /// Denied: numbers other than WXL_StageAnimation says, a `start` so far that it is more than twelve days at this speed, `animation` -1
    /// for the whole, a model that is read and has no such key bone.
    int(__cdecl* Animate)(WXL_StageModel model, const WXL_StageAnimation* what);

    /// Takes a model off with all that stands on it. Their numbers are no longer good and nothing more is told of them. With
    /// WXL_STAGE_LET_END they stay to be seen, 30 seconds at most, until their particles and ribbons are gone; at once all the same where
    /// they are not seen. THEY KEEP THEIR PLACES in the share of the extension until they are gone. The extension does not hear of that:
    /// the numbers are dead for it. A client that does not tell it either has them keep their places for the whole of the 30 seconds,
    /// or until the frame is hidden, those that were not ready too: use the flag for what has particles in the air, and 0 for the rest.
    /// Denied: an unknown flag, a model of the client.
    int(__cdecl* Remove)(WXL_StageModel model, uint32_t flags);

    /// Calls `fn` with what becomes of the models of the caller: each is told ready or never once, those of ClientModel ready again for
    /// each one the client makes in their place, and each end of an animation, with the
    /// `keyBone` it was asked for, -1 for the whole. It is told at the start of a frame, never inside a call of this table, and may call
    /// them all. A hidden stage is told of too when a model is ready, so that it can be shown full. Ask before the first Add: what was told
    /// before is not told again.
    ///
    /// It runs as the client's own code: do nothing there for a script that the client refused it. Each call adds a function, all are
    /// told, in the order they were added.
    int(__cdecl* OnTold)(void(__cdecl* fn)(void* user, WXL_StageModel model, uint32_t what, int32_t keyBone), void* user);

    // These four read a model that was told ready, and never wait for a file. Nonzero, or 0 with nothing written: no model or one that is
    // not ready, no such thing in it, a structSize too small, one that waits for a parent that is not ready, and what is denied above.
    // What they give is where it is now, on a hidden stage too.

    /// A camera of the file, from 0, moved by its animation, in the space of the stage. SetCamera may refuse it.
    int(__cdecl* Camera)(WXL_StageModel model, uint32_t index, WXL_StageCamera* camera);
    /// Where an attachment is, as for WXL_StagePlace. 0 too when the scales of those it stands on leave it no size, or no end.
    int(__cdecl* Point)(WXL_StageModel model, uint32_t attachment, WXL_StagePoint* point);
    /// How long the model plays this animation, in ms at a speed of 1; `variation` -1 as 0. 0 for one it has not: no other is given in its
    /// place.
    int(__cdecl* Sequence)(WXL_StageModel model, uint32_t animation, int32_t variation, uint32_t* ms);
    /// Nonzero when a part of the model is moved by this key bone.
    int(__cdecl* HasBone)(WXL_StageModel model, uint32_t keyBone);

    // ---- added later: read `structSize` before these. WXL_E_UNSUPPORTED on a client that has the stages without them. ----

    /// `model` gets the number of a model the client itself has on the screen where a character is made, 0 when refused: `which` is
    /// WXL_STAGE_BACKGROUND or WXL_STAGE_CHARACTER. The same number each time, good as long as the stage. It is told of from now on, and
    /// all of this table works on it but Remove. The two take no place in the share of the extension.
    ///
    /// The background stands where the client puts it until Place, and on nothing. The character stands on its point 0, or at 0, 0, 0 where
    /// it lacks that point, until Place; the way the scripts of the screen turn it is added to `yaw`. When what it stands on is removed it
    /// goes back to the background, with all that stands on it.
    ///
    /// THE CLIENT MAKES THEM AGAIN: the character for another race, sex, class or body, the background for another race. The number stays,
    /// and before anybody sees the new one it has the place, the alpha and WXL_STAGE_HIDDEN of the last one, the clothes of Wear and the
    /// models that stand on it; one whose point it lacks is not drawn. It is told WXL_STAGE_READY again, once for each. ITS ANIMATIONS ARE
    /// NOT KEPT, for another body has others, and the client has it stand: give them again from the function of OnTold, where Sequence
    /// tells what this body has. Until then it is not ready, and the four above answer 0.
    ///
    /// Denied: a stage of another frame, another `which`.
    int(__cdecl* ClientModel)(WXL_Stage stage, uint32_t which, WXL_StageModel* model);

    /// Has a character wear and hold what `clothes` says and nothing else: that of the client, or a display with a character of its own.
    /// The face stays. Null gives back the clothes of its class, or those the display came with. They come once they are read, and nothing
    /// is told of it. A display that has its clothes painted on its skin is not drawn for a few pictures, until its bare skin is made.
    ///
    /// A weapon is that of the tables newer than 3.3.5, else that of the 3.3.5 table, as in the world. One that no table has, or that has
    /// no model, puts nothing in the hand, and is no reason to refuse the rest; a client of before WXL_StagePoint::scale knows the 3.3.5
    /// table alone. What was placed on the hand stays when a weapon comes. The way it stands with a weapon is for Animate.
    ///
    /// Denied: a model that is no character, a type of item there is not, a shield anywhere but in the off hand.
    int(__cdecl* Wear)(WXL_StageModel model, const WXL_StageClothes* clothes);

    // ---- added later still: `structSize` ends before it in an older core, and on a client that has the stages without it. ----

    /// Blurs the `count` models of `behind`, and what they wear, behind all the others of the stage: a character before a soft background.
    /// ONE THAT IS NOT NAMED STAYS SHARP, also when it is added later, and when it stands on one that is blurred. A sharp model is hidden by
    /// what is solid before it, blurred or not; what is see-through among the blurred, as smoke, is always behind it. Models of one file
    /// may be drawn as one, and are then all blurred when one is.
    ///
    /// `strength` is how far a point spreads, in parts of the HEIGHT OF THE FRAME, so that it looks the same at any size: 0.002 is soft,
    /// 0.01 clearly blurred, 0.04 leaves patches of colour, and more than 1 counts as 1. It may be given anew for each picture, to come
    /// slowly. It costs one more pass over the frame. Where the models leave the interface under the frame to be seen, that is blurred too.
    ///
    /// THE LIST TAKES THE PLACE OF THE LAST ONE, and is copied. No model, or a strength of 0, puts the blur off, and so does the end of the
    /// stage. A model of ClientModel stays named when the client makes it again, until the next call. One that is removed leaves the list by
    /// itself, and the others stay blurred; with WXL_STAGE_LET_END it is seen blurred until it is gone. Its number is over all the same:
    /// leave it out of the next list.
    ///
    /// Denied, with the last list and its strength kept: a number that is no model of this stage, a strength below 0 or that is no number.
    int(__cdecl* SetBlur)(WXL_Stage stage, const WXL_StageModel* behind, uint32_t count, float strength);
} WXL_StagesApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_STAGES_API_H
