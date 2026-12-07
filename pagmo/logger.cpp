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

#include <ostream>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <utility>

#include <pagmo/detail/type_name.hpp>
#include <pagmo/io.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/loggers/null_logger.hpp>
#include <pagmo/population.hpp>
#include <pagmo/problem.hpp>

namespace pagmo
{

/// Default constructor.
/**
 * The default constructor will initialize a pagmo::logger containing a pagmo::null_logger.
 */
logger::logger() : logger(null_logger{}) {}

void logger::generic_ctor_impl()
{
    m_name = ptr()->get_name();
    m_interval = ptr()->get_interval();
    m_enabled = ptr()->get_type_index() != std::type_index(typeid(null_logger));
    m_thread_safety = ptr()->get_thread_safety();
}

logger::logger(const logger &other)
    : m_ptr(other.m_ptr->clone()), m_name(other.m_name), m_interval(other.m_interval), m_enabled(other.m_enabled),
      m_thread_safety(other.m_thread_safety), m_ctx(other.m_ctx)
{
}

logger::logger(logger &&other) noexcept
    : m_ptr(std::move(other.m_ptr)), m_name(std::move(other.m_name)), m_interval(other.m_interval),
      m_enabled(other.m_enabled), m_thread_safety(other.m_thread_safety), m_ctx(std::move(other.m_ctx))
{
}

logger &logger::operator=(logger &&other) noexcept
{
    if (this != &other) {
        m_ptr = std::move(other.m_ptr);
        m_name = std::move(other.m_name);
        m_interval = other.m_interval;
        m_enabled = other.m_enabled;
        m_thread_safety = other.m_thread_safety;
        m_ctx = std::move(other.m_ctx);
    }
    return *this;
}

logger &logger::operator=(const logger &other)
{
    // Copy ctor + move assignment.
    return *this = logger(other);
}

/// Signal the beginning of an evolution.
/**
 * If the logger is enabled, this records the name of the population's problem into the logger
 * context and then invokes the <tt>%on_evolve_begin()</tt> method of the UDL (if available).
 *
 * @param pop the population that is about to be evolved.
 */
void logger::on_evolve_begin(const population &pop)
{
    if (is_enabled()) {
        m_ctx.problem_name = pop.get_problem().get_name();
        ptr()->on_evolve_begin(m_ctx, pop);
    }
}

/// Signal the end of an evolution.
/**
 * @param pop the evolved population.
 */
void logger::on_evolve_end(const population &pop)
{
    if (is_enabled()) {
        ptr()->on_evolve_end(m_ctx, pop);
    }
}

std::string logger::get_extra_info() const
{
    return ptr()->get_extra_info();
}

bool logger::is_valid() const
{
    return static_cast<bool>(m_ptr);
}

std::type_index logger::get_type_index() const
{
    return ptr()->get_type_index();
}

const void *logger::get_ptr() const
{
    return ptr()->get_ptr();
}

void *logger::get_ptr()
{
    return ptr()->get_ptr();
}

#if !defined(PAGMO_DOXYGEN_INVOKED)

std::ostream &operator<<(std::ostream &os, const logger &l)
{
    os << "Logger name: " << l.get_name();
    os << "\n\tC++ class name: " << detail::demangle_from_typeid(l.get_type_index().name()) << '\n';
    stream(os, "\n\tInterval: ", l.get_interval(), '\n');
    stream(os, "\tThread safety: ", l.get_thread_safety(), '\n');
    const auto extra_str = l.get_extra_info();
    if (!extra_str.empty()) {
        stream(os, "\nExtra info:\n", extra_str);
    }
    return os;
}

std::ostream &operator<<(std::ostream &os, island_event ev)
{
    switch (ev) {
        case island_event::evolve_begin:
            os << "evolve_begin";
            break;
        case island_event::evolve_end:
            os << "evolve_end";
            break;
        case island_event::evolve_error:
            os << "evolve_error";
            break;
    }
    return os;
}

#endif

} // namespace pagmo
