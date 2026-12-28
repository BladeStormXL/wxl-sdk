// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.characters service: the list of characters of a realm as it changes, its order and its length, what the server answers to
// a creation, a deletion and a change of a character, the look and the name of a new one.
//
// A 64-bit client that tells these publishes it through the core. ON A 32-BIT CLIENT, and on a 64-bit one that does not, there is no
// such service: GetInterface answers null.
//
// "The list" is what GetNumCharacters and GetCharacterInfo of the scripts answer. FOLLOW A CHARACTER BY ITS GUID ALONE: its place
// changes with the order, and with each list. The scripts give no GUID and choose by place, so look for the place of the GUID in the
// list last SHOWN when you call one of their functions.
//
// SEVERAL EXTENSIONS
//   The list and the answers go to every function given, in the order they were given. A fault in one stops its extension, a script
//   error in one ends there with a line in the log; the others are told all the same.
//   The order: the last one set holds, whole. It stays when its extension ends.
//   The limit: the largest that any extension asked holds. It stays when that extension ends: a shorter one would refuse the list of
//   a player who has more characters.
//   The look of a creation: the last one set holds, whole, until its extension takes it back or ends.

#pragma once

#include "wxl/abi/Common.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_CHARACTERS_API_NAME    "wxl.characters"
#define WXL_CHARACTERS_API_VERSION 1

/// The states of the list. ASKED: asked of the server, the waiting box has just opened; the list in place is the one of before, or
/// empty after GetCharacterListUpdate.
#define WXL_CHARACTERS_ASKED 1u
/// The new list, in its order, before UPDATE_SELECTED_CHARACTER and CHARACTER_LIST_UPDATE. No character is selected yet: select none.
#define WXL_CHARACTERS_ARRIVED 2u
/// The request ended without a list; `code` says why. The list in place as for ASKED.
#define WXL_CHARACTERS_FAILED 3u
/// One character has another name, look, race or flag. The order is the same.
#define WXL_CHARACTERS_CHANGED 4u
/// There is no list: a login to a realm has ended, or the player cancelled. Told once until a list is asked for or arrives.
#define WXL_CHARACTERS_EMPTIED 5u
/// After the events of an arrival, one character being selected: the moment to select another.
#define WXL_CHARACTERS_SHOWN 6u

/// The most characters of a list and of an order, and the stock limit of a list.
#define WXL_CHARACTERS_MAX   255u
#define WXL_CHARACTERS_STOCK 10u

/// Codes of a FAILED list, among others of the client.
#define WXL_CHARACTERS_CANCELLED     2
#define WXL_CHARACTERS_DISCONNECTED  3
#define WXL_CHARACTERS_NOT_CONNECTED 4
/// Damaged, or longer than the limit.
#define WXL_CHARACTERS_WRONG_LIST 45

typedef struct WXL_Character
{
    uint32_t    structSize;
    uint32_t    map;
    uint64_t    guid;
    const char* name;
    uint32_t    zone;
    uint32_t    guild;
    uint32_t    flags;     ///< the server's, with what a new name or its declined forms changed since
    uint32_t    customize; ///< the server's: the changes of look, race and faction that wait; none once one is done
    uint8_t     race, classId, sex, level;
    uint8_t     firstLogin;  ///< 1: never entered the world
    uint8_t     look[5];     ///< skin, face, hair style, hair colour, facial hair
    uint8_t     reserved[6]; ///< 0
} WXL_Character;

/// All it holds is valid during the call only.
typedef struct WXL_CharacterList
{
    uint32_t             structSize;
    uint32_t             state;                      ///< WXL_CHARACTERS_*
    const WXL_Character* characters;                 ///< ARRIVED, CHANGED and SHOWN: entry i is GetCharacterInfo(i + 1); else null
    uint32_t             count;                      ///< 0 without `characters`
    uint32_t             characterSize;              ///< bytes from one character to the next: use it, not sizeof
    int32_t              code;                       ///< of FAILED; else 0
    uint32_t             region, battlegroup, realm; ///< the realm's numbers, 0 when the login server gave none; in every state
    const char*          account;                    ///< in upper case, as its folder in WTF\Account; "" before a login; in every state
} WXL_CharacterList;

typedef void(__cdecl* WXL_CharacterListFn)(void* user, const WXL_CharacterList* list);

/// What was asked, and how it ended.
#define WXL_CHARACTER_CREATION      1u
#define WXL_CHARACTER_DELETION      2u
#define WXL_CHARACTER_CUSTOMIZATION 3u
#define WXL_CHARACTER_RACE          4u
#define WXL_CHARACTER_FACTION       5u

/// By the server; the waiting box has just closed.
#define WXL_CHARACTER_REFUSED 0u
/// By the server, before the client does anything of it: the box, the selection, the next screen, the new request of the list after a
/// deletion, the changed entry after a customization. The list that comes back from the server is what is true.
#define WXL_CHARACTER_DONE 1u
/// Cancelled, disconnected, never sent, or another request took its place. The client shows what it always shows. With a `code` that is
/// not -1 the server had answered: a character may be there, or gone, all the same.
#define WXL_CHARACTER_ENDED 2u

/// All it holds is valid during the call only.
typedef struct WXL_CharacterAnswer
{
    uint32_t    structSize;
    uint32_t    what;   ///< WXL_CHARACTER_CREATION to _FACTION
    uint64_t    guid;   ///< 0 for a creation: the server gives none
    const char* token;  ///< REFUSED: the global that holds the text of the stock box, null when that text has no name; else null
    int32_t     code;   ///< the server's; -1 when it gave none
    uint32_t    result; ///< WXL_CHARACTER_REFUSED, _DONE or _ENDED
} WXL_CharacterAnswer;

/// Nonzero: this extension shows the refusal. It counts for REFUSED alone.
typedef int(__cdecl* WXL_CharacterAnswerFn)(void* user, const WXL_CharacterAnswer* answer);

/// What CheckName gives for a good name.
#define WXL_CHARACTER_NAME_GOOD 87u

/// Main thread only: elsewhere, or from an extension that is disabled, WXL_E_DENIED. Members are only ever added at the end: read
/// `structSize` before one that comes after CheckName. The functions given here run as the client's own code, with no taint in place,
/// so never do in one what the client refused to a script. A script error that leaves one is a line in the log.
typedef struct WXL_CharactersApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Calls `fn` at each state of the list from now on. Each call adds one; an extension's own go when it ends.
    /// WXL_OK, or WXL_E_INVALID_ARGUMENT for a null one.
    ///
    /// One request gives ASKED, then ARRIVED and SHOWN, or FAILED, also when the player cancels or the connection is lost after the
    /// server has answered. A cancel gives FAILED, then EMPTIED. ARRIVED, CHANGED and EMPTIED come before the script events of that
    /// change. A request whose place another request of these screens took is not told further, and entering the world or a reload of
    /// the screens ends the list without a call. When a script asks again from an event of an arrival, ASKED comes before SHOWN, and
    /// SHOWN then has no character.
    ///
    /// Two states are never told one inside the other: what a function causes, by asking for the list again, is told to all once all have
    /// heard the state before. By then the scripts' list may already be that of the later state, so read `list`, not the scripts. Do not
    /// ask at ASKED, nor at FAILED, which comes back at once while the client is not connected: do it from a later frame. Of what
    /// one call sets off, eight states at most are told, and a line in the log says so.
    ///
    /// While a function is there the event CHARACTER_LIST_UPDATE has one argument, the number of characters; else none, as stock.
    int(__cdecl* OnList)(WXL_CharacterListFn fn, void* user);

    /// These characters first, in this order; the others after them, in the server's order, so a new one comes last. A `count` of 0
    /// gives the server's order back. Copied. A GUID given twice counts at its first place; one the list does not hold does nothing.
    /// WXL_OK; WXL_E_INVALID_ARGUMENT, with nothing changed: a null array with a count, or more than WXL_CHARACTERS_MAX.
    ///
    /// It holds from the next answer of the server, that of a request that runs included: set it at ASKED at the latest. The list in
    /// place does not move. To see it at once ask for the list (GetCharacterListUpdate), but never while a dialog is open for a
    /// deletion or a new name: it holds a place, which would then be another character's.
    ///
    /// The client remembers the character last played as a place in this order (lastCharacterIndex), on disk too, but not the order
    /// itself. So set the same one at each start and do not take it back at your end; and from this call to the next list SHOWN, do not
    /// select by that number.
    int(__cdecl* SetOrder)(const uint64_t* guids, uint32_t count);

    /// The most characters this extension wants a list to hold, WXL_CHARACTERS_STOCK to WXL_CHARACTERS_MAX. A longer list is refused
    /// whole: FAILED. It counts from the next list that arrives. The stock selection screen shows the first ten.
    /// WXL_OK, or WXL_E_INVALID_ARGUMENT for another number.
    int(__cdecl* SetLimit)(uint32_t most);

    /// Calls `fn` at the end of each creation, deletion, customization and change of race or faction asked from now on. Each call adds
    /// one; an extension's own go when it ends. WXL_OK, or WXL_E_INVALID_ARGUMENT for a null one.
    ///
    /// REFUSED: the stock box stays closed when one function answers nonzero, and opens when none does. Every function is told all
    /// the same, so two extensions that show refusals both show this one. A new name, the list, the login and the realms are not told
    /// here and keep their stock boxes.
    ///
    /// Each request is told once, but for one case: the client applies the answer of a customization or of a change of race or faction
    /// that the player cancelled or left, so REFUSED or DONE may come after its ENDED, until the player enters the world. The server
    /// does not say which request it answers: the answer of a cancelled creation is taken for that of one that waits, by the client too.
    ///
    /// START NOTHING FROM A FUNCTION, do it from a later frame: a creation, a deletion, a new name, declined names, a customization, a
    /// change of race or faction and entering the world are not made inside one, with a line in the client's log. It may ask for the
    /// list; the end of another request and a state of the list may then be told before this answer is told to the next extension.
    int(__cdecl* OnAnswer)(WXL_CharacterAnswerFn fn, void* user);

    /// Replaces bytes of the look in every creation from now on. `look`: five bytes in the order of WXL_Character::look; bit i of
    /// `mask` replaces byte i, the others stay the stock creation's. A `mask` of 0 takes back what this extension set, and leaves
    /// what another one did. WXL_OK; WXL_E_INVALID_ARGUMENT, with nothing changed: a null `look` with a mask, a bit above the fifth.
    ///
    /// It stays after a creation, refused or not, so that the player can try another name: take it back when the creation screen
    /// closes. The message to the server keeps its form. The function of WXL_NetApi for a creation is called first, and may
    /// call this. A customization is not changed.
    ///
    /// NOBODY CHECKS THESE BYTES HERE, and a server that does not either saves them and shows them to every player: send only what the
    /// 3.3.5 tables have for that race and sex, since another player's client may know no more.
    int(__cdecl* SetCreationLook)(const uint8_t* look, uint32_t mask);

    /// What the client says of a name, by the check it makes before a creation; nothing is sent, and whether the name is taken only a
    /// creation says. `code`: WXL_CHARACTER_NAME_GOOD, else the code of what is wrong; `token`: the global that holds its text, which
    /// stays valid until the client closes. Either may be null. WXL_OK; WXL_E_INVALID_ARGUMENT: a null name; WXL_E_NOT_FOUND, with
    /// nothing written: before the first login to a realm, which loads the rules. They stay those of the last realm joined.
    int(__cdecl* CheckName)(const char* name, uint32_t* code, const char** token);

    // ---- added later: read `structSize` before this one. The table ends before it on a client that has it not. ----

    /// Ends the login and all that came of it, and shows the login screen: the connection to the login server, being made or made, the one
    /// to the realm, being joined, in its queue or joined, and what was asked of either. For a player who wants another account or another
    /// server; the cancel of the waiting box while a realm is joined goes to the list of realms, this does not.
    ///
    /// WXL_OK: done when the call returns, and a login may begin in the next line. Scripts and the functions of this table run inside it:
    /// CLOSE_STATUS_DIALOG, SET_GLUE_SCREEN unless the login screen is there, FAILED with WXL_CHARACTERS_CANCELLED for a list that was
    /// asked, EMPTIED for a list, ENDED for a request. What those begin or ask for is ended too, but for a login begun at
    /// SET_GLUE_SCREEN. There is no DISCONNECTED_FROM_SERVER and no box, and what the scripts opened themselves, as the list of realms,
    /// is theirs to hide.
    ///
    /// ASKED IN THE MIDDLE OF THE CLIENT'S WORK it answers WXL_OK as well, and is done at the start of the next frame: from the handler of
    /// an event of the scripts, a function of this table, the handler of a message of the server, a load of the login interface. A login
    /// begun before that frame is ended too. When the way into the world or the download of a patch begins before it, the end is
    /// dropped and nothing tells it. OnClick and OnUpdate of a frame are no such place.
    ///
    /// A login of Battle.net may still tell its end a little later: do not begin the next one in the same line there. A server given by a
    /// name and not by a number can hold the call for some seconds, while the name is looked up.
    ///
    /// WXL_E_DENIED, with nothing changed: no login begun, in the world or on the way into it, while a patch is downloaded.
    /// WXL_E_UNSUPPORTED on a client that has it not.
    int(__cdecl* EndConnection)(void);
} WXL_CharactersApi;

#ifdef __cplusplus
}
#endif
