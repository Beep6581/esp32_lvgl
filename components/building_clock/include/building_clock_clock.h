#pragma once

#include "building_clock_simulation.h"

/* No RTC, libc timezone state or OS dependency. The caller owns UTC/zone rules.
 * Gregorian dates 1..9999; weekday is Sunday=0. Offsets are whole minutes in
 * seconds, within +/-18 hours. Leap seconds are not modeled. */
typedef struct {
    building_clock_date_t date;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint16_t millisecond;
} building_clock_local_time_t;

typedef struct {
    bool initialized;
    bool preparation_enabled;
    bool offset_change_pending;
    int32_t utc_offset_seconds;
    int32_t next_offset_seconds;
    int64_t utc_ms;
    int64_t offset_change_utc_ms;
    uint32_t corrections;
} building_clock_clock_t;

bool building_clock_local_time(int64_t utc_ms, int32_t offset_seconds, building_clock_local_time_t* local);
bool building_clock_epoch_ms(const building_clock_local_time_t* local, int32_t offset_seconds, int64_t* utc_ms);

/* Zero-initialize clock before first sync. Initial digits are complete; later
 * corrections safely retarget actual physical work, never reset/force finish.
 * UTC samples do not advance simulation elapsed time or replay missed minutes. */
building_clock_simulation_status_t building_clock_clock_sync(building_clock_clock_t* clock, building_clock_simulation_t* simulation, const building_clock_world_t* world, int64_t utc_ms,
                                                             int32_t offset_seconds);
/* Optional one-event DST forecast, on an exact UTC minute. Offset changes
 * affect civil time, not simulation elapsed time or worker action durations. */
bool building_clock_clock_schedule_offset(building_clock_clock_t* clock, int64_t effective_utc_ms, int32_t offset_seconds);
/* Same 1000 ms work cap/unconsumed-time contract as simulation_step. */
building_clock_simulation_step_result_t building_clock_clock_step(building_clock_clock_t* clock, building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms);
