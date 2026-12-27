// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.gxmodel service: the models of the world given to the renderer as things that live, each file and each instance told
// once and listed each frame, in place of draws. A renderer that draws the game's GX stream itself publishes it, and draws the
// models with programs of its own; the extension that animates the client's models calls it. Without the service, or while
// Available() answers 0, the models are drawn by the client's draws alone.
//
// Words: a model is a model file (.m2) with its skins (.skin); a level is one skin, the base one or a far one; a section is a
// piece of a skin (a hand, a hair style); a batch is one draw of a section with one material; an instance is a model put in the
// world; an attached instance hangs on a bone of another one (a sword, a helmet, a saddle).
//
// How it goes:
//   1. Session() tells which session of the renderer runs. When it changes, the renderer knows nothing: every model and every
//      instance is told again.
//   2. ModelMade tells a model, then InstanceMade each of its instances, once, before the first frame that lists it. A Gone tells
//      that one is no more, Clear that none is (the map is left).
//   3. Each world frame, where the client makes its first pass of solid models, the caller reads Ready, chooses which instances
//      the renderer draws, leaves those out of the client's draws and calls Frame. The renderer draws them there, between the draws
//      made before the call and after it, and writes their depth as the client's models do.
//
// Or the frame has two moments: Frame with WXL_GX_MODEL_FRAME_EARLY as soon as the list is known, before the ground is drawn, and
// Here where the client makes its first pass of solid models. The renderer then has the list and its bones for what comes before the
// ground (shadows, lamps, what hides what), and gives them their colours at Here. Frame answers at once how many it draws, so the
// caller knows then what is left to the client.
//
// Who decides: the renderer says which models it can draw (their bits), the caller which instances of them it does (the first
// drawCount of the frame's list), and Frame gives back how many of these the frame had room for. A bit once set stays set until
// the model is told gone or told again, or until everything is forgotten: an instance drawn by the renderer in one frame can
// always be drawn by it in the next. An instance is drawn whole by one of the two, never in parts by both.
//
// The renderer reads the files itself, by name: what the client makes of them as it loads (shader numbers, sections cut in parts,
// lists of bones, texture names without an extension) is not told. The client goes on computing the animation: the
// renderer is given the finished matrices of the bones, and what the animation makes of the colours, weights and coordinates.
// The numbers of bones, sections, batches, colours, weights and moves are the file's own, before the client changes any of them.
//
// Every function is __cdecl and is called on the client's render thread (its main thread), inside a frame (between the
// scene's begin and its present: WXL_GxNativeFrame::inFrame says it). What a pointer of a structure names belongs to the
// caller and is read during the call only: the renderer keeps a copy of what it needs. The one exception is a texture of the
// client's (WXL_GxModelTexture::texture). The bones may lie at any address.
//
// World axes are the client's: x grows to the north, y to the west, z up, in yards. The space of a model is its file's, in yards.
// Colours are red, green, blue from 0 to 1 as the client's tables store them (not linear).
//
// The table and the structures are only ever appended to: structSize and the members named ...Bytes tell what the caller knows.

#ifndef WXL_GX_MODEL_API_H
#define WXL_GX_MODEL_API_H

#include "wxl/abi/GxBuilding.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GX_MODEL_API_NAME    "wxl.gxmodel"
#define WXL_GX_MODEL_API_VERSION 1

#define WXL_GX_MODEL_MAX_MODELS     8192u  ///< a model's number is under it
#define WXL_GX_MODEL_MAX_INSTANCES  32768u ///< an instance's
#define WXL_GX_MODEL_READY_WORDS    256u   ///< the words that hold a bit for each number of a model
#define WXL_GX_MODEL_MAX_LEVELS     8u     ///< the skins of a model
#define WXL_GX_MODEL_MAX_TEXTURES   256u   ///< the texture entries of a model
#define WXL_GX_MODEL_MAX_BONES      1024u  ///< of a model
#define WXL_GX_MODEL_MAX_SECTIONS   4096u  ///< of a model's base skin
#define WXL_GX_MODEL_MAX_BATCHES    4096u  ///< of a model's base skin
#define WXL_GX_MODEL_MAX_ANIMATED   4096u  ///< the colours of a model, its weights, its moves: of each kind
#define WXL_GX_MODEL_MAX_VISIBLE    32768u ///< the entries of a frame's list
#define WXL_GX_MODEL_MAX_ROOMS      4096u  ///< the lights of a frame's instances in rooms
#define WXL_GX_MODEL_MAX_VALUES     65536u ///< the changed values of a frame; more of them go in the next one
#define WXL_GX_MODEL_MAX_NAME_BYTES 259u   ///< a path, without its ending zero

/// The bytes of models and of instances that a frame takes, those of the ground's chunks and of the buildings counted with them
/// (Room).
#define WXL_GX_MODEL_FRAME_BYTES 2097152u

/// The bytes of lists, values and bones that a world frame takes, all its calls of Frame together. An entry of a list takes 24 and
/// 48 a bone.
#define WXL_GX_MODEL_LIST_BYTES 8388608u

// WXL_GxModelInstance::flags
/// No bone of it moves, now or later: none has keys, turns to the eye or is moved by the game, and no wind or physics touches
/// it. It stands where WXL_GxModelInstance::matrix says and is listed without a bone. It may have values (WXL_GxModelValue).
#define WXL_GX_MODEL_INSTANCE_STILL    0x1u
/// It hangs on a bone of another instance: never STILL, as it goes where that one goes. The matrices it is listed with hold that
/// bone already; its light in a frame is the one of the instance it hangs on, as the client does not fill its own.
#define WXL_GX_MODEL_INSTANCE_ATTACHED 0x2u

// WXL_GxModelVisible::flags
/// It stands in a room: the sun throws no shadow on it.
#define WXL_GX_MODEL_DRAW_ROOM   0x1u
/// One matrix moves all of it, as when none of its own bones moves and it hangs on another instance or stands on a ship: `bones`
/// is that one, from the space of the model on.
#define WXL_GX_MODEL_DRAW_WHOLE  0x2u
/// Its opacity is the share of its pixels that are drawn, in a fine noise: an object that fades with the distance. Without it
/// the opacity is the alpha of the batches that are blended, and the solid ones show nothing of it.
#define WXL_GX_MODEL_DRAW_NOISE  0x4u

// WXL_GxModelFrame::flags
/// The list alone, before its place in the frame: the renderer takes the list, the values and the bones, and draws nothing of them
/// among the frame's draws until Here. It may be called while the client draws into a texture. A light it names is of this list
/// alone, nobody else's; without one, the list has the light that is the last told in this world frame when Here is called, so
/// the ground's that is told after it.
///
/// A list waits for one Here of its own world frame. A call of Frame that is taken before it, with this flag or without, takes its
/// place: the older list is never drawn, its values were taken. So does the end of the world frame, and Clear.
#define WXL_GX_MODEL_FRAME_EARLY 0x1u

/// WXL_GxModelVisible::light: the light of the frame.
#define WXL_GX_MODEL_LIGHT_OF_FRAME 0xFFFFFFFFu

// WXL_GxModelValue::kind: what a value is, how many numbers of WXL_GxModelValue::value it has, and what it is while it was not
// told. The numbers of the first two are the instance's own, their index is 0; the others are named by their place in the file.
#define WXL_GX_MODEL_VALUE_TINT      1u ///< 3: a colour that multiplies all of the instance's; 1 1 1
#define WXL_GX_MODEL_VALUE_HIGHLIGHT 2u ///< 3: a light it gives itself, as when the player points at it; 0 0 0
#define WXL_GX_MODEL_VALUE_COLOUR    3u ///< 4: a colour of the file (red, green, blue, alpha) as it is now, without the tint; 1 1 1 1
#define WXL_GX_MODEL_VALUE_WEIGHT    4u ///< 1: a texture weight as it is now; 1
/// 6: how a set of coordinates moves now, two rows: u = value[0] * u + value[1] * v + value[2], v with the last three;
/// 1 0 0 0 1 0.
#define WXL_GX_MODEL_VALUE_MOVE      5u

// What the functions answer: the numbers of wxl.gxbuilding.
#define WXL_GX_MODEL_OK           0u ///< taken
#define WXL_GX_MODEL_UNAVAILABLE  1u ///< Available() is 0
#define WXL_GX_MODEL_WRONG_THREAD 2u ///< not the render thread
#define WXL_GX_MODEL_NOT_IN_FRAME 3u ///< outside a frame, or a frame that draws where the world's picture is not drawn
#define WXL_GX_MODEL_INVALID      4u ///< a value breaks a rule of this header: LastError() says which. Not to be sent again
#define WXL_GX_MODEL_LATER        5u ///< no room this frame: nothing was taken, call again in the next frame
#define WXL_GX_MODEL_NO_LIGHT     6u ///< the frame names no light and none was told in it: nothing was taken, call again with one

/// A model. The first member is the size of the structure the caller filled.
///
/// The counts are what the caller found in the files. The renderer compares them with what it reads itself, and never gives its
/// bit to a model where they differ: a bone or a section named by its number would be another one.
typedef struct WXL_GxModel
{
    uint32_t structSize;   ///< sizeof(WXL_GxModel) of the caller
    /// What the model is called from now on, 0 to WXL_GX_MODEL_MAX_MODELS - 1. The caller keeps the numbers dense. A number that
    /// is still in use: that model is gone, as with ModelGone, and this one takes its number.
    uint32_t number;
    uint32_t levelCount;   ///< 1 to WXL_GX_MODEL_MAX_LEVELS
    uint32_t textureCount; ///< the texture entries of the file, 0 to WXL_GX_MODEL_MAX_TEXTURES
    uint32_t boneCount;    ///< its own bones, of its skeleton file when it has one, not those of that file's parent
    uint32_t sectionCount; ///< of the base skin, before the client cuts any in parts
    uint32_t batchCount;   ///< of the base skin
    uint32_t colourCount;  ///< the animated colours of the file
    uint32_t weightCount;  ///< its texture weights
    uint32_t moveCount;    ///< its texture transforms
    /// Paths in the client's data, zero-terminated, with their extension; the case and the separators ('\\' or '/') do not count. The
    /// name a loaded texture gives has lost its extension: take the file's.
    const char* path;               ///< the model file
    const char* const* skins;       ///< levelCount of them, the base one first, then from the nearest to the farthest
    /// textureCount of them, in the order of the file. NULL: the entry names no file (each instance gives its texture), or its
    /// path is not known. The client's stand-in for a missing one is not to be told. NULL with 0.
    const char* const* textures;
} WXL_GxModel;

/// A texture an instance gives to an entry of its model: the hair or the skin of a creature, a cloak, the skin composed for a
/// character. An array of WXL_GxModelInstance::textureBytes apart.
typedef struct WXL_GxModelTexture
{
    uint32_t    entry;   ///< under the model's textureCount, each at most once
    const char* path;    ///< a file, as WXL_GxModel::textures; NULL: `texture` is the one
    /// A texture the client made (a CGxTex*), when there is no path. The renderer has it sent, now and again in each frame that draws the
    /// instance after the client changed it: nothing else would, once the client no longer draws with it. So it has to live until the
    /// instance is told gone, or told again without it. With neither, the entry has no picture.
    const void* texture;
} WXL_GxModelTexture;

/// An instance. The first member is the size of the structure the caller filled. It is told again, under the same number, when
/// anything of it is another one: its values are then those of the start again. Until a texture given then is there, the
/// renderer shows the one it had for this entry.
typedef struct WXL_GxModelInstance
{
    uint32_t structSize;   ///< sizeof(WXL_GxModelInstance) of the caller
    uint32_t number;       ///< 0 to WXL_GX_MODEL_MAX_INSTANCES - 1, dense. A number that is still in use: the instance is replaced
    uint32_t model;        ///< the number of its model, which was told
    uint32_t flags;        ///< WXL_GX_MODEL_INSTANCE_*
    uint32_t sectionCount; ///< the bits at `sections`: the model's sectionCount, or 0: all sections are shown
    uint32_t textureCount; ///< what it gives, 0 to the model's textureCount
    uint32_t textureBytes; ///< sizeof(WXL_GxModelTexture) of the caller
    /// Read with STILL alone. From the space of the model to the world, by rows as the client keeps it: the x axis of the model goes
    /// to matrix[0..2], its y axis to matrix[4..6], its z axis to matrix[8..10], its origin to matrix[12..14]; matrix[3],
    /// matrix[7], matrix[11] are 0 and matrix[15] is 1. The three axes stay at right angles, right handed, with one scale above 0
    /// for all three.
    float    matrix[16];
    /// The sections shown, a bit each in the order of the base skin's file: sections[i / 32] >> (i % 32) & 1. Those of a far level
    /// follow by their identity, not by their place. NULL with 0.
    const uint32_t*           sections;
    const WXL_GxModelTexture* textures; ///< NULL with 0
} WXL_GxModelInstance;

/// Three rows of four: number i of a place is row i, rows[4 * i .. 4 * i + 3], multiplied with (x, y, z, 1). A bone leads from the
/// space of the model to the space of the camera, where the view matrix of the world frame leads, so the place of
/// the instance is in it: it is what the client's matrices of 16 numbers hold, turned (row i has their numbers i, 4 + i, 8 + i,
/// 12 + i). It turns, moves and may scale by one number for the three axes, never by 0. What is no number is taken as it is: what
/// follows that bone is then not seen, or anywhere.
typedef struct WXL_GxModelBone
{
    float rows[12];
} WXL_GxModelBone;

/// The light of an instance that has its own: in a room, or in a doorway, where it is on its way to that of the day. An array of
/// WXL_GxModelFrame::roomBytes apart. The client turns the direction to the camera's space as it prepares it: turn it back.
typedef struct WXL_GxModelLight
{
    float sunDirection[3]; ///< the way the light travels, unit length, world axes; 0 0 0: none
    float sunColour[3];
    float ambient[3];
} WXL_GxModelLight;

/// An instance in view. An array of WXL_GxModelFrame::visibleBytes apart.
typedef struct WXL_GxModelVisible
{
    uint32_t instance;
    uint32_t level;     ///< under its model's levelCount. When that one is not there yet, the renderer takes the next finer one
    uint32_t flags;     ///< WXL_GX_MODEL_DRAW_*
    float    opacity;   ///< of the instance alone, 0 to 1, without that of its colours and weights
    uint32_t light;     ///< its place in the frame's rooms, or WXL_GX_MODEL_LIGHT_OF_FRAME
    uint32_t boneCount; ///< the model's; 1 with WHOLE; 0 for a STILL instance
    const WXL_GxModelBone* bones; ///< in the order of the file; NULL with 0. Read of what the renderer draws alone
} WXL_GxModelVisible;

/// A value of an instance that is another one from this frame on. An array of WXL_GxModelFrame::valueBytes apart.
typedef struct WXL_GxModelValue
{
    uint32_t instance; ///< told; listed or not
    uint32_t kind;     ///< WXL_GX_MODEL_VALUE_*
    uint32_t index;    ///< under the model's count of its kind; 0 for the instance's own
    float    value[6]; ///< finite; those past the numbers of its kind are not read
} WXL_GxModelValue;

/// The models of one world frame. The first member is the size of the structure the caller filled. The camera, the projection and
/// the size of the picture are those of the world frame it is called in: the renderer has them.
typedef struct WXL_GxModelFrame
{
    uint32_t structSize;   ///< sizeof(WXL_GxModelFrame) of the caller
    uint32_t flags;        ///< WXL_GX_MODEL_FRAME_*
    uint32_t lightBytes;   ///< sizeof(WXL_GxBuildingLight) of the caller
    uint32_t fogBytes;     ///< sizeof(WXL_GxGroundFog) of the caller
    uint32_t lateFogCount; ///< 0 to WXL_GX_GROUND_MAX_FOGS
    uint32_t roomBytes;    ///< sizeof(WXL_GxModelLight) of the caller
    uint32_t roomCount;    ///< 0 to WXL_GX_MODEL_MAX_ROOMS
    uint32_t visibleBytes; ///< sizeof(WXL_GxModelVisible) of the caller
    /// The instances in view that the renderer was told, each once, the nearest first. The renderer draws the first drawCount of
    /// them, or as many of these as the frame has room for: the bits of their models were set in this frame's Ready. The client draws the
    /// others.
    uint32_t visibleCount; ///< 0 to WXL_GX_MODEL_MAX_VISIBLE
    uint32_t drawCount;    ///< at most visibleCount
    uint32_t untoldCount;  ///< the instances in view that were not told yet, and are not in the list
    uint32_t valueBytes;   ///< sizeof(WXL_GxModelValue) of the caller
    uint32_t valueCount;   ///< 0 to WXL_GX_MODEL_MAX_VALUES
    /// NULL: the light last told in this world frame, by the ground, the buildings or an earlier call of Frame. The ground is
    /// drawn first, so where it was told the models take the very same values. When none was, the answer is WXL_GX_MODEL_NO_LIGHT:
    /// of Frame, or of Here for a frame with EARLY.
    const WXL_GxBuildingLight* light;
    /// The fogs of what is drawn after the pass that fogs the solid world on the screen, by the rules of the light's own: that
    /// pass does not reach it. Where there is such a pass, the light's list is empty and this one is not.
    const WXL_GxGroundFog*     lateFogs;
    const WXL_GxModelLight*    rooms;   ///< each different light once; NULL with 0
    const WXL_GxModelVisible*  visible; ///< NULL with 0
    const WXL_GxModelValue*    values;  ///< NULL with 0. Kept until they are told again, or their instance is
} WXL_GxModelFrame;

typedef struct WXL_GxModelApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// 1 while the renderer draws the models in this session. It may change between two frames.
    uint32_t(__cdecl* Available)(void);

    /// The number of the renderer's session, never 0 while Available. Another number than before: the renderer has forgotten
    /// everything, whatever was told; all of it is to be told again. Until it is asked for, the other functions answer
    /// WXL_GX_MODEL_LATER and Ready gives no bit. It is not the session of wxl.gxground nor of wxl.gxbuilding.
    uint32_t(__cdecl* Session)(void);

    /// Every model and every instance is gone. Cheaper than a Gone each.
    uint32_t(__cdecl* Clear)(void);

    /// A model, before its instances. The renderer begins to read its files.
    uint32_t(__cdecl* ModelMade)(const WXL_GxModel* model);

    /// The model of this number is no more, nor are its instances. OK for a number not in use.
    uint32_t(__cdecl* ModelGone)(uint32_t number);

    /// An instance from now on. LATER also when a texture it gives cannot be sent yet.
    uint32_t(__cdecl* InstanceMade)(const WXL_GxModelInstance* instance);

    /// The instance of this number is no more. OK for a number not in use.
    uint32_t(__cdecl* InstanceGone)(uint32_t number);

    /// How many bytes of models and instances this frame still takes: WXL_GX_MODEL_FRAME_BYTES less those told in it, the ground's
    /// chunks and the buildings among them. A model or an instance that takes more is answered WXL_GX_MODEL_LATER, but for one
    /// that comes first in its frame. So the caller tells the nearest first until 0 or LATER, after the ground and the
    /// buildings have told their own. 0 while not Available or outside a frame. Gones are not counted.
    uint32_t(__cdecl* Room)(void);

    /// The world's models at this point of the frame, or with EARLY from this point on and their colours at Here: what is opaque or
    /// cut out of them. Each call draws its own list; none: no model of the renderer's.
    ///
    /// @p drawn, never NULL, takes how many of the first drawCount the renderer draws. It is less than drawCount when the frame has no
    /// room for the bones of all (WXL_GX_MODEL_LIST_BYTES, or a stream the renderer is behind with): the last ones of the list, the
    /// farthest, are then the client's to draw, the values were taken all the same. When the answer is not WXL_GX_MODEL_OK it is 0,
    /// nothing was taken, the values included, and the client draws everything.
    uint32_t(__cdecl* Frame)(const WXL_GxModelFrame* frame, uint32_t* drawn);

    /// The colours of the list last taken with WXL_GX_MODEL_FRAME_EARLY, at this point of the frame: between the draws made before the
    /// call and after it. It draws what Frame answered then. An instance told gone or told again since may still be drawn once more, as
    /// it was, or be left out: a renderer that has drawn the depths of the list before the ground's colours can take nothing back.
    ///
    /// Once for a list: without one that waits in this world frame the answer is WXL_GX_MODEL_INVALID, and nothing is drawn. After
    /// WXL_GX_MODEL_NO_LIGHT and WXL_GX_MODEL_LATER the list still waits; after any answer that is not WXL_GX_MODEL_OK the renderer
    /// has drawn nothing, and the client draws all of the list or it is not seen in this frame.
    uint32_t(__cdecl* Here)(void);

    /// Copies the bits of the models 0 to 32 * count - 1, a model's bit bits[number / 32] >> (number % 32) & 1, set when the
    /// renderer can draw it whole at its base level: its files are read and agree with what was told, the pictures they name and their
    /// programs are there. Returns the words written, at most WXL_GX_MODEL_READY_WORDS; 0 while not Available. After a Gone, a Clear or
    /// a model made again under its number, the bit reads 0 at once, and 1 only when the new model is ready: never for what the old
    /// one was. A model with a part that no program draws, or that has to be drawn among the client's blended ones, never gets
    /// its bit.
    uint32_t(__cdecl* Ready)(uint32_t* bits, uint32_t count);

    /// Why the last call that answered WXL_GX_MODEL_INVALID did, on this thread; "" when none did.
    const char*(__cdecl* LastError)(void);
} WXL_GxModelApi;

#ifdef __cplusplus
}
#endif

// The layouts, for 4-byte pointers and for 8-byte ones: a caller and a renderer built apart agree on them.
#if defined(__cplusplus)
#define WXL_GX_MODEL_LAYOUT(what) static_assert(what, "wxl.gxmodel: " #what)
#else
#define WXL_GX_MODEL_LAYOUT(what) _Static_assert(what, "wxl.gxmodel: " #what)
#endif
#define WXL_GX_MODEL_SIZE(x86, x64) (sizeof(void*) == 4 ? (x86) : (x64))
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModel) == WXL_GX_MODEL_SIZE(52, 64));
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelTexture) == WXL_GX_MODEL_SIZE(12, 24));
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelInstance) == WXL_GX_MODEL_SIZE(100, 112));
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelBone) == 48);
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelLight) == 36);
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelVisible) == WXL_GX_MODEL_SIZE(28, 32));
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelValue) == 36);
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelFrame) == WXL_GX_MODEL_SIZE(72, 96));
WXL_GX_MODEL_LAYOUT(sizeof(WXL_GxModelApi) == WXL_GX_MODEL_SIZE(56, 104));
#undef WXL_GX_MODEL_SIZE
#undef WXL_GX_MODEL_LAYOUT

#endif // WXL_GX_MODEL_API_H
