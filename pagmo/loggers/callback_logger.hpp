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

#ifndef PAGMO_LOGGERS_CALLBACK_LOGGER_HPP
#define PAGMO_LOGGERS_CALLBACK_LOGGER_HPP

#include <functional>
#include <string>

#include <pagmo/detail/visibility.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/threading.hpp>

namespace pagmo
{

/// Callback logger.
/**
 * This UDL forwards records to user-supplied callables.
 *
 * Since pagmo cannot inspect what a callable does, the thread safety level defaults to
 * thread_safety::none, which prevents the logger from being used in islands (and makes an
 * algorithm holding it unusable in a pagmo::thread_island). Pass thread_safety::basic explicitly
 * if distinct copies of the callables can be safely invoked concurrently (e.g., any state shared
 * among copies is synchronised).
 *
 * \verbatim embed:rst:leading-asterisk
 * .. note::
 *
 *    This UDL is not serializable.
 * \endverbatim
 */
class PAGMO_DLL_PUBLIC callback_logger
{
public:
    using generation_callback = std::function<void(const logger_context &, const generation_record &)>;
    using migration_callback = std::function<void(const logger_context &, const migration_record &)>;
    using mo_generation_callback = std::function<void(const logger_context &, const mo_generation_record &)>;
    using island_event_callback = std::function<void(const logger_context &, const island_event_record &)>;

    callback_logger();
    explicit callback_logger(generation_callback, unsigned interval = 1u, thread_safety ts = thread_safety::none,
                             migration_callback = {}, mo_generation_callback = {},
                             island_event_callback = {});

    void on_generation(const logger_context &, const generation_record &);
    void on_mo_generation(const logger_context &, const mo_generation_record &);
    void on_migration(const logger_context &, const migration_record &);
    void on_island_event(const logger_context &, const island_event_record &);

    unsigned get_interval() const
    {
        return m_interval;
    }
    thread_safety get_thread_safety() const
    {
        return m_thread_safety;
    }
    std::string get_name() const
    {
        return "Callback logger";
    }

private:
    generation_callback m_gen_cb;
    migration_callback m_mig_cb;
    mo_generation_callback m_mo_gen_cb;
    island_event_callback m_isl_cb;
    unsigned m_interval;
    thread_safety m_thread_safety;
};

} // namespace pagmo

#endif
