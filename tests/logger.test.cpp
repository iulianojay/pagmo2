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

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include <pagmo/algorithm.hpp>
#include <pagmo/algorithms/bee_colony.hpp>
#include <pagmo/algorithms/compass_search.hpp>
#include <pagmo/algorithms/cstrs_self_adaptive.hpp>
#include <pagmo/algorithms/de.hpp>
#include <pagmo/algorithms/de1220.hpp>
#include <pagmo/algorithms/gaco.hpp>
#include <pagmo/algorithms/gwo.hpp>
#include <pagmo/algorithms/ihs.hpp>
#include <pagmo/algorithms/maco.hpp>
#include <pagmo/algorithms/mbh.hpp>
#include <pagmo/algorithms/moead.hpp>
#include <pagmo/algorithms/moead_gen.hpp>
#include <pagmo/algorithms/nsga2.hpp>
#include <pagmo/algorithms/nspso.hpp>
#include <pagmo/algorithms/null_algorithm.hpp>
#include <pagmo/algorithms/pso.hpp>
#include <pagmo/algorithms/pso_gen.hpp>
#include <pagmo/algorithms/sade.hpp>
#include <pagmo/algorithms/sea.hpp>
#include <pagmo/algorithms/sga.hpp>
#include <pagmo/algorithms/simulated_annealing.hpp>
#include <pagmo/archipelago.hpp>
#include <pagmo/config.hpp>
#include <pagmo/exceptions.hpp>
#include <pagmo/island.hpp>
#include <pagmo/logger.hpp>
#include <pagmo/loggers/buffer_logger.hpp>
#include <pagmo/loggers/callback_logger.hpp>
#include <pagmo/loggers/null_logger.hpp>
#include <pagmo/loggers/stream_logger.hpp>
#include <pagmo/population.hpp>
#include <pagmo/problems/cec2006.hpp>
#include <pagmo/problems/rosenbrock.hpp>
#include <pagmo/problems/zdt.hpp>
#include <pagmo/s11n.hpp>
#include <pagmo/threading.hpp>
#include <pagmo/topologies/ring.hpp>

#if defined(PAGMO_WITH_EIGEN3)
#include <pagmo/algorithms/cmaes.hpp>
#include <pagmo/algorithms/xnes.hpp>
#endif

#if defined(PAGMO_WITH_NLOPT)
#include <pagmo/algorithms/nlopt.hpp>
#endif

using namespace pagmo;

namespace
{

// Minimal UDL: only the mandatory method.
struct minimal_udl {
    void on_generation(const logger_context &, const generation_record &) {}
};

struct not_a_udl {
};

// UDL counting events and checking that generation numbers increase.
struct counting_udl {
    void on_evolve_begin(const logger_context &, const population &)
    {
        ++n_begin;
    }
    void on_generation(const logger_context &, const generation_record &r)
    {
        ++n_gen;
        monotonic = monotonic && r.gen > last_gen && !r.champion_f.empty() && !r.champion_x.empty();
        last_gen = r.gen;
    }
    void on_mo_generation(const logger_context &, const mo_generation_record &r)
    {
        ++n_mo_gen;
        monotonic = monotonic && r.gen > last_gen && !r.ideal_point.empty();
        last_gen = r.gen;
    }
    void on_evolve_end(const logger_context &, const population &)
    {
        ++n_end;
    }
    int n_begin = 0, n_gen = 0, n_mo_gen = 0, n_end = 0;
    unsigned long long last_gen = 0;
    bool monotonic = true;
};

buffer_logger get_buffer(const algorithm &algo)
{
    return *algo.get_logger().extract<buffer_logger>();
}

buffer_logger get_buffer(const island &isl)
{
    return *isl.get_logger().extract<buffer_logger>();
}

// UDA whose evolution always fails.
struct throwing_algo {
    population evolve(const population &) const
    {
        throw std::runtime_error("boom");
    }
};

} // namespace

TEST(logger_test, udl_detection)
{
    EXPECT_TRUE(IsUdLogger<minimal_udl>);
    EXPECT_TRUE(IsUdLogger<buffer_logger>);
    EXPECT_FALSE(IsUdLogger<not_a_udl>);
    EXPECT_FALSE(IsUdLogger<const minimal_udl>);

    EXPECT_TRUE(HasSetLogger<de>);
    EXPECT_FALSE(HasSetLogger<null_algorithm>);
}

TEST(logger_test, defaults)
{
    logger l;
    EXPECT_TRUE(l.is<null_logger>());
    EXPECT_FALSE(l.is_enabled());
    EXPECT_FALSE(l.should_log(1u));
    EXPECT_EQ(l.get_context().island_idx, logger_context::no_island);

    logger m{minimal_udl{}};
    EXPECT_EQ(m.get_interval(), 1u);
    EXPECT_EQ(m.get_thread_safety(), thread_safety::basic);
    EXPECT_FALSE(m.get_name().empty());
}

TEST(logger_test, should_log_interval)
{
    logger l{buffer_logger{3u}};
    std::vector<unsigned long long> logged;
    for (auto gen = 1u; gen <= 10u; ++gen) {
        if (l.should_log(gen)) {
            logged.push_back(gen);
        }
    }
    EXPECT_EQ(logged, (std::vector<unsigned long long>{1u, 4u, 7u, 10u}));
    // A zero interval disables generation records only.
    logger zero{buffer_logger{0u}};
    EXPECT_TRUE(zero.is_enabled());
    EXPECT_FALSE(zero.should_log(1u));
}

TEST(logger_test, algorithm_without_logger_support)
{
    algorithm algo{null_algorithm{}};
    EXPECT_FALSE(algo.has_set_logger());
    EXPECT_THROW(algo.set_logger(logger{}), not_implemented_error);
    EXPECT_THROW(algo.get_logger(), not_implemented_error);
}

TEST(logger_test, de_records_match_legacy_log)
{
    population pop{rosenbrock{4u}, 20u, 23u};
    algorithm algo{de{10u, 0.8, 0.9, 2u, 0., 0., 23u}};
    algo.set_verbosity(2u);
    algo.set_logger(logger{buffer_logger{2u, true}});
    EXPECT_TRUE(algo.has_set_logger());

    std::ostringstream sink;
    auto *old_buf = std::cout.rdbuf(sink.rdbuf());
    pop = algo.evolve(pop);
    std::cout.rdbuf(old_buf);

    const auto buf = get_buffer(algo);
    const auto &log = algo.extract<de>()->get_log();
    ASSERT_EQ(buf.get_generations().size(), log.size());
    ASSERT_EQ(buf.get_generations().size(), 5u);
    EXPECT_EQ(buf.get_extra_names(), (std::vector<std::string>{"dx", "df"}));
    for (std::size_t i = 0; i < log.size(); ++i) {
        const auto &e = buf.get_generations()[i];
        EXPECT_EQ(e.gen, std::get<0>(log[i]));
        EXPECT_EQ(e.fevals, std::get<1>(log[i]));
        EXPECT_EQ(e.champion_f[0], std::get<2>(log[i]));
        EXPECT_EQ(e.extra[0], std::get<3>(log[i]));
        EXPECT_EQ(e.extra[1], std::get<4>(log[i]));
        EXPECT_EQ(e.champion_x.size(), 4u);
    }

    const auto ctx = algo.get_logger().get_context();
    EXPECT_EQ(ctx.algorithm_name, algo.get_name());
    EXPECT_EQ(ctx.problem_name, pop.get_problem().get_name());

    // Records accumulate across evolutions.
    pop = algo.evolve(pop);
    EXPECT_EQ(get_buffer(algo).get_generations().size(), 10u);
}

TEST(logger_test, evolve_end_on_early_exit)
{
    population pop{rosenbrock{4u}, 20u, 23u};
    // A huge ftol triggers the exit condition in the first generation.
    algorithm algo{de{50u, 0.8, 0.9, 2u, 1e300, 0., 23u}};
    algo.set_logger(logger{counting_udl{}});
    pop = algo.evolve(pop);
    const auto l = algo.get_logger();
    const auto *c = l.extract<counting_udl>();
    EXPECT_EQ(c->n_begin, 1);
    EXPECT_EQ(c->n_gen, 1);
    EXPECT_EQ(c->n_end, 1);
}

TEST(logger_test, pso_and_cmaes)
{
    population pop{rosenbrock{4u}, 20u, 23u};

    algorithm p{pso{7u, 0.7298, 2.05, 2.05, 0.5, 5u, 2u, 4u, false, 23u}};
    p.set_logger(logger{buffer_logger{}});
    p.evolve(pop);
    EXPECT_EQ(get_buffer(p).get_generations().size(), 7u);
    EXPECT_EQ(get_buffer(p).get_extra_names(), (std::vector<std::string>{"mean_vel", "mean_lbest", "avg_dist"}));

#if defined(PAGMO_WITH_EIGEN3)
    algorithm c{cmaes{7u, -1, -1, -1, -1, 0.5, 0., 0., false, false, 23u}};
    c.set_logger(logger{buffer_logger{}});
    c.evolve(pop);
    EXPECT_EQ(get_buffer(c).get_generations().size(), 7u);
    EXPECT_EQ(get_buffer(c).get_extra_names(), (std::vector<std::string>{"dx", "df", "sigma"}));
#endif
}

TEST(logger_test, thread_safety)
{
    algorithm algo{de{5u}};
    ASSERT_EQ(algo.get_thread_safety(), thread_safety::basic);
    algo.set_logger(logger{callback_logger{}});
    EXPECT_EQ(algo.get_thread_safety(), thread_safety::none);
    algo.set_logger(logger{buffer_logger{}});
    EXPECT_EQ(algo.get_thread_safety(), thread_safety::basic);

    island isl{de{5u}, rosenbrock{4u}, 20u};
    EXPECT_THROW(isl.set_logger(logger{callback_logger{}}), std::invalid_argument);
}

TEST(logger_test, callback_logger_in_island)
{
    auto count = std::make_shared<std::atomic<int>>(0);
    callback_logger cb{[count](const logger_context &, const generation_record &) { ++*count; }, 1u,
                       thread_safety::basic};

    island isl{de{5u, 0.8, 0.9, 2u, 0., 0.}, rosenbrock{4u}, 20u};
    isl.set_logger(logger{cb});
    isl.evolve(3u);
    isl.wait_check();
    EXPECT_EQ(count->load(), 15);
}

TEST(logger_test, archipelago_context_and_migrations)
{
    archipelago archi{ring{}, 4u, de{5u, 0.8, 0.9, 2u, 0., 0.}, rosenbrock{4u}, 20u};
    archi.set_logger(logger{buffer_logger{}});
    archi.evolve(3u);
    archi.wait_check();

    std::size_t n_migrations = 0;
    for (std::size_t i = 0; i < archi.size(); ++i) {
        const auto algo = archi[i].get_algorithm();
        EXPECT_EQ(algo.get_logger().get_context().island_idx, i);
        EXPECT_EQ(get_buffer(algo).get_generations().size(), 15u);

        const auto isl_logger = archi[i].get_logger();
        EXPECT_EQ(isl_logger.get_context().island_idx, i);
        EXPECT_EQ(isl_logger.get_context().algorithm_name, algo.get_name());
        for (const auto &m : isl_logger.extract<buffer_logger>()->get_migrations()) {
            EXPECT_EQ(m.dst_island, i);
            ++n_migrations;
        }
    }
    EXPECT_GT(n_migrations, 0u);
    EXPECT_EQ(n_migrations, archi.get_migration_log().size());
}

TEST(logger_test, serialization)
{
    population pop{rosenbrock{4u}, 20u, 23u};
    algorithm algo{de{6u, 0.8, 0.9, 2u, 0., 0., 23u}};
    algo.set_logger(logger{buffer_logger{1u, true}});
    pop = algo.evolve(pop);
    const auto before = get_buffer(algo).get_generations();

    std::stringstream ss;
    {
        cereal::BinaryOutputArchive oarchive(ss);
        oarchive(algo);
    }
    algo = algorithm{};
    {
        cereal::BinaryInputArchive iarchive(ss);
        iarchive(algo);
    }

    EXPECT_TRUE(algo.has_set_logger());
    const auto after = get_buffer(algo).get_generations();
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        EXPECT_EQ(after[i].gen, before[i].gen);
        EXPECT_EQ(after[i].champion_f, before[i].champion_f);
        EXPECT_EQ(after[i].champion_x, before[i].champion_x);
        EXPECT_EQ(after[i].extra, before[i].extra);
    }
    EXPECT_EQ(algo.get_logger().get_context().algorithm_name, algo.get_name());
}

TEST(logger_test, stream_logger_output)
{
    population pop{rosenbrock{4u}, 20u, 23u};
    algorithm algo{de{3u, 0.8, 0.9, 2u, 0., 0., 23u}};
    algo.set_logger(logger{stream_logger{2u}});

    std::ostringstream sink;
    auto *old_buf = std::cout.rdbuf(sink.rdbuf());
    algo.evolve(pop);
    std::cout.rdbuf(old_buf);

    const auto out = sink.str();
    EXPECT_NE(out.find("gen: 1 |"), std::string::npos);
    EXPECT_NE(out.find("gen: 3 |"), std::string::npos);
    EXPECT_EQ(out.find("gen: 2 |"), std::string::npos);
    EXPECT_NE(out.find("dx: "), std::string::npos);
}

TEST(logger_test, stream_logger_cerr_target)
{
    population pop{rosenbrock{4u}, 20u, 23u};
    algorithm algo{de{2u, 0.8, 0.9, 2u, 0., 0., 23u}};
    algo.set_verbosity(1u);
    algo.set_logger(logger{stream_logger{1u, stream_logger::target::cerr}});

    std::ostringstream out_sink, err_sink;
    auto *old_out = std::cout.rdbuf(out_sink.rdbuf());
    auto *old_err = std::cerr.rdbuf(err_sink.rdbuf());
    algo.evolve(pop);
    std::cout.rdbuf(old_out);
    std::cerr.rdbuf(old_err);

    // Verbosity output stays on stdout, logger output goes to stderr.
    EXPECT_EQ(out_sink.str().find("gen: 1 |"), std::string::npos);
    EXPECT_NE(out_sink.str().find("Fevals:"), std::string::npos);
    EXPECT_NE(err_sink.str().find("gen: 1 |"), std::string::npos);
    EXPECT_NE(err_sink.str().find("gen: 2 |"), std::string::npos);
}

TEST(logger_test, all_algorithms_emit_records)
{
    const problem so{rosenbrock{4u}};
    const problem mo{zdt{1u, 10u}};
    const problem constrained{cec2006{1u}};

    // (algorithm, problem, multi-objective?)
    std::vector<std::tuple<algorithm, problem, bool>> cases{
        {algorithm{bee_colony{5u}}, so, false},
        {algorithm{compass_search{500u}}, so, false},
        {algorithm{cstrs_self_adaptive{3u, de{5u}}}, constrained, false},
        {algorithm{de1220{5u}}, so, false},
        {algorithm{gaco{5u}}, so, false},
        {algorithm{gwo{5u}}, so, false},
        {algorithm{ihs{50u}}, so, false},
        {algorithm{ihs{50u}}, mo, true},
        {algorithm{maco{5u}}, mo, true},
        {algorithm{mbh{compass_search{100u}, 3u, 0.05}}, so, false},
        {algorithm{moead{5u}}, mo, true},
        {algorithm{moead_gen{5u}}, mo, true},
        {algorithm{nsga2{5u}}, mo, true},
        {algorithm{nspso{5u}}, mo, true},
        {algorithm{pso_gen{5u}}, so, false},
        {algorithm{sade{5u}}, so, false},
        {algorithm{sea{5u}}, so, false},
        {algorithm{sga{5u}}, so, false},
        {algorithm{simulated_annealing{}}, so, false},
#if defined(PAGMO_WITH_EIGEN3)
        {algorithm{xnes{5u}}, so, false},
#endif
    };
#if defined(PAGMO_WITH_NLOPT)
    {
        nlopt nl{"neldermead"};
        nl.set_maxeval(200);
        cases.emplace_back(algorithm{nl}, so, false);
    }
#endif

    for (auto &[algo, prob, is_mo] : cases) {
        SCOPED_TRACE(algo.get_name());
        ASSERT_TRUE(algo.has_set_logger());
        algo.set_logger(logger{counting_udl{}});
        population pop{prob, 64u, 23u};
        pop = algo.evolve(pop);

        const auto l = algo.get_logger();
        const auto *c = l.extract<counting_udl>();
        EXPECT_EQ(c->n_begin, 1);
        EXPECT_EQ(c->n_end, 1);
        EXPECT_TRUE(c->monotonic);
        if (is_mo) {
            EXPECT_GT(c->n_mo_gen, 0);
            EXPECT_EQ(c->n_gen, 0);
        } else {
            EXPECT_GT(c->n_gen, 0);
            EXPECT_EQ(c->n_mo_gen, 0);
        }
    }
}

TEST(logger_test, buffer_logger_mo_records)
{
    population pop{zdt{1u, 10u}, 64u, 23u};
    algorithm algo{nsga2{6u, 0.95, 10., 0.01, 50., 23u}};
    algo.set_logger(logger{buffer_logger{2u}});
    pop = algo.evolve(pop);

    const auto buf = get_buffer(algo);
    EXPECT_TRUE(buf.get_generations().empty());
    ASSERT_EQ(buf.get_mo_generations().size(), 3u);
    EXPECT_EQ(buf.get_mo_generations()[1].gen, 3u);
    EXPECT_EQ(buf.get_mo_generations()[1].ideal_point.size(), 2u);
}

TEST(logger_test, island_events_timeline)
{
    archipelago archi{ring{}, 3u, de{5u, 0.8, 0.9, 2u, 0., 0.}, rosenbrock{4u}, 20u};
    archi.set_logger(logger{buffer_logger{}});
    archi.evolve(2u);
    archi.wait_check();
    archi.evolve(1u);
    archi.wait_check();

    for (std::size_t i = 0; i < archi.size(); ++i) {
        SCOPED_TRACE(i);
        const auto buf = get_buffer(archi[i]);
        const auto &events = buf.get_island_events();
        ASSERT_EQ(events.size(), 6u);
        for (std::size_t k = 0; k < events.size(); ++k) {
            const auto &ev = events[k];
            EXPECT_EQ(ev.step, k / 2u + 1u);
            EXPECT_EQ(ev.event, k % 2u == 0u ? island_event::evolve_begin : island_event::evolve_end);
            if (k > 0u) {
                EXPECT_GE(ev.timestamp, events[k - 1u].timestamp);
            }
            if (ev.event == island_event::evolve_end) {
                EXPECT_GE(ev.duration, 0.);
                EXPECT_LE(ev.duration, ev.timestamp - events[k - 1u].timestamp + 1e-9);
            } else {
                EXPECT_EQ(ev.duration, 0.);
            }
        }

        // Every accepted migrant arrived within one of the island's steps.
        for (const auto &m : buf.get_migrations()) {
            bool inside = false;
            for (std::size_t k = 0; k < events.size(); k += 2u) {
                inside = inside || (m.timestamp >= events[k].timestamp && m.timestamp <= events[k + 1u].timestamp);
            }
            EXPECT_TRUE(inside);
        }
    }
}

TEST(logger_test, zero_interval_keeps_island_events)
{
    archipelago archi{ring{}, 2u, de{5u, 0.8, 0.9, 2u, 0., 0.}, rosenbrock{4u}, 20u};
    archi.set_logger(logger{buffer_logger{0u}});
    archi.evolve(2u);
    archi.wait_check();
    for (std::size_t i = 0; i < archi.size(); ++i) {
        EXPECT_EQ(get_buffer(archi[i]).get_island_events().size(), 4u);
        EXPECT_TRUE(get_buffer(archi[i].get_algorithm()).get_generations().empty());
    }
}

TEST(logger_test, island_error_event)
{
    island isl{throwing_algo{}, rosenbrock{4u}, 20u};
    isl.set_logger(logger{buffer_logger{}});
    isl.evolve();
    EXPECT_THROW(isl.wait_check(), std::runtime_error);

    const auto events = get_buffer(isl).get_island_events();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].event, island_event::evolve_begin);
    EXPECT_EQ(events[1].event, island_event::evolve_error);
    EXPECT_EQ(events[1].step, 1u);
    EXPECT_EQ(events[1].message, "boom");
}

TEST(logger_test, archipelago_logger_propagation)
{
    archipelago archi{2u, de{5u}, rosenbrock{4u}, 20u};
    EXPECT_THROW(archi.set_logger(logger{callback_logger{}}), std::invalid_argument);

    archi.set_logger(logger{buffer_logger{}});
    EXPECT_TRUE(archi.get_logger().is<buffer_logger>());

    // Islands added later inherit the logger, with their own index.
    archi.push_back(de{5u}, rosenbrock{4u}, 20u);
    EXPECT_TRUE(archi[2].get_logger().is<buffer_logger>());
    EXPECT_EQ(archi[2].get_logger().get_context().island_idx, 2u);
    EXPECT_EQ(archi[2].get_algorithm().get_logger().get_context().island_idx, 2u);

    archi.evolve();
    archi.wait_check();

    // The archipelago's logger and the islands' records survive serialization.
    std::stringstream ss;
    {
        cereal::BinaryOutputArchive oarchive(ss);
        oarchive(archi);
    }
    archipelago restored;
    {
        cereal::BinaryInputArchive iarchive(ss);
        iarchive(restored);
    }
    EXPECT_TRUE(restored.get_logger().is<buffer_logger>());
    ASSERT_EQ(restored.size(), 3u);
    EXPECT_EQ(get_buffer(restored[2]).get_island_events().size(), 2u);

    // Copies keep the islands' records rather than resetting them.
    const archipelago copy(archi);
    EXPECT_EQ(get_buffer(copy[1]).get_island_events().size(), 2u);
    EXPECT_TRUE(copy.get_logger().is<buffer_logger>());
}
