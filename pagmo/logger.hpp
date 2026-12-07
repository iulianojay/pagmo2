/* Copyright 2017-2021 PaGMO development team

This file is part of the PaGMO library.

The PaGMO library is free software; you can redistribute it and/or modify
it under the terms of either:

  * the GNU Lesser General Public License as published by the Free
    Software Foundation; either version 3 of the License, or (at your
    option) any later version.

or

  * the GNU General Public License as published by the Free Software
    Foundation; either version 3 of the License, or (at your option) any
    later version.

or both in parallel, as here.

The PaGMO library is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received copies of the GNU General Public License and the
GNU Lesser General Public License along with the PaGMO library.  If not,
see https://www.gnu.org/licenses/. */

#ifndef PAGMO_LOGGER_HPP
#define PAGMO_LOGGER_HPP

#include <cassert>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>

#include <pagmo/concepts.hpp>
#include <pagmo/config.hpp>
#include <pagmo/detail/pagmo.fwd.hpp>
#include <pagmo/detail/support_xeus_cling.hpp>
#include <pagmo/detail/type_name.hpp>
#include <pagmo/detail/typeid_name_extract.hpp>
#include <pagmo/detail/visibility.hpp>
#include <pagmo/exceptions.hpp>
#include <pagmo/s11n.hpp>
#include <pagmo/threading.hpp>
#include <pagmo/type_traits.hpp>

// Declares the compile-time cereal name binding, polymorphic caster relation, and
// archive binding. CEREAL_BIND_TO_ARCHIVES is included here so every DSO that
// includes this header self-registers the type — required for macOS two-level namespace.
#define PAGMO_S11N_LOGGER_EXPORT_KEY(lgr)                                                                              \
    namespace cereal                                                                                                   \
    {                                                                                                                  \
    namespace detail                                                                                                   \
    {                                                                                                                  \
    template <>                                                                                                        \
    struct binding_name<pagmo::detail::logger_inner<lgr>> {                                                            \
        static constexpr char const *name()                                                                            \
        {                                                                                                              \
            return "pagmo::detail::logger_inner<" #lgr ">";                                                            \
        }                                                                                                              \
    };                                                                                                                 \
    }                                                                                                                  \
    } /* end namespaces */                                                                                             \
    CEREAL_REGISTER_POLYMORPHIC_RELATION(pagmo::detail::logger_inner_base, pagmo::detail::logger_inner<lgr>)           \
    CEREAL_BIND_TO_ARCHIVES(pagmo::detail::logger_inner<lgr>)

// Also called from pagmo/s11n_registrations.cpp (idempotent — safe to call multiple times).
#define PAGMO_S11N_LOGGER_IMPLEMENT(lgr)

#define PAGMO_S11N_LOGGER_EXPORT(lgr)                                                                                  \
    PAGMO_S11N_LOGGER_EXPORT_KEY(lgr)                                                                                  \
    PAGMO_S11N_LOGGER_IMPLEMENT(lgr)

namespace pagmo
{

/// A named, algorithm-specific scalar attached to a generation record (e.g., ``{"dx", 0.1}``).
/**
 * The name is expected to refer to storage with static duration (e.g., a string literal), so that
 * building a record never allocates.
 */
struct named_value {
    std::string_view name;
    double value;
};

/// Information about where a logging event originates from.
/**
 * The context is owned by pagmo::logger. The island index is set by pagmo::island (when the island
 * belongs to an archipelago), the algorithm name by pagmo::algorithm::set_logger(), and the problem name
 * at the beginning of each evolution.
 */
struct PAGMO_DLL_PUBLIC logger_context {
    /// Value of \p island_idx when the logger is not associated to an island in an archipelago.
    static constexpr std::size_t no_island = std::numeric_limits<std::size_t>::max();

    std::size_t island_idx = no_island;
    std::string algorithm_name;
    std::string problem_name;

    template <typename Archive>
    void serialize(Archive &ar)
    {
        detail::archive(ar, island_idx, algorithm_name, problem_name);
    }
};

/// A per-generation logging record emitted by an algorithm.
/**
 * All the spans are non-owning views that are valid only for the duration of the call
 * to the logger's <tt>%on_generation()</tt> method. Loggers which need to keep the data
 * around must copy it.
 */
struct generation_record {
    /// Generation number (1-based).
    unsigned long long gen;
    /// Number of fitness evaluations performed since the beginning of the current evolution.
    unsigned long long fevals;
    /// Fitness of the current best individual.
    std::span<const double> champion_f;
    /// Decision vector of the current best individual.
    std::span<const double> champion_x;
    /// Algorithm-specific values (e.g., population spread, step size, etc.).
    std::span<const named_value> extra;
};

/// A per-generation logging record emitted by multi-objective algorithms.
/**
 * Multi-objective algorithms have no single champion, so they emit this record (via the logger's
 * <tt>%on_mo_generation()</tt> method) instead of pagmo::generation_record. The spans are non-owning
 * views valid only for the duration of the call.
 */
struct mo_generation_record {
    /// Generation number (1-based).
    unsigned long long gen;
    /// Number of fitness evaluations performed since the beginning of the current evolution.
    unsigned long long fevals;
    /// Ideal point of the current population (or archive, for archive-based algorithms).
    std::span<const double> ideal_point;
    /// Algorithm-specific values.
    std::span<const named_value> extra;
};

/// A logging record describing a single migrant accepted into an island.
/**
 * The spans are non-owning views valid only for the duration of the call to the logger's
 * <tt>%on_migration()</tt> method. The fields mirror pagmo::archipelago::migration_entry_t.
 */
struct migration_record {
    /// Timestamp of the migration (seconds since an implementation-defined epoch).
    double timestamp;
    /// ID of the migrant.
    unsigned long long id;
    /// Decision vector of the migrant.
    std::span<const double> x;
    /// Fitness vector of the migrant.
    std::span<const double> f;
    /// Index of the island the migrant comes from.
    std::size_t src_island;
    /// Index of the island the migrant migrated to.
    std::size_t dst_island;
};

/// Kinds of island events.
enum class island_event {
    /// An evolution step (immigration, algorithm run, emigration) is starting.
    evolve_begin,
    /// An evolution step completed.
    evolve_end,
    /// An evolution step threw an exception (which is then stored in the island, see island::wait_check()).
    evolve_error
};

/// A logging record emitted by islands at the boundaries of each evolution step.
/**
 * Calling <tt>island::evolve(n)</tt> enqueues \p n steps. Each step consists of the immigration of
 * individuals from connected islands (if the island belongs to an archipelago), one run of the algorithm and
 * the emigration of the selected individuals.
 */
struct island_event_record {
    island_event event;
    /// 1-based index of the step, counted over the lifetime of the island.
    unsigned long long step;
    /// Seconds since the same implementation-defined epoch used by migration timestamps.
    double timestamp;
    /// Seconds elapsed since the beginning of the step (zero for island_event::evolve_begin).
    double duration;
    /// The error message for island_event::evolve_error, empty otherwise. Valid only during the call.
    std::string_view message;
};

/// Detect the (mandatory) \p on_generation() method.
template <typename T>
concept HasOnGeneration = requires(T &t, const logger_context &ctx, const generation_record &r) {
    { t.on_generation(ctx, r) } -> std::same_as<void>;
};

/// Detect the optional \p on_evolve_begin() method.
template <typename T>
concept HasOnEvolveBegin = requires(T &t, const logger_context &ctx, const population &pop) {
    { t.on_evolve_begin(ctx, pop) } -> std::same_as<void>;
};

/// Detect the optional \p on_evolve_end() method.
template <typename T>
concept HasOnEvolveEnd = requires(T &t, const logger_context &ctx, const population &pop) {
    { t.on_evolve_end(ctx, pop) } -> std::same_as<void>;
};

/// Detect the optional \p on_mo_generation() method.
template <typename T>
concept HasOnMoGeneration = requires(T &t, const logger_context &ctx, const mo_generation_record &r) {
    { t.on_mo_generation(ctx, r) } -> std::same_as<void>;
};

/// Detect the optional \p on_island_event() method.
template <typename T>
concept HasOnIslandEvent = requires(T &t, const logger_context &ctx, const island_event_record &r) {
    { t.on_island_event(ctx, r) } -> std::same_as<void>;
};

/// Detect the optional \p on_migration() method.
template <typename T>
concept HasOnMigration = requires(T &t, const logger_context &ctx, const migration_record &r) {
    { t.on_migration(ctx, r) } -> std::same_as<void>;
};

/// Detect the optional \p get_interval() method.
template <typename T>
concept HasGetInterval = requires(const T &t) {
    { t.get_interval() } -> std::same_as<unsigned>;
};

namespace detail
{

// Specialise this to true in order to disable all the UDL checks and mark a type
// as a UDL regardless of the features provided by it.
template <typename>
struct disable_udl_checks : std::false_type {
};

} // namespace detail

/// Detect user-defined loggers (UDL).
template <typename T>
concept IsUdLogger = requires(T) {
    requires IsNotConstVolatileRef<T>;
    requires std::is_default_constructible_v<T>;
    requires std::is_copy_constructible_v<T>;
    requires std::is_move_constructible_v<T>;
    requires std::is_destructible_v<T>;
    requires HasOnGeneration<T>;
    requires !detail::disable_udl_checks<T>::value;
};

namespace detail
{

struct PAGMO_DLL_PUBLIC_INLINE_CLASS logger_inner_base {
    virtual ~logger_inner_base() {}
    virtual std::unique_ptr<logger_inner_base> clone() const = 0;
    virtual void on_evolve_begin(const logger_context &, const population &) = 0;
    virtual void on_generation(const logger_context &, const generation_record &) = 0;
    virtual void on_evolve_end(const logger_context &, const population &) = 0;
    virtual void on_mo_generation(const logger_context &, const mo_generation_record &) = 0;
    virtual void on_migration(const logger_context &, const migration_record &) = 0;
    virtual void on_island_event(const logger_context &, const island_event_record &) = 0;
    virtual unsigned get_interval() const = 0;
    virtual std::string get_name() const = 0;
    virtual std::string get_extra_info() const = 0;
    virtual thread_safety get_thread_safety() const = 0;
    virtual std::type_index get_type_index() const = 0;
    virtual const void *get_ptr() const = 0;
    virtual void *get_ptr() = 0;

private:
    friend class cereal::access;
    template <typename Archive>
    void serialize(Archive &)
    {
    }
};

template <typename T>
struct PAGMO_DLL_PUBLIC_INLINE_CLASS logger_inner final : logger_inner_base {
    // We just need the def ctor, delete everything else.
    logger_inner() = default;
    logger_inner(const logger_inner &) = delete;
    logger_inner(logger_inner &&) = delete;
    logger_inner &operator=(const logger_inner &) = delete;
    logger_inner &operator=(logger_inner &&) = delete;
    // Constructors from T (copy and move variants).
    explicit logger_inner(const T &x) : m_value(x) {}
    explicit logger_inner(T &&x) : m_value(std::move(x)) {}
    // The clone method, used in the copy constructor of logger.
    std::unique_ptr<logger_inner_base> clone() const final
    {
        return std::make_unique<logger_inner>(m_value);
    }
    // The mandatory methods.
    void on_generation(const logger_context &ctx, const generation_record &r) final
    {
        m_value.on_generation(ctx, r);
    }
    // Optional methods.
    void on_evolve_begin(const logger_context &ctx, const population &pop) final
    {
        if constexpr (HasOnEvolveBegin<T>) {
            m_value.on_evolve_begin(ctx, pop);
        }
    }
    void on_evolve_end(const logger_context &ctx, const population &pop) final
    {
        if constexpr (HasOnEvolveEnd<T>) {
            m_value.on_evolve_end(ctx, pop);
        }
    }
    void on_mo_generation(const logger_context &ctx, const mo_generation_record &r) final
    {
        if constexpr (HasOnMoGeneration<T>) {
            m_value.on_mo_generation(ctx, r);
        }
    }
    void on_migration(const logger_context &ctx, const migration_record &r) final
    {
        if constexpr (HasOnMigration<T>) {
            m_value.on_migration(ctx, r);
        }
    }
    void on_island_event(const logger_context &ctx, const island_event_record &r) final
    {
        if constexpr (HasOnIslandEvent<T>) {
            m_value.on_island_event(ctx, r);
        }
    }
    unsigned get_interval() const final
    {
        if constexpr (HasGetInterval<T>) {
            return m_value.get_interval();
        } else {
            return 1u;
        }
    }
    std::string get_name() const final
    {
        if constexpr (HasGetName<T>) {
            return m_value.get_name();
        } else {
            return detail::type_name<T>();
        }
    }
    std::string get_extra_info() const final
    {
        if constexpr (HasGetExtraInfo<T>) {
            return m_value.get_extra_info();
        } else {
            return "";
        }
    }
    thread_safety get_thread_safety() const final
    {
        if constexpr (HasGetThreadSafety<T>) {
            return m_value.get_thread_safety();
        } else {
            return thread_safety::basic;
        }
    }
    // Get the type at runtime.
    std::type_index get_type_index() const final
    {
        return std::type_index(typeid(T));
    }
    // Raw getters for the internal instance.
    const void *get_ptr() const final
    {
        return &m_value;
    }
    void *get_ptr() final
    {
        return &m_value;
    }

private:
    friend class cereal::access;
    // Serialization
    template <typename Archive>
    void serialize(Archive &ar)
    {
        detail::archive(ar, cereal::base_class<logger_inner_base>(this), m_value);
    }

public:
    T m_value;
};

} // namespace detail

template <typename T>
concept LoggerGenericCtorEnabler
    = !std::same_as<logger, RemoveConstVolatileRef<T>> && IsUdLogger<RemoveConstVolatileRef<T>>;

/// Logger class.
/**
 * This class represents a sink for in-run logging events emitted by algorithms (one record every
 * <tt>get_interval()</tt> generations or iterations) and islands (one record per accepted migrant).
 * Single-objective algorithms emit pagmo::generation_record, multi-objective algorithms emit
 * pagmo::mo_generation_record. Islands also emit a pagmo::island_event_record at the beginning and end
 * of each evolution step (and when a step fails).
 *
 * In the same spirit as the other pagmo classes, pagmo::logger type-erases a **user-defined logger**
 * (UDL), which must implement at least the following method:
 * @code{.unparsed}
 * void on_generation(const logger_context &, const generation_record &);
 * @endcode
 *
 * The following optional methods are detected at compile time:
 * @code{.unparsed}
 * void on_evolve_begin(const logger_context &, const population &);
 * void on_evolve_end(const logger_context &, const population &);
 * void on_mo_generation(const logger_context &, const mo_generation_record &);
 * void on_migration(const logger_context &, const migration_record &);
 * void on_island_event(const logger_context &, const island_event_record &);
 * unsigned get_interval() const;      // 0 disables generation records, default is 1
 * std::string get_name() const;
 * std::string get_extra_info() const;
 * thread_safety get_thread_safety() const;
 * @endcode
 *
 * The interval is queried only once at construction, so that checking whether a generation must be logged
 * is a cheap operation on a cached integer. The interval only controls generation records: a logger with a
 * zero interval still receives evolution, migration and island events. This allows to observe islands
 * without paying for the assembly of generation records (some algorithms compute extra statistics for them).
 *
 * A default-constructed logger contains a pagmo::null_logger, which disables the logger altogether:
 * in that case, all the event methods are no-ops.
 *
 * Loggers are value types. When a logger is passed to an algorithm or an island, a copy is stored, so that,
 * by default, loggers owned by different islands never share state (and thus never require
 * synchronisation). UDLs that need to aggregate data across copies (e.g., via a shared sink) must
 * synchronise access themselves and report their thread safety level accordingly.
 */
class PAGMO_DLL_PUBLIC logger
{
public:
    // Default constructor.
    logger();

private:
    void generic_ctor_impl();

public:
    // Generic constructor.
    template <typename T>
        requires(LoggerGenericCtorEnabler<T>)
    explicit logger(T &&x)
        : m_ptr(std::make_unique<detail::logger_inner<RemoveConstVolatileRef<T>>>(std::forward<T>(x)))
    {
        generic_ctor_impl();
    }
    // Copy ctor.
    logger(const logger &);
    // Move ctor.
    logger(logger &&) noexcept;
    // Move assignment.
    logger &operator=(logger &&) noexcept;
    // Copy assignment.
    logger &operator=(const logger &);
    // Generic assignment.
    template <typename T>
        requires(LoggerGenericCtorEnabler<T>)
    logger &operator=(T &&x)
    {
        return (*this) = logger(std::forward<T>(x));
    }

    // Extract.
    template <typename T>
    const T *extract() const noexcept
    {
#if defined(PAGMO_PREFER_TYPEID_NAME_EXTRACT)
        return detail::typeid_name_extract<T>(*this);
#else
        auto p = dynamic_cast<const detail::logger_inner<T> *>(ptr());
        return p == nullptr ? nullptr : &(p->m_value);
#endif
    }
    template <typename T>
    T *extract() noexcept
    {
#if defined(PAGMO_PREFER_TYPEID_NAME_EXTRACT)
        return detail::typeid_name_extract<T>(*this);
#else
        auto p = dynamic_cast<detail::logger_inner<T> *>(ptr());
        return p == nullptr ? nullptr : &(p->m_value);
#endif
    }
    template <typename T>
    bool is() const noexcept
    {
        return extract<T>() != nullptr;
    }

    /// Check whether the logger is enabled (i.e., it does not contain a pagmo::null_logger).
    bool is_enabled() const noexcept
    {
        return m_enabled;
    }
    /// Check whether generation \p gen (1-based) must be logged.
    /**
     * Generations 1, 1 + interval, 1 + 2 * interval, ... are logged. This is the check that algorithms
     * are expected to perform before assembling a pagmo::generation_record.
     */
    bool should_log(unsigned long long gen) const noexcept
    {
        return m_interval != 0u && gen % m_interval == 1u % m_interval;
    }

    // Event methods. They are all no-ops if the logger is disabled. Generation records
    // are also ignored if the interval is zero.
    void on_evolve_begin(const population &);
    void on_generation(const generation_record &r)
    {
        if (m_interval != 0u) {
            ptr()->on_generation(m_ctx, r);
        }
    }
    void on_evolve_end(const population &);
    void on_mo_generation(const mo_generation_record &r)
    {
        if (m_interval != 0u) {
            ptr()->on_mo_generation(m_ctx, r);
        }
    }
    void on_migration(const migration_record &r)
    {
        if (is_enabled()) {
            ptr()->on_migration(m_ctx, r);
        }
    }
    void on_island_event(const island_event_record &r)
    {
        if (is_enabled()) {
            ptr()->on_island_event(m_ctx, r);
        }
    }

    // Context.
    const logger_context &get_context() const noexcept
    {
        return m_ctx;
    }
    void set_island_idx(std::size_t idx) noexcept
    {
        m_ctx.island_idx = idx;
    }
    void set_algorithm_name(std::string name)
    {
        m_ctx.algorithm_name = std::move(name);
    }

    // Name.
    std::string get_name() const
    {
        return m_name;
    }
    // Extra info.
    std::string get_extra_info() const;
    // Logging interval (cached at construction).
    unsigned get_interval() const noexcept
    {
        return m_interval;
    }
    // Thread safety (cached at construction).
    thread_safety get_thread_safety() const noexcept
    {
        return m_thread_safety;
    }

    // Check if the logger is valid.
    bool is_valid() const;

    // Get the type at runtime.
    std::type_index get_type_index() const;

    // Get a const pointer to the UDL.
    const void *get_ptr() const;

    // Get a mutable pointer to the UDL.
    void *get_ptr();

private:
    friend class cereal::access;
    // Serialization.
    template <typename Archive>
    void save(Archive &ar) const
    {
        detail::to_archive(ar, m_ptr, m_name, m_interval, m_enabled, m_thread_safety, m_ctx);
    }
    template <typename Archive>
    void load(Archive &ar)
    {
        try {
            detail::from_archive(ar, m_ptr, m_name, m_interval, m_enabled, m_thread_safety, m_ctx);
        } catch (...) {
            *this = logger{};
            throw;
        }
    }

    // Two small helpers to make sure that whenever we require
    // access to the pointer it actually points to something.
    detail::logger_inner_base const *ptr() const
    {
        assert(m_ptr.get() != nullptr);
        return m_ptr.get();
    }
    detail::logger_inner_base *ptr()
    {
        assert(m_ptr.get() != nullptr);
        return m_ptr.get();
    }

    std::unique_ptr<detail::logger_inner_base> m_ptr;
    // Properties determined at construction time from the UDL. These are constant for the
    // lifetime of logger, but we cannot mark them as such because of serialization.
    std::string m_name;
    unsigned m_interval = 0;
    bool m_enabled = false;
    thread_safety m_thread_safety = thread_safety::basic;
    logger_context m_ctx;
};

#if !defined(PAGMO_DOXYGEN_INVOKED)

// Streaming operator for logger.
PAGMO_DLL_PUBLIC std::ostream &operator<<(std::ostream &, const logger &);

// Streaming operator for island_event.
PAGMO_DLL_PUBLIC std::ostream &operator<<(std::ostream &, island_event);

#endif

} // namespace pagmo

// Add some repr support for CLING
PAGMO_IMPLEMENT_XEUS_CLING_REPR(logger)

#endif
