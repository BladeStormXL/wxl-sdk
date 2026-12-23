// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.lua-values over the stack of the fake wxl.lua: a value of the stack read as a flat list, a flat list pushed
// as one value, and the text form of the arguments a call is played with, tables included.

#pragma once

#include "FakeInterface.hpp"

#include "wxl/abi/LuaValues.h"

#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace fake::ui
{
    inline std::vector<WXL_LuaValue> g_list; // what ReadValue answered last

    /// Whether `state` is the one of the script function or of the push that runs.
    inline bool Running(void* state) { return state && state == g_running; }

    /// A table's pairs in the order they are read: the keys 1 to n, then the others as they were set.
    inline std::vector<size_t> ReadOrder(const Value& table)
    {
        std::map<double, size_t> numbered;
        for (size_t i = 0; i + 1 < table.fields.size(); i += 2)
            if (table.fields[i].type == 3) numbered[table.fields[i].number] = i;
        std::vector<size_t> order;
        std::vector<bool>   taken(table.fields.size(), false);
        for (double next = 1;; ++next)
        {
            const auto found = numbered.find(next);
            if (found == numbered.end()) break;
            order.push_back(found->second);
            taken[found->second] = true;
        }
        for (size_t i = 0; i + 1 < table.fields.size(); i += 2)
            if (!taken[i]) order.push_back(i);
        return order;
    }

    /// Adds `value` to the list, a table of depth `depth` with its pairs; false when the list would pass `maxValues`.
    /// A table that is a key is never opened.
    inline bool ReadInto(const Value& value, uint32_t depth, uint32_t maxDepth, uint32_t maxValues, bool key)
    {
        if (maxValues && g_list.size() >= maxValues) return false;
        WXL_LuaValue out{};
        out.type = value.type;
        if (value.type == 1) out.boolean = value.number != 0;
        if (value.type == 3) out.number = value.number;
        if (value.type == 4)
        {
            out.bytes = value.text.data();
            out.size  = uint32_t(value.text.size());
        }
        if (value.type != 5)
        {
            g_list.push_back(out);
            return true;
        }
        if (key || depth > maxDepth)
        {
            out.cut = 1;
            g_list.push_back(out);
            return true;
        }
        const std::vector<size_t> order = ReadOrder(value);
        out.pairs = uint32_t(order.size());
        g_list.push_back(out);
        for (const size_t i : order)
            if (!ReadInto(value.fields[i], depth, maxDepth, maxValues, true) ||
                !ReadInto(value.fields[i + 1], depth + 1, maxDepth, maxValues, false))
                return false;
        return true;
    }

    inline int __cdecl ReadValue(void* state, int index, uint32_t maxValues, uint32_t maxDepth, const WXL_LuaValue** out,
                                 uint32_t* count)
    {
        // Nothing is left in `out` and `count` by a call that fails.
        if (out) *out = nullptr;
        if (count) *count = 0;
        if (!state || !out || !count) return WXL_E_INVALID_ARGUMENT;
        if (!Running(state)) return WXL_E_DENIED;
        const State& s = Of(state);
        if (index < 0) index = int(s.stack.size()) + index + 1;
        const Value* value = At(state, index);
        if (!value) return WXL_E_INVALID_ARGUMENT;
        if (!maxDepth || maxDepth > WXL_LUA_VALUES_MAX_DEPTH) maxDepth = WXL_LUA_VALUES_MAX_DEPTH;
        g_list.clear();
        if (!ReadInto(*value, 1, maxDepth, maxValues, false))
        {
            g_list.clear();
            return WXL_E_DENIED;
        }
        *out   = g_list.data();
        *count = uint32_t(g_list.size());
        return WXL_OK;
    }

    /// Makes the value the list starts with, `at` left after it; false for what PushValue refuses. `depth`: of the
    /// table this value would be.
    inline bool Build(const WXL_LuaValue*& at, const WXL_LuaValue* end, uint32_t depth, bool key, Value& out)
    {
        if (at == end) return false;
        const WXL_LuaValue& value = *at++;
        switch (value.type)
        {
        case 0: out = Nil(); return !key;
        case 1: out = Boolean(value.boolean != 0); return true;
        case 3: out = Number(value.number); return !key || value.number == value.number;
        case 4:
            if (!value.bytes && value.size) return false;
            out = Bytes(value.size ? std::string(value.bytes, value.size) : std::string());
            return true;
        case 5:
        {
            if (key || value.cut || depth > WXL_LUA_VALUES_MAX_DEPTH) return false;
            out = Table();
            for (uint32_t i = 0; i < value.pairs; ++i)
            {
                Value name, field;
                if (!Build(at, end, depth, true, name) || !Build(at, end, depth + 1, false, field)) return false;
                Set(out, name, field);
            }
            return true;
        }
        default: return false;
        }
    }

    inline int __cdecl PushValue(void* state, const WXL_LuaValue* values, uint32_t count)
    {
        if (!state || !values || !count) return WXL_E_INVALID_ARGUMENT;
        if (!Running(state)) return WXL_E_DENIED;
        const WXL_LuaValue* at = values;
        Value               value;
        if (!Build(at, values + count, 1, false, value) || at != values + count) return WXL_E_INVALID_ARGUMENT;
        Of(state).stack.push_back(std::move(value));
        return WXL_OK;
    }

    inline int __cdecl IsSecure(void* state) { return Running(state) && Of(state).secure; }

    inline const WXL_LuaValuesApi g_luaValuesApi = { sizeof(WXL_LuaValuesApi), WXL_LUA_VALUES_API_VERSION, &ReadValue,
                                                     &PushValue, &IsSecure };

    inline void PublishLuaValues()
    {
        fake::Publish(WXL_LUA_VALUES_API_NAME, WXL_LUA_VALUES_API_VERSION, const_cast<WXL_LuaValuesApi*>(&g_luaValuesApi));
    }

    // --- the arguments of a call, as text ---------------------------------------------------------------
    // Values are split at spaces: nil, true, false, a number, a word (a string), "a string in quotes" (with \" \\ \n and
    // \0 for a zero byte), or a table {1, two, name=3, [4]=five, ["a key"]=true, in={x=1}}: items after , or ;, a bare
    // item at the next of the keys 1, 2, 3 (nil leaves a hole), word= a string key, [value]= any key.
    struct ArgumentText
    {
        const std::string& text;
        size_t             at = 0;

        void Blanks()
        {
            while (at < text.size() && (text[at] == ' ' || text[at] == '\t')) ++at;
        }
        bool Take(char c)
        {
            Blanks();
            if (at >= text.size() || text[at] != c) return false;
            ++at;
            return true;
        }
        bool More()
        {
            Blanks();
            return at < text.size();
        }

        bool Quoted(Value& out)
        {
            std::string bytes;
            for (++at; at < text.size() && text[at] != '"'; ++at)
            {
                if (text[at] != '\\')
                {
                    bytes += text[at];
                    continue;
                }
                if (++at >= text.size()) return false;
                if (text[at] == '0') bytes += '\0';
                else if (text[at] == 'n') bytes += '\n';
                else bytes += text[at];
            }
            if (at >= text.size()) return false;
            ++at;
            out = Bytes(std::move(bytes));
            return true;
        }

        /// A word up to a space or, in a table, to one of , ; = ] }.
        std::string Word(bool inTable)
        {
            const size_t from = at;
            while (at < text.size() && text[at] != ' ' && text[at] != '\t' &&
                   !(inTable && std::string(",;=]}").find(text[at]) != std::string::npos))
                ++at;
            return text.substr(from, at - from);
        }

        static Value Scalar(const std::string& word)
        {
            char*        end    = nullptr;
            const double number = std::strtod(word.c_str(), &end);
            if (word == "nil") return Nil();
            if (word == "true" || word == "false") return Boolean(word == "true");
            if (end && !*end) return Number(number);
            return String(word.c_str());
        }

        bool Read(Value& out, bool inTable, uint32_t depth = 1)
        {
            Blanks();
            if (at >= text.size()) return false;
            if (text[at] == '"') return Quoted(out);
            if (text[at] != '{')
            {
                const std::string word = Word(inTable);
                if (word.empty()) return false;
                out = Scalar(word);
                return true;
            }
            if (depth > 200) return false;
            ++at;
            out         = Table();
            double next = 1;
            while (!Take('}'))
            {
                Value key, value;
                if (Take('['))
                {
                    if (!Read(key, true, depth + 1) || !Take(']') || !Take('=') || !Read(value, true, depth + 1))
                        return false;
                }
                else
                {
                    const size_t from = at;
                    Blanks();
                    const std::string word = text[at] == '"' || text[at] == '{' ? std::string() : Word(true);
                    if (!word.empty() && Take('='))
                    {
                        key = String(word.c_str());
                        if (!Read(value, true, depth + 1)) return false;
                    }
                    else
                    {
                        at  = from;
                        key = Number(next++);
                        if (!Read(value, true, depth + 1)) return false;
                    }
                }
                if (key.type == 0 || key.type == 5 || (key.type == 3 && key.number != key.number)) return false;
                Set(out, key, value);
                if (!Take(',') && !Take(';'))
                {
                    if (!Take('}')) return false;
                    break;
                }
            }
            return true;
        }
    };

    /// Reads the arguments of a call from their text; false for a text that is not in the form above.
    inline bool ReadArguments(const std::string& text, std::vector<Value>& args)
    {
        ArgumentText reader{ text };
        while (reader.More())
        {
            Value value;
            if (!reader.Read(value, false)) return false;
            if (reader.at < text.size() && text[reader.at] != ' ' && text[reader.at] != '\t') return false;
            args.push_back(std::move(value));
        }
        return true;
    }
}
