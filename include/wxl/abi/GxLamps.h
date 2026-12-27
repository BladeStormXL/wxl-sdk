// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.gxlamps service: the lamps of the world given to the renderer, the lights that stand at a place and end at a distance.
// A renderer that draws the game's GX stream itself publishes it, and lights with them what it draws with programs of its own; the
// extensions that read the files of the maps, the buildings and the models call it. Without the service, or while Available()
// answers 0, only what is drawn by the client's own programs is lit, by the client's own point lights.
//
// Words: a lamp is one light, on all sides or in a cone; a source is who has a list of lamps (the file of the map, the buildings, the
// models, the player's character); the bearer of a lamp is who carries it.
//
// How it goes: Tell gives the list of a source. It takes the place of the one the source had, and stays until the source is told
// again or the renderer's session changes. A list that is the one the renderer has already costs a comparison and is not sent, so a
// source may be told in every frame, or only when something of it is another one: then Session() says when it is to be told again.
// It is told before the ground's frame (wxl.gxground): one told after it may be seen in the next frame only.
//
// The renderer leaves out the lamps that light nothing in view and takes the WXL_GX_LAMPS_SEEN nearest to the eye of the others, all
// sources together. The caller neither chooses nor sorts, and tells no lamp twice: one that is in two lists shines twice.
//
// Several extensions may tell, each its own sources. A source is told by one of them alone.
//
// Every function is __cdecl and is called on the client's render thread (its main thread), Tell inside a frame (between the
// scene's begin and its present: WXL_GxNativeFrame::inFrame says it). A list belongs to the caller and is read during the call only.
//
// World axes are the client's: x grows to the north, y to the west, z up, in yards.
//
// The table and the structure are only ever appended to: structSize and lampBytes tell what the caller knows.

#ifndef WXL_GX_LAMPS_API_H
#define WXL_GX_LAMPS_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GX_LAMPS_API_NAME    "wxl.gxlamps"
#define WXL_GX_LAMPS_API_VERSION 1

#define WXL_GX_LAMPS_MAX_SOURCES 16u   ///< a source's number is under it
#define WXL_GX_LAMPS_MAX_LAMPS   1024u ///< of a source. One that has more tells its nearest
#define WXL_GX_LAMPS_SEEN        256u  ///< of all sources, the most that light a picture

/// No number of a lamp is further from 0 than this one.
#define WXL_GX_LAMPS_MAX_VALUE 1000000.0f

// The sources. The numbers after them are free for others.
#define WXL_GX_LAMPS_SOURCE_MAP       0u ///< the lights of the map's light file
#define WXL_GX_LAMPS_SOURCE_BUILDINGS 1u ///< those of the files of the buildings that stand in the world
#define WXL_GX_LAMPS_SOURCE_MODELS    2u ///< those of models: torches, fires
#define WXL_GX_LAMPS_SOURCE_CHARACTER 3u ///< the one the player's character carries

// WXL_GxLamp::flags
/// It shines in a cone. Without it, on all sides: the direction, the angles and the power are not read.
#define WXL_GX_LAMP_CONE 0x1u

// What the functions answer: the numbers of wxl.gxbuilding.
#define WXL_GX_LAMPS_OK           0u ///< taken
#define WXL_GX_LAMPS_UNAVAILABLE  1u ///< Available() is 0
#define WXL_GX_LAMPS_WRONG_THREAD 2u ///< not the render thread
#define WXL_GX_LAMPS_NOT_IN_FRAME 3u ///< outside a frame
#define WXL_GX_LAMPS_INVALID      4u ///< a value breaks a rule of this header: LastError() says which. Not to be sent again
#define WXL_GX_LAMPS_LATER        5u ///< no room this frame: nothing was taken, call again in the next frame

/// A lamp. Its light at a distance d is the whole colour up to `start`, falls from there, and is nothing from `end` on.
/// A list is an array of them, the caller's own size apart.
typedef struct WXL_GxLamp
{
    uint32_t flags;          ///< WXL_GX_LAMP_*
    float    place[3];       ///< world coordinates
    /// Red, green, blue in linear light, times the strength: 0 or more, and more than 1 for a strong one. A colour
    /// that is stored otherwise is brought to linear light first (to the power 2.2), its strength multiplied after.
    float    colour[3];
    float    start;          ///< yards, 0 to `end`. Along the axis for a cone, as `end`
    float    end;            ///< yards, above 0
    float    direction[3];   ///< a cone's: the way it shines, unit length, world axes
    float    innerAngle;     ///< a cone's, from its axis, in radians: the whole colour up to it. 0 to outerAngle
    float    outerAngle;     ///< a cone's, from its axis, in radians: nothing from it on. Above 0, to a quarter of a turn
    float    edgePower;      ///< a cone's: the power of the fall between the two angles, above 0; 1 falls evenly with the cosine
    /// Who carries the lamp is not lit by it: a ball around all of the bearer, its middle in world coordinates and its reach in yards.
    /// With a reach of 0 the lamp lights all there is, and the place is not read.
    float    bearerPlace[3];
    float    bearerReach;
} WXL_GxLamp;

typedef struct WXL_GxLampsApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// 1 while the renderer lights with the lamps in this session. It may change between two frames.
    uint32_t(__cdecl* Available)(void);

    /// The number of the renderer's session, never 0 while Available. Another number than before: the renderer has forgotten every
    /// list, and each caller tells its own again. Asking for it is not needed to tell. It is not the session of the other services.
    uint32_t(__cdecl* Session)(void);

    /// The lamps of @p source, a number under WXL_GX_LAMPS_MAX_SOURCES, in place of those it had: @p count of them at @p lamps,
    /// @p lampBytes apart (sizeof(WXL_GxLamp) of the caller). None with a count of 0, `lamps` may then be NULL.
    /// After any answer that is not WXL_GX_LAMPS_OK the source keeps the list it had.
    uint32_t(__cdecl* Tell)(uint32_t source, const WXL_GxLamp* lamps, uint32_t lampBytes, uint32_t count);

    /// Why the last call that answered WXL_GX_LAMPS_INVALID did, on this thread; "" when none did.
    const char*(__cdecl* LastError)(void);
} WXL_GxLampsApi;

#ifdef __cplusplus
}
#endif

// The layouts, for 4-byte pointers and for 8-byte ones: a caller and a renderer built apart agree on them.
#if defined(__cplusplus)
#define WXL_GX_LAMPS_LAYOUT(what) static_assert(what, "wxl.gxlamps: " #what)
#else
#define WXL_GX_LAMPS_LAYOUT(what) _Static_assert(what, "wxl.gxlamps: " #what)
#endif
WXL_GX_LAMPS_LAYOUT(sizeof(WXL_GxLamp) == 76);
WXL_GX_LAMPS_LAYOUT(sizeof(WXL_GxLampsApi) == (sizeof(void*) == 4 ? 24 : 40));
#undef WXL_GX_LAMPS_LAYOUT

#endif // WXL_GX_LAMPS_API_H
