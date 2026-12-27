// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-dbc-check.exe: wxl::Dbc and wxl::DbcTable over a table of two rows written here.

#include "FakeCore.hpp"

#include "wxl/Dbc.hpp"

#include <cstdio>
#include <cstring>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    // Two rows of the ids -3 and 7; the columns 0 (a number), 1 (a float) and 2 (a text), "Array" being 0 and 1.
    const int g_only = 0;
    const auto kOnly = reinterpret_cast<WXL_DbcTable>(&g_only);
    bool       g_foreign = false; ///< a call with a handle Open did not give

    bool Is(WXL_DbcTable table)
    {
        if (table != kOnly) g_foreign = true;
        return table == kOnly;
    }
    WXL_DbcTable __cdecl Open(const char* name, char* error, size_t size)
    {
        if (!std::strcmp(name, "Only")) return kOnly;
        if (error && size) std::snprintf(error, size, "no table named '%s'", name);
        return nullptr;
    }
    uint32_t __cdecl RowCount(WXL_DbcTable table) { return Is(table) ? 2 : 0; }
    int32_t __cdecl LowestId(WXL_DbcTable table) { return Is(table) ? -3 : 0; }
    int32_t __cdecl HighestId(WXL_DbcTable table) { return Is(table) ? 7 : 0; }
    uint32_t __cdecl PlaceOf(WXL_DbcTable table, int32_t id) { return !Is(table) ? WXL_DBC_NONE : id == -3 ? 0 : id == 7 ? 1 : WXL_DBC_NONE; }
    int __cdecl IdAt(WXL_DbcTable table, uint32_t place, int32_t* id)
    {
        if (!Is(table) || place > 1) return 0;
        *id = place ? 7 : -3;
        return 1;
    }
    uint32_t __cdecl Column(WXL_DbcTable table, const char* name, uint32_t element)
    {
        if (!Is(table) || std::strcmp(name, "Array") || element > 1) return WXL_DBC_NONE;
        return element;
    }
    uint32_t __cdecl Value(WXL_DbcTable table, uint32_t place, uint32_t column) { return Is(table) && place < 2 && column == 0 ? 0u - place - 1 : 0; }
    float __cdecl Float(WXL_DbcTable table, uint32_t place, uint32_t column) { return Is(table) && place < 2 && column == 1 ? 0.5f : 0.0f; }
    const char* __cdecl Text(WXL_DbcTable table, uint32_t place, uint32_t column) { return Is(table) && place < 2 && column == 2 ? "text" : nullptr; }

    WXL_DbcApi g_dbc = { sizeof(WXL_DbcApi), WXL_DBC_API_VERSION, &Open, &RowCount, &LowestId, &HighestId, &PlaceOf, &IdAt, &Column, &Value, &Float, &Text };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // The service is absent until the core publishes it; without it nothing opens, with a reason.
    Service<Dbc> dbc;
    CHECK(!dbc);
    std::string why;
    CHECK(!Dbc().Open("Only", &why) && why == "no wxl.dbc" && !Dbc().Open("Only"));
    api.PublishInterface(WXL_DBC_API_NAME, WXL_DBC_API_VERSION, &g_dbc);
    CHECK(dbc && dbc->Table() == &g_dbc);
    if (!dbc) return 1;

    const DbcTable only = dbc->Open("Only", &why);
    CHECK(only && why.empty());
    CHECK(only.RowCount() == 2 && only.LowestId() == -3 && only.HighestId() == 7);
    CHECK(only.PlaceOf(7) == 1 && only.PlaceOf(-3) == 0 && only.PlaceOf(1) == DbcTable::kNone);
    CHECK(only.IdAt(1) == 7 && only.IdAt(2) == 0);
    CHECK(only.Column("Array") == 0 && only.Column("Array", 1) == 1 && only.Column("Array", 2) == DbcTable::kNone && only.Column("None") == DbcTable::kNone);
    CHECK(only.Value(1, 0) == 0xFFFFFFFEu && only.Signed(1, 0) == -2 && only.Float(1, 1) == 0.5f && !std::strcmp(only.Text(0, 2), "text"));
    CHECK(!only.Text(0, 0) && !only.Value(only.PlaceOf(1), 0));

    // A table that did not open answers nothing, and the service is not asked.
    const DbcTable none = dbc->Open("Other", &why);
    CHECK(!none && why == "no table named 'Other'");
    for (const DbcTable& table : { none, DbcTable() })
        CHECK(!table.RowCount() && !table.LowestId() && !table.HighestId() && table.PlaceOf(7) == DbcTable::kNone && !table.IdAt(0) &&
              table.Column("Array") == DbcTable::kNone && !table.Value(0, 0) && !table.Signed(0, 0) && table.Float(0, 1) == 0.0f && !table.Text(0, 2));
    CHECK(!g_foreign);

    std::printf("dbc-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
