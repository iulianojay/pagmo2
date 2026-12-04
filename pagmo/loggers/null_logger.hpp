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

#ifndef PAGMO_LOGGERS_NULL_LOGGER_HPP
#define PAGMO_LOGGERS_NULL_LOGGER_HPP

#include <string>

#include <pagmo/detail/visibility.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/s11n.hpp>
#include <pagmo/threading.hpp>

namespace pagmo
{

/// Null logger.
/**
 * This is the UDL contained in a default-constructed pagmo::logger. Its interval is zero, which disables
 * logging altogether: all the event methods of a pagmo::logger containing a null_logger are no-ops.
 */
struct PAGMO_DLL_PUBLIC null_logger {
    void on_generation(const logger_context &, const generation_record &) {}
    unsigned get_interval() const
    {
        return 0u;
    }
    std::string get_name() const
    {
        return "Null logger";
    }
    thread_safety get_thread_safety() const
    {
        return thread_safety::constant;
    }
    template <typename Archive>
    void serialize(Archive &)
    {
    }
};

} // namespace pagmo

PAGMO_S11N_LOGGER_EXPORT_KEY(pagmo::null_logger)

#endif
