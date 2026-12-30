// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.spells service: the text of a spell, tools the player holds without an item, auras that put a spell in the place of
// another, and what the client does by itself in the fight of a player who shoots.
//
// A client that has them publishes it through the core. On a client that has them not, there is
// no such service: GetInterface answers null.
//
// The server decides as before: tools and the attack only take away what the client itself refuses or does.
//
// SEVERAL EXTENSIONS share the client's one of each:
//   the tools         all that the extensions ask, together.
//   the replacements  on while one extension asks for them.
//   the attack        each flag is on while one extension asks for it. A request the client refuses leaves those of the others as they were.
//   OnReplacements    each function is told, whatever the one before did. A fault in one stops its extension, a script error ends
//                     there with a line in the log.
// Each of the first three holds from one character and one load of the interface to the next. What an extension asked goes when it
// ends, at the next frame.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SPELLS_API_NAME    "wxl.spells"
#define WXL_SPELLS_API_VERSION 1

/// Room for any text of Description, its zero included.
#define WXL_SPELL_TEXT 1024u
/// The most tools of all the extensions together.
#define WXL_SPELL_MAX_TOOLS 16u

/// The fight stays with the shots or the blows the player asked for, whatever the distance.
#define WXL_ATTACK_KEEP_ASKED 1u
/// The first shot does not wait for the player to stand still.
#define WXL_ATTACK_SHOOT_MOVING 2u
/// With WXL_ATTACK_KEEP_ASKED: an attack that does not say which kind goes to the shots, at contact too.
#define WXL_ATTACK_SHOTS_FIRST 4u

/// Main thread only: elsewhere, or from an extension that is disabled, WXL_E_DENIED (Description and Replacement: 0). Members are only
/// ever added at the end: read `structSize` before one that comes after SetAttackPolicy.
typedef struct WXL_SpellsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The description of a spell, its numbers worked out for the player as they are now, as the window of a trainer shows it: ask again
    /// when the player changes. The server is asked nothing: a recipe without a description of its own, for which the trainer shows
    /// that of the item it makes, has none here.
    ///
    /// Answers the bytes written to `out` in UTF-8, the zero at the end not counted: at most size - 1, never more than
    /// WXL_SPELL_TEXT - 1, a longer text being cut between two letters. 0, `out` being empty: no such spell, no description, or no
    /// player in the world.
    uint32_t(__cdecl* Description)(uint32_t spell, char* out, uint32_t size);

    /// The caller's categories of tools, ids of TotemCategory.dbc, in place of those it asked before; a count of 0 for none. The player
    /// of this client then holds them all as if an item of each were in the bags: for a cast, the totem bar, the tooltips, the
    /// window of a craft and the scripts. A better tool stands for the lesser ones of its kind, as an item's does. The items a spell
    /// names one by one are looked for as before, and the server still refuses a cast that lacks its tool.
    ///
    /// ASK FROM THE LOGIN SCREENS ON, in an OnLoad handler of wxl.interface for instance: the client reads the categories after the start
    /// of the extensions and before the first load of the login screens, and knows none until then.
    ///
    /// With a player in the world the scripts of the action bars and of an open craft window run inside this call. A category of
    /// totems may also fill empty places of the totem bar, and send them to the server, as when such an item arrives.
    ///
    /// NEVER LET A SCRIPT DECIDE IT: it answers the same whatever code led to the call, an addon's included, and in combat.
    ///
    /// WXL_OK. WXL_E_INVALID_ARGUMENT: a null list with a count, more than WXL_SPELL_MAX_TOOLS, or an id that is no category.
    /// WXL_E_DENIED: more than WXL_SPELL_MAX_TOOLS with those of the others. What the caller asked before holds in both.
    int(__cdecl* SetHeldTools)(const uint32_t* categories, uint32_t count);

    /// Whether the caller asks that an aura the server put on the player may put a spell in the place of another: once, at the start. The
    /// client reads the auras by itself, and nobody gives it a pair: the active effects of the kinds 332, then 333. The new spell is
    /// the base points of the effect plus the sides of its die, 0 or 1; the replaced one is its misc value or, with 0 there, every
    /// spell of the aura's family that the class mask of the effect names. The player must know the replaced spell, not the new one.
    /// No passive spell replaces or is replaced. The first effect that fits counts, then what replaces the new spell in turn.
    ///
    /// The buttons of the action bars, macros included, then show the new spell, answer for it to the scripts and cast it, and so do
    /// a press in the spell book, a cast by name and the bar of the forms. A slot still holds its own spell. CastSpellByID, the
    /// picture a macro shows, and the spells of items and of the pet stay as they are. GetActionInfo answers 0 as the place in the
    /// book of a new spell the player does not know: use its fourth answer, the spell.
    ///
    /// WXL_OK, also when it changes nothing. WXL_E_DENIED, and nothing is changed: the client would have to turn them on or off while a
    /// fight holds the protected actions. Those of an extension that ended are turned off once the fight is over.
    /// The scripts of the buttons run inside this call.
    int(__cdecl* SetReplacements)(int on);

    /// The spell a press on `spell` casts now: another one, or `spell` itself, as for a number that is no spell. Ask with the spell of
    /// the book or of the slot, never with an answer: two auras may swap two spells.
    uint32_t(__cdecl* Replacement)(uint32_t spell);

    /// Calls `fn` when what replaces what may have changed with the auras or the spells the player knows, after the buttons were told. Not
    /// for a call of SetReplacements, whoever makes it. Each call adds one; an extension's own go when it ends. WXL_OK, or
    /// WXL_E_INVALID_ARGUMENT for a null one. It runs as the client's own code, with no taint in place, in combat too.
    int(__cdecl* OnReplacements)(void(__cdecl* fn)(void* user), void* user);

    /// The caller's WXL_ATTACK_ flags, in place of those it asked before; 0 for none: at the start, and again when they change. They count
    /// for a player who knows Auto Shot while the setting autoRangedCombat is on, and start no fight. Without a flag the client goes to
    /// blows at contact and back to the shots beyond, and starts to shoot when the player faces the target and neither runs nor turns.
    ///
    /// WXL_ATTACK_KEEP_ASKED: what the player asked last decides, not the distance. Auto Shot, or a spell of the ranged slot: the shots,
    /// at contact too. Attack, or a melee ability: the blows, from afar too. A right click, StartAttack, or a fight that goes on
    /// with another target: by the distance, once. A press on the same button stops the fight. A new target and the end of the fight
    /// forget it.
    /// WXL_ATTACK_SHOOT_MOVING: the client also asks for the first shot while the player moves or turns, facing the target. A server that
    /// lets nobody shoot on the move holds the shot until the player stops. It does nothing for a mounted player.
    /// WXL_ATTACK_SHOTS_FIRST, with WXL_ATTACK_KEEP_ASKED and nothing without it, whichever extension asks for that one: what goes by the
    /// distance above asks for the shots at any distance. Attack and a melee ability still ask for the blows.
    ///
    /// NEVER LET A SCRIPT DECIDE IT, as for SetHeldTools.
    ///
    /// WXL_OK. WXL_E_UNSUPPORTED: the client does not know one of the flags, as one from before WXL_ATTACK_SHOTS_FIRST: ask again
    /// without it. WXL_E_INVALID_ARGUMENT: another flag, as this one is for a core from before it. What the caller asked before holds in
    /// both.
    int(__cdecl* SetAttackPolicy)(uint32_t flags);
} WXL_SpellsApi;

#ifdef __cplusplus
}
#endif
