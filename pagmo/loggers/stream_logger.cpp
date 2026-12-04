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
#include <span>
#include <sstream>
#include <string>

#include <pagmo/logger.hpp>
#include <pagmo/loggers/stream_logger.hpp>

namespace pagmo
{

namespace
{

void stream_prefix(std::ostringstream &oss, const logger_context &ctx)
{
    if (ctx.island_idx != logger_context::no_island) {
        oss << "[island " << ctx.island_idx << "] ";
    }
    if (!ctx.algorithm_name.empty()) {
        oss << ctx.algorithm_name << " | ";
    }
}

void stream_vector(std::ostringstream &oss, std::span<const double> v)
{
    if (v.size() == 1u) {
        oss << v[0];
        return;
    }
    oss << '[';
    for (decltype(v.size()) i = 0; i < v.size(); ++i) {
        oss << (i ? ", " : "") << v[i];
    }
    oss << ']';
}

} // namespace

/// Constructor.
/**
 * @param interval one generation every \p interval is printed (0 disables logging).
 */
stream_logger::stream_logger(unsigned interval) : m_interval(interval) {}

void stream_logger::on_generation(const logger_context &ctx, const generation_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    oss << "gen: " << r.gen << " | fevals: " << r.fevals << " | best: ";
    stream_vector(oss, r.champion_f);
    for (const auto &nv : r.extra) {
        oss << " | " << nv.name << ": " << nv.value;
    }
    oss << '\n';
    std::cout << oss.str();
}

void stream_logger::on_migration(const logger_context &ctx, const migration_record &r)
{
    std::ostringstream oss;
    stream_prefix(oss, ctx);
    oss << "migrant " << r.id << " from island " << r.src_island << " to island " << r.dst_island << " | f: ";
    stream_vector(oss, r.f);
    oss << '\n';
    std::cout << oss.str();
}

std::string stream_logger::get_extra_info() const
{
    return "\tInterval: " + std::to_string(m_interval) + "\n";
}

} // namespace pagmo
