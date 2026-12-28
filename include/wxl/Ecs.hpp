// SPDX-License-Identifier: GPL-3.0-or-later
// Ecs: the table of a 64-bit client's world of entities in C++ (wxl/abi/Ecs.h), typed: components of a plain struct,
// systems with typed columns, life and field handlers, reads. A 64-bit host only: an x86 build gets nothing from
// this header.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/Log.hpp"
#include "wxl/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#if defined(WXL_ARCH_X64)

namespace wxl
{
    namespace detail
    {
        /// What a component is: plain data the client moves by copy, within the sizes the table takes.
        template <class T>
        constexpr void EcsComponentRules()
        {
            static_assert(std::is_trivially_copyable_v<T>, "Ecs: a component is trivially copyable (plain data)");
            static_assert(sizeof(T) <= 4096, "Ecs: a component takes 4096 bytes at most");
            static_assert(alignof(T) <= 16, "Ecs: a component is aligned on 16 bytes at most");
        }

        inline Result<void> EcsStatus(int32_t status)
        {
            switch (status)
            {
            case WXL_ECS_OK:         return Result<void>();
            case WXL_ECS_E_ARGUMENT: return Error::InvalidArgument;
            case WXL_ECS_E_ENTITY:   return Error::NotFound;
            case WXL_ECS_E_STATE:    return Error::Denied; // not allowed at this moment
            case WXL_ECS_E_ACCESS:   return Error::Denied;
            default:                 return Error::Unsupported; // a status of a later table
            }
        }
    }

    /// A component and how a system uses it: one term of Ecs::System, from EcsComponent::Read, Write or Without.
    template <class T>
    struct EcsTerm
    {
        WXL_EcsComponent component = 0;
        uint32_t         access    = WXL_ECS_READ;

        /// Rows without the component come too: their column is absent.
        constexpr EcsTerm Optional() const { return EcsTerm{ component, access | WXL_ECS_OPTIONAL }; }
    };

    /// A component of type T, from Ecs::Register or Ecs::Find. `const T` for one that is only read.
    template <class T>
    class EcsComponent
    {
    public:
        constexpr EcsComponent() = default;
        constexpr explicit EcsComponent(WXL_EcsComponent id) : m_id(id) { detail::EcsComponentRules<T>(); }

        /// Whether the table gave it.
        constexpr explicit operator bool() const { return m_id != 0; }
        constexpr WXL_EcsComponent Id() const { return m_id; }

        /// The terms of a system: the rows that have it, read; the same, written (a component of the extension's
        /// own); the rows that do not have it.
        constexpr EcsTerm<const T> Read() const { return { m_id, WXL_ECS_READ }; }
        constexpr EcsTerm<T>       Write() const
        {
            static_assert(!std::is_const_v<T>, "Ecs: a component that is only read has no Write term");
            return { m_id, WXL_ECS_WRITE };
        }
        constexpr EcsTerm<const T> Without() const { return { m_id, WXL_ECS_NOT }; }

    private:
        WXL_EcsComponent m_id = 0;
    };

    /// One component over the rows of a batch, as a system's handler gets it.
    template <class T>
    class EcsColumn
    {
    public:
        constexpr EcsColumn() = default;
        constexpr explicit EcsColumn(const WXL_EcsColumn* column) : m_column(column) {}

        /// Whether these rows have the component: false for an optional one they lack, and for a Without term.
        explicit operator bool() const { return m_column && m_column->base && m_column->size >= sizeof(T); }

        /// The value of a row. The client lays a column out as values `stride` bytes apart, or, with a stride of 0,
        /// as an array of pointers.
        T& operator[](uint32_t row) const
        {
            const WXL_EcsColumn& c = *m_column;
            void* const at = c.stride ? static_cast<void*>(static_cast<char*>(c.base) + size_t(c.stride) * row)
                                      : static_cast<void**>(c.base)[row];
            return *static_cast<T*>(at);
        }

    private:
        const WXL_EcsColumn* m_column = nullptr;
    };

    /// One batch of rows, as a system's handler gets it first.
    class EcsRows
    {
    public:
        explicit EcsRows(const WXL_EcsRows* rows) : m_rows(rows) {}

        uint32_t      Count() const { return m_rows->count; }
        WXL_EcsEntity Entity(uint32_t row) const { return m_rows->entities[row]; }
        /// Seconds since the phase last ran, 0 the first time.
        float Delta() const { return m_rows->delta; }
        /// The C batch, and the table it came through.
        const WXL_EcsRows&  Raw() const { return *m_rows; }
        const WXL_EcsTable* Table() const { return m_rows->table; }

        /// The column of the term at `index`; absent past the columns given.
        template <class T>
        EcsColumn<T> Column(uint32_t index) const
        {
            return index < m_rows->columnCount ? EcsColumn<T>(m_rows->columns + index) : EcsColumn<T>();
        }

    private:
        const WXL_EcsRows* m_rows;
    };

    /// The core's entities service ("wxl.ecs"): `Service<Ecs> ecs;`, published by the core of a 64-bit client only.
    /// The extension's table is opened at the first call that needs it, under the extension's name. Main thread
    /// only, Log excepted. Handlers are lambdas without captures: the client keeps a plain function. A fault in a
    /// handler disables the extension; nothing may be thrown out of one.
    ///
    /// Components, systems and handlers are declared from OnStart or from a frame (OnUpdate), never from inside a
    /// handler of the table. The table is closed when the extension is disabled, and once it has stopped. When the
    /// client closes from inside a world the extension stops before the world goes, and no leave comes: what is to
    /// be saved is saved at OnWorldLeave or in OnStop.
    class Ecs
    {
    public:
        static constexpr uint32_t Item          = WXL_ECS_KIND_ITEM;
        static constexpr uint32_t Container     = WXL_ECS_KIND_CONTAINER;
        static constexpr uint32_t Unit          = WXL_ECS_KIND_UNIT;
        static constexpr uint32_t Player        = WXL_ECS_KIND_PLAYER;
        static constexpr uint32_t GameObject    = WXL_ECS_KIND_GAME_OBJECT;
        static constexpr uint32_t DynamicObject = WXL_ECS_KIND_DYNAMIC_OBJECT;
        static constexpr uint32_t Corpse        = WXL_ECS_KIND_CORPSE;
        /// Every kind of today.
        static constexpr uint32_t Every = Item | Container | Unit | Player | GameObject | DynamicObject | Corpse;

        Ecs() = default;
        explicit Ecs(const WXL_EcsApi* api) : m_api(api) {}

        /// The extension's table, opened at the first call; null when the core refused it, and Status says why. A
        /// call the core denied, made from another thread than the main one, is not remembered: the next one asks
        /// again.
        const WXL_EcsTable* Table() const
        {
            if (!m_asked && m_api)
            {
                m_status = m_api->Open(&m_table);
                if (m_status != WXL_OK) m_table = nullptr;
                m_asked = m_status != WXL_E_DENIED;
            }
            return m_table;
        }

        /// Whether the extension has its table.
        bool Ready() const { return Table() != nullptr; }

        /// What the core answered when the table was asked: Error::InvalidArgument for an extension whose name the
        /// client does not take, Error::NotFound for a name that is taken, Error::Denied from a wrong thread.
        Result<void> Status() const
        {
            return Table() ? Result<void>() : Result<void>(static_cast<Error>(m_status ? m_status : WXL_E_UNSUPPORTED));
        }

        /// Whether the table goes as far as `member`: `ecs->Has(&WXL_EcsTable::FindTable)`.
        template <class M>
        bool Has(M WXL_EcsTable::* member) const
        {
            const WXL_EcsTable* t = Table();
            if (!t) return false;
            const size_t end = size_t(reinterpret_cast<const char*>(&(t->*member)) - reinterpret_cast<const char*>(t)) +
                               sizeof(M);
            return t->structSize >= end;
        }

        // ---- setup: from OnStart or a frame, never from inside a handler of the table ----

        /// A component of the extension's own, of a plain struct. `name` starts with the extension's name and a dot:
        /// "my-extension.Hits". Every entity of `kinds` gets one filled with zeros before its enter; 0: only by Set.
        /// An empty one, false, when the table refused it.
        template <class T>
        EcsComponent<T> Register(const char* name, uint32_t kinds = 0) const
        {
            detail::EcsComponentRules<T>();
            const WXL_EcsTable* t = Table();
            return EcsComponent<T>(t ? t->RegisterComponent(t, name, uint32_t(sizeof(T)), uint32_t(alignof(T)), kinds)
                                     : 0);
        }

        /// A component by name, read as T: one of the client's, or one the extension registered.
        template <class T>
        EcsComponent<const T> Find(const char* name) const
        {
            const WXL_EcsTable* t = Table();
            return EcsComponent<const T>(t ? t->FindComponent(t, name) : 0);
        }

        /// The components the client publishes: the GUID and the kind of every entity, the place of every kind but
        /// items and containers.
        EcsComponent<const WXL_EcsGuid>      Guid() const { return Find<WXL_EcsGuid>(WXL_ECS_GUID_NAME); }
        EcsComponent<const WXL_EcsKind>      Kind() const { return Find<WXL_EcsKind>(WXL_ECS_KIND_NAME); }
        EcsComponent<const WXL_EcsTransform> Transform() const
        {
            return Find<WXL_EcsTransform>(WXL_ECS_TRANSFORM_NAME);
        }

        /// A phase of the frame by name: "BeginFrame", "AfterNetwork", "AfterMove", "BeforeCamera", "Update",
        /// "AfterEntities", "AfterAnimate". 0 when unknown.
        WXL_EcsPhase Phase(const char* name) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->Phase(t, name) : 0;
        }

        /// A system: at each run of the phase, `handler` gets the rows that match the terms, one batch at a call,
        /// then one column for each term, in order.
        ///     ecs->System("forget", "Update", [](const EcsRows& rows, EcsColumn<Hits> hits) {
        ///         for (uint32_t i = 0; i < rows.Count(); ++i) hits[i].idle += rows.Delta();
        ///     }, hits.Write());
        /// 1 to 16 terms, at least one neither optional nor Without. The systems of a phase run in the order they
        /// were made. Error::NotFound for a phase the client does not have.
        template <class F, class... T>
        Result<void> System(const char* name, const char* phase, F, EcsTerm<T>... terms) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Ecs: the system's handler captures nothing (the client keeps a plain function)");
            static_assert(std::is_invocable_v<F, const EcsRows&, EcsColumn<T>...>,
                          "Ecs: the system's handler takes `const EcsRows&`, then an EcsColumn<T> for each term");
            static_assert(sizeof...(T) >= 1 && sizeof...(T) <= 16, "Ecs: a system has 1 to 16 terms");
            const WXL_EcsTable* t = Table();
            if (!t) return Status();
            const WXL_EcsPhase at = t->Phase(t, phase);
            if (!at) return Error::NotFound;
            const WXL_EcsTerm list[] = { WXL_EcsTerm{ terms.component, terms.access, 0 }... };
            return detail::EcsStatus(t->CreateSystem(t, name, at, list, uint32_t(sizeof...(T)),
                                                     &Ecs::RunSystem<F, T...>, nullptr));
        }

        /// Calls handler(const WXL_EcsLife&) for the entities of `kinds` that enter and leave, and for every world
        /// entered and left, from now on. In a leave the entities are read for the last time and nothing is written.
        template <class F>
        Result<void> OnLife(uint32_t kinds, F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Ecs: the life handler captures nothing (the client keeps a plain function)");
            static_assert(std::is_invocable_v<F, const WXL_EcsLife&>,
                          "Ecs: the life handler takes the event, `const WXL_EcsLife&`");
            const WXL_EcsTable* t = Table();
            if (!t) return Status();
            return detail::EcsStatus(t->OnLife(t, kinds, [](const WXL_EcsLife* life) { F{}(*life); }, nullptr));
        }

        /// Calls handler(const WXL_EcsFieldChanges&), once a frame, with the words `first` to `first + count - 1` that
        /// packets changed on entities of `kinds`. Words are counted from the first of the object: 6 of the object,
        /// then those of its type.
        template <class F>
        Result<void> OnField(uint32_t kinds, uint32_t first, uint32_t count, F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Ecs: the field handler captures nothing (the client keeps a plain function)");
            static_assert(std::is_invocable_v<F, const WXL_EcsFieldChanges&>,
                          "Ecs: the field handler takes the changes, `const WXL_EcsFieldChanges&`");
            const WXL_EcsTable* t = Table();
            if (!t) return Status();
            return detail::EcsStatus(
                t->OnField(t, kinds, first, count, [](const WXL_EcsFieldChanges* changes) { F{}(*changes); }, nullptr));
        }

        // ---- reading: in every handler, and outside them; outside a world nothing is known ----

        /// The player of this client; 0 before its enter.
        WXL_EcsEntity Self() const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->Self(t) : 0;
        }
        /// 0 for a GUID the client does not know, or whose entity the extension was not told yet.
        WXL_EcsEntity EntityOf(uint64_t guid) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->EntityOf(t, guid) : 0;
        }
        uint64_t GuidOf(WXL_EcsEntity entity) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->GuidOf(t, entity) : 0;
        }
        /// One kind (Ecs::Unit, Ecs::Player...), 0 for no such entity.
        uint32_t KindOf(WXL_EcsEntity entity) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->KindOf(t, entity) : 0;
        }
        bool IsAlive(WXL_EcsEntity entity) const
        {
            const WXL_EcsTable* t = Table();
            return t && t->IsAlive(t, entity) != 0;
        }

        /// The component of an entity, null when it has none. Valid until the handler returns, the next Get of the
        /// same component, or a Set or Unset.
        template <class T>
        const T* Get(WXL_EcsEntity entity, EcsComponent<T> component) const
        {
            const WXL_EcsTable* t = Table();
            return t ? static_cast<const T*>(t->Get(t, entity, component.Id())) : nullptr;
        }

        /// How many words of fields the entity has; one word, 0 past the end; `count` words copied from `first` on,
        /// the answer how many.
        uint32_t FieldCount(WXL_EcsEntity entity) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->FieldCount(t, entity) : 0;
        }
        uint32_t Field(WXL_EcsEntity entity, uint32_t field) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->Field(t, entity, field) : 0;
        }
        uint32_t CopyFields(WXL_EcsEntity entity, uint32_t first, uint32_t count, uint32_t* out) const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->CopyFields(t, entity, first, count, out) : 0;
        }

        // ---- the extension's own components: in enter, world enter, field and system handlers only ----

        /// Adds or replaces the component, `value` copied. Inside a system the others see it once the handler has
        /// returned.
        template <class T>
        Result<void> Set(WXL_EcsEntity entity, EcsComponent<T> component, const std::type_identity_t<T>& value) const
        {
            const WXL_EcsTable* t = Table();
            return t ? detail::EcsStatus(t->Set(t, entity, component.Id(), &value)) : Status();
        }

        /// The component, to write in; null when the entity has none. Valid until the handler returns or a Set or
        /// Unset.
        template <class T>
        T* Edit(WXL_EcsEntity entity, EcsComponent<T> component) const
        {
            static_assert(!std::is_const_v<T>, "Ecs: a component that is only read is not edited");
            const WXL_EcsTable* t = Table();
            return t ? static_cast<T*>(t->Edit(t, entity, component.Id())) : nullptr;
        }

        template <class T>
        Result<void> Unset(WXL_EcsEntity entity, EcsComponent<T> component) const
        {
            const WXL_EcsTable* t = Table();
            return t ? detail::EcsStatus(t->Unset(t, entity, component.Id())) : Status();
        }

        /// One line through the table, under the name it was opened with. Any thread, once the table is open. An error
        /// alone in a build without Log::kVerbose.
        void Log(int32_t level, const char* text) const
        {
            if (m_table && (::wxl::Log::kVerbose || level >= WXL_ECS_LOG_ERROR)) m_table->Log(m_table, level, text);
        }

        /// Why the table refused the last call; "" without a table.
        const char* LastError() const
        {
            const WXL_EcsTable* t = Table();
            return t ? t->LastError(t) : "";
        }

    private:
        template <class F, class... T>
        static void __cdecl RunSystem(const WXL_EcsRows* rows)
        {
            const EcsRows batch(rows);
            Columns<F, T...>(batch, std::index_sequence_for<T...>{});
        }

        template <class F, class... T, size_t... I>
        static void Columns(const EcsRows& batch, std::index_sequence<I...>)
        {
            F{}(batch, batch.Column<T>(uint32_t(I))...);
        }

        const WXL_EcsApi*           m_api    = nullptr;
        mutable const WXL_EcsTable* m_table  = nullptr;
        mutable int                 m_status = 0;
        mutable bool                m_asked  = false;
    };

    template <>
    struct ServiceTraits<Ecs>
    {
        using Table                           = WXL_EcsApi;
        static constexpr const char* kName    = ServiceTraits<WXL_EcsApi>::kName;
        static constexpr uint32_t    kVersion = ServiceTraits<WXL_EcsApi>::kVersion;
    };
}

#endif // WXL_ARCH_X64
