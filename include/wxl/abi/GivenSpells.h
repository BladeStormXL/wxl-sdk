// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.given-spells service: whole spells that an extension gives the client, in the place of those of Spell.dbc or beside them.
//
// A client that takes them publishes it through the core. On a client that does not, there is no such service: GetInterface answers
// null, and the spells are those of Spell.dbc.
//
// WHEN. Once, on the main thread, when the client has read all its tables and before anything asks for a spell: ask to be called with
// OnGive as the extension starts, and call Give from inside that call. wxl.dbc and wxl.files answer in it. There is no script state yet.
//
// SEVERAL EXTENSIONS are called one after the other, in the order in which they asked. Of two spells of one number the first one given is
// taken. One that ended is not called, and a fault in one stops that extension: what it gave before stays, and the others are called.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GIVEN_SPELLS_API_NAME    "wxl.given-spells"
#define WXL_GIVEN_SPELLS_API_VERSION 1

/// WXL_GivenSpellEffect::has: the three members of the radius are read. Without it the effect has no radius.
#define WXL_GIVEN_EFFECT_RADIUS 1u

/// WXL_GivenSpell::has. Without its flag the spell has none, and the members are not read.
#define WXL_GIVEN_SPELL_CAST_TIME 1u ///< without it: at once
#define WXL_GIVEN_SPELL_DURATION  2u
#define WXL_GIVEN_SPELL_RANGE     4u ///< without it: on the caster

/// The highest number of a spell.
#define WXL_GIVEN_SPELL_ID_MOST 0xFFFFFFu

/// THE TWO STRUCTS. A member means what the column of Spell.dbc means, and holds the numbers of the 3.3.5 client: its kinds of effects,
/// auras, targets and powers, its flags. Four things are given by value where the file has the number of a row of another table: the
/// cast time, the duration, the range, and the radius of an effect.
///
/// Set all of a struct to 0 first, then what the spell has. 0 is "none" everywhere, but for `equippedItemClass`, where it is -1.
///
/// `structSize` is the sizeof of yours, the same in all the elements of one array: it is also the step from one to the next. Members are
/// only ever added at the end.

/// One effect of a spell.
typedef struct WXL_GivenSpellEffect
{
    uint32_t structSize; ///< sizeof(WXL_GivenSpellEffect)
    uint32_t index;      ///< its place in the spell, from 0, each once. The client takes 0 to 2
    uint32_t has;        ///< WXL_GIVEN_EFFECT_ flags

    int32_t effect; ///< what it does; 0: nothing
    int32_t aura;   ///< what its aura does, for an effect that puts one on

    /// The amount goes from basePoints + 1 to basePoints + dieSides, and grows by pointsPerLevel.
    int32_t basePoints;
    int32_t dieSides;
    float   pointsPerLevel;
    float   pointsPerCombo;   ///< more for each combo point
    float   bonusCoefficient; ///< the share of the spell power

    int32_t targetA;
    int32_t targetB;
    float   radius; ///< in yards
    float   radiusPerLevel;
    float   radiusMost;
    int32_t chainTargets;
    float   chainAmplitude; ///< what each next target of a chain gets of the one before; the texts show it too

    int32_t  auraPeriod; ///< in milliseconds, of a periodic aura
    float    amplitude;  ///< what the amount is multiplied by for some kinds, as the health of a leech
    int32_t  mechanic;
    int32_t  miscValue;
    int32_t  miscValueB;
    int32_t  item;         ///< the item it makes or needs
    int32_t  triggerSpell; ///< the spell it casts or teaches
    uint32_t classMask[4]; ///< the spells of the class it changes, against WXL_GivenSpell::classMask; the fourth word is 0 for the client
} WXL_GivenSpellEffect;

/// One spell, whole.
typedef struct WXL_GivenSpell
{
    uint32_t structSize; ///< sizeof(WXL_GivenSpell)
    int32_t  id;         ///< 1 to WXL_GIVEN_SPELL_ID_MOST

    /// In the language of the client (WXL_Api::Language), UTF-8, zero at the end. Null is the empty text.
    const char* name;
    const char* subtext; ///< the line under the name: "Rank 2"
    const char* description;
    const char* auraDescription;

    const WXL_GivenSpellEffect* effects;     ///< in any order; null for none
    uint32_t                    effectCount; ///< 0 to 3 for the client
    uint32_t                    has;         ///< WXL_GIVEN_SPELL_ flags

    // What it is.
    uint32_t schoolMask;
    int32_t  category; ///< SpellCategory
    int32_t  dispelType;
    int32_t  mechanic;
    int32_t  defenseType;
    int32_t  preventionType;
    uint32_t attributes[8]; ///< Attributes, then AttributesEx, ExB to ExG
    int32_t  classSet;      ///< the class whose modifiers count
    uint32_t classMask[4];  ///< the fourth word is 0 for the client
    int32_t  difficulty;    ///< SpellDifficulty

    // Its times, in milliseconds. The levels are those above baseLevel.
    int32_t castTime;
    int32_t castTimePerLevel;
    int32_t castTimeLeast;
    int32_t duration; ///< -1, with durationMost -1: until it is taken off
    int32_t durationPerLevel;
    int32_t durationMost;
    int32_t recoveryTime;
    int32_t categoryRecoveryTime;
    int32_t startRecoveryCategory; ///< 133: the global cooldown
    int32_t startRecoveryTime;

    // Its range, in yards: on an enemy, and on a friend.
    float    rangeLeast;
    float    rangeMost;
    float    rangeLeastFriend;
    float    rangeMostFriend;
    uint32_t rangeFlags; ///< 1: melee, 2: ranged weapon
    float    speed;      ///< of its missile, in yards a second; 0: it hits at once
    int32_t  missile;    ///< SpellMissile

    // Its cost.
    int32_t powerType; ///< -2: health, 0 to 6: mana, rage, focus, energy, happiness, runes, runic power
    int32_t powerCost;
    int32_t powerCostPerLevel;
    float   powerCostPercent; ///< of the base power. Rounded to the nearest whole number, a half away from 0: 2.5 is 3
    int32_t powerPerSecond;
    int32_t powerPerSecondPerLevel;
    int32_t runeCost;     ///< SpellRuneCost
    int32_t powerDisplay; ///< PowerDisplay

    // Its levels.
    int32_t baseLevel;
    int32_t spellLevel;
    int32_t maxLevel;
    int32_t maxTargetLevel;

    // What ends it, what sets it off, how it stacks.
    uint32_t interruptFlags;
    uint32_t auraInterruptFlags;
    uint32_t channelInterruptFlags;
    uint32_t procFlags;
    int32_t  procChance;
    int32_t  procCharges;
    int32_t  stacks; ///< the most its aura takes

    // What the caster must be.
    uint32_t shapeshiftMask[2];
    uint32_t shapeshiftExclude[2];
    int32_t  casterAuraState;
    int32_t  casterAuraStateExclude;
    int32_t  casterAuraSpell;
    int32_t  casterAuraSpellExclude;
    uint32_t facingFlags;
    int32_t  spellFocus; ///< SpellFocusObject
    int32_t  areas;      ///< AreaGroup
    int32_t  minFaction;
    int32_t  minReputation;
    int32_t  requiredAuraVision;

    // What the target must be.
    uint32_t targetFlags;
    uint32_t targetCreatureTypes;
    int32_t  targetAuraState;
    int32_t  targetAuraStateExclude;
    int32_t  targetAuraSpell;
    int32_t  targetAuraSpellExclude;
    int32_t  maxTargets;

    // What it takes.
    int32_t totem[2];
    int32_t totemCategory[2]; ///< TotemCategory
    int32_t reagent[8];
    int32_t reagentCount[8];
    int32_t equippedItemClass; ///< -1: none. 0 is a class of items
    int32_t equippedItemSubclasses;
    int32_t equippedItemSlots;

    /// How it shows: the visual it has, and the one for a player who wants less blood, 0 when it is the same. Each is looked up as for a
    /// spell of Spell.dbc: the row of SpellVisual.db2 when the client uses that file and it has the number, else the one of SpellVisual.dbc.
    int32_t visual[2];
    /// A row of SpellIcon, or the number of a file when the member after it is not 0: a script is then given its digits where it had a path
    /// (wxl.files says what takes them). The active one is shown while the spell is on.
    int32_t  icon;
    uint32_t iconFile;
    int32_t  activeIcon;
    uint32_t activeIconFile;
    int32_t  priority; ///< of its visual, among the auras of a unit
    int32_t  stanceBarOrder;
    int32_t  modalNextSpell;
    int32_t  descriptionVariables; ///< SpellDescriptionVariables
} WXL_GivenSpell;

/// Main thread only. Members are only ever added at the end: read `structSize` before one that comes after Give.
typedef struct WXL_GivenSpellsApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Has `fn` called, once, when the client takes the spells: ask as the extension starts, whatever its stage. Each call adds one; an
    /// extension's own go when it ends.
    ///
    /// WXL_OK. WXL_E_INVALID_ARGUMENT: a null `fn`. WXL_E_DENIED: too late, the client has begun to read its tables, and `fn` will not be
    /// called; also off the main thread and from an extension that is disabled.
    int(__cdecl* OnGive)(void(__cdecl* fn)(void* user), void* user);

    /// Gives whole spells, from inside the call of OnGive only, in one call or in several. All is copied, texts and effects too, before it
    /// returns; the spells count once every extension was called. For its number a given spell stands in the place of the one of Spell.dbc,
    /// and none of its columns is mixed with it. A number Spell.dbc does not have is a new spell. wxl.dbc goes on giving the rows of the file.
    ///
    /// Answers how many were taken. One that is refused is left out whole, and Spell.dbc answers for its number when it has it. The client
    /// names each of the first 50 in its own log, with the reason, and counts the others:
    /// - a structSize that is not that of the first of the array; when that one is smaller than the client's struct, none is taken;
    /// - a number out of 1 to WXL_GIVEN_SPELL_ID_MOST, or already given, by another extension too;
    /// - more effects than the client takes, null `effects` with a count, an `index` it does not take or that is there twice;
    /// - a float that is no number, or infinite; a powerCostPercent beyond 1000000, or below its opposite;
    /// - a powerType that is not in the list;
    /// - a fourth word of a classMask that is not 0;
    /// - effect 0 teaches a language (39) or skins (95), with a miscValue the client has no language or no kind of skin for.
    /// Nothing else is a reason to refuse: a kind of effect or of aura the client does not know is taken, and does nothing.
    ///
    /// 0 at any other moment, for a null `spells`, off the main thread, and from an extension that is disabled.
    ///
    /// The client reads the array itself: a pointer in it to where nothing can be read ends the client, not the extension alone.
    uint32_t(__cdecl* Give)(const WXL_GivenSpell* spells, uint32_t count);
} WXL_GivenSpellsApi;

#ifdef __cplusplus
}
#endif
