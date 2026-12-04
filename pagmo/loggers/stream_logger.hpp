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

#ifndef PAGMO_LOGGERS_STREAM_LOGGER_HPP
#define PAGMO_LOGGERS_STREAM_LOGGER_HPP

#include <string>

#include <pagmo/detail/visibility.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/s11n.hpp>

namespace pagmo
{

/// Stream logger.
/**
 * This UDL prints one line for each record it receives, either to standard output (the default, like
 * pagmo::print()) or to standard error. Values are formatted with pagmo::stream(), so vectors are printed
 * as by pagmo::print(). Each line is formatted in full before being written with a single stream operation,
 * so lines from loggers in different islands are not split into fragments (unlike pagmo::print(), which
 * streams each argument separately).
 *
 * \verbatim embed:rst:leading-asterisk
 * .. note::
 *
 *    The verbosity output of algorithms (see e.g. :cpp:func:`pagmo::de::set_verbosity()`) is printed
 *    to standard output. Selecting ``stream_logger::target::cerr`` keeps the two outputs apart.
 * \endverbatim
 */
class PAGMO_DLL_PUBLIC stream_logger
{
public:
    /// The output stream.
    enum class target { cout, cerr };

    explicit stream_logger(unsigned interval = 1u, target t = target::cout);

    void on_generation(const logger_context &, const generation_record &);
    void on_mo_generation(const logger_context &, const mo_generation_record &);
    void on_migration(const logger_context &, const migration_record &);
    void on_island_event(const logger_context &, const island_event_record &);

    unsigned get_interval() const
    {
        return m_interval;
    }
    target get_target() const
    {
        return m_target;
    }
    std::string get_name() const
    {
        return "Stream logger";
    }
    std::string get_extra_info() const;

private:
    void write(const std::string &) const;

    friend class cereal::access;
    template <typename Archive>
    void serialize(Archive &ar)
    {
        detail::archive(ar, m_interval, m_target);
    }

    unsigned m_interval;
    target m_target;
};

} // namespace pagmo

PAGMO_S11N_LOGGER_EXPORT_KEY(pagmo::stream_logger)

#endif
