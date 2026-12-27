// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.gxbuilding service: the buildings of the world given to the renderer as things that live, each file and each place
// told once and listed each frame, in place of draws. A renderer that draws the game's GX stream itself publishes it, and
// draws the buildings with programs of its own; the extension that reads the building files calls it. Without the service, or
// while Available() answers 0, the buildings are drawn by the client's draws alone.
//
// Words: a building is a root file (.wmo); a group is one of its group files, a room, a front or a far level; a place is a
// building put on the map; a batch is the triangles of one material in a group.
//
// How it goes:
//   1. Session() tells which session of the renderer runs. When it changes, the renderer knows nothing: every building, group
//      and place is told again.
//   2. BuildingMade tells a building, then GroupMade each of its groups and PlaceMade each of its places, once, before the
//      first frame that lists them. A Gone tells that one is no more, Clear that none is (the map is left).
//   3. Each world frame, where the client draws its buildings (after its ground), the caller reads Ready, chooses which groups
//      the renderer draws, leaves those out of the client's draws and calls Frame. The renderer draws them there, between the
//      draws made before the call and after it, and writes their depth as the client's buildings do.
//
// Who decides: the renderer says which groups it can draw (their bits), the caller which of them it does (the first drawCount
// of the frame's list). A bit once set stays set until the group is told gone or told again, until its building is, or until
// everything is forgotten: a group drawn by the renderer in one frame can always be drawn by it in the next.
//
// Every function is __cdecl and is called on the client's render thread (its main thread), inside a frame (between the
// scene's begin and its present: WXL_GxNativeFrame::inFrame says it). What a pointer of a structure names belongs to the
// caller and is read during the call only: the renderer keeps a copy of what it needs. The lists of a group and the four bytes
// of a colour may lie at any address, as they do in a file.
//
// What is told is what the files hold, as they hold it. The client writes over much of it while it loads and draws: the vertex
// colours, the shader numbers, the flags of a group, the ambient colour of the root, the names of the textures. Each field below
// says where that matters. A value taken after such a change draws a wrong picture, and nothing here can tell it is wrong.
//
// World axes are the client's: x grows to the north, y to the west, z up, in yards. The space of a file is its own, in yards.
// A colour of four bytes is blue, green, red, alpha, as the files and the client have it; a colour of three numbers is red, green,
// blue from 0 to 1.
//
// The table and the structures are only ever appended to: structSize and the members named ...Bytes tell what the caller knows.

#ifndef WXL_GX_BUILDING_API_H
#define WXL_GX_BUILDING_API_H

#include "wxl/abi/GxGround.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GX_BUILDING_API_NAME    "wxl.gxbuilding"
#define WXL_GX_BUILDING_API_VERSION 1

#define WXL_GX_BUILDING_MAX_BUILDINGS   8192u   ///< a building's number is under it
#define WXL_GX_BUILDING_MAX_GROUPS      8192u   ///< a group's
#define WXL_GX_BUILDING_MAX_PLACES      16384u  ///< a place's
#define WXL_GX_BUILDING_READY_WORDS     256u    ///< the words that hold a bit for each number of a group
#define WXL_GX_BUILDING_MAX_MATERIALS   2048u   ///< of a building
#define WXL_GX_BUILDING_MAX_AMBIENTS    1024u   ///< of a building
#define WXL_GX_BUILDING_MAX_PICTURES    9u      ///< of a material
#define WXL_GX_BUILDING_MAX_COLOURS     2u      ///< the lists of colours of a group
#define WXL_GX_BUILDING_MAX_COORDINATES 4u      ///< its lists of texture coordinates
#define WXL_GX_BUILDING_MAX_BATCH_INDICES 65535u ///< of a batch: the file has 16 bits for their count
#define WXL_GX_BUILDING_MAX_VISIBLE     16384u  ///< the entries of a frame's list
#define WXL_GX_BUILDING_MAX_GLOWS       4096u   ///< the changed glows of a frame; more of them go in the next one
#define WXL_GX_BUILDING_MAX_NAME_BYTES  259u    ///< a picture's name, without its ending zero

/// The bytes of a group as it is told: its lists, each as long as its count says, 16 a batch and 64 more. It is what the stream to the
/// renderer takes in one piece, and the only limit of the counts of vertices, indices and batches. A larger group is INVALID, and
/// LastError() gives its bytes: it stays the client's to draw.
#define WXL_GX_BUILDING_MAX_GROUP_BYTES 16777216u

/// The bytes of buildings and of groups that a frame takes, those of the ground's chunks counted with them (Room).
#define WXL_GX_BUILDING_FRAME_BYTES     2097152u

// WXL_GxBuildingBatch::flags
/// The batch lies on the surface of another one, too near for the depth buffer to tell them apart: it is drawn a hair nearer.
/// No file says it: the caller finds it from the triangles.
#define WXL_GX_BUILDING_BATCH_LAID_FLAT 0x1u

// WXL_GxBuildingVisible::marks
#define WXL_GX_BUILDING_MARK_INTERIOR    0x1u ///< the client's walk through the portals reached the group as an interior one
#define WXL_GX_BUILDING_MARK_HIGHLIGHTED 0x2u ///< the player points at the object this place is: it is drawn lighter

// WXL_GxBuildingFrame::flags
/// The triangles are seen from the other side, as those of a ground that faces down (WXL_GX_GROUND_FRAME_UPSIDE_DOWN).
#define WXL_GX_BUILDING_FRAME_UPSIDE_DOWN 0x1u

// What the functions answer. Those of wxl.gxground, and one more.
#define WXL_GX_BUILDING_OK           0u ///< taken
#define WXL_GX_BUILDING_UNAVAILABLE  1u ///< Available() is 0
#define WXL_GX_BUILDING_WRONG_THREAD 2u ///< not the render thread
#define WXL_GX_BUILDING_NOT_IN_FRAME 3u ///< outside a frame, or a frame that draws where the world's picture is not drawn
#define WXL_GX_BUILDING_INVALID      4u ///< a value breaks a rule of this header: LastError() says which. Not to be sent again
#define WXL_GX_BUILDING_LATER        5u ///< no room this frame: nothing was taken, call again in the next frame
#define WXL_GX_BUILDING_NO_LIGHT     6u ///< the frame names no light and none was told in it: nothing was taken, call again with one

/// A material of a building (MOMT), as the root file gives it. An array of WXL_GxBuilding::materialBytes apart.
typedef struct WXL_GxBuildingMaterial
{
    /// The number of the file. The client puts one of its own, 0 to 6, over it while it makes the material: take it before.
    uint32_t shader;
    uint32_t blend;  ///< the blend mode of the file: 0 opaque, 1 cut out, 2 by the alpha, 3 added, and so on
    /// The flags of the file, all of them. 0x1 no light, 0x2 no fog, 0x4 two sided, 0x10 glows at night, 0x20 window, 0x40 and
    /// 0x80 the picture is clamped along its first and its second axis.
    uint32_t flags;
    /// The light the surface gives itself now. A material that glows at night has the colour the client works out by the hour,
    /// not the full one of the file beside it; it is told again in a frame's glows when it changes. All 0: none.
    uint8_t  glow[4];
    uint8_t  tint[4]; ///< the diffuse colour of the file, which shader 23 mixes in
    /// The paths of the pictures in the client's data, in the order of the file: its three textures, then, for shader 23
    /// alone, what the file has in place of the second colour, the second flags and the four values after them (the client
    /// uses some of these fields for itself). Zero-terminated, with their extension; the case and the separators ('\\' or '/')
    /// do not count. The name a loaded texture gives has lost its extension: take the file's.
    /// NULL: the file has none there, or its path is not known. The client's stand-in for a missing one is not to be told. A
    /// path whose file does not exist is told as it is.
    const char* pictures[WXL_GX_BUILDING_MAX_PICTURES];
} WXL_GxBuildingMaterial;

/// The ambient colour of the rooms for one doodad set (a record of MAVG). An array of WXL_GxBuilding::ambientBytes apart.
typedef struct WXL_GxBuildingAmbient
{
    uint32_t doodadSet;
    uint8_t  colour[4]; ///< the first colour of the record
} WXL_GxBuildingAmbient;

/// A building. The first member is the size of the structure the caller filled.
///
/// The ambient colour of a room is the first of these that exists: the group's own (WXL_GxBuildingGroup::ambient, unless all
/// its bits are set), the building's for the doodad set of the place, its first one, volumeAmbient, headerAmbient. The renderer
/// chooses, for each place: the caller tells all of them and never the one the client made of them.
typedef struct WXL_GxBuilding
{
    uint32_t structSize;    ///< sizeof(WXL_GxBuilding) of the caller
    /// What the building is called from now on, 0 to WXL_GX_BUILDING_MAX_BUILDINGS - 1. The caller keeps the numbers dense. A
    /// number that is still in use: that building is gone, as with BuildingGone, and this one takes its number.
    uint32_t number;
    uint32_t rootFlags;     ///< the flags of the root's header (MOHD), all of them: they say how the vertex colours are read
    /// The ambient colour of the root's header, as in the file: the client may put another one in its copy after loading.
    uint8_t  headerAmbient[4];
    uint32_t materialCount; ///< 0 to WXL_GX_BUILDING_MAX_MATERIALS
    uint32_t materialBytes; ///< sizeof(WXL_GxBuildingMaterial) of the caller
    uint32_t ambientCount;  ///< 0 to WXL_GX_BUILDING_MAX_AMBIENTS
    uint32_t ambientBytes;  ///< sizeof(WXL_GxBuildingAmbient) of the caller
    const WXL_GxBuildingMaterial* materials; ///< in the order of the file: a batch names one by its place in it; NULL with 0
    const WXL_GxBuildingAmbient*  ambients;  ///< in the order of the file; NULL with 0
    const uint8_t* volumeAmbient;            ///< 4 bytes: the first colour of the first record of MAVD; NULL: no such record
} WXL_GxBuilding;

/// A batch of a group. An array of WXL_GxBuildingGroup::batchBytes apart.
typedef struct WXL_GxBuildingBatch
{
    uint32_t firstIndex; ///< in the group's indices
    uint32_t indexCount; ///< a multiple of 3, to WXL_GX_BUILDING_MAX_BATCH_INDICES; 0: nothing is drawn of it
    /// The place of the material in the building's list, under its materialCount. In newer files (flag 0x2 of the batch) it is
    /// the 16-bit number at offset 10 of the record, not its last byte.
    uint32_t material;
    uint32_t flags;      ///< WXL_GX_BUILDING_BATCH_*; not those of the file, whose high bits the client marks as it draws
} WXL_GxBuildingBatch;

/// A group. The first member is the size of the structure the caller filled.
///
/// Its lists are those of the group file, vertexCount entries each, unchanged. A list the file does not have is NULL, never one
/// of the caller's: the renderer puts what stands for it, which is not the same in a room and outside. A group whose file has a
/// list shorter than its vertices is not to be told. Of a group without a batch, as those that only stop who walks into them, there is
/// nothing to draw, and nothing is wrong with it: number, building and flags are read, no list and no other count. It is ready as
/// any other. The renderer finds the last vertex of a batch from its indices: the 16 bits the file has for it are too few in the
/// largest groups, whose value there has gone round.
typedef struct WXL_GxBuildingGroup
{
    uint32_t structSize;     ///< sizeof(WXL_GxBuildingGroup) of the caller
    /// What the group is called from now on, 0 to WXL_GX_BUILDING_MAX_GROUPS - 1, whatever its building: dense, and given again
    /// only after GroupGone. A number that is still in use: the group is replaced.
    uint32_t number;
    uint32_t building;       ///< the number of its building, which was told
    /// The flags of the group file's header (MOGP), all of them: 0x8 and 0x40 say how the group is lit, 0x4 and 0x1000000 what its
    /// lists of colours are. The client clears some when a chunk is missing.
    uint32_t flags;
    /// How the header shares out the batches, which lie in this order: those of the doors (between inside and outside, at most
    /// batchCount), those inside, those outside. As in the file: the client sets the last two to 0 in an antiportal group.
    uint32_t doorBatches;
    uint32_t insideBatches;
    uint32_t outsideBatches;
    uint32_t vertexCount;    ///< 1 or more
    uint32_t indexCount;     ///< of the whole list
    uint32_t indexBytes;     ///< 2 (MOVI) or 4 (MOVX, which groups of more than 65,536 vertices have)
    uint32_t batchCount;     ///< 0: nothing to draw, see above
    uint32_t batchBytes;     ///< sizeof(WXL_GxBuildingBatch) of the caller
    uint32_t colourCount;     ///< 0 to WXL_GX_BUILDING_MAX_COLOURS
    uint32_t coordinateCount; ///< 0 to WXL_GX_BUILDING_MAX_COORDINATES
    const float* positions;   ///< x, y, z in the space of the file (MOVT), finite numbers
    const float* normals;     ///< x, y, z in the same space (MONR). One that is no direction is taken as it is, and lights as (0, 0, 1)
    /// The lists of colours (each MOCV) in the order of the file, four bytes a vertex as it has them; those past colourCount are not
    /// read. They have no other name here, as the place does not tell what a list is: in a group with flag 0x1000000 and without
    /// 0x4 a lone list is the second one, the mix of the layers, and not the light baked into the first. The renderer finds it from
    /// the flags. The client changes them in the file's own memory, once as it loads the group and once at its first draw: the
    /// caller keeps a copy made before.
    const uint8_t* colours[WXL_GX_BUILDING_MAX_COLOURS];
    /// Two numbers a vertex, each list (each MOTV) in the order of the file; those past coordinateCount are not read. What is no
    /// number is taken as it is, and stands for 0.
    const float*   coordinates[WXL_GX_BUILDING_MAX_COORDINATES];
    const uint8_t* weights;       ///< four bytes a vertex: the weights of the layers of shader 23 (MOC2)
    const uint8_t* ambient;       ///< 4 bytes: the ambient colour of this group alone (MDAL); NULL: no such chunk
    /// Three a triangle, indexBytes each, at any address. Those that a batch names are each under vertexCount; the others are not
    /// looked at. NULL with 0.
    const void*    indices;
    const WXL_GxBuildingBatch* batches; ///< NULL with 0
} WXL_GxBuildingGroup;

/// A building put on the map. The first member is the size of the structure the caller filled. It is told again, under the same
/// number, when it has moved or shows another doodad set: that changes no bit of Ready.
typedef struct WXL_GxBuildingPlace
{
    uint32_t structSize; ///< sizeof(WXL_GxBuildingPlace) of the caller
    uint32_t number;     ///< 0 to WXL_GX_BUILDING_MAX_PLACES - 1, dense. A number that is still in use: the place is replaced
    uint32_t building;   ///< the number of its building, which was told. Places of one building share its groups
    uint32_t doodadSet;  ///< the doodad set the place shows: it chooses among the building's ambient colours
    /// From the space of the file to the world, by rows as the client keeps it: the x axis of the file goes to m[0..2], its y axis
    /// to m[4..6], its z axis to m[8..10], its origin to m[12..14]; m[3], m[7], m[11] are 0 and m[15] is 1. The three axes stay at
    /// right angles, right handed, with one scale above 0 for all three: a place of another shape is the client's to draw. The
    /// client's draw of a group is given the inverse of this one.
    float    matrix[16];
} WXL_GxBuildingPlace;

/// The light and the fogs of the place where the camera is: the fields of WXL_GxGroundFrame of the same names, with the same
/// meaning and the same rules.
typedef struct WXL_GxBuildingLight
{
    float    sunDirection[3];   ///< the way the sun's light travels, unit length, world axes; 0 0 0: no sun
    float    sunColour[3];
    float    skyAmbient[3];
    float    horizonAmbient[3];
    float    groundAmbient[3];
    uint32_t fogCount;          ///< 0 to WXL_GX_GROUND_MAX_FOGS; 0: drawn without fog (another pass fogs it, or none)
    uint32_t fogBytes;          ///< sizeof(WXL_GxGroundFog) of the caller
    const WXL_GxGroundFog* fogs; ///< the strongest first; NULL with 0
} WXL_GxBuildingLight;

/// A group of a place in view. An array of WXL_GxBuildingFrame::visibleBytes apart.
typedef struct WXL_GxBuildingVisible
{
    uint32_t place;
    uint32_t group; ///< of the place's building. A far level is a group of its own: the one that is to be seen is listed
    uint32_t marks; ///< WXL_GX_BUILDING_MARK_*; 0: none
} WXL_GxBuildingVisible;

/// A material whose glow is another one from this frame on. An array of WXL_GxBuildingFrame::glowBytes apart.
typedef struct WXL_GxBuildingGlow
{
    uint32_t building;
    uint32_t material;
    uint8_t  colour[4]; ///< as WXL_GxBuildingMaterial::glow
} WXL_GxBuildingGlow;

/// The buildings of one world frame. The first member is the size of the structure the caller filled. The camera, the
/// projection and the size of the picture are those of the world frame it is called in: the renderer has them.
typedef struct WXL_GxBuildingFrame
{
    uint32_t structSize;   ///< sizeof(WXL_GxBuildingFrame) of the caller
    uint32_t flags;        ///< WXL_GX_BUILDING_FRAME_*; 0: none
    /// The light the windows of rooms and doors (material flag 0x20) take in place of the sun and of the ambient light: the
    /// two middle colours of the client's light of the day.
    float    windowSunColour[3];
    float    windowAmbient[3];
    uint32_t lightBytes;   ///< sizeof(WXL_GxBuildingLight) of the caller
    uint32_t visibleBytes; ///< sizeof(WXL_GxBuildingVisible) of the caller
    /// The groups in view that the renderer was told, each once a place. The renderer draws the first drawCount of them: their
    /// bits were set in this frame's Ready, and the caller leaves them out of the client's draws. The client draws the others.
    uint32_t visibleCount; ///< 0 to WXL_GX_BUILDING_MAX_VISIBLE
    uint32_t drawCount;    ///< at most visibleCount
    uint32_t untoldCount;  ///< the groups in view that were not told yet, or whose place was not, and are not in the list
    uint32_t glowBytes;    ///< sizeof(WXL_GxBuildingGlow) of the caller
    uint32_t glowCount;    ///< 0 to WXL_GX_BUILDING_MAX_GLOWS
    /// NULL: the light last told in this world frame, by the ground (WXL_GxGroundFrame) or by an earlier call of Frame. The
    /// ground is drawn first, so where it was told the buildings take the very same values. When none was, the answer is
    /// WXL_GX_BUILDING_NO_LIGHT.
    const WXL_GxBuildingLight*   light;
    const WXL_GxBuildingVisible* visible; ///< NULL with 0
    const WXL_GxBuildingGlow*    glows;   ///< NULL with 0. Kept until they are told again, or their building is
} WXL_GxBuildingFrame;

typedef struct WXL_GxBuildingApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// 1 while the renderer draws the buildings in this session. It may change between two frames.
    uint32_t(__cdecl* Available)(void);

    /// The number of the renderer's session, never 0 while Available. Another number than before: the renderer has forgotten
    /// everything, whatever was told; all of it is to be told again. Until it is asked for, the other functions answer
    /// WXL_GX_BUILDING_LATER and Ready gives no bit. It is not the session of wxl.gxground.
    uint32_t(__cdecl* Session)(void);

    /// Every building, group and place is gone. Cheaper than a Gone each.
    uint32_t(__cdecl* Clear)(void);

    /// A building, before its groups and its places.
    uint32_t(__cdecl* BuildingMade)(const WXL_GxBuilding* building);

    /// The building of this number is no more, nor are its groups and its places. OK for a number not in use.
    uint32_t(__cdecl* BuildingGone)(uint32_t number);

    /// A group to draw from now on.
    uint32_t(__cdecl* GroupMade)(const WXL_GxBuildingGroup* group);

    /// The group of this number is no more. OK for a number not in use.
    uint32_t(__cdecl* GroupGone)(uint32_t number);

    /// A place from now on.
    uint32_t(__cdecl* PlaceMade)(const WXL_GxBuildingPlace* place);

    /// The place of this number is no more. OK for a number not in use.
    uint32_t(__cdecl* PlaceGone)(uint32_t number);

    /// How many bytes of buildings and groups this frame still takes: WXL_GX_BUILDING_FRAME_BYTES less those told in it, the
    /// ground's chunks among them. A building or a group that takes more is answered WXL_GX_BUILDING_LATER, but for one that
    /// comes first in its frame: it is taken whatever its size. So the caller tells the nearest first until 0 or LATER, after
    /// the ground has told its own; one that was put off is told first in the next frame, or a large one never passes. 0 while not
    /// Available or outside a frame. Places and Gones are not counted.
    uint32_t(__cdecl* Room)(void);

    /// The world's buildings at this point of the frame. Each call draws its own list; none: no building of the renderer's. When
    /// the answer is not WXL_GX_BUILDING_OK nothing was taken, the glows included, and the client draws everything.
    uint32_t(__cdecl* Frame)(const WXL_GxBuildingFrame* frame);

    /// Copies the bits of the groups 0 to 32 * count - 1, a group's bit bits[number / 32] >> (number % 32) & 1, set when the
    /// renderer can draw it whole: its lists, its materials, their pictures and their programs are there. Returns the words
    /// written, at most WXL_GX_BUILDING_READY_WORDS; 0 while not Available. After a Gone, a Clear, or a group or its building
    /// made again under its number, the bit reads 0 at once, and 1 only when the new group is ready: never for what the old one
    /// was. A group with a part that no program draws never gets its bit.
    uint32_t(__cdecl* Ready)(uint32_t* bits, uint32_t count);

    /// Why the last call that answered WXL_GX_BUILDING_INVALID did, on this thread; "" when none did.
    const char*(__cdecl* LastError)(void);
} WXL_GxBuildingApi;

#ifdef __cplusplus
}
#endif

// The layouts, for 4-byte pointers and for 8-byte ones: a caller and a renderer built apart agree on them.
#if defined(__cplusplus)
#define WXL_GX_BUILDING_LAYOUT(what) static_assert(what, "wxl.gxbuilding: " #what)
#else
#define WXL_GX_BUILDING_LAYOUT(what) _Static_assert(what, "wxl.gxbuilding: " #what)
#endif
#define WXL_GX_BUILDING_SIZE(x86, x64) (sizeof(void*) == 4 ? (x86) : (x64))
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingMaterial) == WXL_GX_BUILDING_SIZE(56, 96));
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingAmbient) == 8);
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuilding) == WXL_GX_BUILDING_SIZE(44, 56));
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingBatch) == 16);
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingGroup) == WXL_GX_BUILDING_SIZE(104, 152));
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingPlace) == 80);
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingLight) == WXL_GX_BUILDING_SIZE(72, 80));
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingVisible) == 12);
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingGlow) == 12);
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingFrame) == WXL_GX_BUILDING_SIZE(72, 88));
WXL_GX_BUILDING_LAYOUT(sizeof(WXL_GxBuildingApi) == WXL_GX_BUILDING_SIZE(60, 112));
#undef WXL_GX_BUILDING_SIZE
#undef WXL_GX_BUILDING_LAYOUT

#endif // WXL_GX_BUILDING_API_H
