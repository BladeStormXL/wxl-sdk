// SPDX-License-Identifier: GPL-3.0-or-later
// The game's own tables through wxl.dbc: one value by the id of its row, and a table read whole. The same source for both
// clients.

#include <wxl/Dbc.hpp>
#include <wxl/wxl.hpp>

#include <map>

using namespace wxl;

class DbcExample : public Extension
{
    Service<Dbc> dbc;

    void OnStart() override
    {
        if (!dbc)
        {
            Log::Info("no wxl.dbc service, nothing to do");
            return;
        }
        // The client reads its tables after its extensions load and before its first frame.
        Once<Update>([this](auto&) {
            OneRow();
            WholeTable();
        });
    }

    /// The name of a spell, in the language of the client.
    void OneRow()
    {
        std::string    why;
        const DbcTable spells = dbc->Open("Spell", &why);
        if (!spells)
        {
            Log::Warn("no spells: {}", why);
            return;
        }
        const uint32_t fireball = spells.PlaceOf(133);
        const char*    name     = spells.Text(fireball, spells.Column("Name_lang")); // null when there is no such row
        Log::Info("spell 133 is {}, level {}", name ? name : "not there", spells.Value(fireball, spells.Column("SpellLevel")));
    }

    /// How many ranks each talent has. The columns are asked for once, before the rows.
    void WholeTable()
    {
        const DbcTable talents = dbc->Open("Talent");
        uint32_t       ranks[9];
        for (uint32_t i = 0; i < 9; ++i) ranks[i] = talents.Column("SpellRank", i); // an array: a column for each element
        std::map<uint32_t, uint32_t> count;
        for (uint32_t row = 0; row < talents.RowCount(); ++row)
        {
            uint32_t rank = 0;
            while (rank < 9 && talents.Value(row, ranks[rank])) ++rank;
            ++count[rank];
        }
        for (const auto& [rank, talentsOf] : count) Log::Info("{} talents of {} rank(s)", talentsOf, rank);
    }
};

Export<DbcExample> extension;
