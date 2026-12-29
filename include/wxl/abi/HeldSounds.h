// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.held-sounds service: sounds an extension starts and holds by a number, until they end or it stops them. Their volume, their
// loop, their fades, their end.
//
// A client that has them publishes it through the core. On a client that has them not, there is no
// such service: GetInterface answers null.
//
// wxl.sound (wxl/abi/Sound.h) IS ANOTHER THING: it plays nothing, it only describes the sound kits of the client, and an extension
// publishes it. The two share neither a number nor a function: a SoundKit id is not a WXL_HeldSound, nor the number of a file.
//
// THE PLAYER IS ABOVE. A sound follows the volume of its channel, and is a part of it, never more; a channel turned off is silent. A
// sound has no place in the world: it is the same on each side.
//
// EACH ITS OWN. An extension plays, stops and is told of its own sounds; the number of another's is one that is over. They stop when
// the extension ends, by a fault or not, at the next frame, and all of them stop when the interface closes: a reload, the way from the
// login screens to the game and back.
//
// SHARED BY ALL: the client holds 32 sounds, 8 of them loops, those that fade out until they are silent included. So one extension
// holds 16 at most, 4 of them loops, and the last 4 places, the last 2 for loops, are for an extension that holds none. AND ONE MUSIC
// for everybody: the last one started, by an extension or by PlayMusic of a script, takes the place of the one before, of any
// extension. That one fades out, and its extension is told that it is over once it is silent (OnEnded). When an extension took the
// place, the number of the one before is no longer good from that moment on: it stops and changes nothing.
//
// Main thread only.

#ifndef WXL_HELD_SOUNDS_API_H
#define WXL_HELD_SOUNDS_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_HELD_SOUNDS_API_NAME    "wxl.held-sounds"
#define WXL_HELD_SOUNDS_API_VERSION 1

/// WXL_SoundPlay::channel: the volume of the player the sound follows, and the settings that turn it off. The general volume and "all
/// sound" count for each of them.
#define WXL_SOUND_CHANNEL_MASTER   0u // nothing else
#define WXL_SOUND_CHANNEL_EFFECTS  1u // the effects; voices too, which have no channel of their own
#define WXL_SOUND_CHANNEL_MUSIC    2u // the music: one at a time
#define WXL_SOUND_CHANNEL_AMBIENCE 3u // the ambience

/// WXL_SoundPlay::flags
#define WXL_SOUND_PLAY_LOOP 1u // it starts again at its end, until it is stopped

/// The most sounds one extension holds, and among them the most loops.
#define WXL_HELD_SOUNDS_OWN      16u
#define WXL_HELD_SOUND_LOOPS_OWN 4u

/// A sound held; 0 is none. A number and nothing more: it is never given to another sound.
typedef uint64_t WXL_HeldSound;

typedef struct WXL_SoundPlay
{
    uint32_t    structSize; // set by the caller: sizeof(WXL_SoundPlay)
    uint32_t    fileId;     // the data number of the file, read when `file` is null
    const char* file;       // its path, as PlaySoundFile takes it, 259 bytes at most, or its number in digits (wxl/abi/Files.h); or null
    uint32_t    channel;    // WXL_SOUND_CHANNEL_*
    uint32_t    flags;      // WXL_SOUND_PLAY_LOOP or 0
    float       volume;     // 0 to 1, cut to these
    float       fadeIn;     // seconds; 0 or less for none
} WXL_SoundPlay;

typedef struct WXL_HeldSoundsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Starts a sound; `sound` gets its number, 0 when nothing started.
    ///
    /// A loop whose channel is off is kept, silent and still, and goes on from there with the setting; it may be started so, and holds a
    /// place meanwhile. A sound that plays once is refused while its channel is off; turned off later, it goes on unheard to its end.
    /// When more sounds play than can be mixed, the loops go first and those that play once last, after the sounds of the game: one that
    /// finds no place is soon over. During a film loops stand still and nothing starts. During a cinematic of the game the music channel
    /// counts as off: a loop on it stands still, a music that plays once is refused.
    ///
    /// As long as a sound of WXL_SOUND_CHANNEL_MUSIC is held, silent or not, the zone has no music. StopMusic of a script does not stop
    /// it. The music of the login screens is another: StopGlueMusic stops it.
    ///
    /// WXL_OK. WXL_E_INVALID_ARGUMENT for a null pointer, a structSize below that of the first version, an unknown channel or flag, a
    /// number that is not finite, no file or a path that is too long. WXL_E_DENIED for the rest: no file of this name or number, a place
    /// that is not free (the music it takes the place of does not count), a channel that is off, a film, another thread, a disabled
    /// extension. A file that cannot be read is a sound that ends.
    int(__cdecl* Play)(const WXL_SoundPlay* what, WXL_HeldSound* sound);

    /// Ends a sound: at once for a `fade` of 0 or less, else in so many seconds. One that stands still, or is not read yet, ends at once.
    /// Called again during the fade, it changes its length. WXL_OK, WXL_E_INVALID_ARGUMENT for a `fade` that is not finite, or
    /// WXL_E_DENIED: a sound that is over or another's, a music that another replaced, another thread.
    int(__cdecl* Stop)(WXL_HeldSound sound, float fade);

    /// Nonzero from Play to the end, while the file is read and while the sound stands still too; 0 once it fades out or is over, and for
    /// another's.
    int(__cdecl* Playing)(WXL_HeldSound sound);

    /// WXL_SoundPlay::volume, from now on. The answers are those of Stop.
    int(__cdecl* SetVolume)(WXL_HeldSound sound, float volume);

    /// Calls `fn` for each sound of the caller that is over, once, whatever ended it: its last byte, Stop once it is silent, another
    /// music, a file that cannot be read, another audio device, the interface that closed. It is told at the start of a frame, never
    /// inside a call of this table, and may call them all: play the next one there. The number is no longer good. Each call adds a
    /// function, all are told, in the order they were added. WXL_OK; WXL_E_INVALID_ARGUMENT for a null function; WXL_E_DENIED from
    /// another thread or a disabled extension.
    int(__cdecl* OnEnded)(void(__cdecl* fn)(void* user, WXL_HeldSound sound), void* user);
} WXL_HeldSoundsApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_HELD_SOUNDS_API_H
