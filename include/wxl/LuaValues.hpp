// SPDX-License-Identifier: GPL-3.0-or-later
// LuaValues: the core's Lua values service in C++, a table read from a script as a view and one built to give back.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace wxl
{
    class LuaPairs;

    /// One value of a list LuaValues::Read answered, a table with its pairs. A view: it is valid as long as the list,
    /// until the next call of the service, and its strings while the value read stays on the stack unchanged.
    class LuaView
    {
    public:
        /// No value: what a lookup that found nothing answers. It is false, of type -1, and reads as an empty table.
        LuaView() = default;
        LuaView(const WXL_LuaValue* at, const WXL_LuaValue* end) : m_at(at < end ? at : nullptr), m_end(end) {}

        /// Whether there is a value, nil included.
        explicit operator bool() const { return m_at != nullptr; }

        /// The Lua type: 0 nil, 1 boolean, 3 number, 4 string, 5 table; 2, 6, 7 or 8 for a kind with no content
        /// here (a function, a userdata); -1 for no value.
        int  Type() const { return m_at ? m_at->type : -1; }
        bool IsNil() const { return Type() == 0; }
        bool IsBoolean() const { return Type() == 1; }
        bool IsNumber() const { return Type() == 3; }
        bool IsString() const { return Type() == 4; }
        bool IsTable() const { return Type() == 5; }

        /// The number, the boolean, the string's bytes (a zero byte is one of them); `fallback`, or no bytes, for a
        /// value of another type: a string is not read as a number, nor a number as a string.
        double           Number(double fallback = 0) const { return IsNumber() ? m_at->number : fallback; }
        bool             Boolean(bool fallback = false) const { return IsBoolean() ? m_at->boolean != 0 : fallback; }
        std::string_view String() const
        {
            return IsString() && m_at->size ? std::string_view(m_at->bytes, m_at->size) : std::string_view();
        }

        /// A table: how many pairs it has; 0 for a table that was cut.
        uint32_t Size() const { return IsTable() ? m_at->pairs : 0; }
        /// A table that lies deeper than the read asked for: its pairs were left out.
        bool IsCut() const { return IsTable() && m_at->cut != 0; }

        /// A table's pairs: `for (auto [key, value] : table.Pairs())`. The keys 1 to n come first, in order, then the
        /// others in no order.
        LuaPairs Pairs() const;

        /// The value under a string key; no value when the table has no such key, or when this is not a table.
        LuaView Field(std::string_view key) const;

        /// Whether the table's keys are exactly 1 to n, n being Size(): then Pairs() gives the items in order. True
        /// for an empty table, false for one that was cut.
        bool IsArray() const;

        /// The entry after a value and all it holds, bounded by the list's end.
        static const WXL_LuaValue* After(const WXL_LuaValue* at, const WXL_LuaValue* end)
        {
            for (uint64_t left = 1; left && at < end; ++at) left += (at->type == 5 ? uint64_t(at->pairs) * 2 : 0) - 1;
            return at;
        }

    private:
        friend class LuaPairs;
        const WXL_LuaValue* m_at  = nullptr;
        const WXL_LuaValue* m_end = nullptr;
    };

    /// A pair of a table.
    struct LuaPair
    {
        LuaView key, value;
    };

    /// The pairs of a table, walked once from the first: a table in a value is stepped over with all it holds.
    class LuaPairs
    {
    public:
        class Iterator
        {
        public:
            Iterator() = default;
            Iterator(const WXL_LuaValue* at, const WXL_LuaValue* end, uint32_t left) : m_at(at), m_end(end), m_left(left)
            {
                Settle();
            }

            LuaPair operator*() const { return { LuaView(m_at, m_end), LuaView(m_value, m_end) }; }
            Iterator& operator++()
            {
                m_at = LuaView::After(m_value, m_end);
                --m_left;
                Settle();
                return *this;
            }
            bool operator!=(const Iterator& other) const { return m_left != other.m_left; }
            bool operator==(const Iterator& other) const { return m_left == other.m_left; }

        private:
            /// Finds the pair's value; a list that ends before the pair is whole ends the walk.
            void Settle()
            {
                m_value = m_left ? LuaView::After(m_at, m_end) : m_end;
                if (m_value >= m_end) m_left = 0;
            }

            const WXL_LuaValue* m_at    = nullptr;
            const WXL_LuaValue* m_value = nullptr;
            const WXL_LuaValue* m_end   = nullptr;
            uint32_t            m_left  = 0; // pairs left, this one included
        };

        LuaPairs(const WXL_LuaValue* first, const WXL_LuaValue* end, uint32_t count)
            : m_first(first), m_end(end), m_count(count)
        {
        }

        Iterator begin() const { return Iterator(m_first, m_end, m_count); }
        Iterator end() const { return Iterator(); }

    private:
        const WXL_LuaValue* m_first;
        const WXL_LuaValue* m_end;
        uint32_t            m_count;
    };

    inline LuaPairs LuaView::Pairs() const { return LuaPairs(m_at ? m_at + 1 : nullptr, m_end, Size()); }

    inline LuaView LuaView::Field(std::string_view key) const
    {
        for (const LuaPair pair : Pairs())
            if (pair.key.IsString() && pair.key.String() == key) return pair.value;
        return LuaView();
    }

    inline bool LuaView::IsArray() const
    {
        if (!IsTable() || IsCut()) return false;
        uint32_t next = 1, seen = 0;
        for (const LuaPair pair : Pairs())
        {
            if (!pair.key.IsNumber() || pair.key.Number() != double(next++)) return false;
            ++seen;
        }
        return seen == Size();
    }

    /// The one value LuaValues::Push pushes, built in order. It keeps a copy of its strings.
    ///     LuaList reply;
    ///     reply.BeginTable().Key("name").String(name).Key("ids").BeginTable().Number(4).Number(8).EndTable().EndTable();
    /// In a table, a value that follows Key is that key's; one that does not takes the next of the keys 1, 2, 3.
    /// A pair whose value is nil is left out by the push.
    class LuaList
    {
    public:
        LuaList()                          = default;
        LuaList(const LuaList&)            = delete;
        LuaList& operator=(const LuaList&) = delete;
        LuaList(LuaList&&)                 = default;
        LuaList& operator=(LuaList&&)      = default;

        LuaList& Nil() { return Value(Entry(0)); }
        LuaList& Boolean(bool value)
        {
            WXL_LuaValue entry = Entry(1);
            entry.boolean      = value ? 1 : 0;
            return Value(entry);
        }
        LuaList& Number(double value)
        {
            WXL_LuaValue entry = Entry(3);
            entry.number       = value;
            return Value(entry);
        }
        /// The bytes are copied, a zero byte included.
        LuaList& String(std::string_view value) { return Value(Text(value)); }

        /// The key of the next value: a string, or a number that is not NaN. Outside a table, or after a key that got
        /// no value, the list is no longer one value and the push refuses it.
        LuaList& Key(std::string_view key) { return Named(Text(key)); }
        LuaList& Key(double key)
        {
            WXL_LuaValue entry = Entry(3);
            entry.number       = key;
            return Named(entry);
        }

        /// Opens a table, as a value: up to EndTable, what is added goes into it.
        LuaList& BeginTable()
        {
            Value(Entry(5));
            m_open.push_back({ m_values.size() - 1, 1, false });
            return *this;
        }
        LuaList& EndTable()
        {
            if (m_open.empty() || m_open.back().named) m_broken = true;
            if (!m_open.empty()) m_open.pop_back();
            return *this;
        }

        /// Whether the list is exactly one value, every table closed: what Push takes.
        bool Complete() const { return !m_broken && m_open.empty() && m_roots == 1; }

        const WXL_LuaValue* Data() const { return m_values.data(); }
        uint32_t            Size() const { return uint32_t(m_values.size()); }

        /// Back to an empty list.
        void Clear() { *this = LuaList(); }

    private:
        struct Open
        {
            size_t at;    // the table's entry
            double next;  // the key a value without one takes
            bool   named; // a key was added, its value is awaited
        };

        static WXL_LuaValue Entry(int type)
        {
            WXL_LuaValue entry{};
            entry.type = type;
            return entry;
        }

        WXL_LuaValue Text(std::string_view value)
        {
            WXL_LuaValue entry = Entry(4);
            m_strings.emplace_back(value);
            entry.bytes = m_strings.back().data();
            entry.size  = uint32_t(value.size());
            return entry;
        }

        LuaList& Named(const WXL_LuaValue& key)
        {
            if (m_open.empty() || m_open.back().named) m_broken = true;
            else m_open.back().named = true;
            m_values.push_back(key);
            return *this;
        }

        LuaList& Value(const WXL_LuaValue& value)
        {
            if (m_open.empty()) ++m_roots;
            else
            {
                Open& table = m_open.back();
                if (!table.named)
                {
                    WXL_LuaValue key = Entry(3);
                    key.number       = table.next++;
                    m_values.push_back(key);
                }
                table.named = false;
                ++m_values[table.at].pairs;
            }
            m_values.push_back(value);
            return *this;
        }

        std::vector<WXL_LuaValue> m_values;
        std::deque<std::string>   m_strings; // a deque: a string added later moves none of them
        std::vector<Open>         m_open;
        uint32_t                  m_roots  = 0;
        bool                      m_broken = false;
    };

    /// The core's Lua values service ("wxl.lua-values"): `Service<LuaValues> values;`. Main thread only, inside a script
    /// function or the push of an event's arguments: elsewhere a call answers Error::Denied. Unlike the calls of
    /// wxl.lua, none raises a script error: each returns, and objects with a destructor may be alive around it.
    class LuaValues
    {
    public:
        /// The deepest table Read opens and Push takes.
        static constexpr uint32_t MaxDepth = WXL_LUA_VALUES_MAX_DEPTH;

        LuaValues() = default;
        explicit LuaValues(const WXL_LuaValuesApi* api) : m_api(api) {}

        /// Reads the value at `index` of the stack (one-based, or from the top when negative), a table with all it
        /// holds; no metamethod runs. `maxValues` (0: no limit): how long the list may be, keys and tables counted;
        /// `maxDepth` (0: MaxDepth): how deep tables are opened, a deeper one being cut (LuaView::IsCut).
        /// Error::InvalidArgument when there is no value at `index`, Error::Denied when the value is longer than
        /// `maxValues`. The view is valid until the next call of the service.
        Result<LuaView> Read(void* state, int index, uint32_t maxValues = 0, uint32_t maxDepth = 0) const
        {
            const WXL_LuaValue* list  = nullptr;
            uint32_t            count = 0;
            const int           status = m_api->ReadValue(state, index, maxValues, maxDepth, &list, &count);
            if (status != WXL_OK) return static_cast<Error>(status);
            if (!list || !count) return Error::Mismatch;
            return LuaView(list, list + count);
        }

        /// Pushes the value of `list`. Error::InvalidArgument, with nothing pushed, for a list that is not one whole
        /// value (LuaList::Complete), a key that is NaN, or a table deeper than MaxDepth.
        Result<void> Push(void* state, const LuaList& list) const
        {
            if (!list.Complete()) return Error::InvalidArgument;
            return Push(state, list.Data(), list.Size());
        }

        /// Pushes the one value a list of the C form describes (wxl/abi/LuaValues.h).
        Result<void> Push(void* state, const WXL_LuaValue* values, uint32_t count) const
        {
            const int status = m_api->PushValue(state, values, count);
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }

        /// Whether the script code that runs is the client's own; false when it is an addon's, or was reached from
        /// one.
        bool IsSecure(void* state) const { return m_api->IsSecure(state) != 0; }

    private:
        const WXL_LuaValuesApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<LuaValues>
    {
        using Table                           = WXL_LuaValuesApi;
        static constexpr const char* kName    = ServiceTraits<WXL_LuaValuesApi>::kName;
        static constexpr uint32_t    kVersion = ServiceTraits<WXL_LuaValuesApi>::kVersion;
    };
}
