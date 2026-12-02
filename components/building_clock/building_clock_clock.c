#include "building_clock_clock.h"

#include <stddef.h>
#include <string.h>

#define PHASE_CORRECTION_MS INT64_C(2000)

static bool leap(unsigned year) {
    return year % 4U == 0U && (year % 100U != 0U || year % 400U == 0U);
}

static unsigned month_days(unsigned year, unsigned month) {
    static const uint8_t lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[month - 1U] + (month == 2U && leap(year) ? 1U : 0U);
}

static int64_t year_days(unsigned year) {
    const int64_t previous = (int64_t)year - 1;
    return previous * 365 + previous / 4 - previous / 100 + previous / 400;
}

static int64_t floor_div(int64_t value, int64_t divisor) {
    return value / divisor - (value % divisor < 0 ? 1 : 0);
}

static bool valid_offset(int32_t seconds) {
    return seconds >= -18 * 3600 && seconds <= 18 * 3600 && seconds % 60 == 0;
}

bool building_clock_epoch_ms(const building_clock_local_time_t* local, int32_t offset_seconds, int64_t* utc_ms) {
    if (local == NULL || utc_ms == NULL || !valid_offset(offset_seconds) || local->date.year < 1U || local->date.year > 9999U || local->date.month < 1U || local->date.month > 12U ||
        local->date.day < 1U || local->date.day > month_days(local->date.year, local->date.month) || local->hour > 23U || local->minute > 59U || local->second > 59U || local->millisecond > 999U) {
        return false;
    }
    int64_t days = year_days(local->date.year) - year_days(1970U) + local->date.day - 1;
    for (unsigned month = 1U; month < local->date.month; month++) {
        days += month_days(local->date.year, month);
    }
    *utc_ms = ((days * 24 + local->hour) * 3600 + (int64_t)local->minute * 60 + local->second - offset_seconds) * 1000 + local->millisecond;
    return true;
}

bool building_clock_local_time(int64_t utc_ms, int32_t offset_seconds, building_clock_local_time_t* local) {
    /* Check before addition so even hostile int64 inputs cannot overflow. */
    if (local == NULL || !valid_offset(offset_seconds) || utc_ms < INT64_C(-62135661600000) || utc_ms > INT64_C(253402365599999)) {
        return false;
    }
    const int64_t civil_ms = utc_ms + (int64_t)offset_seconds * 1000;
    const int64_t days = floor_div(civil_ms, INT64_C(86400000));
    const int64_t ordinal = days + year_days(1970U);
    if (ordinal < 0 || ordinal >= year_days(10000U)) {
        return false;
    }
    unsigned low = 1U, high = 10000U;
    while (high - low > 1U) {
        const unsigned middle = (low + high) / 2U;
        if (year_days(middle) <= ordinal)
            low = middle;
        else
            high = middle;
    }
    int64_t day = ordinal - year_days(low);
    unsigned month = 1U;
    while (day >= month_days(low, month)) {
        day -= month_days(low, month);
        month++;
    }
    const int64_t time = civil_ms - days * INT64_C(86400000);
    memset(local, 0, sizeof(*local));
    *local = (building_clock_local_time_t){
        .date = {.year = (uint16_t)low, .month = (uint8_t)month, .day = (uint8_t)(day + 1), .weekday = (uint8_t)((days + 4) % 7 + ((days + 4) % 7 < 0 ? 7 : 0))},
        .hour = (uint8_t)(time / 3600000),
        .minute = (uint8_t)(time / 60000 % 60),
        .second = (uint8_t)(time / 1000 % 60),
        .millisecond = (uint16_t)(time % 1000),
    };
    return true;
}

building_clock_simulation_status_t building_clock_clock_sync(building_clock_clock_t* clock, building_clock_simulation_t* simulation, const building_clock_world_t* world, int64_t utc_ms,
                                                             int32_t offset_seconds) {
    building_clock_local_time_t local;
    if (clock == NULL || simulation == NULL || world == NULL) {
        return BUILDING_CLOCK_SIMULATION_INVALID_ARGUMENT;
    }
    if (!building_clock_local_time(utc_ms, offset_seconds, &local)) {
        return BUILDING_CLOCK_SIMULATION_INVALID_TIME;
    }
    if (clock->initialized && clock->utc_ms == utc_ms && clock->utc_offset_seconds == offset_seconds) {
        return BUILDING_CLOCK_SIMULATION_OK;
    }
    building_clock_local_time_t previous;
    if (clock->initialized && clock->utc_offset_seconds == offset_seconds && building_clock_local_time(clock->utc_ms, offset_seconds, &previous) && previous.date.year == local.date.year &&
        previous.date.month == local.date.month && previous.date.day == local.date.day && previous.hour == local.hour && previous.minute == local.minute &&
        utc_ms - clock->utc_ms >= -PHASE_CORRECTION_MS && utc_ms - clock->utc_ms <= PHASE_CORRECTION_MS) {
        /* A phase correction within this civil minute changes its deadline,
         * not its work order. Keep physical deliveries and the known DST plan. */
        clock->utc_ms = utc_ms;
        clock->corrections++;
        if (simulation->state.preparation.active) {
            const int64_t boundary = (floor_div(utc_ms, 60000) + 1) * 60000;
            simulation->state.preparation.boundary_elapsed_ms = simulation->state.elapsed_ms + (uint64_t)(boundary - utc_ms);
            simulation->state.preparation.next_evacuation_check_ms = simulation->state.elapsed_ms;
        }
        return BUILDING_CLOCK_SIMULATION_OK;
    }
    building_clock_simulation_cancel_forecast(simulation, world);
    const building_clock_simulation_status_t status = building_clock_simulation_set_time(simulation, world, local.hour, local.minute);
    if (status != BUILDING_CLOCK_SIMULATION_OK) {
        return status;
    }
    if (!clock->initialized) {
        memset(clock, 0, sizeof(*clock));
        clock->preparation_enabled = true;
    } else {
        clock->corrections++;
    }
    clock->initialized = true;
    clock->utc_ms = utc_ms;
    clock->utc_offset_seconds = offset_seconds;
    clock->offset_change_pending = false;
    simulation->state.date = local.date;
    return BUILDING_CLOCK_SIMULATION_OK;
}

bool building_clock_clock_schedule_offset(building_clock_clock_t* clock, int64_t effective_utc_ms, int32_t offset_seconds) {
    building_clock_local_time_t local;
    if (clock == NULL || !clock->initialized || effective_utc_ms <= clock->utc_ms || effective_utc_ms % 60000 != 0 || !building_clock_local_time(effective_utc_ms, offset_seconds, &local)) {
        return false;
    }
    clock->offset_change_pending = true;
    clock->offset_change_utc_ms = effective_utc_ms;
    clock->next_offset_seconds = offset_seconds;
    return true;
}

static void forecast_minute(building_clock_clock_t* clock, building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    const int64_t boundary = (floor_div(clock->utc_ms, 60000) + 1) * 60000;
    const uint64_t remaining = (uint64_t)(boundary - clock->utc_ms);
    if (!clock->preparation_enabled || remaining > simulation->pacing.advance_preparation_ms) {
        return;
    }
    const int32_t offset = clock->offset_change_pending && clock->offset_change_utc_ms <= boundary ? clock->next_offset_seconds : clock->utc_offset_seconds;
    building_clock_local_time_t next;
    if (building_clock_local_time(boundary, offset, &next)) {
        (void)building_clock_simulation_forecast(simulation, world, next.hour, next.minute, simulation->state.elapsed_ms + remaining);
    }
}

building_clock_simulation_step_result_t building_clock_clock_step(building_clock_clock_t* clock, building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms) {
    building_clock_simulation_step_result_t result = {.status = BUILDING_CLOCK_SIMULATION_INVALID_STATE, .requested_ms = elapsed_ms, .unconsumed_ms = elapsed_ms};
    if (clock == NULL || simulation == NULL || world == NULL || !clock->initialized) {
        return result;
    }
    const uint32_t accepted = elapsed_ms < BUILDING_CLOCK_SIMULATION_MAX_STEP_MS ? elapsed_ms : BUILDING_CLOCK_SIMULATION_MAX_STEP_MS;
    while (result.processed_ms < accepted) {
        forecast_minute(clock, simulation, world);
        const int64_t boundary = (floor_div(clock->utc_ms, 60000) + 1) * 60000;
        uint32_t delta = accepted - result.processed_ms;
        /* An exact wall boundary can split a quantum. Resume the same
         * monotonic grid afterwards, independent of 50/1000 ms call grouping. */
        const uint32_t quantum = BUILDING_CLOCK_SIMULATION_QUANTUM_MS - (uint32_t)(simulation->state.elapsed_ms % BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        if (delta > quantum)
            delta = quantum;
        if (delta > (uint64_t)(boundary - clock->utc_ms))
            delta = (uint32_t)(boundary - clock->utc_ms);
        building_clock_local_time_t next;
        const int32_t offset = clock->offset_change_pending && clock->offset_change_utc_ms <= clock->utc_ms + delta ? clock->next_offset_seconds : clock->utc_offset_seconds;
        if (!building_clock_local_time(clock->utc_ms + delta, offset, &next)) {
            result.status = BUILDING_CLOCK_SIMULATION_INVALID_TIME;
            return result;
        }
        const building_clock_simulation_step_result_t step = building_clock_simulation_step(simulation, world, delta);
        result.processed_ms += step.processed_ms;
        result.unconsumed_ms -= step.processed_ms;
        clock->utc_ms += step.processed_ms;
        if (step.status != BUILDING_CLOCK_SIMULATION_OK) {
            result.status = step.status;
            return result;
        }
        if (clock->utc_ms == boundary) {
            if (clock->offset_change_pending && clock->utc_ms >= clock->offset_change_utc_ms) {
                clock->utc_offset_seconds = clock->next_offset_seconds;
                clock->offset_change_pending = false;
            }
            result.status = building_clock_simulation_set_time(simulation, world, next.hour, next.minute);
            if (result.status != BUILDING_CLOCK_SIMULATION_OK)
                return result;
            simulation->state.date = next.date;
        }
        simulation->state.colon.phase_per_mille = (uint16_t)(clock->utc_ms % 1000 + (clock->utc_ms % 1000 < 0 ? 1000 : 0));
    }
    result.status = result.unconsumed_ms == 0U ? BUILDING_CLOCK_SIMULATION_OK : BUILDING_CLOCK_SIMULATION_DELTA_CLAMPED;
    return result;
}
