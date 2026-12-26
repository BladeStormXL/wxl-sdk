// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-xml-check.exe: the C++ names of wxl.xml over a table that stands in for the core's. What a declaration gives the
// core, what a word's function is given, and what it answers. Built for both clients: no address, no script state.

#include "wxl/Xml.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    /// A node: a name, one attribute, a first child and a next one.
    struct FakeNode
    {
        const char* name;
        const char* key;
        const char* value;
        FakeNode*   child;
        FakeNode*   next;
    };
    const FakeNode* Of(WXL_XmlNode node) { return reinterpret_cast<const FakeNode*>(node); }
    WXL_XmlNode     Raw(const FakeNode* node) { return reinterpret_cast<WXL_XmlNode>(node); }

    struct Declared
    {
        WXL_XmlWord              word;
        std::string              type, path, name;
        std::vector<std::string> after;
    };
    std::vector<Declared> g_declared;
    int                   g_status = WXL_OK;
    std::string           g_did;

    int __cdecl Declare(const WXL_XmlWord* word)
    {
        if (g_status != WXL_OK) return g_status;
        Declared one{ *word, word->type, word->path ? word->path : "", word->name, {} };
        for (uint32_t i = 0; i < word->afterCount; ++i) one.after.push_back(word->after[i]);
        g_declared.push_back(one);
        return WXL_OK;
    }
    const char* __cdecl NodeName(WXL_XmlNode node) { return Of(node)->name; }
    const char* __cdecl NodeText(WXL_XmlNode) { return nullptr; }
    const char* __cdecl NodeAttribute(WXL_XmlNode node, const char* name)
    {
        return Of(node)->key && _stricmp(Of(node)->key, name) == 0 ? Of(node)->value : nullptr;
    }
    int __cdecl         NodeAttributeAt(WXL_XmlNode, uint32_t, const char**, const char**) { return 0; }
    WXL_XmlNode __cdecl NodeParent(WXL_XmlNode) { return nullptr; }
    WXL_XmlNode __cdecl NodeFirstChild(WXL_XmlNode node) { return Raw(Of(node)->child); }
    WXL_XmlNode __cdecl NodeNext(WXL_XmlNode node) { return Raw(Of(node)->next); }
    int __cdecl         Secure(WXL_XmlCall*) { return 1; }
    std::string Told(const WXL_ScriptValue* value)
    {
        if (value->type == WXL_XML_GLOBAL) return "global " + std::string(value->bytes, value->size);
        return value->type == 4 ? std::string(value->bytes, value->size) : std::to_string(value->number);
    }
    int __cdecl SetField(WXL_XmlCall*, WXL_Widget widget, const WXL_ScriptValue* key, const WXL_ScriptValue* value, const char* scope)
    {
        g_did += "set " + std::to_string(widget) + " " + Told(key) + "=" + Told(value) + (scope ? std::string(" in ") + scope : "") + ";";
        return 1;
    }
    int __cdecl Mixin(WXL_XmlCall*, WXL_Widget, const char* path, const char*, uint32_t flags)
    {
        g_did += std::string("mixin ") + path + (flags & WXL_XML_MIXIN_KEEP ? " keep;" : ";");
        return 2;
    }
    int __cdecl Append(WXL_XmlCall*, WXL_Widget, const char* field, const WXL_ScriptValue* value, uint32_t flags)
    {
        g_did += std::string("append ") + field + (value->type == WXL_SCRIPT_WIDGET ? " widget" : " value") +
                 (flags & WXL_XML_APPEND_ONCE ? " once;" : ";");
        return 1;
    }
    WXL_Widget __cdecl FieldWidget(WXL_XmlCall*, WXL_Widget, const char*) { return 9; }
    int __cdecl        CallMethod(WXL_XmlCall*, WXL_Widget, const char* method, const WXL_ScriptValue*, uint32_t count, uint32_t flags)
    {
        g_did += std::string("call ") + method + " " + std::to_string(count) + (flags & WXL_XML_CALL_OF_TYPE ? " of type" : "") +
                 (flags & WXL_XML_CALL_LOGS ? " logged;" : ";");
        return 1;
    }
    int __cdecl Template(WXL_XmlCall*, const char* name)
    {
        g_did += std::string("template ") + name + ";";
        return 1;
    }

    // ---- the files: what each call was given
    std::vector<std::pair<WXL_XmlFileFn, void*>>   g_files;
    std::vector<std::pair<WXL_XmlSourceFn, void*>> g_sources;
    std::string                                    g_given;
    FakeNode                                       g_made{ "Made", nullptr, nullptr, nullptr, nullptr };

    const char* Shown(WXL_XmlNode node) { return node ? Of(node)->name : "none"; }
    int __cdecl OnFile(WXL_XmlFileFn fn, void* user)
    {
        if (g_status == WXL_OK) g_files.emplace_back(fn, user);
        return g_status;
    }
    int __cdecl NodeSetName(WXL_XmlNode node, const char* name)
    {
        g_did += std::string("name ") + Shown(node) + "=" + name + ";";
        return *name ? 1 : 0;
    }
    int __cdecl NodeSetText(WXL_XmlNode node, const char* text)
    {
        g_did += std::string("text ") + Shown(node) + "=" + text + ";";
        return 1;
    }
    int __cdecl NodeSetAttribute(WXL_XmlNode node, const char* name, const char* value)
    {
        g_did += std::string("attribute ") + Shown(node) + " " + name + (value ? std::string("=") + value : " away") + ";";
        return 1;
    }
    WXL_XmlNode __cdecl NodeAdd(WXL_XmlNode parent, WXL_XmlNode before, const char* name)
    {
        g_did += std::string("add ") + name + " in " + Shown(parent) + " before " + Shown(before) + ";";
        return Raw(&g_made);
    }
    WXL_XmlNode __cdecl NodeCopy(WXL_XmlNode node, WXL_XmlNode parent, WXL_XmlNode before)
    {
        g_did += std::string("copy ") + Shown(node) + " in " + Shown(parent) + " before " + Shown(before) + ";";
        return Raw(&g_made);
    }
    int __cdecl NodeMove(WXL_XmlNode node, WXL_XmlNode parent, WXL_XmlNode before)
    {
        g_did += std::string("move ") + Shown(node) + " in " + Shown(parent) + " before " + Shown(before) + ";";
        return 0;
    }
    int __cdecl NodeRemove(WXL_XmlNode node)
    {
        g_did += std::string("remove ") + Shown(node) + ";";
        return 1;
    }
    int __cdecl OnSource(WXL_XmlSourceFn fn, void* user)
    {
        if (g_status == WXL_OK) g_sources.emplace_back(fn, user);
        return g_status;
    }
    int __cdecl SourceSetText(WXL_XmlSource* source, const char* text, uint32_t size)
    {
        g_given      = std::string(text, size);
        source->text = g_given.data();
        source->size = size;
        return 1;
    }

    const WXL_XmlApi g_table = { sizeof(WXL_XmlApi), WXL_XML_API_VERSION, &Declare, &NodeName, &NodeText, &NodeAttribute,
                                 &NodeAttributeAt,   &NodeParent,         &NodeFirstChild, &NodeNext, &Secure, &SetField,
                                 &Mixin,             &Append,             &FieldWidget, &CallMethod, &Template, &OnFile,
                                 &NodeSetName,       &NodeSetText,        &NodeSetAttribute, &NodeAdd, &NodeCopy, &NodeMove,
                                 &NodeRemove,        &OnSource,           &SourceSetText };

    int Run(const Declared& declared, WXL_XmlNode level, WXL_XmlNode node, const char* value, uint32_t flags = 0)
    {
        WXL_XmlCall call{ sizeof(WXL_XmlCall), flags, 7, level, node, value, nullptr };
        return declared.word.fn(&call);
    }
}

/// Eight After in a declaration and no more: a ninth does not compile.
static_assert(detail::XmlAftersFit<After, After, After, After, When, After, After, After, After, TakesOver>);
static_assert(!detail::XmlAftersFit<After, After, After, After, After, After, After, After, After>);

int main()
{
    const Xml xml(&g_table);
    CHECK(Xml().Attribute("Frame", "x", [](XmlCall&, std::string_view) {}).Code() == Error::Unsupported);

    CHECK(xml.Attribute("Region", "parentArray", [](XmlCall& call, std::string_view value) {
        call.Append(call.Self(), value, call.Self(), XmlCall::Once);
    }).HasValue());
    CHECK(xml.Block("Region", "KeyValues", [](XmlCall& call, XmlNode block) {
        for (XmlNode pair : block.Children())
            if (pair.Is("keyvalue")) call.Set(call.Self(), pair.Attribute("key"), pair.Name());
        call.Set(call.Self(), "g", Global("A.B"), "Scope, Other");
        call.Set(call.Self(), Global("K"), 2.0);
        call.Mixin(call.Self(), "M", XmlCall::Keep);
        call.Template("Extra");
    }, After("mixin"), After("other")).HasValue());
    CHECK(xml.Attribute("Region", "Anchors/Anchor", "relativeKey", [](XmlCall& call, std::string_view value) -> bool {
        if (!call.Last() && value == "later") return false;
        if (value == "typed") return call.CallOfType(call.Self(), "SetPoint", "LEFT");
        if (value == "typed logged") return call.CallOfType(Logged(), call.Self(), "SetPoint", "LEFT", 2);
        if (value == "logged") return call.Call(Logged(), call.Self(), "SetPoint");
        return call.Call(call.Field(call.Self(), "k"), "SetPoint", "LEFT", call.Self(), 1.5, true, nullptr);
    }, When::Done, Early(), TakesOver()).HasValue());
    CHECK(xml.Block("Frame", "Layers/Layer", [](XmlCall&, XmlNode) {}, When::Whole).HasValue());
    CHECK(xml.Attribute("Frame", "late", [](XmlCall&, std::string_view) {}, When::After).HasValue());

    CHECK(g_declared.size() == 5 && g_declared[4].word.when == WXL_XML_AFTER);
    const Declared &array = g_declared[0], &keys = g_declared[1], &anchor = g_declared[2], &layer = g_declared[3];
    CHECK(array.word.kind == WXL_XML_ATTRIBUTE && array.type == "Region" && array.path.empty() && array.name == "parentArray" &&
          array.word.when == WXL_XML_BASE && array.word.flags == 0 && array.after.empty() && array.word.structSize == sizeof(WXL_XmlWord));
    CHECK(keys.word.kind == WXL_XML_BLOCK && keys.name == "KeyValues" && keys.path.empty() && keys.after.size() == 2 &&
          keys.after[0] == "mixin" && keys.after[1] == "other");
    CHECK(anchor.path == "Anchors/Anchor" && anchor.name == "relativeKey" && anchor.word.when == WXL_XML_DONE &&
          anchor.word.flags == (WXL_XML_EARLY | WXL_XML_TAKES_OVER));
    CHECK(layer.word.kind == WXL_XML_BLOCK && layer.path == "Layers" && layer.name == "Layer" && layer.word.when == WXL_XML_WHOLE);

    FakeNode second{ "KeyValue", "key", "b", nullptr, nullptr }, other{ "Other", nullptr, nullptr, nullptr, &second };
    FakeNode first{ "KeyValue", "key", "a", nullptr, &other }, block{ "KeyValues", nullptr, nullptr, &first, nullptr };
    CHECK(Run(array, Raw(&block), Raw(&block), "Parts") == WXL_XML_HANDLED && g_did == "append Parts widget once;");
    g_did.clear();
    CHECK(Run(keys, Raw(&block), Raw(&block), nullptr) == WXL_XML_HANDLED &&
          g_did == "set 7 a=KeyValue;set 7 b=KeyValue;set 7 g=global A.B in Scope, Other;set 7 global K=2.000000;mixin M keep;template Extra;");
    g_did.clear();
    // A function that returns bool: false is "not yet", and the last try is told.
    CHECK(Run(anchor, Raw(&block), Raw(&first), "later") == WXL_XML_NOT_YET && g_did.empty());
    CHECK(Run(anchor, Raw(&block), Raw(&first), "later", WXL_XML_CALL_LAST) == WXL_XML_HANDLED && g_did == "call SetPoint 5;");
    CHECK(Run(anchor, Raw(&block), Raw(&first), "now") == WXL_XML_HANDLED);
    g_did.clear();
    CHECK(Run(anchor, Raw(&block), Raw(&first), "typed") == WXL_XML_HANDLED && g_did == "call SetPoint 1 of type;");
    g_did.clear();
    CHECK(Run(anchor, Raw(&block), Raw(&first), "typed logged") == WXL_XML_HANDLED && Run(anchor, Raw(&block), Raw(&first), "logged") == WXL_XML_HANDLED &&
          g_did == "call SetPoint 2 of type logged;call SetPoint 0 logged;");

    // ---- the files ----------------------------------------------------------------------------------------------
    CHECK(xml.CanSeeFiles());
    CHECK(xml.OnFile([](XmlFile& file) {
        g_did += std::string(file.Name()) + ";";
        const XmlNode root = file.Root(), one = root.First(), two = one.Next();
        CHECK(one.SetName("Frame") && !one.SetName("") && one.SetText("body") && one.SetAttribute("name", "A") && one.RemoveAttribute("name"));
        CHECK(root.Add("New", two).Name() == "Made" && root.Add("Last") && one.CopyTo(root, two) && one.CopyTo(one));
        CHECK(!one.MoveTo(root) && two.Remove());
        CHECK(!XmlNode().SetName("x") && !XmlNode().Add("x") && !XmlNode().Remove() && !XmlNode().CopyTo(root) && !XmlNode().MoveTo(root) &&
              !XmlNode().SetText("x") && !XmlNode().SetAttribute("a", "b") && !XmlNode().RemoveAttribute("a"));
    }).HasValue() && g_files.size() == 1);
    g_did.clear();
    {
        WXL_XmlFile file{ sizeof(WXL_XmlFile), 0, "Interface\\A.xml", Raw(&block), g_files[0].second };
        g_files[0].first(&file);
    }
    CHECK(g_did == "Interface\\A.xml;name KeyValue=Frame;name KeyValue=;text KeyValue=body;attribute KeyValue name=A;"
                   "attribute KeyValue name away;add New in KeyValues before Other;add Last in KeyValues before none;"
                   "copy KeyValue in KeyValues before Other;copy KeyValue in KeyValue before none;move KeyValue in KeyValues before none;"
                   "remove Other;");

    CHECK(xml.OnSource([](XmlSource& source) {
        if (source.Name() != "Interface\\A.lua") return;
        CHECK(source.Text() == std::string_view("a\0b", 3) && source.SetText("before " + std::string(source.Text())));
        CHECK(source.Text() == std::string_view("before a\0b", 10));
        CHECK(source.SetText(std::string_view()) && source.Text().empty());
    }).HasValue() && g_sources.size() == 1);
    {
        WXL_XmlSource source{ sizeof(WXL_XmlSource), 3, "Interface\\A.lua", "a\0b", g_sources[0].second };
        g_sources[0].first(&source);
        CHECK(source.size == 0 && g_given.empty());
    }

    // A core published before the files: an error, and no member past the end of its table is read.
    {
        static WXL_XmlApi older = g_table;
        older.structSize        = offsetof(WXL_XmlApi, OnFile);
        older.OnFile            = nullptr;
        older.OnSource          = nullptr;
        older.NodeSetName       = nullptr;
        older.NodeAdd           = nullptr;
        older.NodeRemove        = nullptr;
        const Xml     before(&older);
        const XmlNode node(&older, Raw(&block));
        CHECK(!before.CanSeeFiles() && before.OnFile([](XmlFile&) {}).Code() == Error::Unsupported &&
              before.OnSource([](XmlSource&) {}).Code() == Error::Unsupported && Xml().OnFile([](XmlFile&) {}).Code() == Error::Unsupported);
        CHECK(node.Name() == "KeyValues" && !node.SetName("x") && !node.Add("x") && !node.Remove());
    }

    // What the core refuses comes back as an error.
    g_status = WXL_E_DENIED;
    CHECK(xml.Attribute("Frame", "mixin", [](XmlCall&, std::string_view) {}).Code() == Error::Denied && g_declared.size() == 5);
    CHECK(xml.OnFile([](XmlFile&) {}).Code() == Error::Denied && xml.OnSource([](XmlSource&) {}).Code() == Error::Denied &&
          g_files.size() == 1 && g_sources.size() == 1);

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
