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

#include <iostream>
#include <ostream>
#include <span>
#include <sstream>
#include <string>

#include <pagmo/io.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/loggers/stream_logger.hpp>

namespace pagmo
{

namespace
{

void stream_prefix(std::ostringstream &oss, const logger_context &ctx)
{
    if (ctx.island_idx != logger_context::no_island) {
        stream(oss, "[island ", ctx.island_idx, "] ");
    }
    if (!ctx.algorithm_name.empty()) {
        stream(oss, ctx.algorithm_name, " | ");
    }
}

// Scalars are printed as such, vectors as by pagmo::stream().
void stream_values(std::ostringstream &oss, std::span<const double> v)
{
    if (v.size() == 1u) {
        stream(oss, v[0]);
    } else {
        detail::stream_range(oss, v.begin(), v.end());
    }
}

void stream_extra(std::ostringstream &oss, std::span<const named_value> extra)
{
    for (const auto &nv : extra) {
        stream(oss, " | ", nv.name, ": ", nv.value);
    }
}

} // namespace

/// Constructor.
/**
 * @param interval one generation every \p interval is printed (0 disables generation records).
 * @param t the output stream.
 */
stream_logger::stream_logger(unsigned interval, target t) : m_interval(interval), m_target(t) {}

void stream_logger::write(const std::string &line) const
{
    (m_target == target::cerr ? std::cerr : std::cout) << line;
}

void stream_logger::on_generation(const logger_context &ctx, const generation_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    stream(oss, "gen: ", r.gen, " | fevals: ", r.fevals, " | best: ");
    stream_values(oss, r.champion_f);
    stream_extra(oss, r.extra);
    oss << '\n';
    write(oss.str());
}

void stream_logger::on_mo_generation(const logger_context &ctx, const mo_generation_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    stream(oss, "gen: ", r.gen, " | fevals: ", r.fevals, " | ideal: ");
    stream_values(oss, r.ideal_point);
    stream_extra(oss, r.extra);
    oss << '\n';
    write(oss.str());
}

void stream_logger::on_migration(const logger_context &ctx, const migration_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    stream(oss, "migrant ", r.id, " from island ", r.src_island, " to island ", r.dst_island, " | f: ");
    stream_values(oss, r.f);
    oss << '\n';
    write(oss.str());
}

void stream_logger::on_island_event(const logger_context &ctx, const island_event_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    switch (r.event) {
        case island_event::evolve_begin:
            stream(oss, "step ", r.step, " begin");
            break;
        case island_event::evolve_end:
            stream(oss, "step ", r.step, " end | duration: ", r.duration, " s");
            break;
        case island_event::evolve_error:
            stream(oss, "step ", r.step, " error | duration: ", r.duration, " s | ", r.message);
            break;
    }
    oss << '\n';
    write(oss.str());
}

std::string stream_logger::get_extra_info() const
{
    return "\tInterval: " + std::to_string(m_interval)
           + "\n\tTarget: " + (m_target == target::cerr ? "std::cerr" : "std::cout") + "\n";
}

} // namespace pagmo
