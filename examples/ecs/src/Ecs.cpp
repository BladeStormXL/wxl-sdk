// SPDX-License-Identifier: GPL-3.0-or-later
// The entities of a 64-bit client's world, followed through wxl.ecs: one numbered line for each world, the entities
// that came and went by kind, the changes of health, a component of its own and a system over it. A line says WRONG
// when something the table promises is not so.

#include <wxl/wxl.hpp>

using namespace wxl;

namespace
{
    /// Health of a unit or a player: 6 words of object, then the 18th of the unit.
    constexpr uint32_t kHealth = 6 + 18;
    /// Lines of one kind logged for each world; the rest are counted.
    constexpr uint32_t kLinesPerWorld = 20;

    /// What this extension keeps on every unit and player: filled with zeros when the entity comes.
    struct Seen
    {
        uint32_t frames;  ///< runs of the system while it was there
        uint32_t changes; ///< changes of its health
    };

    const char* const kKinds[8] = { "?",      "item",        "container",      "unit",
                                    "player", "game object", "dynamic object", "corpse" };

    /// The place of a kind in the tables above and below: its bit.
    uint32_t Index(uint32_t kind)
    {
        for (uint32_t bit = 1; bit < 8; ++bit)
            if (kind == 1u << bit) return bit;
        return 0;
    }
}

class EcsExample : public Extension
{
    Service<Ecs> ecs;

    EcsComponent<Seen>              m_seen;
    EcsComponent<const WXL_EcsGuid> m_guid;

    unsigned m_line    = 0;
    unsigned m_wrong   = 0;
    bool     m_inside  = false; // a world entered and not left
    uint32_t m_map     = 0;
    uint32_t m_came[8] = {}, m_went[8] = {};
    uint32_t m_changes = 0, m_changeLines = 0;
    uint32_t m_batches = 0, m_rows = 0, m_longest = 0;

    inline static EcsExample* s_self = nullptr;

    template <class... A>
    void Line(std::format_string<A...> format, A&&... args)
    {
        char       text[400];
        const auto end = std::format_to_n(text, sizeof text - 1, format, std::forward<A>(args)...);
        text[end.size < 0 ? 0 : (size_t(end.size) < sizeof text - 1 ? size_t(end.size) : sizeof text - 1)] = 0;
        Log::Info("#{} {}", ++m_line, text);
    }

    template <class... A>
    void Wrong(std::format_string<A...> format, A&&... args)
    {
        char       text[400];
        const auto end = std::format_to_n(text, sizeof text - 1, format, std::forward<A>(args)...);
        text[end.size < 0 ? 0 : (size_t(end.size) < sizeof text - 1 ? size_t(end.size) : sizeof text - 1)] = 0;
        ++m_wrong;
        Log::Info("#{} WRONG: {}", ++m_line, text);
    }

    void OnStart() override
    {
        s_self = this;
        if (!ecs)
        {
            Line("start: no wxl.ecs service, nothing to follow");
            return;
        }
        if (!ecs->Ready())
        {
            Line("start: no table of entities: {}", Message(ecs->Status().Code()));
            return;
        }
        const uint32_t living = Ecs::Unit | Ecs::Player;
        m_seen = ecs->Register<Seen>("wxl-ecs.Seen", living);
        m_guid = ecs->Guid();
        const bool life   = bool(ecs->OnLife(Ecs::Every, [](const WXL_EcsLife& life) { s_self->Life(life); }));
        const bool field  = bool(ecs->OnField(living, kHealth, 1, [](const WXL_EcsFieldChanges& changes) {
            s_self->Health(changes);
        }));
        const bool system = bool(ecs->System("seen", "Update", [](const EcsRows& rows, EcsColumn<Seen> seen,
                                                                   EcsColumn<const WXL_EcsGuid> guid) {
            s_self->Count(rows, seen, guid);
        }, m_seen.Write(), m_guid.Read()));
        if (m_seen && m_guid && life && field && system)
            Line("start: a component, a life handler, a field handler, a system");
        else
            Wrong("start: component {}, client.Guid.1 {}, life {}, field {}, system {}: {}", bool(m_seen), bool(m_guid),
                  life, field, system, ecs->LastError());
    }

    void Life(const WXL_EcsLife& life)
    {
        switch (life.event)
        {
        case WXL_ECS_LIFE_WORLD_ENTER:
            if (m_inside) Wrong("a second world enter without a leave");
            if (life.count) Wrong("a world enter with {} entities", life.count);
            m_inside = true;
            m_map    = life.mapId;
            for (uint32_t& n : m_came) n = 0;
            for (uint32_t& n : m_went) n = 0;
            m_changes = m_changeLines = m_batches = m_rows = m_longest = 0;
            Line("world enter, map {}", life.mapId);
            break;
        case WXL_ECS_LIFE_ENTER:
            if (!m_inside) Wrong("{} entities enter outside a world", life.count);
            for (uint32_t i = 0; i < life.count; ++i) Enter(life.entities[i]);
            break;
        case WXL_ECS_LIFE_LEAVE:
            if (!m_inside) Wrong("{} entities leave outside a world", life.count);
            for (uint32_t i = 0; i < life.count; ++i) Leave(life.entities[i]);
            break;
        case WXL_ECS_LIFE_WORLD_LEAVE:
            if (!m_inside) Wrong("a world leave without an enter");
            else if (life.mapId != m_map) Wrong("the world left is map {}, the one entered was {}", life.mapId, m_map);
            for (uint32_t kind = 1; kind < 8; ++kind)
            {
                if (m_came[kind] != m_went[kind])
                    Wrong("{} {}(s) came and {} left before the world did", m_came[kind], kKinds[kind], m_went[kind]);
                if (m_came[kind]) Line("map {}: {} {}(s) came and went", m_map, m_came[kind], kKinds[kind]);
            }
            Line("world leave, map {}: {} change(s) of health, {} batch(es) of the system over {} row(s), the "
                 "longest stay {} run(s)",
                 life.mapId, m_changes, m_batches, m_rows, m_longest);
            m_inside = false;
            break;
        default: break; // a later client may tell more
        }
    }

    void Enter(WXL_EcsEntity entity)
    {
        const uint32_t kind = ecs->KindOf(entity), index = Index(kind);
        ++m_came[index];
        if (!index) Wrong("entity {:x} enters with kind {:#x}", entity, kind);
        if (!ecs->IsAlive(entity)) Wrong("entity {:x} is not alive at its enter", entity);
        const uint64_t guid = ecs->GuidOf(entity);
        if (!guid || ecs->EntityOf(guid) != entity)
            Wrong("entity {:x}: its GUID {:x} does not lead back to it", entity, guid);
        if (!ecs->FieldCount(entity)) Wrong("entity {:x} has no field at its enter", entity);
        const bool  living = kind == Ecs::Unit || kind == Ecs::Player;
        const Seen* seen   = ecs->Get(entity, m_seen);
        if (living && !seen) Wrong("a {} came without the component of its kind", kKinds[index]);
        if (seen && (seen->frames || seen->changes))
            Wrong("the component of a {} that comes is not zero", kKinds[index]);
        if (entity == ecs->Self())
            Line("the player of this client came, GUID {:x}, health {}", guid, ecs->Field(entity, kHealth));
    }

    void Leave(WXL_EcsEntity entity)
    {
        const uint32_t index = Index(ecs->KindOf(entity));
        ++m_went[index];
        if (!index) Wrong("entity {:x} leaves with no kind", entity);
        if (const Seen* seen = ecs->Get(entity, m_seen))
            if (seen->frames > m_longest) m_longest = seen->frames;
        // Nothing is written in a leave.
        if (ecs->Edit(entity, m_seen)) Wrong("a component can be edited in a leave");
    }

    void Health(const WXL_EcsFieldChanges& changes)
    {
        for (uint32_t i = 0; i < changes.count; ++i)
        {
            const WXL_EcsFieldChange& change = changes.changes[i];
            ++m_changes;
            if (change.field != kHealth) Wrong("a change of word {}, not asked for", change.field);
            if (change.before == change.now) Wrong("a change from {} to the same value", change.before);
            if (ecs->Field(change.entity, kHealth) != change.now)
                Wrong("the health read, {}, is not the one told, {}", ecs->Field(change.entity, kHealth), change.now);
            if (Seen* seen = ecs->Edit(change.entity, m_seen)) ++seen->changes;
            else Wrong("no component on an entity whose health changes");
            if (m_changeLines < kLinesPerWorld)
            {
                ++m_changeLines;
                Line("health of {:x}: {} to {}", ecs->GuidOf(change.entity), change.before, change.now);
            }
        }
    }

    void Count(const EcsRows& rows, EcsColumn<Seen> seen, EcsColumn<const WXL_EcsGuid> guid)
    {
        if (!seen || !guid)
        {
            Wrong("a batch of the system without one of its two columns");
            return;
        }
        if (!m_inside) Wrong("the system runs outside a world");
        const bool first = m_batches++ == 0;
        for (uint32_t i = 0; i < rows.Count(); ++i)
        {
            ++seen[i].frames;
            ++m_rows;
            if (guid[i].guid != ecs->GuidOf(rows.Entity(i)) && m_wrong < kLinesPerWorld)
                Wrong("row {}: the column says GUID {:x}, the entity {:x}", i, guid[i].guid,
                      ecs->GuidOf(rows.Entity(i)));
        }
        if (first) Line("the system runs: {} row(s) in its first batch", rows.Count());
    }

    void OnStop() override
    {
        Line("stop{}, {} line(s) marked wrong", m_inside ? " inside a world (the client closes from it)" : "", m_wrong);
        s_self = nullptr;
    }
};

Export<EcsExample> extension;
