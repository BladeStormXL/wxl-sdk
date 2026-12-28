// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.amounts service: the numbers the client shows by itself, multiplied by a factor for each kind of number, and the two texts
// whose numbers no factor can reach: the names of enchantments, and the points of the effects in the texts of spells.
//
// A 64-bit client that has them publishes it through the core. ON A 32-BIT CLIENT, and on a 64-bit one that has them not, there is
// no such service: GetInterface answers null.
//
// The service says what the client multiplies and what it asks. Which kinds are multiplied, by how much and when is the extension's.
//
// ONE EXTENSION AT A TIME holds each of the three, the factors, the names of enchantments and the points of effects: a product of two
// factors, or a number changed twice, would be neither one's. While one holds it, another that asks gets WXL_E_DENIED, and the log
// names both. Null gives it up, at once, and changes nothing from one that does not hold it. The end of an extension gives up all it
// holds, and the client is told at the next frame.
//
// ONLY WHAT IS SHOWN CHANGES. The client counts and compares with the real numbers, and so do the functions of the scripts that read
// units and items (UnitHealth, UnitStat, GetItemStats) and the combat log written on the disk: an interface that shows what those
// answer multiplies it by itself. Nothing on the screen is written anew by a change: refresh the bars and the tooltips.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_AMOUNTS_API_NAME    "wxl.amounts"
#define WXL_AMOUNTS_API_VERSION 1

/// The kinds of numbers. Energy, rage, runic power, honor, reputation and percentages have none: they are always real.
#define WXL_AMOUNT_DAMAGE        0u  ///< a blow, and what of it was resisted, blocked or too much
#define WXL_AMOUNT_HEALING       1u  ///< a heal, and what of it was too much
#define WXL_AMOUNT_ABSORB        2u  ///< what was absorbed of a blow or of a heal
#define WXL_AMOUNT_THREAT        3u  ///< the client writes none by itself
#define WXL_AMOUNT_WEAPON_DAMAGE 4u  ///< the damage per second too
#define WXL_AMOUNT_STAT          5u
#define WXL_AMOUNT_RATING        6u
#define WXL_AMOUNT_ATTACK_POWER  7u
#define WXL_AMOUNT_SPELL_POWER   8u
#define WXL_AMOUNT_ARMOR         9u
#define WXL_AMOUNT_BLOCK         10u ///< the block value of an item
#define WXL_AMOUNT_RESISTANCE    11u
#define WXL_AMOUNT_HEALTH        12u
#define WXL_AMOUNT_MANA          13u
#define WXL_AMOUNT_KINDS         14u ///< how many there are

/// The most a factor may be; it is above 0.
#define WXL_AMOUNT_FACTOR_MOST 1e9

/// WXL_AmountFactors::flags. They change only the numbers whose factor is not 1.
#define WXL_AMOUNTS_SHORT   1u ///< over the heads: "1.2K", "12K", then M, B, T and Q, cut and not rounded
#define WXL_AMOUNTS_GROUPED 2u ///< the digits by three, with `thousands` between them

/// The most bytes of a separator, its zero not counted.
#define WXL_AMOUNTS_SEPARATOR 7u

/// WXL_AmountsApi::Served: what this client multiplies or asks. An extension that does not mix real and multiplied numbers on the
/// screen asks for WXL_AMOUNTS_EVERY before it gives a factor:
///     if ((amounts->Served() & WXL_AMOUNTS_EVERY) == WXL_AMOUNTS_EVERY) ...
#define WXL_AMOUNTS_FIGHT        1u  ///< the events of the combat log, of the combat text and of a blow on a unit, numbers over the heads
#define WXL_AMOUNTS_SPELLS       2u  ///< the texts of the spells, wherever the client writes them, and their costs in mana
#define WXL_AMOUNTS_ITEMS        4u  ///< the tooltips of the items, the difference with what is worn, and what the lore of a beast tells
#define WXL_AMOUNTS_ENCHANTMENTS 8u  ///< SetEnchantmentText is asked
#define WXL_AMOUNTS_POINTS       16u ///< SetEffectPoints is asked: also what an aura on a unit really has, and a number a rule reduces
/// All those this header knows. A later one may know more: the value an extension was built with is what it asks for.
#define WXL_AMOUNTS_EVERY        31u

/// The factors, for the call only: all of it is copied. Members are only ever added at the end.
typedef struct WXL_AmountFactors
{
    uint32_t      structSize; ///< sizeof(WXL_AmountFactors)
    uint32_t      flags;      ///< WXL_AMOUNTS_SHORT, WXL_AMOUNTS_GROUPED, both or 0
    const double* factors;    ///< one for each kind, in the order of WXL_AMOUNT_*; above 0, at most WXL_AMOUNT_FACTOR_MOST
    uint32_t      count;      ///< of `factors`: a kind past it has the factor 1, a factor past WXL_AMOUNT_KINDS is not read
    uint32_t      reserved;   ///< 0, and refused otherwise
    const char*   thousands;  ///< 1 to WXL_AMOUNTS_SEPARATOR bytes, UTF-8; null for ","
    const char*   decimal;    ///< the same; null for "."
} WXL_AmountFactors;

/// WXL_EffectPoints::stage.
#define WXL_POINTS_READ     0u ///< the points of one effect, before the stacks of an aura
#define WXL_POINTS_FINISHED 1u ///< a number about to be written

/// What the function of SetEffectPoints answers.
#define WXL_POINTS_KEPT    0 ///< the numbers stay as they came, whatever was written in the structure
#define WXL_POINTS_CHANGED 1 ///< `lowest` and `highest` are changed; the stacks still multiply them
#define WXL_POINTS_STACKED 2 ///< they are changed, and hold the stacks already. The same as CHANGED for a finished number

#define WXL_POINTS_NO_SLOT 0xFFFFFFFFu

/// What a number of the text of a spell is made of.
typedef struct WXL_EffectPoints
{
    uint32_t structSize; ///< sizeof(WXL_EffectPoints) of the core
    uint32_t spell;      ///< the one whose effect is read: the one the text names with "$12345s1", not the one of the text
    uint32_t stage;      ///< WXL_POINTS_READ or WXL_POINTS_FINISHED
    uint32_t effect;     ///< 0 to 2; the first of `effects`
    uint32_t effects;    ///< those the number reads, a bit each: 1, 2 and 4
    uint32_t stacks;     ///< of the aura shown; 1 elsewhere
    uint32_t pet;        ///< 1 for a spell of the pet
    uint32_t slot;       ///< of the aura on `unit`, as SMSG_AURA_UPDATE counts them; WXL_POINTS_NO_SLOT for all but the tooltip of an aura
    uint64_t unit;       ///< the guid of who has the aura; 0 with WXL_POINTS_NO_SLOT
    float    lowest;     ///< the function's to change, with `highest` and nothing else. The same number twice where there is only one
    float    highest;
} WXL_EffectPoints;

/// Main thread only, but for Served: elsewhere, from an extension that is disabled, or from inside a function the client asks while it
/// writes a tooltip, WXL_E_DENIED; so too while another extension holds what is asked. Members are only ever added at the end: read
/// `structSize` before one that comes after SetEffectPoints.
typedef struct WXL_AmountsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The parts this client serves, WXL_AMOUNTS_* together. It is the same from the first extension's start to the last one's end,
    /// where it is 0. On any thread.
    uint32_t(__cdecl* Served)(void);

    /// From now on the client shows each number multiplied by the factor of its kind, in place of what the caller gave before. Null, or
    /// factors that are all 1, are the real numbers; null gives the factors up too. They stay from one character and one load of the
    /// interface to the next.
    ///
    /// THE FIGHT. COMBAT_LOG_EVENT, COMBAT_LOG_EVENT_UNFILTERED, CombatLogGetCurrentEntry, COMBAT_TEXT_UPDATE and UNIT_COMBAT carry the
    /// product as it is, not rounded and with no upper limit: a "%d" of a script cuts its decimals and holds 2147483647 at most. An
    /// amount of power is mana when its kind is 0, and real otherwise. An overkill of -1, which says none, stays -1. The log of a
    /// building that is hit is multiplied, the number over it is real.
    ///
    /// THE SPELLS. The kind of a number is that of the effect it reads, from a list of the client: an effect that is not in it, a number
    /// that reads none ("0.3 x attack power") and a percentage stay real. A number worked out from several effects is multiplied as a
    /// whole when their factors are the same, and is real otherwise. A plural is that of the real number. One decimal at most is
    /// written, with `decimal`, where the client writes some.
    ///
    /// THE ITEMS. Damage, armor, block, stats and resistances. A stat has the kind of its number: 0 and 43 mana, 1 and 46 health, 3 to 7
    /// stat, 12 to 37 and 44 rating, 38 to 40 attack power, 41, 42 and 45 spell power, 47 resistance, 48 block; another is real. The
    /// attack power a weapon gives to the forms of a druid is whole(dps x 14) - 767, never below 0, as soon as attack power has a
    /// factor. The name of an enchantment is a text with numbers in it, and stays: see SetEnchantmentText.
    ///
    /// WXL_OK. WXL_E_INVALID_ARGUMENT with nothing changed: a structSize too small, an unknown flag, a `reserved` that is not 0, null
    /// `factors` with a `count`, a factor that is not a number or out of its bounds, a separator that is empty or too long.
    int(__cdecl* SetFactors)(const WXL_AmountFactors* factors);

    /// From now on `fn` may write the name of an enchantment in the tooltips of the items: those an item has, the bonus of its sockets and
    /// what a gem gives. Null gives it up.
    ///   name    that of the data, for the call only
    ///   value   the number the client puts in the place of a "$i" of it, 0 for a bonus and for a gem. It is real. The other numbers are
    ///           in the text; the effects of the enchantment are in its row (wxl.dbc)
    ///   out     where the whole name goes, UTF-8 with its zero, `size` bytes, 1024 or more. It comes in empty, and the core ends it
    /// `fn` answers nonzero for the name in `out`; 0, or an empty text, for what the client writes by itself. The client puts "Socket
    /// Bonus", the time left or the charges around it.
    ///
    /// THE TOOLTIP IS HALF WRITTEN: `fn` answers from what the extension keeps, and calls nothing of the client. Until it returns every
    /// service refuses as from another thread, but for wxl.dbc, wxl.progress, a table of wxl.ecs opened before, Get and Visit of
    /// wxl.settings, Served and FirstOpcode of wxl.net. FunctionDrop and ObjectRelease of wxl.script let go at the next frame. Emit no
    /// event there: the extensions that hear it are refused too. It must return. The same holds below.
    ///
    /// WXL_OK, or WXL_E_UNSUPPORTED on a client that does not ask (WXL_AMOUNTS_ENCHANTMENTS).
    int(__cdecl* SetEnchantmentText)(
        int(__cdecl* fn)(void* user, uint32_t enchantment, const char* name, int32_t value, char* out, uint32_t size), void* user);

    /// From now on `fn` may change the numbers that a text of a spell takes from its effects, wherever the client writes one: what an aura
    /// really has, a heal a rule reduces. Null gives it up. It is asked twice, and answers one of WXL_POINTS_KEPT, _CHANGED and
    /// _STACKED; anything else is KEPT.
    ///
    /// WXL_POINTS_READ, for each effect as it is read: a $s, $m or $o, and each $m of a ${...}. The points come with their sign, and a $o
    /// is not yet multiplied by the ticks.
    ///
    /// WXL_POINTS_FINISHED, for the number a $s, $m, $o, ${...} or $<...> is about to write: without its sign for the first three, the
    /// stacks, the ticks and the sum done. A ${...} that reads no effect is not asked. One that reads the effects of several spells is
    /// asked for the first it reads, and `effects` holds those of that one. Of a ${...} and of a $<...> `lowest` alone is written, of a
    /// $m `lowest`, of a $M `highest`.
    ///
    /// The numbers are real, percentages too: the factors come after. One that is changed is written with a decimal when it is not whole,
    /// but for a ${...} changed only by what it reads. An answer with a number that is none, or past 1e9 either way, counts as KEPT.
    ///
    /// Only texts change: what the client works out with the same points, for a trainer, a lock or a craft, does not. An aura of a member
    /// of the group who is out of sight has no slot.
    ///
    /// WXL_OK, or WXL_E_UNSUPPORTED on a client that does not ask (WXL_AMOUNTS_POINTS).
    int(__cdecl* SetEffectPoints)(int(__cdecl* fn)(void* user, WXL_EffectPoints* points), void* user);
} WXL_AmountsApi;

#ifdef __cplusplus
}
#endif
