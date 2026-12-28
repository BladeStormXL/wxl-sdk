// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.script service: script functions whose result is described and not pushed, objects with methods given to
// the scripts, the widgets of the interface as handles, and script functions kept to be called later. The same table
// in a 32-bit and a 64-bit core.

#ifndef WXL_SCRIPT_API_H
#define WXL_SCRIPT_API_H

#include <stdint.h>

#include "wxl/abi/LuaValues.h"
#include "wxl/abi/Plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SCRIPT_API_NAME    "wxl.script"
#define WXL_SCRIPT_API_VERSION 1

/// The longest name of a function or of an object type, in characters.
#define WXL_SCRIPT_MAX_NAME 127

/// The type of a WXL_ScriptValue that is a widget; the others are Lua's: 0 nil, 1 boolean, 3 number, 4 string.
#define WXL_SCRIPT_WIDGET 100

/// The type of a WXL_ScriptValue that is an object of a type made with ObjectType.
#define WXL_SCRIPT_OBJECT 101

/// The type of a WXL_ScriptValue that is a table: `bytes` is the address of a list of WXL_LuaValue, `size` how many.
/// The list is exactly one value, as PushValue of wxl.lua-values takes it; one that ReadValue answered will do. A core
/// serves it when its table holds GlobalText; one from before passes nil in its place.
#define WXL_SCRIPT_TABLE 102

/// An object an extension gave to the scripts, of a type made with ObjectType; 0 is none. A number and nothing more:
/// it is never given again to another object.
typedef uint64_t WXL_Object;

/// A type of script objects; 0 is none.
typedef uint32_t WXL_ObjectType;

/// A widget of the interface (a frame, a texture, a font string, any object a script holds); 0 is none. A handle
/// is a number and nothing more: it may be copied and kept for the whole session. It stops answering when the client
/// destroys the object or reloads the interface, and never answers for another object, one made at the same address
/// included.
typedef uint64_t WXL_Widget;

/// What MousePast has a frame give up of the mouse.
#define WXL_MOUSE_NO_MOTION 1u /* it is never the frame under the mouse: no OnEnter, no tooltip, no highlight */
#define WXL_MOUSE_NO_CLICKS 2u /* it gets no press of any button; the wheel is not concerned */

/// What MousePast answers. BLOCKED changed nothing, as REFUSED, but may be asked again after the combat.
#define WXL_MOUSE_DONE    1
#define WXL_MOUSE_REFUSED 0
#define WXL_MOUSE_BLOCKED (-1)

/// A script function the core keeps alive for an extension; 0 is none.
typedef uint64_t WXL_KeptFunction;

/// One call of a function added with AddFunction: valid until the function returns. The core's own record of the
/// call follows these members. Only the call of the function that runs now, innermost, answers: a call kept and used
/// from another added function that was reached from it (through a kept function it called) reads as a call without
/// arguments, FunctionIs, FunctionForward and GlobalText answer 0 on it, and its Return and Fail are dropped; it
/// answers again once that other function has returned.
typedef struct WXL_ScriptCall
{
    uint32_t structSize;
    uint32_t reserved;
    void*    state; ///< the script state of the call, what State answers
} WXL_ScriptCall;

/// A function added with AddFunction. It reads its arguments, then describes its result with Return or Fail, and
/// returns: the core pushes the values or raises the error afterwards. No call of this table leaves the function
/// without returning, so objects with a destructor may be alive anywhere in it.
typedef void(__cdecl* WXL_ScriptFn)(WXL_ScriptCall* call);

/// One method of a type of objects. The call has the object as its argument 1, and the script's own arguments
/// from 2.
typedef struct WXL_ScriptMethod
{
    const char*  name;
    WXL_ScriptFn fn;
} WXL_ScriptMethod;

/// The end of an object: `self` is what ObjectNew was given.
typedef void(__cdecl* WXL_ObjectEndFn)(void* self);

/// One value of a result, or one argument of a kept function; several of one list may be tables. A table is copied at
/// the call, its strings included, so its list may go as soon as the call has returned. It is made in the script state
/// when the values are pushed, and takes, with all it holds, the security of the code that runs there, as when the
/// function pushed it itself. A list PushValue would refuse, and a table there is no memory for, are passed as nil: the
/// values after it keep their place. The log says it once for a function, with its name.
typedef struct WXL_ScriptValue
{
    int32_t     type;    ///< 0 nil, 1 boolean, 3 number, 4 string, WXL_SCRIPT_WIDGET, WXL_SCRIPT_OBJECT,
                         ///< WXL_SCRIPT_TABLE
    int32_t     boolean; ///< a boolean: 0 or 1
    double      number;  ///< a number
    const char* bytes;   ///< a string's bytes; a zero byte is one of them. A table: its list of WXL_LuaValue
    uint32_t    size;    ///< a string's length in bytes; a table: how many WXL_LuaValue
    uint32_t    reserved;
    uint64_t    handle;  ///< a widget or an object; one that no longer answers is passed as nil
} WXL_ScriptValue;

/// The places of WXL_ModelOutfit::items.
#define WXL_OUTFIT_HEAD      0u
#define WXL_OUTFIT_SHOULDERS 1u
#define WXL_OUTFIT_SHIRT     2u
#define WXL_OUTFIT_CHEST     3u
#define WXL_OUTFIT_WAIST     4u
#define WXL_OUTFIT_LEGS      5u
#define WXL_OUTFIT_FEET      6u
#define WXL_OUTFIT_WRISTS    7u
#define WXL_OUTFIT_HANDS     8u
#define WXL_OUTFIT_BACK      9u
#define WXL_OUTFIT_TABARD    10u
#define WXL_OUTFIT_ITEMS     11u

/// What a character in a window looks like, for ModelOutfit: the numbers SMSG_MIRRORIMAGE_DATA (0x402) carries, in its order. Those of
/// the look are of a 3.3.5 character, whatever model draws it. Members are only ever added at the end.
typedef struct WXL_ModelOutfit
{
    uint32_t structSize; ///< sizeof(WXL_ModelOutfit) of the caller
    uint32_t display;    ///< of CreatureDisplayInfo: the models it is for
    uint32_t race;       ///< of ChrRaces
    uint32_t sex;        ///< 0 male, 1 female
    uint32_t classId;    ///< of ChrClasses
    uint32_t skin, face, hairStyle, hairColour, facialHair;
    uint32_t items[WXL_OUTFIT_ITEMS]; ///< of ItemDisplayInfo, not items, at WXL_OUTFIT_*; 0 for nothing
} WXL_ModelOutfit;

/// What the extensions gave a model frame, for ModelGiven. Members are only ever added at the end.
typedef struct WXL_ModelGiven
{
    uint32_t structSize; ///< in: sizeof(WXL_ModelGiven) of the caller
    uint32_t display;    ///< the last of ModelDisplay; 0 for none, and once emptied
    uint32_t displayOwn; ///< 1 when the caller gave it
    uint32_t outfit;     ///< the display that the outfit of ModelOutfit is for; 0 for none, and once taken off
    uint32_t outfitOwn;  ///< 1 when the caller gave it
} WXL_ModelGiven;

/// Main thread only. From another thread, or from an extension that is disabled, AddFunction answers WXL_E_DENIED and
/// every other call answers 0, null or nothing. Members are only ever added at the end: read `structSize` before a
/// member that came after the first version.
typedef struct WXL_ScriptApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Adds a global function to every script context, the one in place included. The name (WXL_SCRIPT_MAX_NAME
    /// characters at most) is copied. It may have one dot, "Table.Name": the function is then a field of the global
    /// table of that name, which is made when the global is absent; a global that is not a table is left alone,
    /// with one line in the log. A name is written once per script state, before the first file of the interface
    /// runs, or when it is added: what an addon puts in its place afterwards stays. A name added before, here or
    /// with wxl.lua, is replaced. There is no limit on their number. A fault or an exception in `fn` disables the
    /// calling extension alone, and the script that called gets an error. WXL_OK; WXL_E_INVALID_ARGUMENT, also for
    /// more than one dot or an empty part; WXL_E_DENIED, also for a dotted name on a client that takes none. A core
    /// built when the limit was 63 answers WXL_E_INVALID_ARGUMENT for a longer name, whatever this header says.
    int(__cdecl* AddFunction)(const char* name, WXL_ScriptFn fn);

    // ---- inside a function, on its call -------------------------------------------------------------------------

    /// How many arguments the call has. They are numbered from 1.
    int(__cdecl* Count)(WXL_ScriptCall* call);
    /// The Lua type of an argument: -1 none, 0 nil, 1 boolean, 2 light userdata, 3 number, 4 string, 5 table,
    /// 6 function, 7 userdata, 8 thread.
    int(__cdecl* Type)(WXL_ScriptCall* call, int index);
    /// A number; 0 for an argument of another type: a string is not read as a number.
    double(__cdecl* Number)(WXL_ScriptCall* call, int index);
    /// A boolean, 0 or 1; 0 for an argument of another type.
    int(__cdecl* Bool)(WXL_ScriptCall* call, int index);
    /// A string's bytes, valid until the function returns, its length in `size` (may be null); null for an argument
    /// of another type: a number is not read as a string.
    const char*(__cdecl* Text)(WXL_ScriptCall* call, int index, uint32_t* size);
    /// The widget an argument is; 0 for anything else.
    WXL_Widget(__cdecl* Widget)(WXL_ScriptCall* call, int index);
    /// Keeps the value an argument is, for the calling extension, until FunctionDrop: a script function, or a table
    /// or a userdata whose metatable has a `__call` that is a function; 0 for anything else. The metatable is read
    /// raw, one hidden behind `__metatable` too, and only now: a `__call` that is gone when the value is called is
    /// a script error of that call, as any other. The search leaves the security of the caller as it found it. Each
    /// call answers a new one; there is no limit on their number.
    WXL_KeptFunction(__cdecl* Function)(WXL_ScriptCall* call, int index);
    /// Nonzero while the script code that called is the client's own; 0 when it is an addon's, or was reached from
    /// one.
    int(__cdecl* Secure)(WXL_ScriptCall* call);
    /// The script state of the call, for the wxl.lua-values service (a table read, a table given back). A function
    /// raises a script error with Fail only: one raised by hand on this state (wxl.lua's Error, a push that fails)
    /// leaves the function by a jump, and what its frames held is lost. A jump of the extension's own over functions of the
    /// core, in any service, must unwind the stack as longjmp of the C runtime does: the core ends its calls by that.
    void*(__cdecl* State)(WXL_ScriptCall* call);

    /// The call answers `count` values, copied now. The last Return or Fail of a call is the one that counts; a call
    /// with neither answers nothing. A widget that no longer answers, and a value of an unknown type, are passed as
    /// nil. More values than the script stack takes (about 2000 in a 32-bit client) are a script error of the call,
    /// raised once the function has returned.
    void(__cdecl* Return)(WXL_ScriptCall* call, const WXL_ScriptValue* values, uint32_t count);
    /// The call ends in a script error, with `text` (copied now) after the place of the script that called.
    void(__cdecl* Fail)(WXL_ScriptCall* call, const char* text);

    // ---- widgets ------------------------------------------------------------------------------------------------
    // Every read answers 0, null or nothing for a handle that no longer answers. A read runs the client's own code
    // on the widget, and WidgetRect its pending layout, which may run scripts (OnSizeChanged): any widget may be
    // changed or destroyed when one returns, the one asked included.

    /// Nonzero while the handle answers.
    int(__cdecl* WidgetAlive)(WXL_Widget widget);
    /// The name a script gets from GetObjectType ("Frame", "Button", "Texture"), valid for the whole session; null
    /// for a handle that no longer answers.
    const char*(__cdecl* WidgetType)(WXL_Widget widget);
    /// What a script gets from IsObjectType: the widget's own type or one it derives from, without case.
    int(__cdecl* WidgetIs)(WXL_Widget widget, const char* type);
    /// Copies the widget's name, cut to `capacity` - 1 bytes and ended by a zero, and answers its whole length; 0,
    /// and an empty string, for a widget without a name.
    uint32_t(__cdecl* WidgetName)(WXL_Widget widget, char* buffer, uint32_t capacity);
    /// The parent; 0 for a widget without one, or whose parent no script can see.
    WXL_Widget(__cdecl* WidgetParent)(WXL_Widget widget);
    /// What IsShown and IsVisible answer; 0 for a widget that has no such method.
    int(__cdecl* WidgetShown)(WXL_Widget widget);
    int(__cdecl* WidgetVisible)(WXL_Widget widget);
    /// The rectangle after the pending layout, in the units of GetLeft; nonzero when the widget has one (a frame, a
    /// texture, a font string that is placed). An output may be null.
    int(__cdecl* WidgetRect)(WXL_Widget widget, float* left, float* bottom, float* width, float* height);
    /// What GetScale and GetAlpha answer; 0 for a widget that has no such method.
    float(__cdecl* WidgetScale)(WXL_Widget widget);
    float(__cdecl* WidgetAlpha)(WXL_Widget widget);

    // ---- kept functions -----------------------------------------------------------------------------------------

    /// Nonzero while the function can be called: 0 once dropped, and once the interface it came from was reloaded.
    int(__cdecl* FunctionAlive)(WXL_KeptFunction function);
    /// Calls the function with `count` values as its arguments, on the interface in place. Its results are dropped.
    /// A function an addon wrote, or handed over, runs as that addon's code. One that was kept from the client's own
    /// code runs with the security in place at the call: as the client's own from a handler the core calls outside
    /// any script, as an addon's when an addon's code led to the call. The security of the caller is put back when
    /// the call returns, after an error too. A script error in it goes where the client sends script errors, and the
    /// answer is 0; nonzero when the function returned. It may run anything: a reload, the drop of this very function,
    /// the end of any widget. With more values than the script stack takes (about 2000 in a 32-bit client) the
    /// function is not called and the answer is 0.
    int(__cdecl* FunctionCall)(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count);
    /// Lets go of the function. One that is running goes on to its end. A value that is not a kept function of the
    /// caller does nothing.
    void(__cdecl* FunctionDrop)(WXL_KeptFunction function);

    // ---- objects ------------------------------------------------------------------------------------------------
    // These members came after the others: read `structSize` before them.
    //
    // A script sees an object as a userdata: `type` answers "userdata", getmetatable answers false, no field can be
    // written, and its methods are C functions. The same object is always the same script value. An object lives
    // while its extension holds it or a script does; the end of the interface (a reload) ends every object, held or
    // not. An object that ended no longer answers: Object and ObjectAlive answer 0, and it is passed as nil.

    /// Makes a type of the calling extension: `name` (WXL_SCRIPT_MAX_NAME characters at most) is the word of the
    /// error messages, `methods` are copied. The type holds for the whole session, across reloads. The core checks
    /// argument 1 of a method before the extension is entered: for anything but a live object of this type the
    /// script gets the error "Usage: <name>:<method>()". An object does not end while one of its methods runs.
    /// `end` (may be null) is called once for each object that ended, with its `self`: from the frame, outside every
    /// script, never from inside a collection or a call of this table. `self` stays valid until then. It is not called
    /// for an extension that is disabled, and need not be called when the process ends. 0 when refused: no name,
    /// a name the extension already gave, a method without name or function, the same method twice, a client that
    /// has no script objects.
    WXL_ObjectType(__cdecl* ObjectType)(const char* name, const WXL_ScriptMethod* methods, uint32_t count,
                                        WXL_ObjectEndFn end);
    /// Makes an object of `type`, held once by the caller. 0 when there is no script state, or no memory: `end` is
    /// then never called for that `self`.
    WXL_Object(__cdecl* ObjectNew)(WXL_ObjectType type, void* self);
    /// The object an argument is; 0 for anything else, an object of another type of the same extension included.
    /// It is not held.
    WXL_Object(__cdecl* Object)(WXL_ScriptCall* call, int index, WXL_ObjectType type);
    /// What ObjectNew was given, until `end` was called for the object, also once it no longer answers; null for an
    /// object of another type.
    void*(__cdecl* ObjectSelf)(WXL_Object object, WXL_ObjectType type);
    /// Nonzero while the object answers.
    int(__cdecl* ObjectAlive)(WXL_Object object);
    /// Holds the object once more: nonzero when held, 0 for an object that is over, which the collector may have
    /// taken just before.
    int(__cdecl* ObjectHold)(WXL_Object object);
    /// Lets go of one hold. Without a hold left, the object ends when no script holds it any more.
    void(__cdecl* ObjectRelease)(WXL_Object object);

    // ---- kept functions and the arguments of a call -------------------------------------------------------------
    // These members came after the objects: read `structSize` before them.

    /// Nonzero when the argument is the very value the function keeps: the same function, the same callable table.
    /// Two closures of one piece of code are two functions, and a table equal to another is another. The security
    /// of the caller is left as it was, whoever made either value. 0 for a function that is dropped or whose
    /// interface was reloaded, and for an index that names no argument.
    int(__cdecl* FunctionIs)(WXL_KeptFunction function, WXL_ScriptCall* call, int index);
    /// FunctionCall, with the arguments of `call` from `first` on passed after the `count` values, as they are: of
    /// any type, the same tables and functions. `first` counts from 1; one past the last argument passes none, and
    /// the function is called all the same. The security is FunctionCall's: a function kept with an addon's
    /// security runs as that addon's whatever the arguments are; one kept from the client's own code runs with the
    /// security in place at the call, and as an addon's when an argument is that addon's. The copies change neither
    /// each other's security nor the caller's, which is put back when the call returns, after an error too. The
    /// arguments of `call` stay as they were: it may be called again on the same call. A call made by a coroutine
    /// is served too: the function runs on the interface in place, not in the coroutine. 0, with nothing called,
    /// for a `first` below 1, a call of another script context, and more values and arguments together than the
    /// script stack takes (about 2000 in a 32-bit client); 0 also when the function raised. A function that reloads the interface
    /// ends the call it was forwarded from: Count then answers 0, every read answers empty, FunctionIs and
    /// FunctionForward answer 0, and what the call returns is dropped.
    int(__cdecl* FunctionForward)(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count,
                                  WXL_ScriptCall* call, int first);

    // ---- a text of the interface --------------------------------------------------------------------------------
    // This member came after the others: read `structSize` before it. A table that holds it says too that the core
    // takes WXL_SCRIPT_TABLE.

    /// Copies the text of the global `name` (LARGE_NUMBER_SEPERATOR, a text of GlobalStrings) into `buffer`, cut to
    /// `capacity` - 1 bytes and ended by a zero, and gives its whole length in `size`; `buffer` and `size` may be null.
    /// Nonzero when the global is a string, an empty one included. 0, with an empty string and a length of 0, for a
    /// global that is absent or of another type: a number is not read as a string. The global is read raw: no
    /// metamethod runs, and no script error is raised. 0 also on a client that cannot read a global.
    /// The security is that of a script that reads the global itself: with a value an addon wrote, whatever its type,
    /// Secure answers 0 from here on, what the call answers is that addon's, and the script that called goes on as that
    /// addon's code. A value the client's own code wrote, and a global nobody wrote, change nothing. So read the text
    /// at each call that uses it, and keep neither it nor what was made of it for another: kept as bytes it has lost
    /// that security, and an addon's text would be handed to the client's own code as clean.
    int(__cdecl* GlobalText)(WXL_ScriptCall* call, const char* name, char* buffer, uint32_t capacity, uint32_t* size);

    // ---- a kept function run as the client's own ------------------------------------------------------------------
    // This member came after the others: read `structSize` before it.

    /// FunctionCall with the security of the caller set aside: a function kept from the client's own code runs as the
    /// client's own, also when an addon's code led to the call. One kept with an addon's security runs as that addon's, as
    /// in FunctionCall. The security of the caller is put back when the call returns, after an error, and when a
    /// fault in what the function reached ended it and disabled the extension; a call made from inside this one has its
    /// own. No finalizer of a script runs during it, unless a script asks for a collection.
    ///
    /// The values are made anew, as the client's own: a nil, a boolean, a number, a string and a table carry nothing of whoever
    /// gave them, so what an addon handed to the extension arrives as if the client's code had written it. Pass what the
    /// function may be told by anybody, and never let a script name the function or its values freely. A widget is
    /// passed as itself, whoever made it: a field an addon wrote on it has the function go on as that addon's from where
    /// it reads it, as for any code of the client. No argument of a script's call can be passed on as it is here:
    /// FunctionForward does not run this way.
    ///
    /// The answers are FunctionCall's; 0 also on a client that cannot set the security aside.
    int(__cdecl* FunctionCallOwn)(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count);

    // ---- the mouse, and the tooltips of the login screens ------------------------------------------------------------
    // These two came after the others: read `structSize` before them. They are not there on a 32-bit client, nor on a 64-bit one
    // that tells no frame under the mouse.

    /// The frame under the mouse, 0 for none: what GetMouseFocus of the game answers, on the login screens too.
    WXL_Widget(__cdecl* MouseFocus)(void);
    /// Whether the login screens have the frame type GameTooltip, in XML and for CreateFrame, from their next load on: ask it when
    /// the extension starts. They have it while one extension asks for it with a nonzero `on`; 0 takes back what the caller asked. Its
    /// methods there are those of every frame and AddFontStrings, SetMinimumWidth, GetMinimumWidth, SetPadding, GetPadding, IsOwned,
    /// GetOwner, SetOwner, GetAnchorType, SetAnchorType, ClearLines, AddLine, AddDoubleLine, AddTexture, SetText, AppendText, FadeOut
    /// and NumLines. The others read the player or the world and are absent there. The game always has them all. WXL_OK, or
    /// WXL_E_DENIED.
    int(__cdecl* LoginTooltip)(int on);

    // ---- tooltips, and the end of widgets ----------------------------------------------------------------------------
    // TooltipLine and OnTooltipSized came together, OnWidgetEnd after them: read `structSize` before each group. None of them is
    // there on a 32-bit client. OnTooltipSized and OnWidgetEnd are called on the main thread; elsewhere, or from an extension that is
    // disabled, WXL_E_DENIED, and WXL_E_INVALID_ARGUMENT for a null function. Each call adds one, all are told in the order
    // they were added, whatever the one before did, and an extension's own go when it ends.

    /// The font string at the left of a line of a tooltip, or at its right when `right` is not 0. Lines are counted from 1 to the last
    /// one the tooltip has, shown or not. 0 for another line, and for a widget that is not a tooltip. A tooltip gets its lines
    /// after its OnLoad, or by AddFontStrings.
    WXL_Widget(__cdecl* TooltipLine)(WXL_Widget tooltip, uint32_t line, int right);

    /// Calls `fn` each time a tooltip with an owner has computed its width and its height from its lines, on the login screens and in
    /// the game, before it is laid out: the place to correct them, for a room on four sides or lines that are indented.
    ///
    /// IN IT CHANGE THE SIZE, THE POINTS AND THE LOOK OF THIS TOOLTIP AND OF ITS LINES, AND NOTHING ELSE; never end the tooltip. It is not
    /// told again of the same tooltip meanwhile. Several extensions correct one after the other, each what the one before
    /// left: add to the width and the height that are there. It runs as the client's own code, in combat too.
    int(__cdecl* OnTooltipSized)(void(__cdecl* fn)(void* user, WXL_Widget tooltip), void* user);

    /// Calls `fn` for each widget that has ended after an extension or the core had its handle: the client destroyed it, or built the
    /// interface again. To drop what is kept beside a widget, a table that would grow otherwise: the handle answers nothing
    /// any more, and is given to no other.
    ///
    /// It is told once, at the next frame, and before the first file of a new interface: not inside what ended the widget, so
    /// WidgetAlive may answer 0 before it is told. Not while the client closes or the extension ends: drop everything there. One
    /// that ended before the function was added may be told too.
    int(__cdecl* OnWidgetEnd)(void(__cdecl* fn)(void* user, WXL_Widget widget), void* user);

    // ---- the models of a window --------------------------------------------------------------------------------------
    // These two came together, after the others: read `structSize` before them. They are not there on a 32-bit client. Main thread;
    // for a PlayerModel and a DressUpModel, no other frame, a TabardModel included. They move, size and show no frame, so both work in
    // combat and on a protected frame. The OnUpdateModel of the frame may run inside the call, and lead back here or end the extension.
    // WXL_OK, or WXL_E_DENIED with nothing changed: a widget that is gone or of another kind, a number no file has, another thread, a
    // disabled extension, memory that runs out.

    /// The model frame shows this creature display, a row of CreatureDisplayInfo, at once or when it is next shown, and again after
    /// each hide; 0 empties it. A display that has clothes of its own wears them. The last one holds, of any extension, and SetUnit,
    /// SetCreature and ClearModel of a script take its place as it takes that of theirs. The camera is that of the whole body
    /// once the model is loaded, as after those: set yours after that.
    ///
    /// It is what the frame shows, not a thing beside it: it stays when the extension ends, as after SetCreature, but for a body whose
    /// outfit goes then: see ModelOutfit.
    int(__cdecl* ModelDisplay)(WXL_Widget frame, uint32_t display);

    /// The clothes and the face of the models this frame shows of `outfit->display`, by ModelDisplay or by SetCreature: worn at once when
    /// it shows one, and each time it does later. It is kept with the frame, and may come before the display or after it. The model of a
    /// unit (SetUnit, RefreshUnit) never wears it, whatever its display. It wins over the clothes of the display. No weapons, no
    /// colours of a guild. Of a DressUpModel, Undress and TryOn change what is worn, and Dress puts the outfit back.
    ///
    /// One for a frame: a new one, of any extension, takes the place of the last, whose end then changes nothing. The struct is copied.
    /// Null takes it off, whoever gave it: a model that wore it is made again, bare or in its own clothes, with its camera as at first.
    /// When the extension that gave it ends, by a fault or not, it goes the same way, at the next frame. If the frame shows
    /// `outfit->display` by ModelDisplay, of any extension, it is emptied then, and no bare body stays; it is left as it is when another
    /// extension gave that display after the outfit. A model that a script of the client has put there since (SetUnit, SetCreature)
    /// cannot be told from it, and goes too.
    ///
    /// An item display no file has is left out. A class or a number of the look above 255 counts as 0, and one of the look the
    /// race does not have becomes another it has. Denied for a display, a race or a sex that is unknown; WXL_E_INVALID_ARGUMENT for a
    /// structSize below that of the first version.
    int(__cdecl* ModelOutfit)(WXL_Widget frame, const WXL_ModelOutfit* outfit);

    // This member came after the others: read `structSize` before it.

    /// What the frame has by the two above, of any extension: so that several can work on one frame. It answers what was given, and asks
    /// nothing of the client: a model that a script put there since (SetUnit, SetCreature, ClearModel) is not seen, and a widget of
    /// another kind has nothing. What an extension that ended gave is there until it goes, and is nobody's own.
    ///
    /// WXL_OK, WXL_E_INVALID_ARGUMENT for a null `given` or a structSize below that of the first version, WXL_E_DENIED from another
    /// thread or a disabled extension.
    int(__cdecl* ModelGiven)(WXL_Widget frame, WXL_ModelGiven* given);

    // ---- a model that stays, the mouse, and script types of the extensions ---------------------------------------------
    // These seven came together, after the others: read `structSize` before them. They are not there on a 32-bit client. Main thread; from
    // another thread or a disabled extension, WXL_E_DENIED, and 0 of those that answer yes or no.

    /// The model of the frame plays this animation, a row of AnimationData, from now on, and so does each model it shows later, that of a
    /// unit too. The client no longer puts standing back. SetSequence of a script still works, until this is called again or another
    /// model comes. `variation`: one of those the model has of the animation, from 0; -1, or one it has not, for any. Where the model
    /// lacks the animation it plays the one the client falls back to.
    ///
    /// One that plays once stays in its last pose, and the script OnAnimFinished tells its end, as it tells each turn of one that
    /// loops. The same numbers again play it from the start. An `animation` of -1: the model stands again, as the client has it, whoever
    /// held one.
    ///
    /// One for a frame: the last call holds, of any extension. When the extension that made it ends, the model stands again at the next
    /// frame. For the frames of ModelDisplay, and as there: WXL_OK, or WXL_E_DENIED with nothing changed, also for a number below -1 or
    /// above 65535.
    int(__cdecl* ModelAnimation)(WXL_Widget frame, int32_t animation, int32_t variation);

    /// `on` not 0: the model stays when the frame, or one it is in, is hidden, and what ModelDisplay or SetCreature asks of the hidden
    /// frame is loaded at once, so that it can be ready before it is shown. It is neither animated nor drawn while hidden, and goes on
    /// from there. The model of a unit (SetUnit) never stays. It costs the memory of a model for as long as the frame lives.
    /// 0: as the client has it, and the model of a frame that is hidden goes now.
    ///
    /// One for a frame: the last call holds, of any extension, and it goes when the extension that made it ends, at the next frame. The
    /// OnUpdateModel of the frame may run inside. The answers are those of ModelDisplay.
    int(__cdecl* ModelKeep)(WXL_Widget frame, int on);

    /// Calls `fn` for each model put in a PlayerModel or a DressUpModel from now on, by an extension, a script or the client, once it and
    /// what it wears can be drawn: once for a model, after the OnUpdate scripts of a frame and before the interface is drawn, so what
    /// is done there is in that picture. The client has set its camera: this is the place to set another. To show nothing before:
    /// a hidden frame, ModelKeep, and the frame shown here.
    ///
    /// Of a hidden frame too, when it has a model. Never of a model replaced before, of one whose file is missing (have a time limit),
    /// nor while the client is minimised. Clothes given to a model already told of are not told, a model made again is. Two may
    /// be drawn before: one put from inside OnUpdateModel, and a body whose helm, shoulders or weapon is still read.
    ///
    /// It is told as OnTooltipSized is: several extensions, in the order they asked, as the client's own code. So do nothing in it for
    /// a script that the client refused that script. `fn` may do anything to the frame; the next one is told of it all the same.
    int(__cdecl* OnModelReady)(void(__cdecl* fn)(void* user, WXL_Widget frame), void* user);

    /// Calls `fn` for each press (`down` 1) and each release (0) of a button of the mouse, before a frame gets it, on the login screens
    /// too. `button`: 1 left, 2 right, 3 middle, 4 and 5; none past them. `frame` is the one about to get it, 0 for none: of a press, the
    /// one under the mouse, or the one that holds the mouse since an earlier press; of a release, the one that got the press,
    /// wherever the mouse is. The world is a frame as another, also while the mouse is hidden.
    ///
    /// IT IS TOLD, NOTHING MORE: it takes no press, changes none and makes none. The frame was chosen before, for every extension, and
    /// hiding it there does not give the press to the one below: nobody gets it. Not told: Click of a script, a key bound to a button,
    /// what a loading screen or the console takes, the Ctrl or Alt press that moves a frame. The release that ends the drag of a window
    /// by its title is told with frame 0.
    ///
    /// Several extensions, in the order they asked, as the client's own code, in combat too. So do not do there for the script of an
    /// addon what the client refuses that addon: signal an event, whose scripts run with their own security. WXL_E_INVALID_ARGUMENT for a
    /// null function.
    int(__cdecl* OnMouseButton)(void(__cdecl* fn)(void* user, WXL_Widget frame, uint32_t button, int down), void* user);

    /// Nonzero while the player holds this slider with the mouse, from inside the first OnValueChanged of the press on; a press beside the
    /// thumb counts, since the thumb comes there. 0 once it is released, anywhere, or hidden, for a slider that was disabled at the
    /// press, and for what is no slider.
    int(__cdecl* SliderHeld)(WXL_Widget slider);

    /// Declares a script type for a kind of frame ("Frame", "Button", "PlayerModel"...) and for all that come from it. The scripts then use
    /// the name as one of the client's: SetScript, HookScript, GetScript, HasScript and an element of <Scripts> take it. The client never
    /// runs it: RunScript does.
    ///
    /// `name`: letters and digits after "On", 63 bytes at most. `arguments`: the names an XML body has them by, "self,x,y", the frame
    /// first, a comma and no blank between them, 255 bytes at most; null for "self".
    ///
    /// Declare it when the extension starts, before the interface loads its files: later it is for the next load. It holds for each
    /// load after that, also when the extension ends, so that no file of an addon stops at the name.
    ///
    /// Several extensions share a name: one may declare it again with the same arguments, for the same kind or another, and each may run
    /// it. With other arguments it is refused, and the log says who has the name. WXL_OK; WXL_E_INVALID_ARGUMENT for no kind, no name, or a
    /// text that is too long; WXL_E_DENIED for a kind there is not, a name or arguments not as above, a name the client has for this kind,
    /// for one it comes from or for one that comes from it.
    int(__cdecl* DeclareScript)(const char* kind, const char* name, const char* arguments);

    /// Runs what the frame has for a declared type, with `count` values as its arguments after the frame itself, 99 at most. It runs with
    /// the security of whoever set it, whatever the caller's, which is put back after it; a script error goes where the client sends
    /// them. The values are made anew, as the client's own, and carry nothing of whoever gave them: see FunctionCallOwn, and never let a
    /// script name the type or the values freely.
    ///
    /// The script may do anything: end this frame, reload the interface, end the extension. Nonzero when one ran, with an error too. 0
    /// when nothing did: a frame that is gone, a name not declared for it in this load, a frame nobody set one on, too many values.
    int(__cdecl* RunScript)(WXL_Widget frame, const char* name, const WXL_ScriptValue* values, uint32_t count);

    /// Lets a part of the mouse past the frame, to what lies below it: `flags`, of WXL_MOUSE_NO_MOTION and WXL_MOUSE_NO_CLICKS, and
    /// `buttons`, those whose press it does not take, bit 0 for the button 1 of OnMouseButton to bit 4 for the button 5. A frame with a
    /// tooltip and WXL_MOUSE_NO_CLICKS lies over a button without stopping its clicks. 0 and 0: as the client has it.
    ///
    /// For this frame, not for those in it. It stays through each EnableMouse, may be given before the mouse of the frame is
    /// enabled, and enables nothing. A press still goes to one frame or to nobody: the first from the top, under the mouse and with its
    /// mouse enabled, that takes this button. That frame then holds the mouse until the release, and gets a second button pressed
    /// meanwhile, whatever it lets past. A press that is being told (OnMouseButton) has its frame already.
    ///
    /// One for a frame: the last call holds, of any extension. It goes with the extension that made it, at the next frame.
    ///
    /// WXL_MOUSE_DONE. WXL_MOUSE_REFUSED: a widget that is dead or no frame, an unknown flag, a button past the fifth, another thread, a
    /// disabled extension. WXL_MOUSE_BLOCKED: in combat, for a script that is an addon's, on every frame, protected or not, and for 0
    /// and 0 too, since it decides which frame below gets the click of the player. The client then tells the interface before the call
    /// returns, and a handler of that event may do anything: the frame may be gone after it. Do not ask again for that script from a
    /// notice, a Signal or FunctionCallOwn, where the client sees no addon: wait for the end of the combat.
    int(__cdecl* MousePast)(WXL_Widget frame, uint32_t flags, uint32_t buttons);
} WXL_ScriptApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_SCRIPT_API_H */
