// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-ecs-check.exe: wxl::Ecs over a made-up service and table of entities: the table asked once, what each call
// passes on, typed columns read by the stride rule, the handlers reached through plain functions.

#include "FakeCore.hpp"

#include "wxl/Ecs.hpp"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    struct Hits
    {
        uint32_t count;
        float    idle;
    };
    struct alignas(16) Wide
    {
        float v[4];
    };

    // ---- the table: it notes what it was given ----
    const WXL_EcsTable* g_given = nullptr; ///< the table of the last call
    std::string         g_name, g_logged;
    uint32_t            g_size = 0, g_align = 0, g_kinds = 0, g_first = 0, g_count = 0, g_termCount = 0;
    WXL_EcsTerm         g_terms[16];
    WXL_EcsSystemFn     g_system = nullptr;
    WXL_EcsLifeFn       g_life   = nullptr;
    WXL_EcsFieldFn      g_field  = nullptr;
    int32_t             g_answer = WXL_ECS_OK; ///< what the calls that answer a status answer
    Hits                g_stored{ 3, 1.5f };
    Hits                g_set{};
    bool                g_setNull = false;

    WXL_EcsComponent __cdecl Register(const WXL_EcsTable* t, const char* name, uint32_t size, uint32_t align,
                                      uint32_t kinds)
    {
        g_given = t, g_name = name, g_size = size, g_align = align, g_kinds = kinds;
        return 1001;
    }
    WXL_EcsComponent __cdecl Find(const WXL_EcsTable* t, const char* name)
    {
        g_given = t, g_name = name;
        return std::strncmp(name, "client.", 7) == 0 ? 2 : 0;
    }
    WXL_EcsPhase __cdecl Phase(const WXL_EcsTable*, const char* name)
    { return std::strcmp(name, "Update") == 0 ? 5 : 0; }
    int32_t __cdecl CreateSystem(const WXL_EcsTable* t, const char* name, WXL_EcsPhase phase, const WXL_EcsTerm* terms,
                                 uint32_t count, WXL_EcsSystemFn fn, void*)
    {
        g_given = t, g_name = name, g_termCount = count, g_system = fn;
        for (uint32_t i = 0; i < count && i < 16; ++i) g_terms[i] = terms[i];
        return phase == 5 ? g_answer : WXL_ECS_E_ARGUMENT;
    }
    int32_t __cdecl OnLife(const WXL_EcsTable* t, uint32_t kinds, WXL_EcsLifeFn fn, void*)
    {
        g_given = t, g_kinds = kinds, g_life = fn;
        return g_answer;
    }
    int32_t __cdecl OnField(const WXL_EcsTable* t, uint32_t kinds, uint32_t first, uint32_t count, WXL_EcsFieldFn fn,
                            void*)
    {
        g_given = t, g_kinds = kinds, g_first = first, g_count = count, g_field = fn;
        return g_answer;
    }
    WXL_EcsEntity __cdecl Self(const WXL_EcsTable*) { return 500; }
    WXL_EcsEntity __cdecl EntityOf(const WXL_EcsTable*, uint64_t guid) { return guid - 1000; }
    uint64_t __cdecl      GuidOf(const WXL_EcsTable*, WXL_EcsEntity entity) { return entity + 1000; }
    uint32_t __cdecl KindOf(const WXL_EcsTable*, WXL_EcsEntity entity)
    { return entity == 500 ? WXL_ECS_KIND_PLAYER : 0; }
    int32_t __cdecl       IsAlive(const WXL_EcsTable*, WXL_EcsEntity entity) { return entity == 500; }
    const void* __cdecl   Get(const WXL_EcsTable*, WXL_EcsEntity entity, WXL_EcsComponent component)
    {
        return entity == 500 && component == 1001 ? &g_stored : nullptr;
    }
    uint32_t __cdecl FieldCount(const WXL_EcsTable*, WXL_EcsEntity) { return 148; }
    uint32_t __cdecl Field(const WXL_EcsTable*, WXL_EcsEntity, uint32_t field) { return field * 2; }
    uint32_t __cdecl CopyFields(const WXL_EcsTable*, WXL_EcsEntity, uint32_t first, uint32_t count, uint32_t* out)
    {
        for (uint32_t i = 0; i < count; ++i) out[i] = (first + i) * 2;
        return count;
    }
    int32_t __cdecl Set(const WXL_EcsTable*, WXL_EcsEntity, WXL_EcsComponent, const void* value)
    {
        g_setNull = value == nullptr;
        if (value) std::memcpy(&g_set, value, sizeof g_set);
        return g_answer;
    }
    void* __cdecl Edit(const WXL_EcsTable*, WXL_EcsEntity entity, WXL_EcsComponent)
    { return entity == 500 ? &g_stored : nullptr; }
    int32_t __cdecl Unset(const WXL_EcsTable*, WXL_EcsEntity, WXL_EcsComponent) { return g_answer; }
    void __cdecl TableLog(const WXL_EcsTable*, int32_t level, const char* text)
    { g_logged = std::to_string(level) + ":" + text; }
    const char* __cdecl LastError(const WXL_EcsTable*) { return "the last error"; }
    const void* __cdecl FindTable(const WXL_EcsTable*, const char*, uint32_t) { return nullptr; }

    WXL_EcsTable g_table = { WXL_ECS_ABI,   sizeof(WXL_EcsTable),
                             nullptr,       &Register,
                             &Find,         &Phase,
                             &CreateSystem, &OnLife,
                             &OnField,      &Self,
                             &EntityOf,     &GuidOf,
                             &KindOf,       &IsAlive,
                             &Get,          &FieldCount,
                             &Field,        &CopyFields,
                             &Set,          &Edit,
                             &Unset,        &TableLog,
                             &LastError,    &FindTable };

    // ---- the service: it counts how often it is asked ----
    int g_opens = 0, g_openStatus = WXL_OK;
    int __cdecl Open(const WXL_EcsTable** out)
    {
        ++g_opens;
        *out = g_openStatus == WXL_OK ? &g_table : nullptr;
        return g_openStatus;
    }
    WXL_EcsApi g_service = { sizeof(WXL_EcsApi), WXL_ECS_API_VERSION, &Open };

    // ---- what the handlers saw ----
    uint32_t g_rows = 0, g_lifeEvent = 0, g_changes = 0;
    uint64_t g_guidSum = 0;
    float    g_delta = -1;
    bool     g_hasHits = false, g_hasGuid = false, g_hasWide = true;

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // Absent until the core publishes it; nothing is asked before the first call that needs the table.
    Service<Ecs> ecs;
    CHECK(!ecs);
    fake::Publish(WXL_ECS_API_NAME, WXL_ECS_API_VERSION, &g_service);
    CHECK(ecs && g_opens == 0);
    if (!ecs) return 1;

    // A table the core refuses: asked once, every call answers nothing, and Status says why.
    {
        g_openStatus = WXL_E_INVALID_ARGUMENT;
        const Ecs refused(&g_service);
        CHECK(!refused.Ready() && !refused.Ready() && g_opens == 1 && refused.Table() == nullptr);
        CHECK(Code(refused.Status()) == Error::InvalidArgument);
        CHECK(!refused.Register<Hits>("check.Hits") && refused.Self() == 0 && refused.Phase("Update") == 0);
        CHECK(Code(refused.OnLife(Ecs::Unit, [](const WXL_EcsLife&) {})) == Error::InvalidArgument && !g_life);
        CHECK(std::strcmp(refused.LastError(), "") == 0 && !refused.Has(&WXL_EcsTable::Log));
        refused.Log(WXL_ECS_LOG_INFO, "nowhere");
        CHECK(g_logged.empty());
        g_openStatus = WXL_OK;
        g_opens      = 0;
    }

    // A call the core denies, as from another thread, is not remembered: the next one asks again and gets the table.
    {
        g_openStatus = WXL_E_DENIED;
        const Ecs denied(&g_service);
        CHECK(!denied.Ready() && Code(denied.Status()) == Error::Denied && g_opens == 2);
        g_openStatus = WXL_OK;
        CHECK(denied.Ready() && denied.Table() == &g_table && denied.Status() && g_opens == 3 && denied.Ready() && g_opens == 3);
        g_opens = 0;
    }

    // The table: asked at the first call, once.
    CHECK(ecs->Ready() && ecs->Table() == &g_table && ecs->Status() && g_opens == 1);
    CHECK(ecs->Has(&WXL_EcsTable::FindTable));
    g_table.structSize = offsetof(WXL_EcsTable, FindTable);
    CHECK(!ecs->Has(&WXL_EcsTable::FindTable) && ecs->Has(&WXL_EcsTable::LastError));
    g_table.structSize = sizeof(WXL_EcsTable);

    // A component: its size and alignment are the struct's.
    const EcsComponent<Hits> hits = ecs->Register<Hits>("check.Hits", Ecs::Unit | Ecs::Player);
    CHECK(hits && hits.Id() == 1001 && g_given == &g_table && g_name == "check.Hits" && g_size == sizeof(Hits) &&
          g_align == 4);
    CHECK(g_kinds == (WXL_ECS_KIND_UNIT | WXL_ECS_KIND_PLAYER));
    const EcsComponent<Wide> wide = ecs->Register<Wide>("check.Wide");
    CHECK(wide && g_size == 16 && g_align == 16 && g_kinds == 0);
    const EcsComponent<const WXL_EcsGuid> guid = ecs->Guid();
    CHECK(guid && guid.Id() == 2 && g_name == WXL_ECS_GUID_NAME);
    CHECK(!ecs->Find<Hits>("other.Hits") && ecs->Transform() && ecs->Kind());
    CHECK(ecs->Phase("Update") == 5 && ecs->Phase("Never") == 0);

    // A system: its terms in order, with their access; a phase the client does not have is not asked for.
    const auto system = [](const EcsRows& rows, EcsColumn<Hits> hits, EcsColumn<const WXL_EcsGuid> guid,
                           EcsColumn<const Wide> wide) {
        g_rows += rows.Count();
        g_delta   = rows.Delta();
        g_hasHits = bool(hits), g_hasGuid = bool(guid), g_hasWide = bool(wide);
        for (uint32_t i = 0; i < rows.Count(); ++i)
        {
            if (hits) hits[i].count += 10;
            if (guid) g_guidSum += guid[i].guid + rows.Entity(i);
        }
    };
    CHECK(Code(ecs->System("never", "Never", system, hits.Write(), guid.Read(), wide.Without())) == Error::NotFound &&
          !g_system);
    CHECK(ecs->System("count", "Update", system, hits.Write(), guid.Read().Optional(), wide.Without()));
    CHECK(g_name == "count" && g_termCount == 3 && g_system);
    CHECK(g_terms[0].component == 1001 && g_terms[0].access == WXL_ECS_WRITE && g_terms[0].reserved == 0);
    CHECK(g_terms[1].component == 2 && g_terms[1].access == (WXL_ECS_READ | WXL_ECS_OPTIONAL));
    CHECK(g_terms[2].component == 1001 && g_terms[2].access == WXL_ECS_NOT);
    g_answer = WXL_ECS_E_STATE;
    CHECK(Code(ecs->System("late", "Update", system, hits.Write(), guid.Read(), wide.Without())) == Error::Denied);
    g_answer = WXL_ECS_OK;

    // A batch: the first column as an array of pointers (a stride of 0), the second as values side by side with a
    // stride larger than the value, the third absent.
    if (g_system)
    {
        Hits  first{ 1, 0 }, second{ 2, 0 }, third{ 3, 0 };
        void* pointers[3] = { &third, &first, &second };
        struct Padded
        {
            WXL_EcsGuid guid;
            uint64_t    other;
        } guids[3] = { { { 7 }, 99 }, { { 8 }, 99 }, { { 9 }, 99 } };
        const WXL_EcsColumn columns[3] = { { pointers, 0, sizeof(Hits) },
                                           { guids, sizeof(Padded), sizeof(WXL_EcsGuid) },
                                           { nullptr, 0, 0 } };
        const WXL_EcsEntity entities[3] = { 100, 200, 300 };
        WXL_EcsRows         rows = { sizeof(WXL_EcsRows), 3, entities, columns, 3, 0.5f, nullptr, &g_table };
        g_system(&rows);
        CHECK(g_rows == 3 && g_delta == 0.5f && g_hasHits && g_hasGuid && !g_hasWide);
        CHECK(first.count == 11 && second.count == 12 && third.count == 13 && g_guidSum == 7 + 8 + 9 + 600);
        // An optional column the rows lack, and a batch with fewer columns than terms: absent, not read.
        const WXL_EcsColumn lacking[2] = { { pointers, 0, sizeof(Hits) }, { nullptr, 0, 0 } };
        rows.columns     = lacking;
        rows.columnCount = 2;
        g_guidSum        = 0;
        g_system(&rows);
        CHECK(g_rows == 6 && g_hasHits && !g_hasGuid && !g_hasWide && g_guidSum == 0 && first.count == 21);
    }

    // The handlers: plain functions the table keeps, which reach the lambdas.
    CHECK(ecs->OnLife(Ecs::Every, [](const WXL_EcsLife& life) { g_lifeEvent = life.event; }));
    CHECK(g_life && g_kinds == 0xFE);
    if (g_life)
    {
        const WXL_EcsLife life = { sizeof(WXL_EcsLife), WXL_ECS_LIFE_WORLD_ENTER, 0, 571, nullptr, nullptr, &g_table };
        g_life(&life);
        CHECK(g_lifeEvent == WXL_ECS_LIFE_WORLD_ENTER);
    }
    CHECK(ecs->OnField(Ecs::Unit, 24, 2, [](const WXL_EcsFieldChanges& changes) { g_changes += changes.count; }));
    CHECK(g_field && g_kinds == WXL_ECS_KIND_UNIT && g_first == 24 && g_count == 2);
    if (g_field)
    {
        const WXL_EcsFieldChange  change  = { 600, 24, 10, 9, 0 };
        const WXL_EcsFieldChanges changes = { sizeof(WXL_EcsFieldChanges), 1, &change, nullptr, &g_table };
        g_field(&changes);
        CHECK(g_changes == 1);
    }
    g_answer = WXL_ECS_E_ARGUMENT;
    CHECK(Code(ecs->OnField(0, 0, 0, [](const WXL_EcsFieldChanges&) {})) == Error::InvalidArgument);
    g_answer = WXL_ECS_OK;

    // Reads and writes pass through, typed.
    CHECK(ecs->Self() == 500 && ecs->EntityOf(1500) == 500 && ecs->GuidOf(500) == 1500 &&
          ecs->KindOf(500) == Ecs::Player);
    CHECK(ecs->IsAlive(500) && !ecs->IsAlive(501));
    const Hits* read = ecs->Get(500, hits);
    CHECK(read && read->count == 3 && read->idle == 1.5f && !ecs->Get(501, hits) && !ecs->Get(500, guid));
    uint32_t words[3] = {};
    CHECK(ecs->FieldCount(500) == 148 && ecs->Field(500, 24) == 48 && ecs->CopyFields(500, 6, 3, words) == 3 &&
          words[2] == 16);
    CHECK(ecs->Set(500, hits, { 9, 2.0f }) && g_set.count == 9 && g_set.idle == 2.0f && !g_setNull);
    if (Hits* edit = ecs->Edit(500, hits)) edit->count = 4;
    CHECK(g_stored.count == 4 && !ecs->Edit(501, hits) && ecs->Unset(500, hits));
    g_answer = WXL_ECS_E_ENTITY;
    CHECK(Code(ecs->Set(1, hits, {})) == Error::NotFound);
    g_answer = WXL_ECS_E_ACCESS;
    CHECK(Code(ecs->Unset(500, hits)) == Error::Denied);
    g_answer = WXL_ECS_OK;
    ecs->Log(WXL_ECS_LOG_WARNING, "a line");
    CHECK(g_logged == (Log::kVerbose ? "1:a line" : "")); // a build with the errors alone does not have it
    ecs->Log(WXL_ECS_LOG_ERROR, "an error");
    CHECK(g_logged == "2:an error" && std::strcmp(ecs->LastError(), "the last error") == 0 && g_opens == 1);

    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
