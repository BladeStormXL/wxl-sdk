// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.xml service: words of the interface files. An extension declares an attribute or a block the client does
// not read, with the type of widgets it holds for, and a function the core calls for each level of each widget that
// says it. The same table in a 32-bit and a 64-bit core. A core that does not publish the service has no words: an
// extension that finds none goes on without them.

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
/// AFTER: once for each level that says it, the templates first, then the element. Everything the client reads of
/// the level is read, the part of the widget's class included.
/// WHOLE: once for the widget, with what the last level that said it said. Every level is read; the OnLoad of the
/// widget has not run.
/// DONE: once for each level that says it, when the outermost element being made is made: everything inside it
/// exists and the OnLoad scripts have run. A level whose widget is gone by then is dropped.
#define WXL_XML_AFTER 0u
#define WXL_XML_WHOLE 1u
#define WXL_XML_DONE  2u

/// The word is one the client reads itself: the client still reads it, and the word runs as well. Without this flag
/// such a word is refused.
#define WXL_XML_TAKES_OVER 1u
/// A word at DONE is tried earlier too: when its level is read, then before the OnLoad of each frame made while it
/// waits. An early try that answers WXL_XML_NOT_YET is asked again; the last try is the one at DONE, and has
/// WXL_XML_CALL_LAST. A try that answers WXL_XML_HANDLED is the last one.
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

/// An element of an interface file, with its attributes and children; null is none. Read only, and good during the
/// call of the word it was given to: never kept.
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
    uint32_t    when;  ///< WXL_XML_AFTER, WXL_XML_WHOLE or WXL_XML_DONE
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
    // Texts are valid during the call of the word. Every read answers null or 0 for a null node.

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
    // script error is raised. A key or a value is a WXL_ScriptValue that is nil, a boolean, a number, a string or a
    // widget; a table or an object is nil.
    //
    // Security. The function runs with the security of the level that said the word, kept from the time the level
    // was read: that of the template when the level is a template's, else the one in place then, a calling script's
    // included. It is the same at WHOLE and at DONE, which run later. What the function writes takes that security;
    // once it has read a value an addon wrote, what it writes afterwards in this call is that addon's. The security
    // in place before the call is put back after it. One case differs, as for the client's own reading of the
    // element: at AFTER on the element itself, when a script made the element, a read of an addon's value leaves
    // the rest of that script the addon's.

    /// Nonzero while the code the function runs as is the client's own.
    int(__cdecl* Secure)(WXL_XmlCall* call);
    /// widget[key] = value. A nil key is refused. Nonzero when written.
    int(__cdecl* SetField)(WXL_XmlCall* call, WXL_Widget widget, const WXL_ScriptValue* key, const WXL_ScriptValue* value);
    /// widget[key] = the global `path` leads to: "A" is the global A, "A.B.C" its field B's field C, nil as soon as
    /// a step is no table. With `scope` (may be null), the first name is looked for in the global table of that
    /// name before the globals, and in the tables its `__index` chain leads to. Nonzero when written, nil included.
    int(__cdecl* SetFieldGlobal)(WXL_XmlCall* call, WXL_Widget widget, const WXL_ScriptValue* key, const char* path,
                                 const char* scope);
    /// Copies every field of the table `path` leads to (as SetFieldGlobal finds it) into the widget, over the fields
    /// it has, or beside them with WXL_XML_MIXIN_KEEP. How many were written; -1 when the path leads to no table.
    int(__cdecl* Mixin)(WXL_XmlCall* call, WXL_Widget widget, const char* path, const char* scope, uint32_t flags);
    /// Adds `value` at the end of the array widget[field], made when the field holds no table. 1 when added, 0 when
    /// it was there already (WXL_XML_APPEND_ONCE), -1 when refused.
    int(__cdecl* Append)(WXL_XmlCall* call, WXL_Widget widget, const char* field, const WXL_ScriptValue* value,
                         uint32_t flags);
    /// The widget that widget[key] is; 0 for anything else.
    WXL_Widget(__cdecl* FieldWidget)(WXL_XmlCall* call, WXL_Widget widget, const char* key);
    /// Calls widget:method(values...). The method is the field of that name of the widget when it has one, else the
    /// method of its type; a field an addon wrote runs as that addon's code. Its results are dropped. A script error
    /// in it goes where the client sends script errors, and the answer is 0; 0 also when there is no such function;
    /// nonzero when it returned. The method may run anything, the end of any widget included.
    int(__cdecl* CallMethod)(WXL_XmlCall* call, WXL_Widget widget, const char* method, const WXL_ScriptValue* values,
                             uint32_t count);
} WXL_XmlApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_XML_API_H */
