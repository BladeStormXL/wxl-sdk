// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-lua-values-check.exe: wxl::LuaValues, wxl::LuaView and wxl::LuaList over the fake Lua values service, and the
// text form of a call's arguments.

#include "FakeCore.hpp"
#include "FakeInterface.hpp"
#include "FakeLuaValues.hpp"

#include "wxl/LuaValues.hpp"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace wxl;
using fake::ui::Value;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    Service<LuaValues> values;

    template <class T>
    Error Code(const Result<T>& result)
    {
        return result ? Error{} : result.Code();
    }

    // WXL_Check_Probe(...): runs what the case set, inside a script function.
    std::function<int(void*)> g_body;
    int __cdecl Probe(void* state) { return g_body(state); }

    /// Calls the probe with `args`; what it answered, as the log shows it, or "error".
    std::string Run(const std::vector<Value>& args, std::function<int(void*)> body, bool secure = true)
    {
        g_body = std::move(body);
        std::vector<Value> results;
        if (!fake::ui::Call("WXL_Check_Probe", args, &results, secure)) return "error";
        return fake::ui::Show(results);
    }

    size_t Height(void* state) { return fake::ui::Of(state).stack.size(); }

    /// The arguments a text gives, as the log shows them; "refused" for a text that is not in the form.
    std::string Parsed(const std::string& text)
    {
        std::vector<Value> args;
        return fake::ui::ReadArguments(text, args) ? fake::ui::Show(args) : "refused";
    }

    WXL_LuaValue Entry(int type, double number = 0, uint32_t pairs = 0)
    {
        WXL_LuaValue entry{};
        entry.type   = type;
        entry.number = number;
        entry.pairs  = pairs;
        return entry;
    }

    WXL_LuaValue Text(const char* bytes, uint32_t size)
    {
        WXL_LuaValue entry = Entry(4);
        entry.bytes        = bytes;
        entry.size         = size;
        return entry;
    }

    /// A table in a table, `depth` times: {{{}}} is of depth 3.
    Value Nested(uint32_t depth)
    {
        Value table = fake::ui::Table();
        for (uint32_t i = 1; i < depth; ++i) table = fake::ui::Array({ table });
        return table;
    }

    /// How many tables a view opens, itself included, going down the first value each time.
    uint32_t Opened(LuaView view)
    {
        uint32_t depth = 0;
        while (view.IsTable() && !view.IsCut())
        {
            ++depth;
            LuaView inner;
            for (const LuaPair pair : view.Pairs())
            {
                inner = pair.value;
                break;
            }
            view = inner;
        }
        return depth;
    }
}

int main()
{
    using namespace fake::ui;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // The service is absent until the core publishes it.
    CHECK(!values);
    PublishLuaValues();
    CHECK(values);
    if (!values) return 1;
    CHECK(g_luaApi.RegisterFunction("WXL_Check_Probe", &Probe) == 1);
    const WXL_LuaApi& lua = g_luaApi;

    // Outside a script function nothing is read or pushed, and no code is the client's own.
    {
        State   idle;
        LuaList one;
        one.Number(1);
        idle.stack.push_back(fake::ui::Number(1));
        CHECK(Code(values->Read(&idle, 1)) == Error::Denied);
        CHECK(Code(values->Push(&idle, one)) == Error::Denied && idle.stack.size() == 1);
        CHECK(!values->IsSecure(&idle));
    }

    // Plain values, by their index from the bottom or from the top; a string keeps its zero bytes.
    {
        const std::vector<Value> args = { Nil(), Boolean(true), fake::ui::Number(2.5), Bytes(std::string("a\0b", 3)),
                                          Opaque(6), String("") };
        CHECK(Run(args, [&](void* state) {
            const size_t height = Height(state);
            auto         nil = values->Read(state, 1);
            CHECK(nil && *nil && nil->IsNil() && nil->Type() == 0 && !nil->IsTable() && nil->Size() == 0);
            auto boolean = values->Read(state, 2);
            CHECK(boolean && boolean->IsBoolean() && boolean->Boolean() && boolean->Number(7) == 7);
            auto number = values->Read(state, 3);
            CHECK(number && number->IsNumber() && number->Number() == 2.5 && number->String().empty());
            CHECK(number && !number->Boolean() && number->Boolean(true));
            auto text = values->Read(state, 4);
            CHECK(text && text->IsString() && text->String() == std::string_view("a\0b", 3) && text->Number(-1) == -1);
            auto function = values->Read(state, 5);
            CHECK(function && *function && function->Type() == 6 && !function->IsNil() && function->String().empty());
            auto empty = values->Read(state, -1);
            CHECK(empty && empty->IsString() && empty->String().empty());
            auto fromTop = values->Read(state, -4);
            CHECK(fromTop && fromTop->Number() == 2.5);
            CHECK(Code(values->Read(state, 0)) == Error::InvalidArgument);
            CHECK(Code(values->Read(state, 7)) == Error::InvalidArgument);
            CHECK(Code(values->Read(state, -7)) == Error::InvalidArgument);
            CHECK(Height(state) == height);
            return 0;
        }) == "");
        // A null argument of the C call.
        Run({ Nil() }, [&](void* state) {
            const WXL_LuaValue* list  = nullptr;
            uint32_t            count = 0;
            CHECK(g_luaValuesApi.ReadValue(nullptr, 1, 0, 0, &list, &count) == WXL_E_INVALID_ARGUMENT);
            CHECK(g_luaValuesApi.ReadValue(state, 1, 0, 0, nullptr, &count) == WXL_E_INVALID_ARGUMENT);
            CHECK(g_luaValuesApi.ReadValue(state, 1, 0, 0, &list, nullptr) == WXL_E_INVALID_ARGUMENT);
            // A call that fails leaves nothing in what it was given.
            CHECK(g_luaValuesApi.ReadValue(state, 1, 0, 0, &list, &count) == WXL_OK && list && count == 1);
            CHECK(g_luaValuesApi.ReadValue(state, 9, 0, 0, &list, &count) == WXL_E_INVALID_ARGUMENT && !list && count == 0);
            return 0;
        });
    }

    // A table: its pairs, the keys 1 to n first, a table in a value stepped over with all it holds.
    {
        const Value inner = Table({ String("a"), fake::ui::Number(1), String("deep"),
                                    Table({ String("b"), fake::ui::Number(2), fake::ui::Number(1), String("one") }) });
        const Value table = Table({ String("inner"), inner, fake::ui::Number(2), fake::ui::Number(20), String("name"),
                                    String("x"), Boolean(true), fake::ui::Number(5), fake::ui::Number(1),
                                    fake::ui::Number(10) });
        Run({ table }, [&](void* state) {
            auto read = values->Read(state, 1);
            CHECK(read && read->IsTable() && !read->IsCut() && read->Size() == 5 && !read->IsArray());
            if (!read) return 0;
            std::string walked;
            for (const auto [key, value] : read->Pairs())
            {
                const std::string shown = value.IsTable()    ? "{}"
                                          : value.IsString() ? std::string(value.String())
                                                             : std::to_string(int(value.Number()));
                if (key.IsNumber()) walked += std::to_string(int(key.Number()));
                else if (key.IsString()) walked += key.String();
                else if (key.IsBoolean()) walked += "[true]";
                walked += "=" + shown + " ";
            }
            CHECK(walked == "1=10 2=20 inner={} name=x [true]=5 ");
            CHECK(read->Field("name").String() == "x");
            CHECK(!read->Field("none") && read->Field("none").Type() == -1 && read->Field("none").Size() == 0);
            CHECK(!read->Field("a") && !read->Field("b") && !read->Field("deep")); // the keys of the inner tables
            const LuaView in = read->Field("inner");
            CHECK(in.IsTable() && in.Size() == 2 && in.Field("a").Number() == 1);
            CHECK(in.Field("deep").Field("b").Number() == 2);
            CHECK(!in.Field("deep").Field("one") && in.Field("deep").Size() == 2);
            // A lookup in what is not a table finds nothing, and walks nothing.
            CHECK(!read->Field("name").Field("x") && !LuaView().Field("x") && !LuaView().IsArray());
            for (const LuaPair pair : read->Field("name").Pairs()) CHECK(!pair.key);
            return 0;
        });
        // The log shows a table as it was made: a bare item is the next of the keys 1, 2, 3, wherever it stands.
        CHECK(fake::Logged("lua: WXL_Check_Probe({inner={a=1, deep={b=2, \"one\"}}, [2]=20, name=\"x\", [true]=5, 10})"
                           " = nothing"));
    }

    // An empty table, keys 1 to n whatever the order they were set in, a hole, keys that start after 1.
    Run({ Table(), Table({ fake::ui::Number(3), String("c"), fake::ui::Number(1), String("a"), fake::ui::Number(2),
                           String("b") }),
          Array({ fake::ui::Number(1), Nil(), fake::ui::Number(3) }), Table({ fake::ui::Number(2), Boolean(true) }),
          Table({ fake::ui::Number(1), Boolean(true), fake::ui::Number(1.5), Boolean(true) }) },
        [&](void* state) {
            auto empty = values->Read(state, 1);
            CHECK(empty && empty->IsTable() && empty->Size() == 0 && empty->IsArray() && !empty->IsCut());
            if (empty)
                for (const LuaPair pair : empty->Pairs()) CHECK(!pair.key);
            auto        array = values->Read(state, 2);
            std::string items;
            if (array)
                for (const auto [key, value] : array->Pairs()) items += value.String();
            CHECK(array && array->IsArray() && array->Size() == 3 && items == "abc");
            auto hole = values->Read(state, 3);
            CHECK(hole && hole->Size() == 2 && !hole->IsArray());
            auto late = values->Read(state, 4);
            CHECK(late && late->Size() == 1 && !late->IsArray());
            auto half = values->Read(state, 5);
            CHECK(half && half->Size() == 2 && !half->IsArray());
            return 0;
        });

    // How deep tables are opened: a deeper one is cut, its pairs left out. 0 is the deepest the service takes.
    Run({ Nested(3), Nested(WXL_LUA_VALUES_MAX_DEPTH), Nested(WXL_LUA_VALUES_MAX_DEPTH + 1) }, [&](void* state) {
        auto one = values->Read(state, 1, 0, 1);
        CHECK(one && one->Size() == 1 && Opened(*one) == 1);
        if (one)
            for (const LuaPair pair : one->Pairs())
                CHECK(pair.value.IsTable() && pair.value.IsCut() && pair.value.Size() == 0 && !pair.value.IsArray());
        auto two = values->Read(state, 1, 0, 2);
        CHECK(two && Opened(*two) == 2);
        auto three = values->Read(state, 1, 0, 3);
        CHECK(three && Opened(*three) == 3);
        auto all = values->Read(state, 1);
        CHECK(all && Opened(*all) == 3);
        auto deepest = values->Read(state, 2);
        CHECK(deepest && Opened(*deepest) == LuaValues::MaxDepth);
        auto past = values->Read(state, 3);
        CHECK(past && Opened(*past) == LuaValues::MaxDepth);
        auto asked = values->Read(state, 3, 0, 1000);
        CHECK(asked && Opened(*asked) == LuaValues::MaxDepth);
        // The list of a cut table: the table, its key, the table that was cut.
        const WXL_LuaValue* list  = nullptr;
        uint32_t            count = 0;
        CHECK(g_luaValuesApi.ReadValue(state, 1, 0, 1, &list, &count) == WXL_OK && count == 3);
        CHECK(count == 3 && list[0].pairs == 1 && list[0].cut == 0 && list[2].type == 5 && list[2].cut == 1 &&
              list[2].pairs == 0);
        return 0;
    });

    // How long the list may be, keys and tables counted: exactly that long is read, one more is refused.
    Run({ Array({ fake::ui::Number(1), fake::ui::Number(2), Table({ String("k"), String("v") }) }), String("s") },
        [&](void* state) {
            const WXL_LuaValue* list  = nullptr;
            uint32_t            count = 0;
            CHECK(g_luaValuesApi.ReadValue(state, 1, 0, 0, &list, &count) == WXL_OK && count == 9);
            CHECK(values->Read(state, 1, 9));
            CHECK(values->Read(state, 1, 10));
            CHECK(Code(values->Read(state, 1, 8)) == Error::Denied);
            CHECK(Code(values->Read(state, 1, 1)) == Error::Denied);
            // With the inner table cut the list is shorter by its pair.
            CHECK(values->Read(state, 1, 7, 1) && Code(values->Read(state, 1, 6, 1)) == Error::Denied);
            CHECK(values->Read(state, 2, 1));
            return 0;
        });

    // A list built and pushed: plain values, an array, string and number keys, tables in tables.
    {
        CHECK(Run({}, [&](void* state) {
            LuaList number, text, yes, nil, empty, table;
            number.Number(3);
            text.String(std::string_view("z\0z", 3));
            yes.Boolean(true);
            nil.Nil();
            empty.BeginTable().EndTable();
            table.BeginTable().Number(1).String("two").Key("name").String(std::string_view("x\0y", 3));
            table.Key("in").BeginTable().Key("a").Boolean(true).Key("list").BeginTable().Number(4).Number(8).EndTable();
            table.EndTable().Key(10).Number(4).Boolean(false).Key(-0.5).String("").EndTable();
            CHECK(number.Complete() && table.Complete() && table.Size() == 23);
            for (const LuaList* list : { &number, &text, &yes, &nil, &empty, &table }) CHECK(values->Push(state, *list));
            return 6;
        }) == "3, \"z\\0z\", true, nil, {}, {1, \"two\", name=\"x\\0y\", in={a=true, list={4, 8}}, [10]=4, false, "
              "[-0.5]=\"\"}");

        // The strings are the list's own: what they were copied from may go, and the list may move.
        CHECK(Run({}, [&](void* state) {
            LuaList list;
            list.BeginTable();
            for (int i = 0; i < 40; ++i)
            {
                const std::string word = "w" + std::to_string(i);
                list.String(word);
            }
            list.EndTable();
            const LuaList moved = std::move(list);
            CHECK(values->Push(state, moved));
            auto read = values->Read(state, -1);
            CHECK(read && read->IsArray() && read->Size() == 40);
            std::string last;
            if (read)
                for (const auto [key, value] : read->Pairs()) last = value.String();
            CHECK(last == "w39");
            return 0;
        }) == "");

        // A pair whose value is nil is left out; a key given twice keeps its last value.
        CHECK(Run({}, [&](void* state) {
            LuaList list;
            list.BeginTable().Number(1).Nil().Number(3).Key("gone").Nil().Key("k").Number(1).Key("k").Number(2).EndTable();
            CHECK(values->Push(state, list));
            return 1;
        }) == "{1, [3]=3, k=2}");

        // A list is cleared and built again.
        CHECK(Run({}, [&](void* state) {
            LuaList list;
            list.BeginTable().Number(1);
            CHECK(!list.Complete());
            list.Clear();
            CHECK(!list.Complete() && list.Size() == 0);
            list.String("again");
            CHECK(values->Push(state, list));
            return 1;
        }) == "\"again\"");
    }

    // What is not exactly one value is refused, and nothing is pushed.
    Run({}, [&](void* state) {
        const size_t height = Height(state);
        LuaList      none, open, two, keyOutside, noValue, twoKeys, closedTwice, nan;
        open.BeginTable().Number(1);
        two.Number(1).Number(2);
        keyOutside.Key("k").Number(1);
        noValue.BeginTable().Key("k").EndTable();
        twoKeys.BeginTable().Key("a").Key("b").Number(1).EndTable();
        closedTwice.BeginTable().EndTable().EndTable();
        nan.BeginTable().Key(std::nan("")).Number(1).EndTable();
        for (const LuaList* list : { &none, &open, &two, &keyOutside, &noValue, &twoKeys, &closedTwice })
        {
            CHECK(!list->Complete());
            CHECK(Code(values->Push(state, *list)) == Error::InvalidArgument);
        }
        // The core refuses these as well, were it given the list as it is.
        for (const LuaList* list : { &two, &keyOutside, &noValue, &twoKeys })
            CHECK(Code(values->Push(state, list->Data(), list->Size())) == Error::InvalidArgument);
        CHECK(nan.Complete() && Code(values->Push(state, nan)) == Error::InvalidArgument);

        const WXL_LuaValue one         = Entry(3, 1);
        const WXL_LuaValue shortList[] = { Entry(5, 0, 2), Entry(3, 1), Entry(3, 1) };
        const WXL_LuaValue longList[]  = { Entry(5, 0, 1), Entry(3, 1), Entry(3, 1), Entry(3, 2) };
        const WXL_LuaValue noEnd[]     = { Entry(5, 0, 0xFFFFFFFFu), Entry(3, 1), Entry(3, 1) };
        const WXL_LuaValue function[]  = { Entry(6) };
        const WXL_LuaValue inTable[]   = { Entry(5, 0, 1), Entry(3, 1), Entry(7) };
        const WXL_LuaValue nilKey[]    = { Entry(5, 0, 1), Entry(0), Entry(3, 1) };
        const WXL_LuaValue tableKey[]  = { Entry(5, 0, 1), Entry(5, 0, 0), Entry(3, 1) };
        const WXL_LuaValue noBytes[]   = { Text(nullptr, 3) };
        CHECK(Code(values->Push(state, nullptr, 1)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, &one, 0)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, shortList, 3)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, longList, 4)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, noEnd, 3)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, function, 1)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, inTable, 3)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, nilKey, 3)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, tableKey, 3)) == Error::InvalidArgument);
        CHECK(Code(values->Push(state, noBytes, 1)) == Error::InvalidArgument);
        WXL_LuaValue cut = Entry(5); // a table a read cut
        cut.cut          = 1;
        CHECK(Code(values->Push(state, &cut, 1)) == Error::InvalidArgument);
        CHECK(g_luaValuesApi.PushValue(nullptr, &one, 1) == WXL_E_INVALID_ARGUMENT);

        // The deepest table is pushed, one deeper is not.
        LuaList deepest, past;
        for (uint32_t i = 0; i < LuaValues::MaxDepth; ++i) deepest.BeginTable();
        for (uint32_t i = 0; i < LuaValues::MaxDepth; ++i) deepest.EndTable();
        for (uint32_t i = 0; i < LuaValues::MaxDepth + 1; ++i) past.BeginTable();
        for (uint32_t i = 0; i < LuaValues::MaxDepth + 1; ++i) past.EndTable();
        CHECK(past.Complete() && Code(values->Push(state, past)) == Error::InvalidArgument);
        CHECK(Height(state) == height);
        CHECK(deepest.Complete() && values->Push(state, deepest) && Height(state) == height + 1);
        auto read = values->Read(state, -1);
        CHECK(read && Opened(*read) == LuaValues::MaxDepth);
        // An empty string needs no bytes, and a plain C list is pushed as a built one is.
        const WXL_LuaValue plain[] = { Entry(5, 0, 2), Text("k", 1), Text(nullptr, 0), Entry(3, 1), Entry(1) };
        CHECK(values->Push(state, plain, 5) && Height(state) == height + 2);
        return 0;
    });

    // A list that ends before its tables do is walked up to its end, and no further.
    {
        const WXL_LuaValue cutShort[] = { Entry(5, 0, 3), Entry(3, 1), Entry(5, 0, 4), Text("k", 1) };
        const LuaView      view(cutShort, cutShort + 4);
        uint32_t           pairs = 0;
        for (const LuaPair pair : view.Pairs()) pairs += pair.key.IsNumber() && pair.value.IsTable();
        CHECK(pairs == 1 && !view.IsArray() && !view.Field("k"));
        for (const LuaPair pair : LuaView(cutShort + 2, cutShort + 4).Pairs()) CHECK(!pair.key);
        CHECK(LuaView::After(cutShort, cutShort + 4) == cutShort + 4);
        CHECK(!LuaView(cutShort + 4, cutShort + 4) && !LuaView());
    }

    // A value read, then given back in a new table, another push in between: the strings read are still the stack's.
    CHECK(Run({ Table({ String("name"), String("short"), String("ids"),
                        Array({ fake::ui::Number(4), fake::ui::Number(8) }) }) },
              [&](void* state) {
                  auto read = values->Read(state, 1);
                  if (!read) return 0;
                  const std::string_view name = read->Field("name").String();
                  for (int i = 0; i < 100; ++i) lua.PushNumber(state, i);
                  LuaList reply;
                  reply.BeginTable().Key("hello").String(name).Key("count").Number(read->Field("ids").Size()).EndTable();
                  CHECK(values->Push(state, reply));
                  return 1;
              }) == "{hello=\"short\", count=2}");
    CHECK(fake::Logged("lua: WXL_Check_Probe({name=\"short\", ids={4, 8}}) = {hello=\"short\", count=2}"));

    // Whose code runs: the client's own, an addon's, and the client's own again in the push of an event's arguments.
    {
        bool secure = false;
        Run({}, [&](void* state) { return secure = values->IsSecure(state), 0; });
        CHECK(secure);
        Run({}, [&](void* state) { return secure = values->IsSecure(state), 0; }, false);
        CHECK(!secure);
        CHECK(fake::Logged("lua: WXL_Check_Probe() from an addon = nothing"));

        WXL_InterfaceEvent event = 0;
        CHECK(g_interfaceApi.AddEvent("CHECK_VALUES", WXL_INTERFACE_GAME, &event) == WXL_OK);
        Load(WXL_INTERFACE_GAME);
        static bool inPush;
        inPush = false;
        // Raised from an addon's call: the push runs as the client's own code, and the call is the addon's after it.
        bool after = true;
        Run({}, [&](void* state) {
            const int raised = g_interfaceApi.Signal(event, [](void*, void* pushState) -> int {
                inPush = values->IsSecure(pushState);
                LuaList list;
                list.BeginTable().Number(1).BeginTable().Key("x").Number(1).EndTable().Key("s").String("t").EndTable();
                g_luaApi.PushNumber(pushState, 7);
                return values->Push(pushState, list) ? 2 : 1;
            }, nullptr);
            CHECK(raised == WXL_OK);
            after = values->IsSecure(state);
            return 0;
        }, false);
        CHECK(inPush && !after);
        CHECK(fake::Logged("interface: CHECK_VALUES raised in game: 7, {1, {x=1}, s=\"t\"}"));
    }

    // The arguments of a call as text: plain values, strings in quotes, tables.
    CHECK(Parsed("") == "" && Parsed("  ") == "");
    CHECK(Parsed("3 text true false nil -1.5") == "3, \"text\", true, false, nil, -1.5");
    CHECK(Parsed("\"two words\" \"q\\\"b\\\\n\\0z\" \"\"") == "\"two words\", \"q\"b\\n\\0z\", \"\"");
    CHECK(Parsed("{}") == "{}" && Parsed("{ }") == "{}" && Parsed("{1,2,3}") == "{1, 2, 3}");
    CHECK(Parsed("{1, two, name=3, [4]=five, [\"a key\"]=true, in={x=1}}") ==
          "{1, \"two\", name=3, [4]=\"five\", a key=true, in={x=1}}");
    CHECK(Parsed("{1,nil,3} {a=nil} {x=1;y=\"a, b\",} {{1},{2}}") == "{1, [3]=3}, {}, {x=1, y=\"a, b\"}, {{1}, {2}}");
    CHECK(Parsed("{[true]=1, [2]=b, [1]=a} last") == "{[true]=1, [2]=\"b\", \"a\"}, \"last\"");
    CHECK(Parsed("{1") == "refused" && Parsed("{a=}") == "refused" && Parsed("{[nil]=1}") == "refused");
    CHECK(Parsed("{[{}]=1}") == "refused" && Parsed("\"open") == "refused" && Parsed("{1}x") == "refused");
    CHECK(Parsed("{1 2}") == "refused" && Parsed("{[1]}") == "refused" && Parsed("{,}") == "refused");
    {
        std::vector<Value> args;
        CHECK(ReadArguments("\"a\\0b\" {k=\"v\"}", args) && args.size() == 2);
        CHECK(args.size() == 2 && args[0].text == std::string("a\0b", 3) && args[1].type == 5);
    }
    CHECK(fake::g_refused.empty());

    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures ? 1 : 0); // the SDK's statics still reach the fake core at exit
}
