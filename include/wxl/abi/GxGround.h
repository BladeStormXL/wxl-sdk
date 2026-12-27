// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.gxground service: the ground of the world given to the renderer as things that live, a map chunk told once and
// listed each frame, in place of draws. A renderer that draws the game's GX stream itself publishes it, and draws the
// ground with programs of its own; the extension that reads the terrain files calls it. Without the service, or while
// Available() answers 0, the ground is drawn by the client's draws alone.
//
// How it goes:
//   1. Session() tells which session of the renderer runs. When it changes, the renderer knows no chunk: every chunk is
//      told again.
//   2. ChunkMade tells a chunk once, before the first frame that lists it. ChunkGone tells it is no more, Clear that none is
//      (the map is left).
//   3. Each world frame, where the client draws its ground, the caller reads Ready, chooses which chunks the renderer draws,
//      leaves those out of the client's draws and calls Frame. The renderer draws them there, between the draws made before
//      the call and after it, and writes their depth as the client's ground does.
//
// Who decides: the renderer says which chunks it can draw (their bits), the caller which of them it does (the first
// drawCount of the frame's list). A bit once set stays set until the chunk is told gone, told again, or everything is
// forgotten: a chunk drawn by the renderer in one frame can always be drawn by it in the next.
//
// Every function is __cdecl and is called on the client's render thread (its main thread), inside a frame (between the
// scene's begin and its present: WXL_GxNativeFrame::inFrame says it). What a pointer of a structure names belongs to the
// caller and is read during the call only: the renderer keeps a copy of what it needs.
//
// World axes are the client's: x grows to the north, y to the west, z up, in yards. A map is 1024 x 1024 chunks of 100/3
// yards; row 0 is the most northern, column 0 the most western:
//     x of a chunk's north west corner = (512 - row) * 100/3,  y = (512 - column) * 100/3
//
// The table and the structures are only ever appended to: structSize, layerBytes and fogBytes tell what the caller knows.

#ifndef WXL_GX_GROUND_API_H
#define WXL_GX_GROUND_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GX_GROUND_API_NAME    "wxl.gxground"
#define WXL_GX_GROUND_API_VERSION 1

#define WXL_GX_GROUND_MAX_CHUNKS     16384u ///< a chunk's number is under it
#define WXL_GX_GROUND_READY_WORDS    512u   ///< the words that hold a bit for each number
#define WXL_GX_GROUND_ROWS           1024u  ///< the rows, and the columns, of a map
#define WXL_GX_GROUND_VERTICES       145u   ///< 9 rows of 9 corners with 8 rows of 8 centres between them
#define WXL_GX_GROUND_MAX_LAYERS     8u
#define WXL_GX_GROUND_MAX_FOGS       4u
#define WXL_GX_GROUND_MAX_NAME_BYTES 259u   ///< a texture's name, without its ending zero

// WXL_GxGroundChunk::mix: how the weights of the layers are used, one for a whole map.
#define WXL_GX_GROUND_MIX_OVER    0u ///< small weights: each layer laid over those before it with its weight
#define WXL_GX_GROUND_MIX_SUM     1u ///< big weights: parts of a sum of 255; layer 0 has what the others leave
#define WXL_GX_GROUND_MIX_HEIGHTS 2u ///< big weights, and the heights of the pictures decide where the layers meet

// WXL_GxGroundChunk::flags
/// The last row and the last column of the weights and of the baked shadow are not to be read: each takes the one before
/// it (the files of small weights whose MCNK has no flag 0x8000).
#define WXL_GX_GROUND_CHUNK_REPEAT_EDGE 0x1u

// WXL_GxGroundLayer::flags
#define WXL_GX_GROUND_LAYER_REFLECTS   0x1u ///< it reflects its surroundings through a cube map
#define WXL_GX_GROUND_LAYER_OVERBRIGHT 0x2u ///< it is drawn without the light

// WXL_GxGroundLayer::weightForm: how the weights lie in the bytes, a side of weightSide texels, rows from the north, in a
// row from the west. A byte is 0 to 255, a nibble 0 to 15, both 0: not there, the largest: whole.
#define WXL_GX_GROUND_WEIGHTS_NONE    0u ///< no weights: layer 0 (it has none), or a layer not there (0 everywhere)
#define WXL_GX_GROUND_WEIGHTS_BYTES   1u ///< a byte a texel, side * side bytes
/// A byte a texel, each row packed apart: a head byte, its low 7 bits a count; with bit 7 the next byte is that many
/// texels, without it that many bytes follow as they are. A count past the row's end is cut there, its bytes still passed.
#define WXL_GX_GROUND_WEIGHTS_PACKED  2u
#define WXL_GX_GROUND_WEIGHTS_NIBBLES 3u ///< 4 bits a texel, the low ones first, side * side / 2 bytes

// WXL_GxGroundFrame::flags
/// The ground of this map faces down (a ceiling): its triangles are seen from the other side.
#define WXL_GX_GROUND_FRAME_UPSIDE_DOWN 0x1u

// WXL_GxGroundFog::flags
/// The fog of older maps: only weight, start, end, power and the colours count.
#define WXL_GX_GROUND_FOG_OLDER 0x1u

// What the functions answer.
#define WXL_GX_GROUND_OK           0u ///< taken
#define WXL_GX_GROUND_UNAVAILABLE  1u ///< Available() is 0
#define WXL_GX_GROUND_WRONG_THREAD 2u ///< not the render thread
#define WXL_GX_GROUND_NOT_IN_FRAME 3u ///< outside a frame
#define WXL_GX_GROUND_INVALID      4u ///< a value breaks a rule of this header: LastError() says which. Not to be sent again
#define WXL_GX_GROUND_LATER        5u ///< no room this frame: nothing was taken, call again in the next frame

/// A layer of a chunk, as the tile file gives it. An array of WXL_GxGroundChunk::layerBytes apart.
typedef struct WXL_GxGroundLayer
{
    /// The path of the colour texture in the client's data, zero-terminated, as the tile names it: the case and the
    /// separators ('\\' or '/') do not count.
    const char*    colour;
    const char*    height;      ///< the same for the texture whose alpha is the height; NULL: none
    const uint8_t* weights;     ///< weightBytes bytes as they lie in the file; NULL with WEIGHTS_NONE
    uint32_t       weightBytes; ///< what is there: when it is less than the form needs, the rest of the weights is 0
    uint32_t       weightForm;  ///< WXL_GX_GROUND_WEIGHTS_*
    uint32_t       flags;       ///< WXL_GX_GROUND_LAYER_*; 0: an ordinary layer
    float          repeats;     ///< how many times the picture lies along a side of the chunk, above 0; ordinary: 8
    float          heightScale; ///< how much of its height the layer weighs with; 0: none, always so without a height
    /// Added to that. Ordinary: 1. Never 0 beside a heightScale of 0: such a layer would never show.
    float          heightOffset;
    /// How fast the layer moves, in repeats a second; 0 0: it lies still. It is added to the coordinate of the picture
    /// that grows to the south (move[0]) and to the one that grows to the east (move[1]).
    float          move[2];
} WXL_GxGroundLayer;

/// A map chunk. The first member is the size of the structure the caller filled.
typedef struct WXL_GxGroundChunk
{
    uint32_t structSize;  ///< sizeof(WXL_GxGroundChunk) of the caller
    /// What the chunk is called from now on, 0 to WXL_GX_GROUND_MAX_CHUNKS - 1. The caller keeps the numbers dense and gives
    /// one again only after ChunkGone. A number that is still in use: the chunk is replaced.
    uint32_t number;
    uint32_t row;         ///< 0 to 1023 from the north
    uint32_t column;      ///< 0 to 1023 from the west. A tile is 16 x 16 chunks from a multiple of 16 on
    uint32_t mix;         ///< WXL_GX_GROUND_MIX_*
    uint32_t flags;       ///< WXL_GX_GROUND_CHUNK_*; 0: none
    uint32_t weightSide;  ///< the side of the weights and of the baked shadow, in texels: 64, or 32, 16, 8 in a smaller tile
    uint32_t layerCount;  ///< 1 to WXL_GX_GROUND_MAX_LAYERS
    float    baseHeight;  ///< yards: added to every height
    /// The cells without ground: 8 x 8 cells of four triangles, a byte a row from the north, its bit 0 the most western
    /// cell. All 0: no hole.
    uint8_t  holes[8];
    uint32_t layerBytes;  ///< sizeof(WXL_GxGroundLayer) of the caller
    /// WXL_GX_GROUND_VERTICES of each, a row of 9 corners then a row of 8 centres and so on, from the north, in a row from
    /// the west.
    const float*   heights;     ///< yards over baseHeight
    const int8_t*  normals;     ///< x, y, z in world axes, 127 = 1
    const uint8_t* colours;     ///< blue, green, red, alpha; 127 leaves the layers as they are, 255 doubles them; NULL: 127 all
    const uint8_t* bakedShadow; ///< a bit a texel, weightSide * weightSide / 8 bytes, the low bit first; 1: in shadow; NULL: no shadow
    const WXL_GxGroundLayer* layers; ///< layerCount of them, the first the lowest
} WXL_GxGroundChunk;

/// One fog of the place. It has two mixtures, one on its plane and under it, one over it. At a height above the sea,
///     h    = clamp((height - planeHeight) * planeRange, 0, 1)
///     over = 1 - clamp(planeCurve(1 - h), 0, 1)
/// is the share of the upper mixture. A curve is the cubic c[0] t^3 + c[1] t^2 + c[2] t + c[3]. Distances are in yards from
/// the eye, colours are red, green, blue from 0 to 1 as the tables store them (not linear).
typedef struct WXL_GxGroundFog
{
    uint32_t flags;          ///< WXL_GX_GROUND_FOG_*
    float    weight;         ///< the fog's share at the place, above 0; the shares of a list need not add up to 1
    float    start;          ///< where the fog begins; neutral: 0
    float    end;            ///< where nothing is seen through it; neutral: 1000000
    float    power;          ///< an older fog alone: what is seen is the line from 1 at start to 0 at end to this power
    float    density;        ///< a yard, on the plane and under it; neutral: 0
    float    offset;         ///< added to density times distance; neutral: 0
    float    planeHeight;    ///< the world height of the plane
    float    planeRange;     ///< 1 / the thickness of the band over the plane; 0: the same fog at all heights
    /// Yards: for the distance alone, a height over or under the eye is made this much smaller, down to 0; neutral: 0.
    float    planeSlack;
    float    planeCurve[4];  ///< neutral: 0 0 1 0
    float    upperDensity;   ///< a yard, over the band; neutral: 0
    float    nearColour[3];  ///< on the plane and under it
    float    farColour[3];
    float    upperNearColour[3]; ///< over the band
    float    upperFarColour[3];
    float    colourStart;    ///< where the near colour begins to turn into the far one
    float    colourDistance; ///< over how many yards it does, above 0
    float    sunColour[3];   ///< toward the sun
    float    sunCone;        ///< the cosine of the angle to the sun where its colour begins, under 1
    float    sunStrength;    ///< 0: no colour of the sun
    float    endFar;         ///< the end fog: the distance where its curves are at t = 0
    float    endNear;        ///< and where they are at t = 1; not equal to endFar
    float    endShare;       ///< 1: no end fog, 0: the end fog alone
    float    endCurve[4];    ///< on the plane and under it
    float    upperEndCurve[4]; ///< over the band
} WXL_GxGroundFog;

/// The ground of one world frame. The first member is the size of the structure the caller filled. The camera, the
/// projection and the size of the picture are those of the world frame it is called in: the renderer has them.
typedef struct WXL_GxGroundFrame
{
    uint32_t structSize;        ///< sizeof(WXL_GxGroundFrame) of the caller
    uint32_t flags;             ///< WXL_GX_GROUND_FRAME_*; 0: none
    float    sunDirection[3];   ///< the way the sun's light travels, unit length, world axes; 0 0 0: no sun
    /// The light of the place, red, green, blue from 0 to 1 as the client's tables store it (not linear). The ambient light
    /// comes from the sky on what faces up, from the horizon on what faces a side, from the ground on what faces down. A
    /// place that has one ambient colour gives it three times.
    float    sunColour[3];
    float    skyAmbient[3];
    float    horizonAmbient[3];
    float    groundAmbient[3];
    uint32_t fogCount;          ///< 0 to WXL_GX_GROUND_MAX_FOGS; 0: the ground is drawn without fog (another pass fogs it, or none)
    uint32_t fogBytes;          ///< sizeof(WXL_GxGroundFog) of the caller
    /// The chunks in view that the renderer was told, each once. The renderer draws the first drawCount of them: their bits
    /// were set in this frame's Ready, and the caller leaves them out of the client's draws. The client draws the others.
    uint32_t visibleCount;
    uint32_t drawCount;         ///< at most visibleCount
    uint32_t untoldCount;       ///< the chunks in view that were not told yet, and are not in the list
    const WXL_GxGroundFog* fogs; ///< the strongest first: a pixel takes the colours of the first for all of them; NULL with 0
    const uint32_t* visible;     ///< visibleCount numbers; NULL with 0
} WXL_GxGroundFrame;

typedef struct WXL_GxGroundApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// 1 while the renderer draws the ground in this session. It may change between two frames.
    uint32_t(__cdecl* Available)(void);

    /// The number of the renderer's session, never 0 while Available. Another number than before: the renderer has forgotten
    /// every chunk, whatever was told; all are to be told again.
    uint32_t(__cdecl* Session)(void);

    /// Every chunk is gone. Cheaper than a ChunkGone each.
    uint32_t(__cdecl* Clear)(void);

    /// A chunk to draw from now on.
    uint32_t(__cdecl* ChunkMade)(const WXL_GxGroundChunk* chunk);

    /// The chunk of this number is no more. OK for a number not in use.
    uint32_t(__cdecl* ChunkGone)(uint32_t number);

    /// The world's ground at this point of the frame. Each call draws its own list; none: no ground of the renderer's.
    uint32_t(__cdecl* Frame)(const WXL_GxGroundFrame* frame);

    /// Copies the bits of the numbers 0 to 32 * count - 1, a chunk's bit bits[number / 32] >> (number % 32) & 1, set when the
    /// renderer can draw it whole: its pictures, its programs and its blocks are there. Returns the words written, at most
    /// WXL_GX_GROUND_READY_WORDS; 0 while not Available. After ChunkGone, Clear or a chunk made again under its number, the
    /// bit reads 0 at once, and 1 only when the new chunk is ready: never for what the old one was.
    uint32_t(__cdecl* Ready)(uint32_t* bits, uint32_t count);

    /// Why the last call that answered WXL_GX_GROUND_INVALID did, on this thread; "" when none did.
    const char*(__cdecl* LastError)(void);
} WXL_GxGroundApi;

#ifdef __cplusplus
}
#endif

// The layouts, for 4-byte pointers and for 8-byte ones: a caller and a renderer built apart agree on them.
#if defined(__cplusplus)
#define WXL_GX_GROUND_LAYOUT(what) static_assert(what, "wxl.gxground: " #what)
#else
#define WXL_GX_GROUND_LAYOUT(what) _Static_assert(what, "wxl.gxground: " #what)
#endif
#define WXL_GX_GROUND_SIZE(x86, x64) (sizeof(void*) == 4 ? (x86) : (x64))
WXL_GX_GROUND_LAYOUT(sizeof(WXL_GxGroundLayer) == WXL_GX_GROUND_SIZE(44, 56));
WXL_GX_GROUND_LAYOUT(sizeof(WXL_GxGroundChunk) == WXL_GX_GROUND_SIZE(68, 88));
WXL_GX_GROUND_LAYOUT(sizeof(WXL_GxGroundFog) == 180);
WXL_GX_GROUND_LAYOUT(sizeof(WXL_GxGroundFrame) == WXL_GX_GROUND_SIZE(96, 104));
WXL_GX_GROUND_LAYOUT(sizeof(WXL_GxGroundApi) == WXL_GX_GROUND_SIZE(40, 72));
#undef WXL_GX_GROUND_SIZE
#undef WXL_GX_GROUND_LAYOUT

#endif // WXL_GX_GROUND_API_H
