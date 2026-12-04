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

#ifndef PAGMO_LOGGERS_BUFFER_LOGGER_HPP
#define PAGMO_LOGGERS_BUFFER_LOGGER_HPP

#include <cstddef>
#include <string>
#include <vector>

#include <pagmo/detail/visibility.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/s11n.hpp>
#include <pagmo/types.hpp>

namespace pagmo
{

/// Buffer logger.
/**
 * This UDL stores in memory the records it receives, so that they can be inspected after (or between)
 * evolutions, e.g., via <tt>algo.get_logger().extract<buffer_logger>()->get_generations()</tt>.
 * Records accumulate across evolutions until clear() is called.
 *
 * The buffer is serializable and is carried along with the algorithm it belongs to (including
 * across process boundaries, e.g., in pagmo::fork_island).
 *
 * \verbatim embed:rst:leading-asterisk
 * .. note::
 *
 *    Since loggers are value types, the buffer is copied together with its owner (e.g., every time an
 *    island copies its algorithm before an evolution). For very long runs with many records, consider
 *    a larger interval or a UDL that streams to an external sink.
 * \endverbatim
 */
class PAGMO_DLL_PUBLIC buffer_logger
{
public:
    /// A stored generation record (an owning copy of pagmo::generation_record).
    struct generation_entry {
        unsigned long long gen = 0;
        unsigned long long fevals = 0;
        vector_double champion_f;
        /// Empty unless the logger was constructed with \p store_x set to \p true.
        vector_double champion_x;
        /// Values of the extra quantities, in the order given by get_extra_names().
        vector_double extra;

        template <typename Archive>
        void serialize(Archive &ar)
        {
            detail::archive(ar, gen, fevals, champion_f, champion_x, extra);
        }
    };
    /// A stored multi-objective generation record (an owning copy of pagmo::mo_generation_record).
    struct mo_generation_entry {
        unsigned long long gen = 0;
        unsigned long long fevals = 0;
        vector_double ideal_point;
        /// Values of the extra quantities, in the order given by get_mo_extra_names().
        vector_double extra;

        template <typename Archive>
        void serialize(Archive &ar)
        {
            detail::archive(ar, gen, fevals, ideal_point, extra);
        }
    };
    /// A stored migration record (an owning copy of pagmo::migration_record).
    struct migration_entry {
        double timestamp = 0;
        unsigned long long id = 0;
        vector_double x;
        vector_double f;
        std::size_t src_island = 0;
        std::size_t dst_island = 0;

        template <typename Archive>
        void serialize(Archive &ar)
        {
            detail::archive(ar, timestamp, id, x, f, src_island, dst_island);
        }
    };

    /// A stored island event (an owning copy of pagmo::island_event_record).
    struct island_event_entry {
        island_event event = island_event::evolve_begin;
        unsigned long long step = 0;
        double timestamp = 0;
        double duration = 0;
        std::string message;

        template <typename Archive>
        void serialize(Archive &ar)
        {
            detail::archive(ar, event, step, timestamp, duration, message);
        }
    };

    explicit buffer_logger(unsigned interval = 1u, bool store_x = false, std::size_t reserve = 0u);

    void on_generation(const logger_context &, const generation_record &);
    void on_mo_generation(const logger_context &, const mo_generation_record &);
    void on_migration(const logger_context &, const migration_record &);
    void on_island_event(const logger_context &, const island_event_record &);

    unsigned get_interval() const
    {
        return m_interval;
    }
    std::string get_name() const
    {
        return "Buffer logger";
    }
    std::string get_extra_info() const;

    const std::vector<generation_entry> &get_generations() const
    {
        return m_generations;
    }
    const std::vector<mo_generation_entry> &get_mo_generations() const
    {
        return m_mo_generations;
    }
    const std::vector<migration_entry> &get_migrations() const
    {
        return m_migrations;
    }
    const std::vector<island_event_entry> &get_island_events() const
    {
        return m_island_events;
    }
    /// Names of the algorithm-specific quantities, captured from the first generation record.
    const std::vector<std::string> &get_extra_names() const
    {
        return m_extra_names;
    }
    /// Names of the multi-objective extra quantities, captured from the first multi-objective record.
    const std::vector<std::string> &get_mo_extra_names() const
    {
        return m_mo_extra_names;
    }
    void clear();

private:
    friend class cereal::access;
    template <typename Archive>
    void serialize(Archive &ar)
    {
        detail::archive(ar, m_interval, m_store_x, m_generations, m_mo_generations, m_migrations, m_island_events,
                        m_extra_names, m_mo_extra_names);
    }

    unsigned m_interval;
    bool m_store_x;
    std::vector<generation_entry> m_generations;
    std::vector<mo_generation_entry> m_mo_generations;
    std::vector<migration_entry> m_migrations;
    std::vector<island_event_entry> m_island_events;
    std::vector<std::string> m_extra_names;
    std::vector<std::string> m_mo_extra_names;
};

} // namespace pagmo

PAGMO_S11N_LOGGER_EXPORT_KEY(pagmo::buffer_logger)

#endif
