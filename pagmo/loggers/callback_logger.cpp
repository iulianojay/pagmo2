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

#include <utility>

#include <pagmo/logger.hpp>
#include <pagmo/loggers/callback_logger.hpp>
#include <pagmo/threading.hpp>

namespace pagmo
{

/// Default constructor: no callbacks, interval 1, thread_safety::none.
callback_logger::callback_logger() : callback_logger(generation_callback{}) {}

/// Constructor.
/**
 * @param gen_cb callable invoked for each logged generation (may be empty).
 * @param interval one generation every \p interval is forwarded to \p gen_cb (0 disables generation records).
 * @param ts thread safety level of the callables.
 * @param mig_cb callable invoked for each accepted migrant (may be empty).
 * @param mo_gen_cb callable invoked for each logged generation of multi-objective algorithms (may be empty).
 * @param isl_cb callable invoked for each island event (may be empty).
 */
callback_logger::callback_logger(generation_callback gen_cb, unsigned interval, thread_safety ts,
                                 migration_callback mig_cb, mo_generation_callback mo_gen_cb,
                                 island_event_callback isl_cb)
    : m_gen_cb(std::move(gen_cb)), m_mig_cb(std::move(mig_cb)), m_mo_gen_cb(std::move(mo_gen_cb)),
      m_isl_cb(std::move(isl_cb)), m_interval(interval), m_thread_safety(ts)
{
}

void callback_logger::on_generation(const logger_context &ctx, const generation_record &r)
{
    if (m_gen_cb) {
        m_gen_cb(ctx, r);
    }
}

void callback_logger::on_mo_generation(const logger_context &ctx, const mo_generation_record &r)
{
    if (m_mo_gen_cb) {
        m_mo_gen_cb(ctx, r);
    }
}

void callback_logger::on_migration(const logger_context &ctx, const migration_record &r)
{
    if (m_mig_cb) {
        m_mig_cb(ctx, r);
    }
}

void callback_logger::on_island_event(const logger_context &ctx, const island_event_record &r)
{
    if (m_isl_cb) {
        m_isl_cb(ctx, r);
    }
}

} // namespace pagmo
