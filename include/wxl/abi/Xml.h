// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.xml service: words of the interface files. An extension declares an attribute or a block the client does
// not read, with the type of widgets it holds for, and a function the core calls for each level of each widget that
// says it. The files themselves: an extension hears each interface file before it is loaded, and may change its tree, and
// each script file before it is compiled, and may give another text. The same table in a 32-bit and a 64-bit core. A core
// that does not publish the service has no words: an extension that finds none goes on without them.

#ifndef WXL_XML_API_H
#define WXL_XML_API_H

#include <stdint.h>

#include "wxl/abi/Plugin.h"
#include "wxl/abi/Script.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_XML_API_NAME    "wxl.xml"
#define WXL_XML_API_VERSION 1

/// The longest type, path or name of a word, in characters.
#define WXL_XML_MAX_NAME 127

/// What a word is: an attribute, or a child element with all it holds.
#define WXL_XML_ATTRIBUTE 0u
#define WXL_XML_BLOCK     1u

/// When a word runs.
/// BASE: once for each level that says it, the templates first, then the element, as soon as the client has read
/// what every region reads of the level: its name, its size, its anchors, parentKey and its animations. What the
/// class of the widget reads of it is not read yet: whether a frame is hidden, its strata, its layers and the
/// regions in them, its scripts. So a region made in the same level, and its OnLoad, find what a word at BASE wrote
/// on the frame. This is the moment for a word that writes fields, and the one a declaration has when it names
/// none. Frames, textures and font strings have it; for an animation group and an animation BASE is AFTER. A 32-bit
/// core has no word at all for a title region, which that client reads in a function of its own.
/// AFTER: once for each level that says it, the templates first, then the element. Everything the client reads of
/// the level is read, the part of the widget's class included.
/// The words at AFTER of an animation run before those of the element of its group on a 64-bit core, after them on a
/// 32-bit one.
/// WHOLE: once for the widget, with what the last level that said it said. Every level is read; the OnLoad of the
/// widget has not run.
/// DONE: once for each level that says it, when the outermost element being made is made: everything inside it
/// exists and the OnLoad scripts have run. A level whose widget is gone by then is dropped. When a script error stops the
/// making of the outermost element, no word at WHOLE or DONE of it runs afterwards: a 64-bit core drops them there, a 32-bit
/// one when the next element is made. When it stops an element made inside another one that goes on, the words at DONE of
/// the levels it had read run with those of that one if their widget lives, and those at WHOLE are dropped.
#define WXL_XML_BASE  0u
#define WXL_XML_AFTER 1u
#define WXL_XML_WHOLE 2u
#define WXL_XML_DONE  3u

/// The word is one the client reads itself: the client still reads it, and the word runs as well. Without this flag
/// such a word is refused.
#define WXL_XML_TAKES_OVER 1u
/// A word at DONE is tried earlier too: when its level is read, then before the OnLoad of each frame made while it
/// waits. An early try that answers WXL_XML_NOT_YET is asked again; the last try is the one at DONE, and has
/// WXL_XML_CALL_LAST. A try that answers WXL_XML_HANDLED is the last one.
/// The try before the OnLoad of a frame comes before its child frames are made on a 32-bit core, and after on a 64-bit one:
/// each child frame has a try of its own before its OnLoad on both.
/// All the tries of one such word for one level are given the same `node` and `level`, the first try included, and no
/// other level has them while it waits: a word may keep the address to compare it with that of a later try, and still
/// reads the node inside the call only.
#define WXL_XML_EARLY 2u

/// What a word's function answers.
#define WXL_XML_HANDLED 0
#define WXL_XML_NOT_YET 1 ///< an early try only: ask again later. From any other call it is WXL_XML_HANDLED.

/// The call is the last try of the word for this level: what it does not do now is not done.
#define WXL_XML_CALL_LAST 1u

/// Mixin: a field the widget already has is kept.
#define WXL_XML_MIXIN_KEEP 1u
/// Append: a value the array already holds (the same widget, an equal number or text) is not added again.
#define WXL_XML_APPEND_ONCE 1u
/// CallMethod: the method of the widget's type is called, even when a field of the widget has its name.
#define WXL_XML_CALL_OF_TYPE 1u
/// CallMethod: a script error the method raises does not reach the client's error handler. It is one line in the log, with
/// the method, the widget and the text of the error; the same line is said once.
#define WXL_XML_CALL_LOGS 2u

/// A `type` of WXL_ScriptValue that only this table takes: the global a path leads to. `bytes` and `size` are the
/// path: "A" is the global A, "A.B.C" its field B's field C, nil as soon as a step is no table. Where the call
/// takes a `scope`, the first name of the path is looked for there before the globals.
#define WXL_XML_GLOBAL 110

/// An element of an interface file, with its attributes and children; null is none. Good during the call it was given
/// to: never kept, and outside every call of this service each function answers 0 or null for it. In a word it is read
/// only: at BASE and AFTER it is the client's own, at WHOLE and DONE a copy of the level with all that is under it, made while
/// the level was read, and the level has no parent and no next element there. In a function of OnFile it may be changed.
typedef const struct WXL_XmlNodeData* WXL_XmlNode;

/// One call of a word's function: valid until the function returns. The core's own record follows these members.
typedef struct WXL_XmlCall
{
    uint32_t    structSize;
    uint32_t    flags;     ///< WXL_XML_CALL_LAST
    WXL_Widget  widget;    ///< the widget the level belongs to, a handle of wxl.script
    WXL_XmlNode level;     ///< the element or the template whose level says the word
    WXL_XmlNode node;      ///< an attribute: the element that holds it (`level`, or the child the path leads to);
                           ///< a block: the block itself
    const char* value;     ///< an attribute: its text, ended by a zero; a block: null
    void*       user;      ///< what the declaration gave
} WXL_XmlCall;

/// One interface file, read and parsed, before anything of it is loaded: valid until the function returns.
typedef struct WXL_XmlFile
{
    uint32_t    structSize;
    uint32_t    reserved;
    const char* file; ///< the name the client opened ("Interface\\FrameXML\\UIParent.xml")
    WXL_XmlNode root; ///< the outermost element of the file (Ui)
    void*       user; ///< what OnFile was given
} WXL_XmlFile;

/// One script file, read and not compiled yet: valid until the function returns. The core's own record follows these
/// members.
typedef struct WXL_XmlSource
{
    uint32_t    structSize;
    uint32_t    size; ///< of `text`, in bytes
    const char* file; ///< the name the client opened ("Interface\\FrameXML\\UIParent.lua")
    const char* text; ///< the bytes of the file, or what a function before this one gave; no zero need follow them
    void*       user; ///< what OnSource was given
} WXL_XmlSource;

typedef void(__cdecl* WXL_XmlFileFn)(WXL_XmlFile* file);
typedef void(__cdecl* WXL_XmlSourceFn)(WXL_XmlSource* source);

/// A word's function. It reads the node and acts on widgets through the table, with `call`. A fault or an exception
/// in it disables the calling extension alone, and its words go with it.
typedef int(__cdecl* WXL_XmlWordFn)(WXL_XmlCall* call);

/// The declaration of a word.
typedef struct WXL_XmlWord
{
    uint32_t structSize;
    uint32_t kind;  ///< WXL_XML_ATTRIBUTE or WXL_XML_BLOCK
    /// A name IsObjectType answers ("Frame", "Button", "Texture", "FontString", "AnimationGroup", "Animation"...).
    /// The word holds for every type made from it: "Region" is every frame, texture and font string, "Object"
    /// every widget, animation groups and animations included.
    const char* type;
    /// Where the word is said, from the element of the widget: null or empty for the element itself, else the names
    /// of child elements separated by '/' ("Anchors/Anchor"). The word then runs once for each such child.
    const char* path;
    const char* name;  ///< the attribute, or the element name of the block; compared without case
    uint32_t    when;  ///< WXL_XML_BASE, WXL_XML_AFTER, WXL_XML_WHOLE or WXL_XML_DONE
    uint32_t    flags; ///< WXL_XML_TAKES_OVER, WXL_XML_EARLY
    /// The names of words that run before this one in the same moment, whoever declared them; may be null. A name
    /// nobody declared is one line in the log and is ignored.
    const char* const* after;
    uint32_t           afterCount;
    WXL_XmlWordFn      fn;
    void*              user;
} WXL_XmlWord;

/// Main thread only. From another thread, or from an extension that is disabled, Declare answers WXL_E_DENIED and
/// every other call answers 0, null or nothing. Members are only ever added at the end: read `structSize` before a
/// member that came after the first version.
typedef struct WXL_XmlApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Declares a word of the calling extension, for the whole session: a reload of the interface keeps it. In one
    /// moment the words of an extension run in the order it declared them, and after those their `after` names.
    /// WXL_OK. WXL_E_INVALID_ARGUMENT: a member missing or too long, an unknown kind or moment, WXL_XML_EARLY on a
    /// word that is not at DONE, and an `after` that would make a loop. WXL_E_DENIED: the word is held already, by
    /// a declaration of the same kind, path and name whose type is this type, one of its bases or one made from it
    /// (the log names the extension that holds it); or the client reads it itself and the declaration does not say
    /// WXL_XML_TAKES_OVER. WXL_E_UNSUPPORTED: a client the core has no words for.
    int(__cdecl* Declare)(const WXL_XmlWord* word);

    // ---- a node -------------------------------------------------------------------------------------------------
    // Texts are valid during the call. Every read answers null or 0 for a null node.

    /// The name of the element.
    const char*(__cdecl* NodeName)(WXL_XmlNode node);
    /// The text between the element's tags; null when there is none.
    const char*(__cdecl* NodeText)(WXL_XmlNode node);
    /// The value of an attribute, its name compared without case; null when the element does not say it.
    const char*(__cdecl* NodeAttribute)(WXL_XmlNode node, const char* name);
    /// The attribute number `index`, from 0, in the order of the file; 0 past the last. An output may be null.
    int(__cdecl* NodeAttributeAt)(WXL_XmlNode node, uint32_t index, const char** name, const char** value);
    WXL_XmlNode(__cdecl* NodeParent)(WXL_XmlNode node);
    WXL_XmlNode(__cdecl* NodeFirstChild)(WXL_XmlNode node);
    WXL_XmlNode(__cdecl* NodeNext)(WXL_XmlNode node);

    // ---- what a word does on a widget ---------------------------------------------------------------------------
    // Through the call, and only while its function runs: on a call that is over each answers 0. `widget` is any
    // widget that answers, the call's own or another. Fields are read and written raw: no metamethod runs, and no
    // script error is raised. A flag the core does not know is ignored. A key or a value is a WXL_ScriptValue that is nil,
    // a boolean, a number, a string, a widget or a WXL_XML_GLOBAL; a table or an object is nil.
    //
    // A `scope` (may be null) is one or more names of global tables, separated by ','. The first of them that is a
    // table is the scope: the first name of a path is looked for in it, and in the tables its `__index` chain leads
    // to, before the globals.
    //
    // Security. The function runs with the security of the level that said the word, kept from the time the level
    // was read: that of the addon when the level is a template an addon's file made, or an element inside one; else the one
    // in place then, a calling script's included. The client puts it aside to read a template of its own into a frame, and
    // leaves it in place to read one into a texture, a font string, an animation group or an animation: such a level in an
    // addon's file or script is that addon's. It is the same at WHOLE and at DONE, which run later. What the function
    // writes takes that security; once it has read a value an addon wrote, what it writes afterwards in this call is that
    // addon's. The security in place before the call is put back after it. One case differs, as for the client's
    // own reading of the element: on a 32-bit core, at BASE and AFTER on the element itself, when a script made the
    // element, a read of an addon's value leaves the rest of that script the addon's. A 64-bit core puts back what it found in every case.

    /// Nonzero while the code the function runs as is the client's own.
    int(__cdecl* Secure)(WXL_XmlCall* call);
    /// widget[key] = value. A key that is nil, a global that is nil included, is refused. Nonzero when written.
    int(__cdecl* SetField)(WXL_XmlCall* call, WXL_Widget widget, const WXL_ScriptValue* key, const WXL_ScriptValue* value,
                           const char* scope);
    /// Copies every field of the table `path` leads to (as a WXL_XML_GLOBAL finds it) into the widget, over the
    /// fields it has, or beside them with WXL_XML_MIXIN_KEEP. How many were written; -1 when the path leads to no
    /// table.
    int(__cdecl* Mixin)(WXL_XmlCall* call, WXL_Widget widget, const char* path, const char* scope, uint32_t flags);
    /// Adds `value` at the end of the array widget[field], made when the field holds no table. 1 when added, 0 when
    /// it was there already (WXL_XML_APPEND_ONCE), -1 when refused. A global is read without a scope.
    int(__cdecl* Append)(WXL_XmlCall* call, WXL_Widget widget, const char* field, const WXL_ScriptValue* value,
                         uint32_t flags);
    /// The widget that widget[key] is; 0 for anything else.
    WXL_Widget(__cdecl* FieldWidget)(WXL_XmlCall* call, WXL_Widget widget, const char* key);
    /// Calls widget:method(values...). The method is the field of that name of the widget when it has one, else the
    /// method of its type; with WXL_XML_CALL_OF_TYPE, the method of its type in every case. A function an addon
    /// wrote, on the widget or in the place of the type's own, runs as that addon's code. Its results are dropped. A
    /// script error in it goes where the client sends script errors, or with WXL_XML_CALL_LOGS in the log alone, and the
    /// answer is 0; 0 also when there is no such function; nonzero when it returned. What the function writes after an error
    /// has the security the error was raised under. The method may run anything, the end of any widget included. A
    /// global among the values is read without a scope.
    int(__cdecl* CallMethod)(WXL_XmlCall* call, WXL_Widget widget, const char* method, const WXL_ScriptValue* values,
                             uint32_t count, uint32_t flags);
    /// One more level for the widget of the call: the template `name`, one name, for a template the client was not
    /// given. Only in a call at BASE or AFTER, and only for a texture, a font string, an animation group or an
    /// animation. A frame reads every name of its `inherits` itself; for these four the client looks the whole text
    /// up as one name, so of "A, B" it finds no template at all, not even A: a word that reads such a list asks for
    /// each of its names. The words the template says run before this returns, the ones of the templates it inherits
    /// first, each with the security of its template, or that of the level that asks for it when the template is the
    /// client's; a word at WHOLE it says holds only when no level said it before, and one at DONE waits as any other. 1, or
    /// 0: another moment or kind of widget, no such template, or one that is being read. A template looks its own `inherits`
    /// up as the client does, as one name: a list in it is asked for by the word that reads such lists.
    ///
    /// A 64-bit core has the client read the level as well, as if the element inherited it. A 32-bit core runs the
    /// words and nothing else: the client reads nothing of that template. At BASE of a texture or a font string a 64-bit core
    /// answers 0: a word that asks for one there is declared at AFTER.
    int(__cdecl* Template)(WXL_XmlCall* call, const char* name);

    // ---- the files ----------------------------------------------------------------------------------------------
    // These members came after the others: read `structSize` before them.
    //
    // The functions given to OnFile and OnSource are called in the order they were given, whoever gave them, and each sees
    // what the one before left. They are kept for the whole session: a reload of the interface keeps them. A fault or an
    // exception in one disables its extension alone; the others are called, and the file is loaded with what was changed
    // until then. A file loaded from inside such a function (one that has an addon loaded) is told as any other.
    //
    // Security. Such a function runs as the client's own code, whatever the security of the file: the one in place is set
    // aside and put back after it. A script it runs has the rules of its own call (FunctionCall of wxl.script, Execute of
    // wxl.interface) and nothing of an addon runs as the client's own through it. A script error raised by hand on the
    // script state ends the function, with one line in the log, and the file goes on. On a 32-bit core a function that
    // reads by hand, through that state, a value an addon wrote goes on as that addon's code to its end; on a 64-bit core
    // it does not.

    /// Calls `fn` for each interface file: those of the tables of contents, those they include, those of the addons. Not the
    /// key bindings and not the text of an html frame. Declared by nobody, it costs a load nothing. The tree may be
    /// changed with the functions below, and what is put there is loaded with the security of the file, as the rest of it.
    /// WXL_OK; WXL_E_INVALID_ARGUMENT without a function; WXL_E_DENIED; WXL_E_UNSUPPORTED for a client whose files the core
    /// does not see.
    int(__cdecl* OnFile)(WXL_XmlFileFn fn, void* user);

    // The changes: in the function of OnFile that runs, innermost, on the elements of its own file. Anywhere else, and for an
    // element of another file, one that was removed, or the copy a word is given, each answers 0 or null and changes
    // nothing. Names and texts are copied. A text or a value read before is good until its element changes.

    /// 0 for an empty name.
    int(__cdecl* NodeSetName)(WXL_XmlNode node, const char* name);
    /// The text of the element: the body of a script written in the file. Null or empty takes it away.
    int(__cdecl* NodeSetText)(WXL_XmlNode node, const char* text);
    /// Replaces the attribute, its name compared without case, or adds it after the others. A null value takes it away; the
    /// answer is 1 when there was none. 0 for an empty name.
    int(__cdecl* NodeSetAttribute)(WXL_XmlNode node, const char* name, const char* value);
    // A place is a parent and one of its children, `before`, null for the last place. A `before` that is no child of
    // `parent` is refused.
    /// A new element without attributes; null for an empty name.
    WXL_XmlNode(__cdecl* NodeAdd)(WXL_XmlNode parent, WXL_XmlNode before, const char* name);
    /// A copy of the element with all that is under it. It may go under the element itself.
    WXL_XmlNode(__cdecl* NodeCopy)(WXL_XmlNode node, WXL_XmlNode parent, WXL_XmlNode before);
    /// 0 for the root, and for a place under the element itself.
    int(__cdecl* NodeMove)(WXL_XmlNode node, WXL_XmlNode parent, WXL_XmlNode before);
    /// 0 for the root. The element and all under it may be read until the function returns, in this one and in those called
    /// after it for this file, and have no other use; its own parent and next are null.
    int(__cdecl* NodeRemove)(WXL_XmlNode node);

    /// Calls `fn` for each script file: a line of a table of contents, a Script or an Include element. Never for a file
    /// under the WTF folder, where the saved variables are, however its name is written, nor for a text that is no file:
    /// what a script, the core or an extension runs, and a script written in an interface file, which is the text of an
    /// element of OnFile. The answers are OnFile's.
    int(__cdecl* OnSource)(WXL_XmlSourceFn fn, void* user);
    /// Gives another text for the file, copied now; the last one counts, and `source` then names it. It is compiled under
    /// the name of the file and runs with its security, and the checksum of the interface stays the one of the file as it
    /// was read. An empty text is a script that does nothing. 1; 0 for a null text and outside the call `source` was given
    /// to.
    int(__cdecl* SourceSetText)(WXL_XmlSource* source, const char* text, uint32_t size);
} WXL_XmlApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_XML_API_H */
