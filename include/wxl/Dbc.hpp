// SPDX-License-Identifier: GPL-3.0-or-later
// Dbc: the wxl.dbc service in C++, the rows of the game's own tables.
//
//     Service<Dbc> dbc;
//     if (!dbc) return; // a 64-bit client that does not give its rows
//     if (const DbcTable spells = dbc->Open("Spell"))
//     {
//         const uint32_t icon     = spells.Column("SpellIconID");
//         const uint32_t fireball = spells.Value(spells.PlaceOf(133), icon);
//     }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Dbc.h"

#include <cstdint>
#include <string>

namespace wxl
{
    /// One table of the client (Dbc::Open), a handle to copy freely. Its functions are those of wxl/abi/Dbc.h: a place or a
    /// column there is not answers 0, null or kNone.
    class DbcTable
    {
    public:
        static constexpr uint32_t kNone = WXL_DBC_NONE;

        DbcTable() = default;
        DbcTable(const WXL_DbcApi* api, WXL_DbcTable table) : m_api(api), m_table(table) {}

        explicit operator bool() const { return m_table != nullptr; }

        /// The rows are at the places 0 to RowCount() - 1.
        uint32_t RowCount() const { return m_table ? m_api->RowCount(m_table) : 0; }
        int32_t  LowestId() const { return m_table ? m_api->LowestId(m_table) : 0; }
        int32_t  HighestId() const { return m_table ? m_api->HighestId(m_table) : 0; }

        /// The place of the row of an id; kNone when there is none, which each read takes and answers nothing for.
        uint32_t PlaceOf(int32_t id) const { return m_table ? m_api->PlaceOf(m_table, id) : kNone; }
        /// The id of the row at a place; 0 when there is none.
        int32_t IdAt(uint32_t place) const
        {
            int32_t id = 0;
            if (m_table) m_api->IdAt(m_table, place, &id);
            return id;
        }

        /// The number of a column by its name, or of one element of an array: ask once and keep it. kNone when there is none.
        uint32_t Column(const char* name, uint32_t element = 0) const
        {
            return m_table ? m_api->Column(m_table, name, element) : kNone;
        }

        uint32_t    Value(uint32_t place, uint32_t column) const { return m_table ? m_api->Value(m_table, place, column) : 0; }
        int32_t     Signed(uint32_t place, uint32_t column) const { return static_cast<int32_t>(Value(place, column)); }
        float       Float(uint32_t place, uint32_t column) const { return m_table ? m_api->Float(m_table, place, column) : 0.0f; }
        const char* Text(uint32_t place, uint32_t column) const { return m_table ? m_api->Text(m_table, place, column) : nullptr; }

    private:
        const WXL_DbcApi* m_api   = nullptr;
        WXL_DbcTable      m_table = nullptr;
    };

    /// The game's own tables: `Service<Dbc> dbc;`. Absent on a 64-bit client that does not give its rows.
    class Dbc
    {
    public:
        Dbc() = default;
        explicit Dbc(const WXL_DbcApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_DbcApi* Table() const { return m_api; }

        /// The table named `name` ("Spell", in either case); empty when there is none or the client has not read it yet, with the
        /// reason in `why` when it is given.
        DbcTable Open(const char* name, std::string* why = nullptr) const
        {
            char reason[160] = "";
            if (!m_api)
            {
                if (why) *why = "no wxl.dbc";
                return {};
            }
            const WXL_DbcTable table = m_api->Open(name, reason, sizeof reason);
            if (why) *why = reason;
            return DbcTable(m_api, table);
        }

    private:
        const WXL_DbcApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Dbc>
{
    using Table                           = WXL_DbcApi;
    static constexpr const char* kName    = WXL_DBC_API_NAME;
    static constexpr uint32_t    kVersion = WXL_DBC_API_VERSION;
};
