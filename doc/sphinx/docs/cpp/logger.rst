Logger
======

*#include <pagmo/logger.hpp>*

.. cpp:namespace-push:: pagmo

In-run logging lets algorithms and islands report progress *while* an evolution is running,
instead of only exposing a log after it completes (e.g., via ``get_log()``).

Following the design of the other core classes, :cpp:class:`logger` type-erases a
**user-defined logger** (UDL). Algorithms opt into logging by implementing
``set_logger()``/``get_logger()`` (see :cpp:func:`algorithm::set_logger()`), and islands forward
migration and evolution-step events to their own logger (see :cpp:func:`island::set_logger()` and
:cpp:func:`archipelago::set_logger()`).

The design minimises the performance impact:

* a default-constructed :cpp:class:`logger` contains a :cpp:class:`null_logger`, so a disabled logger
  costs a single branch on a cached integer per generation;
* the interval only controls generation records: with a zero interval, a logger still receives island,
  migration and evolution begin/end events, without the algorithms assembling any generation record;
* the logging interval is read once, at construction, and records are only assembled for the
  generations that must be logged;
* records are non-owning views (``std::span``) into data that the algorithm already holds, and
  algorithm-specific quantities are passed as an array of :cpp:class:`named_value` on the stack,
  so emitting a record never allocates;
* loggers are value types: each island (and each island's algorithm) owns a separate copy,
  so no synchronisation is needed unless a UDL explicitly shares state among copies.

All the algorithms shipped with pagmo (except :cpp:class:`null_algorithm`) emit in-run logs:

* single-objective algorithms emit a :cpp:class:`generation_record` per logged generation, with the
  current champion and their verbosity log columns as extras;
* multi-objective algorithms (:cpp:class:`nsga2`, :cpp:class:`moead`, :cpp:class:`moead_gen`,
  :cpp:class:`nspso`, :cpp:class:`maco`, and :cpp:class:`ihs` on multi-objective problems) emit a
  :cpp:class:`mo_generation_record`;
* meta-algorithms (:cpp:class:`mbh`, :cpp:class:`cstrs_self_adaptive`) log their own outer loop only.
  To observe the inner algorithm, set a logger on it before wrapping it;
* local solvers (:cpp:class:`nlopt`, :cpp:class:`ipopt`) count objective evaluations as generations and
  report the current iterate as champion.

Observing archipelago runs
--------------------------

:cpp:func:`archipelago::set_logger()` installs a copy of the logger into each island and into each island's
algorithm (and into islands added later). All records share the island index in their
:cpp:class:`logger_context`, and island events and migrations share the same clock, so together they
form a timeline of the run:

* :cpp:class:`island_event_record`: the begin, end (with duration) or failure of every evolution step of every island;
* :cpp:class:`migration_record`: every accepted migrant, within the step during which it arrived;
* :cpp:class:`generation_record`/:cpp:class:`mo_generation_record`: the progress of each algorithm run.

Example
-------

.. code-block:: c++

   #include <pagmo/algorithms/de.hpp>
   #include <pagmo/archipelago.hpp>
   #include <pagmo/loggers/buffer_logger.hpp>
   #include <pagmo/problems/rosenbrock.hpp>
   #include <pagmo/topologies/ring.hpp>

   using namespace pagmo;

   archipelago archi{ring{}, 4u, de{100u}, rosenbrock{10u}, 20u};
   // One record every 10 generations, for every island.
   archi.set_logger(logger{buffer_logger{10u}});
   archi.evolve(5u);
   archi.wait_check();

   // Generation records live in each island's algorithm...
   const auto gens = archi[0].get_algorithm().get_logger().extract<buffer_logger>()->get_generations();
   // ...while migration records and island events live in the island's own logger.
   const auto isl_buf = archi[0].get_logger();
   const auto migs = isl_buf.extract<buffer_logger>()->get_migrations();
   const auto steps = isl_buf.extract<buffer_logger>()->get_island_events();

Records
-------

.. cpp:class:: named_value

   An algorithm-specific scalar (e.g., ``{"dx", 0.1}``). The ``name`` member is a ``std::string_view``
   that is expected to refer to static storage (e.g., a string literal).

.. cpp:class:: logger_context

   Where an event comes from: ``island_idx`` (``logger_context::no_island`` outside an archipelago),
   ``algorithm_name`` (set by :cpp:func:`algorithm::set_logger()`) and ``problem_name`` (set at the
   beginning of each evolution).

.. cpp:class:: generation_record

   Emitted by algorithms once every ``get_interval()`` generations (generations 1, 1 + interval, ...).
   Members: ``gen``, ``fevals`` (since the beginning of the current evolution), ``champion_f``,
   ``champion_x`` and ``extra`` (a span of :cpp:class:`named_value`). The spans are valid only for
   the duration of the call.

.. cpp:class:: mo_generation_record

   Emitted by multi-objective algorithms instead of :cpp:class:`generation_record`. Members: ``gen``,
   ``fevals``, ``ideal_point`` and ``extra``.

.. cpp:class:: migration_record

   Emitted by islands for each accepted migrant. Members mirror
   :cpp:type:`archipelago::migration_entry_t`: ``timestamp``, ``id``, ``x``, ``f``, ``src_island``
   and ``dst_island``.

.. cpp:enum-class:: island_event

   .. cpp:enumerator:: evolve_begin
   .. cpp:enumerator:: evolve_end
   .. cpp:enumerator:: evolve_error

.. cpp:class:: island_event_record

   Emitted by islands at the beginning and end of each evolution step (immigration, one algorithm run,
   emigration), or when the step throws. Members: ``event``, ``step`` (1-based, counted over the island's
   lifetime), ``timestamp`` (same clock as migration timestamps), ``duration`` (seconds since the beginning
   of the step, zero for ``evolve_begin``) and ``message`` (the error message for ``evolve_error``).

The logger class
----------------

.. cpp:class:: logger

   A UDL must implement at least:

   .. code-block:: c++

      void on_generation(const logger_context &, const generation_record &);

   and may implement any of:

   .. code-block:: c++

      void on_evolve_begin(const logger_context &, const population &);
      void on_evolve_end(const logger_context &, const population &);
      void on_mo_generation(const logger_context &, const mo_generation_record &);
      void on_migration(const logger_context &, const migration_record &);
      void on_island_event(const logger_context &, const island_event_record &);
      unsigned get_interval() const;          // 0 disables generation records, default 1
      std::string get_name() const;
      std::string get_extra_info() const;
      thread_safety get_thread_safety() const; // default thread_safety::basic

   UDLs must also be default, copy and move constructible. They should be serializable (and
   registered via ``PAGMO_S11N_LOGGER_EXPORT()``) if the owning algorithm or island needs to be
   serialized.

   .. cpp:function:: logger()

      Constructs a logger containing a :cpp:class:`null_logger`.

   .. cpp:function:: template <typename T> explicit logger(T &&x)

      Constructs a logger from the UDL *x*. Enabled only if ``T`` satisfies :cpp:concept:`IsUdLogger`.

   .. cpp:function:: bool is_enabled() const noexcept

      :return: ``true`` unless the logger contains a :cpp:class:`null_logger`.

   .. cpp:function:: bool should_log(unsigned long long gen) const noexcept

      :return: ``true`` if the (1-based) generation *gen* must be logged. Algorithms call this
         before assembling a :cpp:class:`generation_record`.

   .. cpp:function:: void on_evolve_begin(const population &pop)
   .. cpp:function:: void on_generation(const generation_record &r)
   .. cpp:function:: void on_evolve_end(const population &pop)
   .. cpp:function:: void on_mo_generation(const mo_generation_record &r)
   .. cpp:function:: void on_migration(const migration_record &r)
   .. cpp:function:: void on_island_event(const island_event_record &r)

      Forward an event, together with the logger's context, to the UDL. These are no-ops if the
      logger is disabled. :cpp:func:`on_evolve_begin()` also records the problem name in the context.

   .. cpp:function:: const logger_context &get_context() const noexcept
   .. cpp:function:: void set_island_idx(std::size_t idx) noexcept
   .. cpp:function:: void set_algorithm_name(std::string name)

      Context accessors.

   .. cpp:function:: unsigned get_interval() const noexcept
   .. cpp:function:: thread_safety get_thread_safety() const noexcept
   .. cpp:function:: std::string get_name() const
   .. cpp:function:: std::string get_extra_info() const

      Properties of the UDL. The interval, name and thread safety level are cached at construction.

   .. cpp:function:: template <typename T> const T *extract() const noexcept
   .. cpp:function:: template <typename T> T *extract() noexcept
   .. cpp:function:: template <typename T> bool is() const noexcept

      Access the UDL, with the same semantics as :cpp:func:`algorithm::extract()`.

Interaction with algorithms and islands
---------------------------------------

* :cpp:func:`algorithm::set_logger()` stores a copy of the logger into the UDA and records the
  algorithm's name in its context. The thread safety level of the algorithm becomes the minimum
  between that of the UDA and that of the logger.
* :cpp:func:`island::set_logger()` requires at least :cpp:enumerator:`thread_safety::basic`. It stores a copy
  into the island (for migration and island events) and, if supported, another copy into the island's algorithm
  (for evolution events). If the island is in an archipelago, the island's index is recorded in the context.
  Calling :cpp:func:`island::set_algorithm()` afterwards replaces the algorithm's copy.
* :cpp:func:`archipelago::set_logger()` calls :cpp:func:`island::set_logger()` on every island currently
  in the archipelago, and stores the logger so that islands added later via :cpp:func:`archipelago::push_back()`
  receive it too. The stored logger is copied and serialized with the archipelago.

Built-in loggers
----------------

.. cpp:class:: null_logger

   *#include <pagmo/loggers/null_logger.hpp>*

   The default UDL, which disables the logger altogether.

.. cpp:class:: buffer_logger

   *#include <pagmo/loggers/buffer_logger.hpp>*

   Stores owning copies of the records in memory, accumulating across evolutions until ``clear()``.
   It is serializable and therefore travels with its algorithm (e.g., through a :cpp:class:`fork_island`).
   Since loggers are values, the buffer is copied together with its owner.

   .. cpp:function:: explicit buffer_logger(unsigned interval = 1u, bool store_x = false, std::size_t reserve = 0u)

   .. cpp:function:: const std::vector<generation_entry> &get_generations() const
   .. cpp:function:: const std::vector<mo_generation_entry> &get_mo_generations() const
   .. cpp:function:: const std::vector<migration_entry> &get_migrations() const
   .. cpp:function:: const std::vector<island_event_entry> &get_island_events() const
   .. cpp:function:: const std::vector<std::string> &get_extra_names() const
   .. cpp:function:: const std::vector<std::string> &get_mo_extra_names() const
   .. cpp:function:: void clear()

.. cpp:class:: stream_logger

   *#include <pagmo/loggers/stream_logger.hpp>*

   Prints one line per record to ``std::cout`` (the default, like :cpp:func:`print()`) or ``std::cerr``.
   Values are formatted with :cpp:func:`stream()`, so vectors look as they do in :cpp:func:`print()`. Each line
   is formatted in full and written with a single stream operation. Algorithms' verbosity output
   (``set_verbosity()``) goes to ``std::cout``; selecting ``target::cerr`` keeps the two apart.

   .. cpp:enum-class:: target

      .. cpp:enumerator:: cout
      .. cpp:enumerator:: cerr

   .. cpp:function:: explicit stream_logger(unsigned interval = 1u, target t = target::cout)

.. cpp:class:: callback_logger

   *#include <pagmo/loggers/callback_logger.hpp>*

   Forwards records to user-supplied ``std::function`` objects. Not serializable. Its thread safety
   level defaults to :cpp:enumerator:`thread_safety::none`; pass :cpp:enumerator:`thread_safety::basic`
   if distinct copies of the callables can be safely invoked concurrently.

   .. cpp:function:: explicit callback_logger(generation_callback gen_cb, unsigned interval = 1u, thread_safety ts = thread_safety::none, migration_callback mig_cb = {}, mo_generation_callback mo_gen_cb = {}, island_event_callback isl_cb = {})
