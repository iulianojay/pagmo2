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

#include <cstddef>
#include <string>
#include <utility>

#include <pagmo/logger.hpp>
#include <pagmo/loggers/buffer_logger.hpp>
#include <pagmo/types.hpp>

namespace pagmo
{

/// Constructor.
/**
 * @param interval one generation every \p interval is recorded (0 disables generation records).
 * @param store_x whether to store the decision vector of the champion in each generation entry.
 * @param reserve number of generation entries to pre-allocate.
 */
buffer_logger::buffer_logger(unsigned interval, bool store_x, std::size_t reserve)
    : m_interval(interval), m_store_x(store_x)
{
    m_generations.reserve(reserve);
}

void buffer_logger::on_generation(const logger_context &, const generation_record &r)
{
    if (m_extra_names.empty() && !r.extra.empty()) {
        m_extra_names.reserve(r.extra.size());
        for (const auto &nv : r.extra) {
            m_extra_names.emplace_back(nv.name);
        }
    }

    generation_entry e;
    e.gen = r.gen;
    e.fevals = r.fevals;
    e.champion_f.assign(r.champion_f.begin(), r.champion_f.end());
    if (m_store_x) {
        e.champion_x.assign(r.champion_x.begin(), r.champion_x.end());
    }
    e.extra.reserve(r.extra.size());
    for (const auto &nv : r.extra) {
        e.extra.push_back(nv.value);
    }
    m_generations.push_back(std::move(e));
}

void buffer_logger::on_mo_generation(const logger_context &, const mo_generation_record &r)
{
    if (m_mo_extra_names.empty() && !r.extra.empty()) {
        m_mo_extra_names.reserve(r.extra.size());
        for (const auto &nv : r.extra) {
            m_mo_extra_names.emplace_back(nv.name);
        }
    }

    mo_generation_entry e;
    e.gen = r.gen;
    e.fevals = r.fevals;
    e.ideal_point.assign(r.ideal_point.begin(), r.ideal_point.end());
    e.extra.reserve(r.extra.size());
    for (const auto &nv : r.extra) {
        e.extra.push_back(nv.value);
    }
    m_mo_generations.push_back(std::move(e));
}

void buffer_logger::on_migration(const logger_context &, const migration_record &r)
{
    m_migrations.push_back(migration_entry{r.timestamp, r.id, vector_double(r.x.begin(), r.x.end()),
                                           vector_double(r.f.begin(), r.f.end()), r.src_island, r.dst_island});
}

void buffer_logger::on_island_event(const logger_context &, const island_event_record &r)
{
    m_island_events.push_back(island_event_entry{r.event, r.step, r.timestamp, r.duration, std::string(r.message)});
}

/// Clear all the stored records.
void buffer_logger::clear()
{
    m_generations.clear();
    m_mo_generations.clear();
    m_migrations.clear();
    m_island_events.clear();
    m_extra_names.clear();
    m_mo_extra_names.clear();
}

std::string buffer_logger::get_extra_info() const
{
    return "\tInterval: " + std::to_string(m_interval) + "\n\tStore x: " + (m_store_x ? "true" : "false")
           + "\n\tGeneration entries: " + std::to_string(m_generations.size())
           + "\n\tMulti-objective generation entries: " + std::to_string(m_mo_generations.size())
           + "\n\tMigration entries: " + std::to_string(m_migrations.size())
           + "\n\tIsland events: " + std::to_string(m_island_events.size()) + "\n";
}

} // namespace pagmo
