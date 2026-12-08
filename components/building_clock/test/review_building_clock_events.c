/* Host-only observation of the simulation. Reuse the established
 * continuous-operation ownership/inventory checks, not a second simulation. */
#define main building_clock_continuous_test_main
#include "test_building_clock_continuous.c"
#undef main
#include "building_clock_clock.h"

typedef struct {
    uint64_t started, ended, slot_finished, released, milliseconds;
} activity_counts_t;

static building_clock_simulation_state_t before;
static bool trace_events;
static unsigned start_hhmm = 2358U;
static struct {
    activity_counts_t idle[4], upkeep[7];
    uint64_t stationary_turns, drink_turns, forward, backward, drunk_ms;
    uint64_t cheese_eaten, animal_cancelled, animal_ms, animal_min, animal_max;
    uint64_t animal_attempts, animal_phase_ms[16];
    uint64_t balance_causes[4], drunk_balance[4], pending_falls[4], drunk_pending[4];
    uint64_t automatic_falls, balance_falls, heaven, hell, knife_deaths;
    uint64_t stable_ms, prepared_ms, tend_ms, tend_starts, cart_starts, dispersals, station_rounds;
    uint64_t upkeep_preparation_starts;
    uint64_t retaliation_phase_ms[6], retaliation_total_ms, retaliation_max_ms, retaliation_recovery_max_ms;
    uint64_t retaliation_durations[5], retaliation_timeouts, retaliation_free_wait_ms;
} counts;

static int idle_activity(const building_clock_worker_t* w) {
    if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || w->site_activity != BUILDING_CLOCK_UPKEEP_NONE || w->current_job_id != BUILDING_CLOCK_INVALID_ID ||
        w->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_NONE || w->balance.duration_ms != 0U)
        return -1;
    switch (w->state) {
    case BUILDING_CLOCK_WORKER_DRINK:
        return 0;
    case BUILDING_CLOCK_WORKER_SMOKE:
        return 1;
    case BUILDING_CLOCK_WORKER_REST:
        return 2;
    case BUILDING_CLOCK_WORKER_WATCH:
        return 3;
    default:
        return -1;
    }
}

static void observe(void) {
    const building_clock_simulation_state_t* now = &simulation.state;
    counts.stable_ms += !building_clock_simulation_transition_active(&simulation) ? 50U : 0U;
    counts.prepared_ms += now->preparation.active ? 50U : 0U;
    for (unsigned id = 0U; id < now->worker_count; id++) {
        const building_clock_worker_t* old = &before.workers[id];
        const building_clock_worker_t* w = &now->workers[id];
        const int old_idle = id < before.worker_count ? idle_activity(old) : -1, idle = idle_activity(w);
        const bool same_slot = old->incarnation == w->incarnation && old->behavior_timer_ms / 4000U == w->behavior_timer_ms / 4000U && w->behavior_timer_ms >= old->behavior_timer_ms;
        if (idle >= 0) {
            counts.idle[idle].milliseconds += 50U;
            counts.idle[idle].started += idle != old_idle || !same_slot;
        }
        if (old_idle >= 0 && (idle != old_idle || !same_slot)) {
            counts.idle[old_idle].ended++;
            counts.idle[old_idle].slot_finished += w->behavior_timer_ms > old->behavior_timer_ms && old->behavior_timer_ms / 4000U != w->behavior_timer_ms / 4000U;
        }
        const unsigned old_site = old->site_activity, site = w->site_activity;
        CHECK(site < 7U && old_site < 7U);
        if (site != 0U) {
            counts.upkeep[site].started += old_site != site;
            counts.upkeep[site].milliseconds += 50U;
            if (old_site != site && now->preparation.active) {
                counts.upkeep_preparation_starts++;
                if (trace_events && counts.upkeep_preparation_starts <= 3U)
                    printf("PREP_UPKEEP t=%" PRIu64 " worker=%u kind=%u phase=%u\n", now->elapsed_ms, id, site, w->site_phase);
            }
        }
        if (old_site != 0U && old_site != site)
            counts.upkeep[old_site].ended++;
        if (old->facing != w->facing && old->presence == BUILDING_CLOCK_WORKER_PRESENT && w->presence == BUILDING_CLOCK_WORKER_PRESENT && old->position.x == w->position.x &&
            old->position.y == w->position.y) {
            counts.stationary_turns++;
            counts.drink_turns += idle == 0 || site == BUILDING_CLOCK_UPKEEP_TEA;
        }
        counts.drunk_ms += w->presence == BUILDING_CLOCK_WORKER_PRESENT && w->drunk_until_ms > now->elapsed_ms ? 50U : 0U;
        const building_clock_bottle_throw_t* bottle = &now->bottle_throws[id];
        if (bottle->direction != 0 && bottle->elapsed_ms != before.bottle_throws[id].elapsed_ms) {
            const int facing = w->facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1;
            if (bottle->direction == -facing)
                counts.forward++;
            else
                counts.backward++;
            counts.idle[0].released++;
        }
        if (w->balance.duration_ms != 0U && (old->balance.duration_ms == 0U || old->balance.started_ms != w->balance.started_ms)) {
            const unsigned cause = w->balance.cause;
            CHECK(cause < 4U);
            counts.balance_causes[cause]++;
            counts.drunk_balance[cause] += w->drunk_until_ms > now->elapsed_ms;
            counts.pending_falls[cause] += w->balance.fall_pending;
            counts.drunk_pending[cause] += w->balance.fall_pending && w->drunk_until_ms > now->elapsed_ms;
        }
        counts.tend_ms += w->tended_builder_id != BUILDING_CLOCK_INVALID_ID ? 50U : 0U;
        counts.tend_starts += w->tended_builder_id != BUILDING_CLOCK_INVALID_ID && old->tended_builder_id != w->tended_builder_id;
        counts.cart_starts += w->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_APPROACH && old->platform_activity_phase != BUILDING_CLOCK_PLATFORM_CART_APPROACH;
        counts.dispersals += w->platform_activity_phase == BUILDING_CLOCK_PLATFORM_WALK_OUT && old->platform_activity_phase != BUILDING_CLOCK_PLATFORM_WALK_OUT;
    }
    for (unsigned station = 0U; station < world.platform_count; station++)
        counts.station_rounds += now->upkeep[station].rounds_completed - before.upkeep[station].rounds_completed;
    const building_clock_animal_story_t* a = &now->animals;
    counts.cheese_eaten += before.animals.cheese_present && !a->cheese_present && a->phase == BUILDING_CLOCK_ANIMALS_TRANSFORM;
    counts.animal_cancelled += before.animals.phase != BUILDING_CLOCK_ANIMALS_DORMANT && a->phase == BUILDING_CLOCK_ANIMALS_DORMANT && a->sequences_completed == before.animals.sequences_completed;
    CHECK(a->phase < 16U);
    counts.animal_phase_ms[a->phase] += 50U;
    if (a->sequences_completed != before.animals.sequences_completed) {
        const uint64_t duration = now->elapsed_ms - a->started_ms;
        counts.animal_ms += duration;
        if (duration < counts.animal_min)
            counts.animal_min = duration;
        if (duration > counts.animal_max)
            counts.animal_max = duration;
    }
    const uint32_t falls = now->balance_events.falls - before.balance_events.falls;
    const building_clock_retaliation_t* r = &now->retaliation;
    if (r->phase != BUILDING_CLOCK_RETALIATION_IDLE) {
        counts.retaliation_phase_ms[r->phase] += 50U;
        if (r->phase == BUILDING_CLOCK_RETALIATION_RECOVER) {
            if (r->phase_elapsed_ms > counts.retaliation_recovery_max_ms)
                counts.retaliation_recovery_max_ms = r->phase_elapsed_ms;
            const uint8_t actors[] = {r->attacker_id, r->thrower_id};
            for (unsigned actor = 0U; actor < 2U; actor++) {
                const building_clock_worker_t* w = &now->workers[actors[actor]];
                counts.retaliation_free_wait_ms += w->current_job_id == BUILDING_CLOCK_INVALID_ID && w->carried_load_id == BUILDING_CLOCK_INVALID_ID &&
                                                           w->carried_debris_id == BUILDING_CLOCK_INVALID_ID && w->rope.phase == BUILDING_CLOCK_ROPE_NONE &&
                                                           w->reserved_edge_id == BUILDING_CLOCK_INVALID_EDGE_ID && w->balance.duration_ms == 0U
                                                       ? 50U
                                                       : 0U;
            }
        }
    }
    if (r->completed != before.retaliation.completed || r->cancelled != before.retaliation.cancelled) {
        const uint64_t duration = now->elapsed_ms - before.retaliation.started_ms;
        counts.retaliation_total_ms += duration;
        if (duration > counts.retaliation_max_ms)
            counts.retaliation_max_ms = duration;
        counts.retaliation_durations[duration <= 10000U ? 0U : duration <= 20000U ? 1U : duration <= 30000U ? 2U : duration <= 60000U ? 3U : 4U]++;
        counts.retaliation_timeouts += duration > BUILDING_CLOCK_RETALIATION_TIMEOUT_MS && r->cancelled != before.retaliation.cancelled;
    }
    const uint32_t knife = now->retaliation.completed - before.retaliation.completed;
    const uint32_t starts = now->accident.started - before.accident.started;
    counts.balance_falls += falls;
    counts.automatic_falls += starts - falls - knife;
    if (now->accident.deaths != before.accident.deaths) {
        counts.heaven += now->accident.heaven;
        counts.hell += !now->accident.heaven;
        counts.knife_deaths += now->accident.cause == BUILDING_CLOCK_DEATH_RETALIATION;
    }
    if (trace_events && (now->retaliation.started != before.retaliation.started || now->retaliation.cancelled != before.retaliation.cancelled)) {
        unsigned priority_jobs = 0U;
        for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_JOBS; id++)
            priority_jobs += live(&now->jobs[id]) && now->jobs[id].priority > 1U;
        printf("RETALIATION_EVENT t=%" PRIu64 " kind=%s old_phase=%u new_phase=%u active_transition=%u preparation=%u hazards=%u priority_jobs=%u\n", now->elapsed_ms,
               now->retaliation.started != before.retaliation.started ? "start" : "cancel", before.retaliation.phase, now->retaliation.phase, building_clock_simulation_transition_active(&simulation),
               now->preparation.active, now->hazard_count, priority_jobs);
    }
}

static void review(unsigned family, unsigned replica, unsigned minutes, bool compare) {
    static const uint64_t roots[5] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x811f470770313572), UINT64_C(0xa678d9daf251c133)};
    for (unsigned search = 0U; search < 1000U; search++) {
        root_seed = roots[family] + (uint64_t)replica * UINT64_C(0x9e3779b97f4a7c15) + search;
        const building_clock_world_selection_result_t result = building_clock_select_world(&world, root_seed, BUILDING_CLOCK_GENERATOR_VERSION);
        CHECK(result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
        if (world.topology_family == family)
            break;
    }
    CHECK(world.topology_family == family);
    CHECK(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    building_clock_clock_t wall = {0}, replay_wall;
    const building_clock_local_time_t start = {.date = {.year = 2026, .month = 12, .day = 7}, .hour = (uint8_t)(start_hhmm / 100U), .minute = (uint8_t)(start_hhmm % 100U)};
    int64_t utc;
    CHECK(building_clock_epoch_ms(&start, 0, &utc));
    CHECK(building_clock_clock_sync(&wall, &simulation, &world, utc, 0) == BUILDING_CLOCK_SIMULATION_OK);
    replay = simulation;
    replay_wall = wall;
    memset(&counts, 0, sizeof(counts));
    memset(&observed, 0, sizeof(observed));
    counts.animal_min = UINT64_MAX;
    printf("START family=%u replica=%u seed=%016" PRIx64 " minutes=%u replay=%u hhmm=%04u\n", family, replica, root_seed, minutes, compare, start_hhmm);
    const clock_t cpu = clock();
    for (uint64_t tick = 0U; tick < (uint64_t)minutes * 1200U; tick++) {
        before = simulation.state;
        if (before.animals.phase == BUILDING_CLOCK_ANIMALS_DORMANT && simulation.animals_enabled && before.elapsed_ms + 50U >= before.animals.next_start_ms)
            counts.animal_attempts++;
        CHECK(building_clock_clock_step(&wall, &simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        if (compare) {
            CHECK(building_clock_clock_step(&replay_wall, &replay, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
            CHECK(memcmp(&simulation, &replay, sizeof(simulation)) == 0 && memcmp(&wall, &replay_wall, sizeof(wall)) == 0);
        }
        observe();
        if (tick % 20U == 19U)
            invariants();
        if (tick % 72000U == 71999U)
            printf("HOUR family=%u replica=%u hour=%" PRIu64 " bottles=%" PRIu64 " head=%u balance=%u deaths=%u animals=%u retaliation=%u/%u/%u\n", family, replica, (tick + 1U) / 72000U,
                   counts.forward + counts.backward, simulation.state.balance_events.head_hits, simulation.state.balance_events.started, simulation.state.accident.deaths,
                   simulation.state.animals.sequences_completed, simulation.state.retaliation.started, simulation.state.retaliation.completed, simulation.state.retaliation.cancelled);
    }
    const double hours = (double)minutes / 60.0;
    printf("RESULT family=%u replica=%u seed=%016" PRIx64 " hours=%.2f cpu=%.3f stable=%.3f prepared=%.3f\n", family, replica, root_seed, hours, (double)(clock() - cpu) / CLOCKS_PER_SEC,
           (double)counts.stable_ms / 3600000.0, (double)counts.prepared_ms / 3600000.0);
    const char* idle_names[] = {"bottle_drink", "smoke", "rest", "watch"};
    const char* upkeep_names[] = {"none", "sweep", "tighten", "tools", "plan", "tea", "survey"};
    for (unsigned activity = 0U; activity < 4U; activity++) {
        const activity_counts_t c = counts.idle[activity];
        printf("IDLE %s starts=%" PRIu64 " ended=%" PRIu64 " slot_finished=%" PRIu64 " worker_seconds=%.2f per_hour=%.3f\n", idle_names[activity], c.started, c.ended, c.slot_finished,
               (double)c.milliseconds / 1000.0, (double)c.started / hours);
    }
    for (unsigned activity = 1U; activity < 7U; activity++) {
        const activity_counts_t c = counts.upkeep[activity];
        printf("UPKEEP %s starts=%" PRIu64 " ended=%" PRIu64 " worker_seconds=%.2f per_hour=%.3f\n", upkeep_names[activity], c.started, c.ended, (double)c.milliseconds / 1000.0,
               (double)c.started / hours);
    }
    printf("SITE turns=%" PRIu64 " drink_turns=%" PRIu64 " forward=%" PRIu64 " backward=%" PRIu64 " drunk_worker_seconds=%.2f rounds=%" PRIu64 " tend_starts=%" PRIu64
           " tend_seconds=%.2f cart_approaches=%" PRIu64 " dispersals=%" PRIu64 "\n",
           counts.stationary_turns, counts.drink_turns, counts.forward, counts.backward, (double)counts.drunk_ms / 1000.0, counts.station_rounds, counts.tend_starts, (double)counts.tend_ms / 1000.0,
           counts.cart_starts, counts.dispersals);
    printf("UPKEEP_PREPARATION starts=%" PRIu64 "\n", counts.upkeep_preparation_starts);
    for (unsigned kind = 0U; kind < BUILDING_CLOCK_EVENT_COUNT; kind++)
        printf("EVENT kind=%u started=%u completed=%u cancelled=%u start_interval=%.2f complete_interval=%.2f\n", kind, simulation.incidental_started[kind], simulation.incidental_completed[kind],
               simulation.incidental_cancelled[kind], simulation.incidental_started[kind] == 0U ? 0.0 : (double)minutes * 60.0 / simulation.incidental_started[kind],
               simulation.incidental_completed[kind] == 0U ? 0.0 : (double)minutes * 60.0 / simulation.incidental_completed[kind]);
    const building_clock_balance_events_t b = simulation.state.balance_events;
    printf("BALANCE started=%u recovered=%u fell=%u interrupted=%u hits=%u head=%u\n", b.started, b.recovered, b.falls, b.interrupted, b.bottle_hits, b.head_hits);
    for (unsigned cause = 1U; cause < 4U; cause++)
        printf("CAUSE id=%u starts=%" PRIu64 " drunk=%" PRIu64 " pending=%" PRIu64 " drunk_pending=%" PRIu64 "\n", cause, counts.balance_causes[cause], counts.drunk_balance[cause],
               counts.pending_falls[cause], counts.drunk_pending[cause]);
    const building_clock_accident_t a = simulation.state.accident;
    printf("DEATH starts=%u deaths=%u replacements=%u aborted=%u automatic=%" PRIu64 " balance=%" PRIu64 " knife=%" PRIu64 " heaven=%" PRIu64 " hell=%" PRIu64 "\n", a.started, a.deaths,
           a.replacements, a.aborted, counts.automatic_falls, counts.balance_falls, counts.knife_deaths, counts.heaven, counts.hell);
    const building_clock_retaliation_t r = simulation.state.retaliation;
    printf("RETALIATION started=%u completed=%u cancelled=%u phase=%u\n", r.started, r.completed, r.cancelled, r.phase);
    const uint64_t ended = r.completed + r.cancelled;
    printf("RETALIATION_TIMING ended=%" PRIu64 " mean_ms=%" PRIu64 " max_ms=%" PRIu64 " recovery_max_ms=%" PRIu64 " free_wait_worker_ms=%" PRIu64 " timeouts=%" PRIu64
           " bins_le10_20_30_60_over60=%" PRIu64 "/%" PRIu64 "/%" PRIu64 "/%" PRIu64 "/%" PRIu64 " phases_ms=%" PRIu64 "/%" PRIu64 "/%" PRIu64 "/%" PRIu64 "/%" PRIu64 "\n",
           ended, ended == 0U ? 0U : counts.retaliation_total_ms / ended, counts.retaliation_max_ms, counts.retaliation_recovery_max_ms, counts.retaliation_free_wait_ms, counts.retaliation_timeouts,
           counts.retaliation_durations[0], counts.retaliation_durations[1], counts.retaliation_durations[2], counts.retaliation_durations[3], counts.retaliation_durations[4],
           counts.retaliation_phase_ms[1], counts.retaliation_phase_ms[2], counts.retaliation_phase_ms[3], counts.retaliation_phase_ms[4], counts.retaliation_phase_ms[5]);
    const building_clock_animal_story_t animals = simulation.state.animals;
    printf("ANIMALS attempts=%" PRIu64 " started=%u completed=%u cancelled=%" PRIu64 " eaten=%" PRIu64 " duration_min=%" PRIu64 " duration_mean=%.1f duration_max=%" PRIu64 "\n",
           counts.animal_attempts, animals.sequences_started, animals.sequences_completed, counts.animal_cancelled, counts.cheese_eaten, counts.animal_min == UINT64_MAX ? 0U : counts.animal_min,
           animals.sequences_completed == 0U ? 0.0 : (double)counts.animal_ms / animals.sequences_completed, counts.animal_max);
    for (unsigned phase = 0U; phase < 16U; phase++)
        if (counts.animal_phase_ms[phase] != 0U)
            printf("ANIMAL_PHASE id=%u seconds=%.2f\n", phase, (double)counts.animal_phase_ms[phase] / 1000.0);
    printf("END family=%u replica=%u invariant_checks_passed replay=%u\n", family, replica, compare);
}

int main(int argc, char** argv) {
    unsigned minutes = 1440U, first = 0U, last = 5U, replica = 0U;
    bool compare = false;
    setvbuf(stdout, NULL, _IONBF, 0U);
    for (int arg = 1; arg < argc; arg++) {
        if (strcmp(argv[arg], "--minutes") == 0 && arg + 1 < argc)
            minutes = (unsigned)strtoul(argv[++arg], NULL, 0);
        else if (strcmp(argv[arg], "--world") == 0 && arg + 1 < argc) {
            first = (unsigned)strtoul(argv[++arg], NULL, 0);
            last = first + 1U;
        } else if (strcmp(argv[arg], "--replica") == 0 && arg + 1 < argc)
            replica = (unsigned)strtoul(argv[++arg], NULL, 0);
        else if (strcmp(argv[arg], "--replay") == 0)
            compare = true;
        else if (strcmp(argv[arg], "--trace") == 0)
            trace_events = true;
        else if (strcmp(argv[arg], "--start-hhmm") == 0 && arg + 1 < argc)
            start_hhmm = (unsigned)strtoul(argv[++arg], NULL, 10);
        else {
            fprintf(stderr, "Usage: %s [--minutes 1..10080] [--world 0..4] [--replica 0..100] [--start-hhmm HHMM] [--replay] [--trace]\n", argv[0]);
            return 2;
        }
    }
    if (minutes == 0U || minutes > 10080U || first >= 5U || replica > 100U || start_hhmm / 100U > 23U || start_hhmm % 100U > 59U)
        return 2;
    for (unsigned family = first; family < last; family++)
        review(family, replica, minutes, compare);
    return 0;
}
