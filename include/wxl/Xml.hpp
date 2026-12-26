// SPDX-License-Identifier: GPL-3.0-or-later
// Words of the interface files in C++, over the core's wxl.xml service: an attribute or a block the client does not
// read, declared with the type of widgets it holds for and a function. No hook, no address, no script stack, and the
// same source for the 32-bit and the 64-bit client.
//
//     wxl::Service<wxl::Xml> xml;
//     xml->Attribute("Region", "parentArray", [](wxl::XmlCall& call, std::string_view value) {
//         call.Append(call.Self().Parent(), value, call.Self(), wxl::XmlCall::Once);
//     });
//     xml->Block("Region", "KeyValues", [](wxl::XmlCall& call, wxl::XmlNode block) { ... }, wxl::After("mixin"));
//
// And the files themselves, before the client loads them:
//
//     xml->OnFile([](wxl::XmlFile& file) {
//         for (wxl::XmlNode element : file.Root().Children())
//             if (element.Is("EventFrame")) element.SetName("Frame");
//     });
//     xml->OnSource([](wxl::XmlSource& source) {
//         if (source.Name().ends_with("Mine.lua")) source.SetText("local mine = true; " + std::string(source.Text()));
//     });

#pragma once

#include "wxl/Script.hpp"
#include "wxl/abi/Xml.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>

namespace wxl
{
    /// When a word runs. Base, the default: once for each level that says it, templates first, as soon as the client
    /// has read what every region reads of it (size, anchors, parentKey, animations) and before what the widget's
    /// class reads (layers and their regions, scripts): the moment to write fields, which the regions of the same
    /// level then find. For an animation group and an animation Base is After. After: the same, once everything the
    /// client reads of the level is read. Whole: once for the widget, with the last value said, before its OnLoad.
    /// Done: once for each level, when the outermost element being made is made and the OnLoad scripts have run.
    enum class When : uint32_t
    {
        Base  = WXL_XML_BASE,
        After = WXL_XML_AFTER,
        Whole = WXL_XML_WHOLE,
        Done  = WXL_XML_DONE,
    };

    /// An option of a declaration: the word runs after the words of this name in the same moment.
    struct After
    {
        const char* name;
        explicit constexpr After(const char* word) : name(word) {}
    };
    /// An option of a declaration: the client reads the word itself, and this one runs as well.
    struct TakesOver
    {
    };
    /// An option of a word at When::Done: it is tried earlier too, when its level is read and before the OnLoad of
    /// each frame made while it waits. Its function returns bool: false is "not yet, ask again". XmlCall::Last says
    /// that the try is the last one.
    struct Early
    {
    };

    /// An option of XmlCall::Call and CallOfType, before the widget: a script error the method raises is one line in the log, with
    /// the method, the widget and the text, and does not reach the client's error handler.
    struct Logged
    {
    };

    /// A key or a value of XmlCall::Set, a value of Append and Call: the global the path leads to ("A", "A.B.C"), nil
    /// as soon as a step is no table. The text is read during the call it is given to.
    struct Global
    {
        std::string_view path;
        explicit constexpr Global(std::string_view where) : path(where) {}
    };

    namespace detail
    {
        template <class T>
        concept XmlValue = ScriptValue<T> || std::is_same_v<T, Global>;

        template <XmlValue T>
        WXL_ScriptValue ToXmlValue(const T& value)
        {
            if constexpr (std::is_same_v<T, Global>)
            {
                WXL_ScriptValue out{};
                out.type  = WXL_XML_GLOBAL;
                out.bytes = value.path.data();
                out.size  = static_cast<uint32_t>(value.path.size());
                return out;
            }
            else return ToScriptValue(value);
        }

        /// Whether `api` has OnFile, OnSource and what goes with them: a core published before them has a shorter table.
        inline bool XmlFiles(const WXL_XmlApi* api)
        {
            return api && api->structSize >= offsetof(WXL_XmlApi, SourceSetText) + sizeof api->SourceSetText;
        }
    }

    /// An element of an interface file, good during the call it was given to. Read only in a word; in a function of
    /// Xml::OnFile the elements of the file may be changed.
    class XmlNode
    {
    public:
        XmlNode() = default;
        XmlNode(const WXL_XmlApi* api, WXL_XmlNode node) : m_api(api), m_node(node) {}

        explicit operator bool() const { return m_api && m_node; }
        WXL_XmlNode Raw() const { return m_node; }

        std::string_view Name() const { return View(m_node ? m_api->NodeName(m_node) : nullptr); }
        std::string_view Text() const { return View(m_node ? m_api->NodeText(m_node) : nullptr); }
        /// The text of an attribute, its name compared without case; empty when the element does not say it.
        std::string_view Attribute(const char* name) const { return View(m_node ? m_api->NodeAttribute(m_node, name) : nullptr); }
        bool             Has(const char* name) const { return m_node && m_api->NodeAttribute(m_node, name) != nullptr; }
        /// Whether the element is called `name`, without case.
        bool Is(std::string_view name) const
        {
            const std::string_view own = Name();
            if (own.size() != name.size()) return false;
            for (size_t i = 0; i < own.size(); ++i)
                if ((own[i] | 0x20) != (name[i] | 0x20)) return false;
            return true;
        }

        XmlNode Parent() const { return m_node ? XmlNode(m_api, m_api->NodeParent(m_node)) : XmlNode(); }
        XmlNode First() const { return m_node ? XmlNode(m_api, m_api->NodeFirstChild(m_node)) : XmlNode(); }
        XmlNode Next() const { return m_node ? XmlNode(m_api, m_api->NodeNext(m_node)) : XmlNode(); }
        /// The first child called `name`; an empty node when there is none.
        XmlNode Child(std::string_view name) const
        {
            for (XmlNode child = First(); child; child = child.Next())
                if (child.Is(name)) return child;
            return {};
        }

        /// The children, for a range for: `for (XmlNode pair : block.Children())`.
        class Range;
        Range Children() const;

        // ---- the changes ---------------------------------------------------------------------------------------
        // In the function of Xml::OnFile that runs, innermost, on the elements of its own file. Anywhere else, on an
        // element that was removed and on a core without them, each answers false or an empty node and changes nothing.
        // Names and texts are copied; a text read before is good until its element changes.

        /// False for an empty name.
        bool SetName(std::string_view name) const { return Can() && m_api->NodeSetName(m_node, std::string(name).c_str()) != 0; }
        /// The text of the element, the body of a script written in the file; an empty one takes it away.
        bool SetText(std::string_view text) const { return Can() && m_api->NodeSetText(m_node, std::string(text).c_str()) != 0; }
        /// Replaces the attribute, or adds it after the others.
        bool SetAttribute(std::string_view name, std::string_view value) const
        {
            return Can() && m_api->NodeSetAttribute(m_node, std::string(name).c_str(), std::string(value).c_str()) != 0;
        }
        /// True also when the element did not say it.
        bool RemoveAttribute(std::string_view name) const
        {
            return Can() && m_api->NodeSetAttribute(m_node, std::string(name).c_str(), nullptr) != 0;
        }
        /// A new child called `name`, in front of the child `before`, or last for an empty node. An empty node when refused.
        XmlNode Add(std::string_view name) const { return Add(name, XmlNode()); }
        XmlNode Add(std::string_view name, XmlNode before) const
        {
            return Can() ? XmlNode(m_api, m_api->NodeAdd(m_node, before.m_node, std::string(name).c_str())) : XmlNode();
        }
        /// A copy of this element, with all that is under it, among the children of `parent`, placed as Add does. The parent
        /// may be the element itself.
        XmlNode CopyTo(XmlNode parent) const { return CopyTo(parent, XmlNode()); }
        XmlNode CopyTo(XmlNode parent, XmlNode before) const
        {
            return Can() ? XmlNode(m_api, m_api->NodeCopy(m_node, parent.m_node, before.m_node)) : XmlNode();
        }
        /// Moves the element with all that is under it. False for the root, and for a place under the element itself.
        bool MoveTo(XmlNode parent) const { return MoveTo(parent, XmlNode()); }
        bool MoveTo(XmlNode parent, XmlNode before) const
        {
            return Can() && m_api->NodeMove(m_node, parent.m_node, before.m_node) != 0;
        }
        /// Takes the element out with all that is under it: it may be read until the function returns, and nothing else.
        /// False for the root. In a loop over Children take the next one first.
        bool Remove() const { return Can() && m_api->NodeRemove(m_node) != 0; }

        friend bool operator==(const XmlNode& a, const XmlNode& b) { return a.m_node == b.m_node; }

    private:
        static std::string_view View(const char* text) { return text ? std::string_view(text) : std::string_view(); }
        bool                    Can() const { return m_node && detail::XmlFiles(m_api); }

        const WXL_XmlApi* m_api  = nullptr;
        WXL_XmlNode       m_node = nullptr;
    };

    class XmlNode::Range
    {
    public:
        class Iterator
        {
        public:
            explicit Iterator(XmlNode at) : m_at(at) {}
            XmlNode   operator*() const { return m_at; }
            Iterator& operator++()
            {
                m_at = m_at.Next();
                return *this;
            }
            bool operator!=(const Iterator& other) const { return m_at.Raw() != other.m_at.Raw(); }

        private:
            XmlNode m_at;
        };
        explicit Range(XmlNode first) : m_first(first) {}
        Iterator begin() const { return Iterator(m_first); }
        Iterator end() const { return Iterator(XmlNode()); }

    private:
        XmlNode m_first;
    };
    inline XmlNode::Range XmlNode::Children() const { return Range(First()); }

    /// One interface file, parsed and not loaded yet: what a function of Xml::OnFile is given. Valid until it returns.
    class XmlFile
    {
    public:
        XmlFile(const WXL_XmlApi* api, const WXL_XmlFile* file) : m_api(api), m_file(file) {}
        XmlFile(const XmlFile&)            = delete;
        XmlFile& operator=(const XmlFile&) = delete;

        /// The name the client opened.
        std::string_view Name() const { return m_file->file ? std::string_view(m_file->file) : std::string_view(); }
        /// The outermost element, Ui.
        XmlNode Root() const { return XmlNode(m_api, m_file->root); }

    private:
        const WXL_XmlApi*  m_api;
        const WXL_XmlFile* m_file;
    };

    /// One script file, read and not compiled yet: what a function of Xml::OnSource is given. Valid until it returns.
    class XmlSource
    {
    public:
        XmlSource(const WXL_XmlApi* api, WXL_XmlSource* source) : m_api(api), m_source(source) {}
        XmlSource(const XmlSource&)            = delete;
        XmlSource& operator=(const XmlSource&) = delete;

        /// The name the client opened.
        std::string_view Name() const { return m_source->file ? std::string_view(m_source->file) : std::string_view(); }
        /// The bytes of the file, or what was given in their place. Good until SetText.
        std::string_view Text() const { return m_source->text ? std::string_view(m_source->text, m_source->size) : std::string_view(); }
        /// Another text for the file, copied now. It runs under the name and with the security of the file.
        bool SetText(std::string_view text)
        {
            return m_api->SourceSetText(m_source, text.data() ? text.data() : "", static_cast<uint32_t>(text.size())) != 0;
        }

    private:
        const WXL_XmlApi* m_api;
        WXL_XmlSource*    m_source;
    };

    /// One call of a word: the widget, the node, and what the word may do on widgets. Valid until the function
    /// returns. Fields are read and written raw, and nothing here raises a script error.
    ///
    /// The function runs with the security of the level that said the word (its template's, else the one in place
    /// when the level was read), at every moment. What it writes takes that security, and an addon's once it
    /// has read a value an addon wrote.
    class XmlCall
    {
    public:
        /// For Append: a value the array already holds is not added again.
        static constexpr uint32_t Once = WXL_XML_APPEND_ONCE;
        /// For Mixin: a field the widget already has is kept.
        static constexpr uint32_t Keep = WXL_XML_MIXIN_KEEP;

        XmlCall(const WXL_XmlApi* api, WXL_XmlCall* call) : m_api(api), m_call(call) {}
        XmlCall(const XmlCall&)            = delete;
        XmlCall& operator=(const XmlCall&) = delete;

        /// The widget the level belongs to.
        Widget Self() const { return Widget(detail::ScriptApi(), m_call->widget); }
        /// The element or the template whose level says the word. At Whole and Done it has no parent and no next element.
        XmlNode Level() const { return XmlNode(m_api, m_call->level); }
        /// The element that holds the attribute (the level, or the child the path leads to); a block: the block.
        XmlNode Node() const { return XmlNode(m_api, m_call->node); }
        /// A word with Early: whether this try is the last one.
        bool Last() const { return (m_call->flags & WXL_XML_CALL_LAST) != 0; }
        /// Whether the code the function runs as is the client's own.
        bool Secure() const { return m_api->Secure(m_call) != 0; }

        /// widget[key] = value: a number, a boolean, a text, nullptr, a Widget or a Global. The key is a text, a
        /// number, a boolean or a Global. `scope` names one or more global tables, separated by ',': the first that
        /// is a table is where the first name of a Global is looked for, along its `__index`, before the globals.
        template <detail::XmlValue K, detail::XmlValue V>
        bool Set(const Widget& widget, const K& key, const V& value, const char* scope = nullptr)
        {
            const WXL_ScriptValue k = detail::ToXmlValue(key), v = detail::ToXmlValue(value);
            return m_api->SetField(m_call, widget.Id(), &k, &v, scope) != 0;
        }
        /// Copies the fields of the global table `path` leads to into the widget; with Keep, only the ones it does
        /// not have. How many were written; -1 when there is no such table. `scope` as for Set.
        int Mixin(const Widget& widget, std::string_view path, uint32_t flags = 0, const char* scope = nullptr)
        {
            return m_api->Mixin(m_call, widget.Id(), std::string(path).c_str(), scope, flags);
        }
        /// Adds `value` at the end of the array widget[field], made when needed. With Once, a value already there is
        /// not added again. True when it is there afterwards.
        template <detail::XmlValue V>
        bool Append(const Widget& widget, std::string_view field, const V& value, uint32_t flags = 0)
        {
            const WXL_ScriptValue v = detail::ToXmlValue(value);
            return m_api->Append(m_call, widget.Id(), std::string(field).c_str(), &v, flags) >= 0;
        }
        /// The widget that widget[key] is; empty for anything else.
        Widget Field(const Widget& widget, std::string_view key) const
        {
            return Widget(detail::ScriptApi(), m_api->FieldWidget(m_call, widget.Id(), std::string(key).c_str()));
        }
        /// Calls widget:method(values...): the field of that name when the widget has one, else the method of its
        /// type. False when there is none, and when it raised a script error, which goes where the client sends them.
        template <detail::XmlValue... A>
        bool Call(const Widget& widget, const char* method, const A&... values)
        {
            return CallWith(0, widget, method, values...);
        }
        /// The same with its script error in the log alone.
        template <detail::XmlValue... A>
        bool Call(Logged, const Widget& widget, const char* method, const A&... values)
        {
            return CallWith(WXL_XML_CALL_LOGS, widget, method, values...);
        }
        /// The same with the method of the widget's type in every case, whatever field of the widget has its name.
        template <detail::XmlValue... A>
        bool CallOfType(const Widget& widget, const char* method, const A&... values)
        {
            return CallWith(WXL_XML_CALL_OF_TYPE, widget, method, values...);
        }
        template <detail::XmlValue... A>
        bool CallOfType(Logged, const Widget& widget, const char* method, const A&... values)
        {
            return CallWith(WXL_XML_CALL_OF_TYPE | WXL_XML_CALL_LOGS, widget, method, values...);
        }
        /// One more level for the widget of this call: the words of the template `name`, a template the client was
        /// not given. In a call at Base or After, for a texture, a font string, an animation group or an animation.
        /// A 64-bit core has the client read the level too, and takes none at Base for a texture or a font string; a 32-bit
        /// core runs the words only.
        bool Template(std::string_view name) { return m_api->Template(m_call, std::string(name).c_str()) != 0; }

    private:
        template <class... A>
        bool CallWith(uint32_t flags, const Widget& widget, const char* method, const A&... values)
        {
            if constexpr (sizeof...(A) == 0) return m_api->CallMethod(m_call, widget.Id(), method, nullptr, 0, flags) != 0;
            else
            {
                const WXL_ScriptValue list[] = { detail::ToXmlValue(values)... };
                return m_api->CallMethod(m_call, widget.Id(), method, list, static_cast<uint32_t>(sizeof...(A)), flags) != 0;
            }
        }

        const WXL_XmlApi* m_api;
        WXL_XmlCall*      m_call;
    };

    namespace detail
    {
        /// The most After a declaration may have.
        inline constexpr size_t kXmlAfters = 8;
        template <class... O>
        inline constexpr bool XmlAftersFit = (size_t{ 0 } + ... + size_t{ std::is_same_v<O, wxl::After> }) <= kXmlAfters;

        struct XmlOptions
        {
            uint32_t    when  = WXL_XML_BASE;
            uint32_t    flags = 0;
            const char* after[kXmlAfters]{};
            uint32_t    afterCount = 0;

            void Take(When when_) { when = static_cast<uint32_t>(when_); }
            void Take(wxl::After option)
            {
                after[afterCount++] = option.name;
            }
            void Take(TakesOver) { flags |= WXL_XML_TAKES_OVER; }
            void Take(Early) { flags |= WXL_XML_EARLY; }
        };

        template <class T>
        concept XmlOption = std::is_same_v<T, When> || std::is_same_v<T, wxl::After> || std::is_same_v<T, TakesOver> ||
                            std::is_same_v<T, Early>;

        /// What a word's function is given: the text of an attribute, or the block.
        template <class F>
        concept XmlAttributeFn = std::is_invocable_v<F, XmlCall&, std::string_view>;
        template <class F>
        concept XmlBlockFn = std::is_invocable_v<F, XmlCall&, XmlNode>;

        /// Runs `F` on a call: a function that returns bool answers "not yet" with false, any other is handled.
        template <class F, class Arg>
        int RunXmlWord(const WXL_XmlApi* api, WXL_XmlCall* raw, Arg&& arg)
        {
            XmlCall call(api, raw);
            if constexpr (std::is_same_v<std::invoke_result_t<F, XmlCall&, Arg>, bool>)
                return F{}(call, std::forward<Arg>(arg)) ? WXL_XML_HANDLED : WXL_XML_NOT_YET;
            else
            {
                F{}(call, std::forward<Arg>(arg));
                return WXL_XML_HANDLED;
            }
        }
    }

    /// The core's service of words ("wxl.xml"): `Service<Xml> xml;`, used from the extension's start. Main thread
    /// only. A declaration holds for the whole session. Refused, it answers an error: Error::Denied when another
    /// extension holds the word for this type, one of its bases or one made from it (the log names it), or when the
    /// client reads the word itself and the declaration has no TakesOver; Error::InvalidArgument for a bad name and
    /// for an After that would make a loop.
    ///
    /// The function is a lambda without captures. Options, in any order after it: a When (Base by default),
    /// After("word"), eight at most, TakesOver(), Early().
    class Xml
    {
    public:
        Xml() = default;
        explicit Xml(const WXL_XmlApi* api) : m_api(api) {}

        /// An attribute of the element of every widget of `type`: f(XmlCall&, std::string_view value).
        template <detail::XmlAttributeFn F, detail::XmlOption... O>
        Result<void> Attribute(const char* type, const char* name, F f, O... options) const
        {
            return Attribute(type, nullptr, name, f, options...);
        }
        /// An attribute of a child element, by its path from the element of the widget ("Anchors/Anchor"): the
        /// function runs once for each such child that says it, and XmlCall::Node is that child.
        template <detail::XmlAttributeFn F, detail::XmlOption... O>
        Result<void> Attribute(const char* type, const char* path, const char* name, F, O... options) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Attribute: the function captures nothing (the core keeps a plain function)");
            return Declare(WXL_XML_ATTRIBUTE, type, path, name, [](WXL_XmlCall* raw) -> int {
                int answer = WXL_XML_HANDLED;
                detail::Boundary([raw, &answer] {
                    answer = detail::RunXmlWord<F>(Table(), raw, std::string_view(raw->value ? raw->value : ""));
                });
                return answer;
            }, options...);
        }

        /// A child element of the element of every widget of `type`, with all it holds: f(XmlCall&, XmlNode block).
        /// `name` may be a path ("Layers/Layer"): the last name is the block's.
        template <detail::XmlBlockFn F, detail::XmlOption... O>
        Result<void> Block(const char* type, const char* name, F, O... options) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Block: the function captures nothing (the core keeps a plain function)");
            const std::string_view whole = name ? name : "";
            const size_t           cut   = whole.rfind('/');
            const std::string      path(cut == std::string_view::npos ? std::string_view() : whole.substr(0, cut));
            const std::string      last(cut == std::string_view::npos ? whole : whole.substr(cut + 1));
            return Declare(WXL_XML_BLOCK, type, path.c_str(), last.c_str(), [](WXL_XmlCall* raw) -> int {
                int answer = WXL_XML_HANDLED;
                detail::Boundary([raw, &answer] { answer = detail::RunXmlWord<F>(Table(), raw, XmlNode(Table(), raw->node)); });
                return answer;
            }, options...);
        }

        /// Whether this core tells the files: OnFile and OnSource answer Error::Unsupported when it does not.
        bool CanSeeFiles() const { return detail::XmlFiles(m_api); }

        /// f(XmlFile&) for each interface file, parsed and not loaded yet: its tree may be changed there. Several functions
        /// are called in the order they were given, whoever gave them, each on what the one before left. Kept for the
        /// whole session. The function runs as the client's own code, and what it puts in the tree is loaded with the
        /// security of the file. A fault or an exception disables the extension alone, and the file is loaded.
        template <class F>
            requires std::is_invocable_v<F, XmlFile&>
        Result<void> OnFile(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "OnFile: the function captures nothing (the core keeps a plain function)");
            if (!detail::XmlFiles(m_api)) return Error::Unsupported;
            Table() = m_api;
            return Answer(m_api->OnFile([](WXL_XmlFile* raw) {
                detail::Boundary([raw] {
                    XmlFile file(Table(), raw);
                    (void)F{}(file);
                });
            }, nullptr));
        }

        /// f(XmlSource&) for each script file, read and not compiled yet: XmlSource::SetText gives another text. Never for a
        /// file of the WTF folder, nor for a text that is no file; a script written in an interface file is the text of
        /// an element of OnFile. The rest is as for OnFile.
        template <class F>
            requires std::is_invocable_v<F, XmlSource&>
        Result<void> OnSource(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "OnSource: the function captures nothing (the core keeps a plain function)");
            if (!detail::XmlFiles(m_api)) return Error::Unsupported;
            Table() = m_api;
            return Answer(m_api->OnSource([](WXL_XmlSource* raw) {
                detail::Boundary([raw] {
                    XmlSource source(Table(), raw);
                    (void)F{}(source);
                });
            }, nullptr));
        }

    private:
        static Result<void> Answer(int status)
        {
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }

        /// The table the functions of this extension's words use: the one its first declaration went to.
        static const WXL_XmlApi*& Table()
        {
            static const WXL_XmlApi* table = nullptr;
            return table;
        }

        template <class... O>
        Result<void> Declare(uint32_t kind, const char* type, const char* path, const char* name, WXL_XmlWordFn fn,
                             O... options) const
        {
            static_assert(detail::XmlAftersFit<O...>, "a word runs after eight others at most");
            if (!m_api) return Error::Unsupported;
            Table() = m_api;
            detail::XmlOptions taken;
            (taken.Take(options), ...);
            WXL_XmlWord word{};
            word.structSize = sizeof word;
            word.kind       = kind;
            word.type       = type;
            word.path       = path;
            word.name       = name;
            word.when       = taken.when;
            word.flags      = taken.flags;
            word.after      = taken.afterCount ? taken.after : nullptr;
            word.afterCount = taken.afterCount;
            word.fn         = fn;
            return Answer(m_api->Declare(&word));
        }

        const WXL_XmlApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Xml>
    {
        using Table                           = WXL_XmlApi;
        static constexpr const char* kName    = WXL_XML_API_NAME;
        static constexpr uint32_t    kVersion = WXL_XML_API_VERSION;
    };
}
