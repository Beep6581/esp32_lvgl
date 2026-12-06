# Clock - Builders visual/gameplay status

Reviewed 2026-12-06 on `buildclock`, after shared-renderer/firmware integration
commit `d05ac7b`, scheduling checkpoint `31e3a3b` and planning optimization
`0720cc8` and rendering/smoothness commit `081d506`, with the drinking/throwing refinement below. This handoff retains the animal
story, selected character artwork, mixed crew and faster bottle throws. The
previously failing ladder-junction regression passes the full 32-root animal
batch. Living-site and reusable-crane behavior remains unchanged.
The character/site overhaul was committed in `4ccb755`; independent ropes,
logistics and crane/date color corrections followed in `035220d`. This file
describes the current viewer, not the superseded mandatory-tender model.
See [the specification](building_clock_simulation.md) for architecture and
design. The old standalone throughput document was retired; historical
measurements remain below, with current matched reruns identified separately.
Hardware/display configuration, clock scale, traversal speeds and construction
action durations are unchanged. Generator version 6 removes vertical supports.

## Drinking, throws and short after-effects (2026-12-06)

Latest uncommitted follow-up adds rare head-hit retaliation, a real-platform/
ladder approach, repeated stylized jabs and reuse of death/afterlife/replacement.
The eight-row review sheet and complete viewer scenario are documented in the
incremental `docs/building_clock_handoff.txt`. Device firmware remains at the
previous balance/bottle commit; this follow-up has not been flashed.

Current follow-up: recoverable balance and actual bottle-to-worker contacts are
implemented, with E "One Foot" selected and flashed. The small incremental handoff is
`docs/building_clock_handoff.txt`; it records the policy, measured costs,
animation-review artifacts and the additional one-case throughput regression.
The drinking/throwing measurements below describe the preceding checkpoint.

The first refinement was committed as `4192230`, following `081d506`.
A follow-up makes drunken platform walking three times slower,
including upkeep and routed walks; ladders, ropes and trolley pushing retain
their existing speeds. The eight-second expiry is unchanged. Fractional thirds
come from absolute elapsed-time division, with no added persistent state; a
mid-edge expiry changes speed without moving the worker backwards. Completed
edges preserve unused real time for the next edge or action.

Follow-up verification: 40 core/viewer CTest entries pass, including exact 3:1
movement, fractional updates, expiry, short multi-edge routes, upkeep walking
and unchanged climbing. The extended 32-root throughput check now reports
86/96 (89.6%) single-digit rebuilds within 60 s versus 87/96 (90.6%) in
`4192230`; its >=90% assertion fails and has not been weakened. No construction
retuning or speed compensation was made. Ordered 18-second SDL sequences for
central machinery and asymmetric loop show the slower post-drink walking;
`build/drunk_slow_review/before_after.mp4` compares the same loop seed before
(left) and after (right). The slower walk and its measured throughput trade-off
were accepted for commit. This follow-up has not been flashed.

Alternate fallback bottle-break
opportunities now become non-drinking watch breaks. The counter survives ordinary
job interruptions and idle-timer resets, so short recurring breaks also receive
the 50% reduction; merely doubling a long idle cycle would not ensure that.
Shared flask/cup tea opportunities are also halved. Tea does not cause drunkenness.

Workers look around at break entry and after the throw, including while still
in the drinking state. They do not turn halfway through pouring. Actual bottle
release captures origin/time/direction, so subsequent turns, work or rollover
cannot redirect a discarded bottle. Forward flicks alternate with the accepted
backward throw, with unchanged drinking, windup and release durations. Arms retain
their normal lengths, and the forward held/released positions meet exactly.

The existing first-real-platform landing search already supported lower floors.
Its former 1400 ms horizon could cut off a fall from the very top of the world
to the lowest platform. The bounded horizon is now 1600 ms, sufficient to leave
the 480-high world even from y=0. Tests cover a y=479 floor reached after 1400 ms,
missing an upper ledge, no platform, both throw directions and release continuity.
Gravity still uses safe signed 32-bit arithmetic; no bottle particles or collision
state were added. Existing five-pixel smash/rolling remains unchanged.

For eight seconds after release, ordinary platform walking has a two-pixel upper
body sway and balancing arms. Feet remain on the actual surface; ladders, ropes,
normal travel speed, jobs, carried-material ownership and construction durations are not
changed. This absolute expiry is separate from the current job/action, so useful
work interrupts a break without accidentally removing or restarting its after-effect.

Automatic accidents retain all busy-worker, safe-column and construction/evacuation
exclusions. The old first-eligible-worker selection is replaced by weighted safe
opportunities: sober weight 1, drunken weight 2. The rare-event clock advances by
the corresponding total exposure, using one fractional-ms accumulator, rather than
merely biasing the victim without increasing risk. Explicit test triggers remain
unchanged. Geometry probing is skipped until an opportunity is due unless a free
drunken worker exists. Replacement workers do not inherit drunkenness. Tests check
1/1.5/2x exposure for zero/one/two drunken workers out of two eligible workers,
exact deterministic weighted choices, replay and disabled automatic accidents.

Evaluation and costs for the `4192230` baseline (see follow-up above for the
slower walk's throughput regression):

- Both 20-entry core/viewer test suites pass, including interruption, expiry,
  fixed arm reach, deep landings and full-vs-incremental rendering of swaying
  motion/expiry. Focused ASan/UBSan tests pass with leak detection disabled in
  the sandbox. Strict host compilation and the Builders ESP-IDF build pass.
- The established 32-root/480-case throughput report is identical to `081d506`
  except size totals: 87/96 (90.6%) single-digit transitions stable within 60 s.
- Three stable minutes per family produced 10/11/10/12/11 bottles, of which
  5/6/5/6/6 were forward throws, plus 65.85 total drunken-walking worker-seconds.
  This is an observation of natural activity, not a statistical accident-rate test.
- Eight-row animated studies preserve native pixels and show separated exact 4x copies,
  both facings: `build/drinking_review/forward_throws_rows.gif` (A existing backward
  reference; B-H forward variants) and `drunken_walks_rows.gif` (A initial sway; B-H
  alternatives). `forward_throws_rows_slow.gif` isolates the throw at quarter
  playback speed: these variants differ only in the short backswing, not the
  flight path. Production uses B's forward gesture and A's restrained sway.
- Reviewed consecutive release/fall frames and full ordered 30 ms SDL exports:
  `stable_loop.mp4`, `stable_bridge.mp4` (30 s each), and `single.mp4` (80 s),
  all under `build/drinking_review`. Bottles leave the hand in the chosen
  direction and remain independent of later turns; wobbling feet stay planted
  on the platform. This was frame inspection, not optical hardware validation.
- Host pose-only measurements for four workers were about 1.67 us sober versus
  1.83 us drunken; automatic accident checks about 0.003 us sober versus 0.229 us
  with a drunken eligible worker in the two-worker fixture. These are diagnostic
  host measurements, not ESP32 CPU/frame-time estimates.
- Target ELF type sizes: worker 312 -> 328 B; simulation/state each +144 B for
  nine slots; snapshot +144 B. Thus the app's three PSRAM snapshots add 432 B,
  with 144 B more simulation context. The 80 B accident record stays the same
  size (fractional exposure uses former padding), and bottle records/cache/image
  counts remain unchanged. No per-frame allocation or added particle system.

Recoverable balance loss and bottle/worker collisions are deliberately absent.
The independent expiry and captured ballistic release record provide small
existing boundaries for those future features; no speculative entity framework
was introduced. Display configuration and the optimized presentation path are
unchanged. Verification above is host/build-only; no fresh on-device performance
measurements were taken for this refinement. The existing firmware profile uses
the central-root midnight demo clock and 30 ms presentation.

## Rendering performance and smoother presentation (2026-12-06)

Current implementation, following planning-latency commit `0720cc8`.
The accepted artwork and simulation remain shared with Linux. Default firmware
presentation changes from 50 to 30 ms (20 to 33.3 nominal FPS). The authoritative
simulation still advances in 50 ms quanta at the original movement/action rates.
LCD timing, PCLK, bounce buffers, panel framebuffer count, cache, PSRAM, LVGL and
the other application modes are unchanged.

### Evidence and selected approach

A temporary on-device startup probe measured the existing whole-screen clear
at 15.199 ms and full redraw at 26.213 ms, averaged over twenty repetitions.
This probe was removed. It established that writing unchanged RGB565 background
pixels accounted for much of the cost; drawing only changed regions was useful.

Flame Clock's 32-pixel dirty tiles and safe alternating-buffer synchronization
apply here. Its cell/sprite comparison cannot directly describe Builders'
procedural artwork. The selected solution records the existing opaque rectangle
and line primitives, in their original draw order. Exact comparisons with the
previous command at each index mark both old and new bounds as dirty. Removed
trailing commands also mark their old bounds. Command-count changes can cause
conservative extra damage, but cannot leave stale pixels. No hash collision or
hand-maintained worker/effect bounds are involved.

After the existing completion fence makes the old front reusable, tiles changed
in the last image are copied from the current front unless they will be fully
redrawn anyway. Dirty tiles are cleared and intersecting commands replayed in
order, clipped to those tiles. Axis-aligned lines use inclusive rectangle spans
instead of dispatching one clipped pixel at a time; diagonal rasterization is
unchanged. Exact pixel comparison against the current front suppresses identical
submissions, including commands whose changes are hidden by later drawing.

The fixed cache holds 4096 commands in 49620 bytes of caller-owned PSRAM. Exhaustion
falls back to the existing complete renderer and invalidates the incremental
history. It never truncates artwork. A deliberately sixteen-command test build
exercises this path. Full redraw remains available for scaled surfaces, overlays
and reference tests. No third full-screen image is allocated.

Alternatives considered:

- Faster full redraw would still rewrite 460800 bytes each frame and would not
  produce intermediate poses by itself.
- A cached full-screen background adds another 460800 bytes and still needs
  reliable damage for every moving effect.
- Manually tracking bounds of each worker/load/animal/falling brick is smaller
  initially, but duplicates knowledge of the artwork and is easy to invalidate
  when it changes.
- Shortening simulation quanta changes scheduling and integer movement/replay
  behavior. Presentation interpolation supplies known intermediate positions
  without that change.
- Extrapolation could predict a worker through a reservation or state boundary.
  The selected one-quantum delay instead uses two known samples.

### Intermediate poses, timing and diagnostics

The simulation publishes two alternating semantic snapshots under its existing
mutex. The renderer copies/interpolates into its own scene using monotonic time
minus 50 ms, clamped to the available endpoints. Worker positions, carried kits,
rope anchors, crane hooks, cart travel, falling-section ages, animal motion and
continuous action/effect clocks interpolate with integer arithmetic. Discrete
ownership, incarnation, jobs and phases change only at sample boundaries.
Matching falling sections use semantic digit/section references, not array index.
No renderer output is fed back to gameplay. Exact endpoints preserve the original
scene, and late simulation samples are held rather than predicted.

Pixel positions remain integral. No blending, antialiasing, rescaled artwork or
faster limbs are introduced. A worker moving roughly four pixels per old frame
now has intermediate two/three-pixel positions. Some tiny movements and slow
discrete poses naturally produce unchanged images; these are not resubmitted.

The 40 FPS trial produced real new images but had more 25 ms deadline overruns
during heavy collapse. The default 30 ms period leaves more room for those
frames and reduces CPU/memory traffic. Menuconfig can still select 25 ms for
testing. Missed presentation slots are skipped instead of issuing catch-up
bursts; simulation elapsed time is independently retained as before.

Serial output itself caused a recurring five-second pause when emitted by the
renderer. A one-record queue now hands diagnostics to a priority-one logger
with a fixed 4096-byte stack. Enqueue never blocks the renderer; a busy logger
drops a report rather than delaying gameplay. Simulation/render priorities and
their two 8192-byte stacks are unchanged. The additional logger stack was selected
after a 3072-byte trial left only 584 bytes free while formatting long reports.

Every five seconds diagnostics report raster/snapshot-lock/buffer-wait timings,
changed submissions, skipped identical images, dirty/copy tiles, command high
water, overflow fallbacks and submission-interval bins. `late` uses the selected
presentation budget, so it cannot be compared directly with the old 50 ms count.
Submission intervals describe changed images: long quiet intervals can be
intentional and must be read with `unchanged`, not labeled display stalls.
All are elapsed on-device times, including interrupts, rather than exclusive CPU
cycles or optical LCD measurements. The LCD continues its existing ~54.09 Hz
scan, so 33.3/40 FPS image updates cannot have perfectly uniform optical intervals
at that refresh rate. The completion fence is unchanged and remains conservative.

### Verification and visual evidence

The incremental/full-render oracle covers all five topology families with
100-second single-digit and 180-second rollover/midnight scenarios, at both
25 ms intermediate and 50 ms authoritative instants. It also checks repeated
images and synchronization of the alternating old back buffer. All images match.
The maximum observed command count is 2160, with no overflow in that batch.
Focused interpolation tests cover endpoint identity, intermediate positions,
carried materials, fall ages, clamping, ownership/replacement boundaries and
non-mutation. SDL line/stride/clip tests remain in place.

An independent preserved pre-change viewer provides 1601 images from a complete
80-second single-digit sequence. All original 50 ms endpoints match exactly;
1503 of 1600 halfway images differ from both adjacent originals. This verifies
that the extra frames carry new visual information. The 32-root/480-case
throughput output is byte-identical to the planning baseline: six plus relief
still achieves 87/96 (90.6%) single-digit transitions stable within 60 seconds.
No construction timing or clock behavior was tuned in this pass.

Repository-local ignored artifacts are under `build/builders_rendering`:
`before_after.mp4`, `loop_single.mp4`, `bridge_midnight.mp4`,
`central_rollover.mp4`, `towers_animals.mp4`, `accident.mp4`, their source PNG sequences,
`consecutive.png`, `midnight.png`, `visual_equivalence.log`, `oracle_final.log`,
sanitizer/test/strict-build logs and before/after hardware captures. Inspection
used ordered complete sequences and consecutive native-resolution frames.
No real-time movie playback or optical camera measurement is claimed.
`before_after.mp4` compares 20 FPS with the 40 FPS interpolation diagnostic;
`loop_33fps.mp4` instead uses the selected nominal 30 ms firmware interval.

Observed in those sequences: moving workers remain crisp and separately readable;
baskets and suspended loads follow their carriers, ropes retain their anchors,
and the collapse wave gains intermediate positions without changing its final
rubble. The midnight sequence still finishes as four masonry zeroes. Discrete
brick installation, pose changes and state-boundary updates remain intentionally
coarse. Existing crowding or logistics behavior is not revised here.

### Final hardware measurements

Six matched final runs cover all five families: four 100-wall-second single
fixtures starting 14:37:35, plus central-world 180-second 14:59:35 and 23:59:35
fixtures. Each run resets only at boot, then advances minutes naturally,
including unfinished projects. Comparisons use the saved planning-optimized
full-redraw logs under `build/builders_planning`, with the same roots, generator
version 6, accepted attempt 0 and clock inputs. Final logs/JSON are in
`build/builders_rendering/*_final.log` and `matched_summary.json`.

| Workload | Full redraw window mean range (ms) | Incremental window mean range (ms) | Raster peak before -> after (ms) | Changed FPS in transition windows |
| --- | ---: | ---: | ---: | ---: |
| Lower single | 27.07-27.91 | 4.77-13.57 | 30.15 -> 32.93 | 31.5-33.4 |
| Bridge single | 26.58-27.71 | 4.75-13.19 | 29.92 -> 34.21 | 25.4-33.3 |
| Loop single | 26.95-28.19 | 3.98-12.80 | 30.31 -> 34.75 | 21.9-33.3 |
| Towers single | 26.49-27.53 | 4.63-11.41 | 29.70 -> 33.04 | 31.9-33.3 |
| Central rollover | 22.98-25.74 | 4.35-13.46 | 27.54 -> 31.31 | 30.1-33.4 |
| Central midnight | 21.98-25.88 | 4.92-14.86 | 27.95 -> 32.20 | 28.9-33.4 |

The table's FPS counts only changed RGB565 images, and a transition window means
its ending sample has a non-stable digit. Low bridge/loop windows include the
quiet lead-up to rollover; they skip unchanged poses instead of manufacturing
frames. Moving scenes generally deliver about 33 changed images per second,
versus the former 20. The six runs contain 146 complete windows, 732.635 logged
seconds and 24256 render passes. Of those, 171 (0.70%) exceed the new 30 ms
frame budget. This is not a zero-miss guarantee. There are no simulation/route
errors, fatal logs, late simulation catch-up passes or full-render overflows.
Hardware command high water is 2043; the broader host oracle reaches 2160.

Mean rendering is substantially cheaper, but peak raster cost rises slightly:
broad damage still needs bookkeeping and buffer synchronization. Higher-rate
trials show why the default is conservative. The central 40 FPS trial with
asynchronous logging has 201 25-ms-budget misses, whereas the final midnight
run misses fewer deadlines at 30 ms. The two budgets are different, so raw late
counts are not a fair comparison with the old 50 ms baseline. Initial trials
are retained separately in `central_40fps.log`, `central_async40.log`,
`loop33.log` and `loop30.log`; these precede final allocation/settings.

Snapshot/lock worst observed time is 25.418 ms, still governed by the remaining
planning burst rather than ordinary capture. The single-digit fixture completion
brackets remain about 35-45 seconds after rollover. Heavy central projects still
miss their first minute as before, accept subsequent targets safely, complete
unchanged digit work and continue normally. Rendering improvements do not alter
physical logistics or manufacture completed digits.

Final raw storage is 11888 bytes internal app context, 42464 bytes PSRAM for the
world plus three snapshots, and 49620 bytes PSRAM for the command cache. The
simulation/model sizes and both existing panel images are unchanged. Comparing
actual free heaps with the planning baseline shows 73940 bytes more PSRAM and
4844 bytes more internal RAM used, including the logger/queue/TCB and allocation
overheads. Free internal heap remains exactly 88915 bytes (largest block 38912),
and free PSRAM 6628884 bytes throughout all six runs. Minimum free task stacks
are 3424 bytes simulation, 5452 renderer and 1672 logger. No leak or stack
exhaustion appears in these captures.

Verification: 20 core and 20 viewer/diagnostic CTest entries pass, including the
forced-overflow renderer and four serial-summary fixtures. Focused ASan/UBSan
renderer/overflow tests pass with leak detection enabled outside the sandbox.
Strict C11/conversion/shadow compilation passes for the changed scene/raster
implementation and focused tests; formatting, ASCII and whitespace checks pass.
Builders builds/flashes successfully. An isolated build of the existing particle
clock also passes, using a copy of local sdkconfig, with no change to the user's
configuration or the running device. Only the existing SDK atomic-header
warnings and component include-directory warnings remain; no changed-source
warnings were found.

Remaining limits: damage grows conservatively when command counts shift; heavy
frames can still miss a deadline; snapshot locking retains a rare planner stall;
the 54 Hz scan does not divide evenly by the selected presentation rate. A
future higher-FPS pass should measure broad-damage fallback/per-layer comparison
and presentation phase, rather than increase simulation speed. No such extra
optimization is assumed here. Optical display stability was not camera-measured.

The device retains the final central-root midnight profiling image, demo boot
23:59:35 on 1984-10-26, followed by continuous clock progression at normal speed.
The serial reader has exited and released `/dev/ttyACM0`. This rendering work was
committed as `081d506` on `buildclock`; no other branch/reference was modified. Ordinary
local app selection remains the particle clock, with repository defaults and
all display/cache/PSRAM configuration preserved.

## Historical shared RGB565 renderer integration (2026-12-03)

Committed in `d05ac7b`, following `31e3a3b`. Gameplay, generator version,
capacities, speeds, actions and timing profiles are unchanged. Display timing,
bounce buffers, two panel framebuffers, cache, PSRAM and LVGL configuration are
unchanged. This historical integration checkpoint used full redraw; the current
dirty-region/interpolation implementation is described above.

### Architecture and implementation

- `building_clock_render.h` exposes a caller-owned RGB565 surface and full scene
  draw. `building_clock_render.c` preserves the old viewer's draw order;
  `building_clock_raster.c` supplies clipped opaque rectangles, endpoint-inclusive
  integer lines and outlines. No SDL/ESP-IDF types enter the renderer API.
- `building_clock_art.inc` is the one private artwork implementation, extracted
  from the viewer with unchanged poses, animation timing and layering. Existing
  contact-sheet fixtures exercise those same helpers. There is no sprite-sheet
  conversion or second firmware artwork implementation.
- Linux renders native RGB565 into an SDL-owned software surface. SDL handles
  scaling, controls and PNG/BMP export only. RGB888 -> RGB565 color quantization
  is intentional and is now visible during desktop development.
- The pre-existing 5x7 font was moved unchanged into `components/pixel_font` so
  display and portable renderer share an accurate independent dependency.
- `components/building_clock_app` wires the separate `APP_MODE_BUILDERS` choice.
  `main` only starts the existing direct panel path, starts the app and enables
  the backlight. Air Quality, diagnostics and the particle clock stay separate;
  Kconfig's fallback is Air Quality, the checked-in sdkconfig.defaults selects
  Screen Diagnostics, and local sdkconfig selects the particle clock. None of
  these selections changed. No touch/I2C/sensor initialization is added to Builders.

The firmware uses public ESP-IDF RGB APIs and the Flame Clock's conservative
framebuffer-completion fence. It renders only into the reusable back buffer,
submits that panel-owned pointer without an intermediate image, and waits for
a completion after the post-submit count before recycling the old front.
Full redraw needs no cross-buffer dirty synchronization. The initial complete
frame is submitted before enabling backlight. Existing Flame Clock code is not
refactored or redirected.

The simulation task runs elapsed time in 50 ms quanta, retains microsecond
remainder/backlog, and processes at most 1000 ms per pass. It never waits for
the display. A lower-priority rendering task captures a coherent snapshot under
a mutex, releases it, draws, submits and independently paces presentation.
Default presentation is 50 ms (20 FPS), matching accepted simulation/pose timing;
`CONFIG_BUILDERS_RENDER_PERIOD_MS` may be reduced for profiling without changing
gameplay. Faster submissions can repeat the same simulation instant; metrics
distinguish them. No render interpolation or faster worker behavior is added.

Startup obtains an automatic boot seed or a fixed root through menuconfig.
Replay root/version/attempt/family are logged. Existing system UTC/local timezone
are sampled once per second, including a next-minute DST offset forecast. With
unset time (civil year <2020), an explicitly logged 1984-10-26 14:37 demo runs
continuously until valid system time arrives. Valid time at startup initializes
complete current digits; later corrections use the existing safe retargeting.
No Wi-Fi, SNTP, timezone database or RTC acquisition was added.

For reproducible hardware workloads, `CONFIG_BUILDERS_DEMO_CLOCK` optionally
ignores system time and starts a normally progressing clock at configurable
hour/minute/second on 1984-10-26. This changes test inputs, not simulation speed,
milestones or safety. It is off by default.

### Resource review and serial instrumentation

An initial all-internal context left only about 104442 B of linker DIRAM
headroom before runtime allocation. The unchanged bounce pair alone needs
76800 B. The final adapter therefore allocates the immutable world plus copied
snapshot once in PSRAM (19280 B), keeping hot simulation and ISR/task state in
11872 B internal BSS. This restores linker DIRAM headroom to about 123706 B;
that is not a measured runtime free heap or proof that allocation succeeds.

Two task stacks request 8192 B each, plus FreeRTOS task/mutex overhead. The two
existing panel framebuffers remain 921600 B total and there is no third image.
Renderer loops allocate nothing and keep no persistent per-brick state.
Compiler stack-usage reports are generated for Builders components: render task
336 B, simulation task 112 B, worker drawing 448 B and falling/debris drawing
832 B own frames; nested calls and library/ISR overhead are additional.
Hardware stack high-water values, not these individual frames, decide safety.

Every five seconds, three concise serial lines now report:

- submission FPS and number of distinct simulation instants presented;
- mean/max full raster time, snapshot+mutex time and framebuffer-reuse wait;
- presentation deadline overruns;
- simulation step count/mean time, window/lifetime worst step, current/maximum retained
  backlog, late catch-up passes and errors;
- free/largest internal heap block, free PSRAM, task stack high-water bytes and
  worker/job/load slot use;
- semantic elapsed/clock time, current/target digits, lifecycle phases, falling
  sections, loose debris, completed digits and route failures.

Times are elapsed wall time including preemption/interrupts, not CPU utilization.
FPS counts accepted submissions, not an independently measured optical display
rate. High-water/backlog maxima are labeled lifetime; rendering maxima reset
each log window. Instrumentation has no per-frame serial logging. The extra
window maximum and semantic line are diagnostic additions after `d05ac7b`, not
gameplay changes. The backlog counter is sampled after draining each simulation
pass; it does not measure transient lag during an expensive step.

### Verification and visual evidence

The headless core suite passes 20/20; the viewer suite passes 18/18, including
the new renderer tests. The 32-root/480-case throughput run retains **87/96
(90.6%)** single-digit <=60 s for six plus relief; no simulation code changed.
The renderer passes strict C warnings including conversion/shadow checks, and
ASan/UBSan checks cover raster boundaries and 500 read-only deterministic
construction snapshots.

A preserved pre-extraction executable was used for 120 paired full-scene
captures: five family fixtures x stable/single/three-digit/midnight/animals x
2/12/30/65 seconds, plus twenty angel/devil frames including consecutive
fall/impact/departure poses. All have **zero differing RGB565 pixels**. Original RGB888
captures are compared after conversion to RGB565, not falsely claimed to retain
all 24-bit colors. Line tests cover 2401 slopes/directions against SDL, which
caught and corrected midpoint rounding during extraction.

Complete 100 ms sequences were exported for central-family continuous midnight
(120 s), bridge animals (120 s), angel/devil replacement stories (22 s each),
and a 50 ms single-digit collapse sequence (20 s). Selected frames and consecutive
frames are inspected, not claimed as a viewing of every exported frame. The
native artwork, worker scale, ropes, masonry, crane and calendar layering remain
unchanged. No artistic/gameplay redesign is part of this milestone.

Evidence is repository-local and ignored under `build/builders_integration/`:
`fidelity_compare.log`, `core_tests.log`, `viewer_tests.log`, `throughput.log`,
`sanitizer_render.log`, `sequence_sheet.png` and the sequence directories.
All four firmware modes build: Builders, particle clock, Air Quality and screen
diagnostics. Source formatting, ASCII and diff checks pass. Logs are the
`firmware_*.log` files in the same evidence directory.

The serial device was initially invisible inside the sandbox but accessible
outside it. The isolated profiling build was successfully flashed (verified
flash hashes), and the user confirmed that the display looks excellent. A
separate serial reader captured startup and three five-second metric windows
without changing console/display configuration. The ordinary IDF monitor did
not capture UART output in this environment; its session-owned processes were
stopped, and the standalone reader has exited, releasing the port.

Initial hardware observations (`hardware_runtime.log`, not prolonged qualification):

- 19.9-20.0 submission FPS at the configured 50 ms presentation interval.
- Mean full raster 27.9-28.1 ms; observed maximum 29.377 ms.
- Simulation mean 0.288-1.127 ms; a supply/route burst reached 36.741 ms.
  Snapshot+mutex waiting peaked at 35.463 ms in that window, with one late
  presentation. This is a real remaining scheduling/latency observation, not
  hidden by the otherwise steady frame rate.
- Zero simulation errors/late catch-up passes; retained fractional backlog
  stayed at 31-32 ms, below a simulation quantum.
- Free internal heap 93759 B, largest block 47104 B; PSRAM free 6703048 B.
- Minimum observed free stacks: simulation 4740 B, render 6028 B, startup 1456 B.

These windows cover initial activity/preparation, not the full first rollover,
all families, collapse peaks or midnight. No rendering optimization was made
from this short sample. On-device visual feedback is the user's observation;
the agent inspected the SDL frames, not a camera view of the LCD.

### Build, flash and next measurements

For a normal build, run `idf.py menuconfig`, select Application -> Clock -
Builders, optionally choose a fixed seed, then `idf.py build`. No fullclean or
display-setting changes are required.

This session also keeps an isolated Builders configuration/build at
`build/builders_firmware` (fixed seeds, 50 ms presentation and explicit
profiling clock inputs),
without changing the original local application selection. Once the device is
visible, use the configured build directory explicitly:

```sh
idf.py -B build/builders_firmware -p /dev/ttyACM0 flash monitor
```

Startup framebuffer/bounce/task allocation and initial stack headroom passed.
The December 6 follow-up below extends serial coverage through transitions.
Optical tearing/corruption checks still require observation of the actual LCD.
No presentation pacing, dirty-region or simulation optimization is included in
this diagnostic follow-up. Changes after `d05ac7b` remain uncommitted.

## Extended ESP32 serial profiling (2026-12-06)

This is the pre-optimization measurement checkpoint. The following planning
section reports the implemented optimization; rendering and gameplay are unchanged.
Only firmware diagnostic fields/logs and host capture/summary/route-count tools
were added. The board was running Air Quality when inspected; it was explicitly
reflashed with isolated Builders profiles. Repository app defaults and ordinary
local sdkconfig were not changed. All captures verify the actual boot seed,
family and profile time rather than assuming a filename identifies an image.

### Five-family single-digit runs

Each run captures 100 wall seconds from reset, with 19 complete metric windows
(about 95.9 seconds). The clock starts at 14:37:35, advances naturally through
14:38 and begins the next transition at 14:39. Generator version 6, attempt 0,
six initial workers with normal relief, 50 ms simulation and presentation,
full redraw, MIN HBP 54Hz/16.6 MHz, PSRAM 80 MHz/XIP and 64 KiB/64-byte cache
are unchanged. Measurements include preparation, collapse, recovery, rebuild,
stable activity and the next minute's early construction.

Times below are milliseconds except completion, which is seconds after the
first minute boundary. Parenthesized lower limits are last negative samples;
brackets are first positive samples. Five-second logs do not provide exact
recognition/completion timestamps.

| Family / root seed | Mean raster window range | Max raster | Max simulation quantum | Max snapshot + lock | Recognizable interval | Fully stable interval |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Lower `2827ef2c6643fe98` | 27.19-27.93 | 30.17 | 54.90 | 55.50 | (35.60, 40.65] | (40.65, 45.70] |
| Bridge `44b05394719c3d48` | 26.63-27.72 | 29.96 | 125.56 | 125.49 | (35.60, 40.65] | (40.65, 45.70] |
| Loop `6a09e667f3bcc909` | 26.94-28.27 | 30.95 | 142.73 | 142.55 | (30.50, 35.55] | (35.55, 40.60] |
| Towers `811f470770313572` | 26.57-27.51 | 29.71 | 67.45 | 67.46 | (30.55, 35.60] | (35.60, 40.65] |
| Central `a678d9daf251c133` | 24.86-26.15 | 29.12 | 61.62 | 60.55 | (30.55, 35.60] | (40.65, 45.70] |

Every window reports 19.9-20.0 accepted submissions/s. Late frames total
3/4/6/4/2 respectively: stable average FPS is not hitch-free animation. Buffer
reuse waiting peaks at 15.80 ms across these five captures. All five first
projects finish before the next minute; this tiny fixture set is not a new
32-root throughput benchmark or a universal completion guarantee.

Across those runs internal free heap stays exactly 93759 B (largest block
47104 B), and free PSRAM stays exactly 6702824 B. Minimum free stacks are
4740 B simulation / 5804 B renderer; startup reports 1456 B. Context sizes
remain 11872 B internal plus 19280 B PSRAM scene/world and two 8192 B task
stacks. No third framebuffer, per-frame allocation or per-brick state was added.
No fatal logs, simulation errors or route failures occur in these captures.
Post-drain retained remainder peaks at 48 ms; the longer simulation quantum
costs above still represent real transient lag and snapshot blocking.

### Multi-digit and midnight continuity

Two additional 180-second captures use the central root above, starting at
14:59:35 and 23:59:35. Each advances through three natural minute boundaries
without resetting workers, holding a target or forcing completion.

| Starting clock | Mean raster window range (ms) | Max raster (ms) | Max simulation quantum (ms) | Max snapshot + lock (ms) | Late frames |
| --- | ---: | ---: | ---: | ---: | ---: |
| 14:59:35 | 22.96-25.78 | 27.48 | 56.90 | 57.50 | 4 |
| 23:59:35 | 22.07-25.92 | 27.97 | 49.39 | 49.11 | 2 |

Both retain 19.9-20.0 submissions/s, identical flat free heaps and zero logged
simulation/route errors, fatal errors or late catch-up passes. Minimum free
simulation stack decreases to 4420 B with the heavier workload; renderer free
stack stays at least 5852 B. Normal relief expands the crew to nine workers.
These are observed stack margins, not proof against every future call path.

Neither first multi-digit project is fully complete at the following minute.
This is the existing central-world construction-throughput limitation, not a
renderer-induced clock freeze. Obsolete units are retargeted while unchanged
projects continue. The three-digit fixture is fully stable at 15:01:56 before
starting 15:02. In the midnight fixture, the 00:01:56 sample has one digit still
FINISHING; by 00:02:01 all four earlier digit completions are counted, previous
current time is promoted to 00:01 and the new units collapse is underway.
Five-second sampling cannot resolve the brief interval between these events.
Neither project is reported as an on-time 15:00/00:00 completion.

The seven captures total 833.31 seconds of complete logged windows, with 25
late presentations. They qualify a useful spread of short target workloads,
not long-term on-device reliability or a newly sampled 90% throughput rate.

### Planning bursts, not a raster-only bottleneck

A Linux-only linker wrapper counts calls to the unchanged real route finder
for the same continuous input sequence. Peak query counts per 50 ms quantum:

| Family | Simulation instant | Route queries | Edge-list examinations in that quantum |
| --- | ---: | ---: | ---: |
| Lower | 66.700 s | 60 | 250624 |
| Bridge | 88.800 s | 151 | 574695 |
| Loop | 88.650 s | 150 | 673569 |
| Towers | 5.950 s | 46 | 202400 |
| Central | 67.550 s | 59 | 289212 |

The loop/bridge bursts fall in the same early-clearing window as their largest
hardware simulation/snapshot stalls. This supports a planning-work explanation;
it is not exclusive target-cycle attribution or proof that routing accounts
for every microsecond. Host counts do not estimate ESP32 execution time.

`building_clock_simulation.c:assign_job` evaluates candidate jobs and compares
other workers using repeated route searches. The weighted finder in
`building_clock_runtime_navigation.c:building_clock_find_route` scans the full
edge array for each settled node. Edge examinations count those scans, not
unique edges. Simulation owns the snapshot mutex while stepping, so expensive
planning can stall presentation even though normal rasterization stays below
the 50 ms frame budget.

Recommended next investigation: attribute/reuse repeated dispatch route-cost
queries, then consider a bounded adjacency index preserving existing ID/tie
order. Any cache must respect active temporary connections, traversal flags
and hazards. Reducing snapshot lock coupling could protect presentation but
would not remove expensive simulation work. Do not start with dirty rectangles
or change LCD/cache/timing settings to address this measured planning latency.
No such optimization was implemented at this baseline checkpoint.

Verification: 20/20 core tests and 19/19 viewer/diagnostic CTest entries pass;
the new summary entry runs three host-only fixture tests. Firmware profile
builds and verified flashes pass. New diagnostic C passes strict conversion
and shadow warnings, and changed C passes clang-format/ASCII/diff checks.
The full IDF build retains unused-static-function warnings in the SDK's
FreeRTOS `atomic.h`; no changed project source warnings were found. The prior
480-case throughput/fidelity results are not rerun or relabeled as new results,
because no simulation or renderer code changed.

Evidence is ignored and repository-local under `build/builders_hardware_review`:
`*_single.log`, `central_rollover.log`, `central_midnight.log`,
`all_summary.json`, `routes_*.csv`, `routes_*_peak.txt`,
firmware build/verified-flash logs and test outputs. Host README documents the
capture/summarizer and optional `building_clock_route_profile` target. Serial
profiling cannot detect optical corruption/tearing; no camera capture of the
LCD was available. These minutes of target traces do not replace the earlier
host day/week reliability runs or constitute a 24-hour hardware qualification.

The serial reader has exited and released the port. The device remains on the
last isolated central-seed profiling image: demo date 1984-10-26, boot time
23:59:35, then ordinary continuous minute progression. This is intentionally
not synchronized wall time. The ordinary local sdkconfig still selects the
particle clock. The following section completes the planning-latency follow-up;
rendering optimization remains deferred. Changes remain uncommitted for review.

## Planning latency optimization (2026-12-06)

### Selected implementation and alternatives

The loop fixture's busiest 50 ms quantum (simulation instant 88.650 seconds)
made 150 searches but only 13 distinct requests, including endpoints, traversal
flags and active temporary mask. Across the 100-second run there were 604
queries, versus 168 unique request/quantum combinations. Job dispatch repeatedly
compared the same workers and pickup destinations. Each search also scanned the
entire edge array after every settled node, even when only two edges left it.

Two bounded changes were selected:

- `building_clock_runtime_navigation.c` constructs an adjacency index during
  the existing graph-validation pass. It is local to each query, not stored in
  the immutable world or simulation. Forward/reverse entries retain ascending
  edge IDs; weighted Dijkstra, node selection, predecessor/hop/edge tie rules,
  traversal constraints and error results are unchanged. Only outgoing entries
  are searched. A graph change or temporary-mask change needs no invalidation.
- `building_clock_simulation.c:assign_job` reuses a full primary route for
  consecutive matching destinations. A sixteen-entry local table also reuses
  safe travel durations for nearby-worker comparisons, including failed/unsafe
  comparisons. It exists only during that read-only candidate scan, while
  geometry, hazards and temporary activation cannot change. Eligibility,
  occupancy, release timing, priorities and worker-ID ties are still evaluated
  normally. Saturation falls back to searching, never omitting a candidate.

This deliberately does not cache across assignments or simulation quanta.
A broader cache could remove more of the remaining duplicate queries, but
would need extra state/lifetime and invalidation rules as workers move, hazards
change or temporary connections activate. A permanently stored adjacency index
would add world/replay storage to save a small setup pass. A heap-based search
would add another ordering implementation for a graph of at most 112 nodes.
Neither was needed to achieve the measured reduction, so the existing linear
node selection remains. No planner budget, deferred job decision, task-priority
change, faster worker, rendering optimization or higher animation rate is used.

### Measured ablation and work reduction

Matched loop-root hardware captures use the same 14:37:35 start, 100-second
duration, full redraw and 50 ms presentation as the baseline above:

| Implementation | Worst simulation quantum (ms) | Worst snapshot + lock (ms) | Late presentations |
| --- | ---: | ---: | ---: |
| Original | 142.725 | 142.548 | 6 |
| Adjacency only | 55.131 | 55.496 | 1 |
| Adjacency + local dispatch reuse | 25.684 | 25.405 | 1 |

The combined loop maximum falls 82.0%. The primary hotspot drops from 150 to
68 searches, from 6819 to 2962 settled nodes, and from 673569 full-list edge
examinations to 6138 outgoing-entry examinations. Whole-run queries fall
604 -> 329. The new edge counter excludes the separate one-pass validation/
index construction; it must not be interpreted as a 99% execution-time saving.
Host CPU maxima include wrapper/unique-count instrumentation and are not used
as target timing predictions.

The bridge hotspot likewise drops from 151 to 58 searches. Further hardware
comparisons use the same five roots, profile times and durations as the baseline.
Exact completion intervals can shift by a 50 ms sample because rendering and
simulation phase alignment is not fixed; semantic input timings do not change.

All seven matched hardware repeats are complete. Single-digit captures last
100 wall seconds; three-digit/midnight captures last 180 seconds, retaining the
natural unfinished-minute updates. The baseline image/logs are from the prior
measurement pass, not an assumed host-to-target extrapolation.

| Workload | Worst simulation quantum before -> after (ms) | Worst snapshot + lock before -> after (ms) | Late presentations before -> after |
| --- | ---: | ---: | ---: |
| Lower single | 54.896 -> 10.687 | 55.496 -> 10.568 | 3 -> 0 |
| Bridge single | 125.557 -> 19.596 | 125.493 -> 19.309 | 4 -> 0 |
| Loop single | 142.725 -> 25.684 | 142.548 -> 25.405 | 6 -> 1 |
| Towers single | 67.445 -> 15.894 | 67.457 -> 15.635 | 4 -> 0 |
| Central single | 61.620 -> 8.731 | 60.545 -> 7.446 | 2 -> 0 |
| Central 14:59 -> 15:00 | 56.902 -> 14.377 | 57.496 -> 14.158 | 4 -> 0 |
| Central 23:59 -> 00:00 | 49.391 -> 12.175 | 49.112 -> 11.892 | 2 -> 0 |

The seven optimized captures contain 833.31 seconds of complete metric windows.
Their combined late count falls 25 -> 1; worst step falls 82.0%. Submission FPS
stays 19.9-20.0. Full-raster window means remain 21.98-28.19 ms (maximum raster
30.307 ms), rather than being optimized in this change. One late presentation
remains: reduced stalls are not a promise of perfect deadlines or optical FPS.
These are observed maxima for matched fixtures, not a proof of worst-case
timing across all possible seeds, activity histories or external interrupts.

There are no logged simulation/route errors, fatal errors or late catch-up
passes. Heavier projects still miss their first minute where they did before;
targets continue advancing and later construction completes normally. The
optimization does not accelerate traversal/actions, improve construction's
simulated-time throughput, force milestones or conceal the central-world
logistics limitation. Full redraw, 50 ms presentation/simulation, task settings,
LCD/buffering/cache/PSRAM settings and all other application modes are untouched.

### Memory and correctness

The adjacency index is 992 bytes of fixed query-local scratch. Compiler target
stack frames for `building_clock_find_route` change 1200 -> 2192 bytes; dispatch
changes 1200 -> 1328 bytes. The local comparison table itself is 132 bytes;
compiler slot reuse makes the dispatch frame increase 128 bytes. These own-frame
measurements do not replace nested-call hardware high-water measurements.
There is no persistent cache, heap allocation, model/world/snapshot size change
or task-stack-size increase. Existing internal/PSRAM ownership is unchanged.
Measured loop free-stack headroom changes 4740 -> 3620 bytes, spending 1120
bytes of the existing 8192-byte stack. Across all optimized fixtures the lowest
free stacks are 3428 bytes simulation and 5804 bytes renderer; startup still
reports 1456 bytes. No extra task-stack allocation was made. Internal free heap
stays 93759 bytes and free PSRAM 6702824 bytes throughout every matched capture.
Firmware context storage remains 11872 bytes internal plus 19280 bytes PSRAM.

Verification performed:

- 20 core and 19 viewer/diagnostic CTest entries pass.
- 18432 fixed route queries recorded against the original implementation retain
  semantic hash `e69259cb1c617e1f` (status, costs, nodes, edges and settled-node
  counts; no padding or implementation-specific edge-examination counts).
  Fixtures include directed/parallel/equal-cost edges, machinery/load flags,
  temporary activation combinations and full node/edge capacities.
- Focused tests cover maximum reverse adjacency, invalid graphs, changed graph
  contents between queries, dispatch-cache saturation and removed hazards.
- ASan/UBSan navigation and worker tests pass. LeakSanitizer cannot complete
  inside the sandbox's ptrace layer; the same binaries pass outside it with
  leak detection enabled. No sanitizer suppression was added to project code.
- Preserved baseline/new SDL runs compare 1068 native RGB565-derived frames
  with zero differing pixels: five 100-second single-digit sequences, two
  180-second multi-digit/midnight sequences at 1-second sampling, plus 201
  consecutive 50 ms frames around the loop planning hotspot.
- The complete 32-root/480-case throughput output is byte-identical to the
  preserved integration result, including 87/96 (90.6%) single-digit <=60 s
  with six plus relief. The minute-ahead benchmark is also rerun; these are
  gameplay-throughput checks, not CPU-latency measurements.
- Separate old/new headless binaries each run five families for 24 continuous
  hours with replay and ownership/recovery invariants. All 136 non-CPU hourly,
  result, distribution, drain and size summary lines match exactly. This
  harness uses immediate minute inputs, not the forecast-controller day test;
  its 6029/6475 single-digit-minute result is not the separate 6031/6475 figure
  in the historical prepared-clock experiment. No state was reset at rollover.

Evidence is repository-local and ignored under `build/builders_planning`:
baseline executable/source copies, before/after profile logs, route-count CSVs,
`visual_comparison.log`, `core_tests.log`, `viewer_tests.log`,
`sanitizers_verified.log`, `throughput.log`, `preparation_benchmark.log`, and
matched `continuous_semantics.txt` files. Rendering/display settings are unchanged.
`matched_summary.json` contains before/after metrics and sampled timelines for
all seven fixtures. Strict changed-C compilation (including conversion/shadow
warnings), clang-format, ASCII and diff checks pass. The final Builders firmware
build/flash succeeds; full builds still report the SDK `atomic.h` unused-static
warnings noted above, with no changed-source warnings found.

At this planning checkpoint the serial reader exited and released the port.
The device retained the optimized central-root midnight profile (boot demo time
23:59:35, then continuous minutes), not synchronized wall time. The planning
changes were subsequently committed as `0720cc8`; the current rendering review
above remains uncommitted
on `buildclock`; the ordinary local sdkconfig still selects the particle clock.
Planning optimization is complete for this milestone. Renderer optimization,
higher animation frequency and broader on-device long-run qualification remain
separate work, not silently started here.

## Minute-ahead preparation and real-time scheduling (2026-12-02)

### Implemented behavior

The new portable `building_clock_clock` controller owns UTC/local-calendar
progression, not an RTC/network driver. It accepts signed 64-bit Unix milliseconds
and an explicit zone offset, forecasts the next civil minute from second 40,
and supplies the real target only at its boundary. Gregorian dates 1..9999,
weekday, leap days, month/year rollover, backward/forward corrections and a
caller-supplied future DST offset event are supported. Offsets are whole-minute
seconds within +/-18 hours; leap seconds are not modeled. No timezone database
or libc clock dependence was added to the simulation.

Stable digits can use their incoming plan for future kit delivery while the
outgoing masonry and actual target remain unchanged. Actual kit jobs, routes,
staging positions and the existing crane/manual cost choice are reused. The
same eight-slot load pool provides backpressure. Unfinished digits keep working
on their current plan until their evacuation window; there is no second full
future plan per unfinished digit and no forced completion.

Two nearby idle ground workers are reserved **before** dispatching couriers,
walk through actual routes to lower/right access positions, then watch the
impending work. Roof workers are not dragged down against the supply stream to
fill this allowance, and active construction is not preempted for positioning.
Optional upkeep yields. Experiments limiting advance supply to three kits
deferred necessary trips and regressed continuous central-world construction;
that restriction was rejected. The final policy stages available appropriate
kits within the normal pool while retaining the local clearing crew.

Once per second the scheduler evaluates actual retreat durations plus existing
margin/contention/stagger allowances. Changed-digit hazards and evacuation start
when this lead plus one check interval reaches the boundary. Only affected
projects pause; other construction continues. Existing falls are not frozen.
The normal safe lifecycle starts at rollover, so newly collapsing masonry
cannot begin early and cannot pass through workers if clearance runs late.
Traversal speeds, build actions and reconstruction milestone minima are unchanged.

Small phase corrections (up to two seconds inside the same civil minute) adjust
the boundary without cancelling deliveries. Larger/offset changes cancel the
forecast and safely retarget current physical work, without replaying missed
minutes or changing simulation elapsed time. Obsolete manual kit deliveries
finish at supported caches as reusable, counted unclaimed LANDED stock; real
rubble recovery continues. Safe cancelled travellers finish their current edge
before releasing ownership. Existing crane abort/offload behavior is retained.
Partial masonry survives interruption. Tests now distinguish unused resources
from legitimate unowned cache stock instead of requiring that material vanish.

### Measured throughput: matched isolated transitions

`building_clock_clock_tests --benchmark` uses the established 32-root roster plus
five fixed family fixtures (the loop fixture repeats one roster root). Each mode
has 111 single-digit cases, 37 `14:59 -> 15:00` and 37 midnight cases: 370 runs
total. Both modes start at second 40, run the same 20-second preceding window,
then hold the actual target to isolate one transition. Preparation is disabled
only in the control. Times below are after rollover, in seconds.
Recognition means all changed digits reach at least lifecycle RECOGNIZABLE;
full completion means the entire clock is STABLE, including finishing/retrieval.

| Family | Single cases | Mean recognizable, off -> on | Mean stable, off -> on | Stable <=60 s, off -> on |
| --- | ---: | ---: | ---: | ---: |
| Lower route | 15 | 40.3 -> 35.3 | 50.4 -> 45.0 | 15 -> 15 |
| Split/bridge | 15 | 40.6 -> 34.9 | 51.9 -> 45.7 | 15 -> 15 |
| Asymmetric loop | 30 | 37.7 -> 34.0 | 48.3 -> 45.6 | 30 -> 29 |
| Two towers | 27 | 38.7 -> 34.8 | 49.3 -> 45.8 | 26 -> 25 |
| Central machinery | 24 | 42.5 -> 34.0 | 54.7 -> 46.2 | 14 -> 20 |

Combined single-digit completion improves **100/111 (90.1%) -> 104/111 (93.7%)**;
weighted mean recognition 39.7 -> 34.5 s, stable 50.7 -> 45.7 s. Central p90
stable improves 62.8 -> 60.45 s; its worst prepared case is still 60.65 s.
Not every seed/tail improves: loop/tower cases lose one <=60 s success each.
The separate original immediate-input 32-root/three-crew benchmark remains
87/96 (90.6%) for six plus relief; it has no preceding quiet window and is not
the same population as the matched benchmark.

Three-digit weighted means: recognition 70.2 -> 60.7 s, stable 96.1 -> 90.3 s.
Midnight: recognition 112.4 -> 108.5 s, stable 141.0 -> 135.5 s. Multi-digit
rollovers remain unfinished at subsequent boundaries; no result was forced
under a minute and manual delivery remains fully available.

### Uninterrupted operation and explicit tradeoffs

Final on/off runs each retain live state for 24 hours per family, starting at
2026-12-31 23:58, with calendar/year rollover, construction, machinery, incidental
activities and accidents enabled. Each simulation is independently replayed;
20x50 ms calls compare byte-for-byte to 1x1000 ms calls every second. Counts,
owners, cargo and complete rubble conservation are checked throughout, and an
unchanged project may not stall over five minutes. No reset or commissioning
shortcut is used. Values are whole-clock stability during single-digit minutes,
including existing unfinished projects, sampled once per second.

| Fixed fixture | Stable <=60 s, off -> on (/1295) | Recognizable <=60 s, off -> on (/1295) |
| --- | ---: | ---: |
| Lower route | 1292 -> 1237 | 1295 -> 1295 |
| Split/bridge | 1243 -> 1280 | 1294 -> 1295 |
| Asymmetric loop | 1268 -> 1292 | 1295 -> 1295 |
| Two towers | 1293 -> 1295 | 1295 -> 1295 |
| Central machinery | 881 -> 927 | 1205 -> 1262 |

Aggregate stable improves **5977/6475 (92.3%) -> 6031/6475 (93.1%)**; recognizable
6384/6475 (98.6%) -> 6442/6475 (99.5%). The lower-route fixture regresses from
99.8% to 95.5%, despite improved isolated mean times. This is a real crew/travel
tradeoff, not hidden by the aggregate. Central improves 68.0% -> 71.6% stable
and 93.1% -> 97.5% recognizable, but is still below the per-world 90% ambition.
Its constrained access/serial support and supply work remain bottlenecks; this
milestone does not claim a universal timing guarantee or solve them with speeds.

Final fixed-target diagnostic drains (excluded from day statistics) take 38-54 s
with preparation on. All five end with no live jobs, active transports,
temporary structures, bay/outlet/trolley cargo or unclaimed kits; recovered
equals created rubble, and no route failures/capacity delays occur. Unclaimed
cache stock is allowed and ownership-checked in interruption tests, not silently
deleted to satisfy a zero-slot assertion. Logs are under ignored
`build/scheduling/qualified_on_final.log`, `qualified_off_final.log` and
`timing_accepted.log`. These replace exploratory policy logs, not the historical
qualification measurements in later sections.

### Simulator, visual evidence and resources

Continuous mode now starts at complete 14:37:00 and advances date/time naturally.
`--clock-start YYYY-MM-DDTHH:MM:SS` selects a deterministic continuous run;
`--no-preparation` supplies a matched control. `--live-clock` uses host UTC and
its configured zone at 1x, including its next-minute DST offset. These sources
are explicitly separate from the portable engine. No firmware RTC/network,
application-mode or renderer integration is included.

Native frame sequences were captured across all five topology fixtures, including
single-digit, three-digit and midnight transitions. Selected native frames and
consecutive boundary frames were inspected. Materials travel before rollover
while old masonry remains intact; ground crew are already near the rubble front,
and date/year changes at the actual boundary while old digits may still stand
briefly for safety. Rope builders remain individually legible. Central still
shows long ladder travel and some late upper work; bridge midnight remains a
long multi-project rebuild rather than an artificial finished clock.
Sequences/video evidence are under `build/scheduling/{central_sequence,
bridge_midnight,rollover_sequence,lower_sequence,towers_sequence}`.

Measured host and Xtensa sizes: world 7688 B (unchanged), worker 312 B (unchanged),
simulation 11736 B (+40), state 10792 B (+32), snapshot 11592 B (+32), clock
controller 40 B. World + simulation + snapshot + controller = **31056 B**, an
increase of 112 B. The forecast record is 24 B; alignment accounts for some of
the aggregate growth. There are no extra entity capacities, heap allocations,
per-brick state or per-frame path searches for a renderer. Real retreat checks
are bounded and run at one-second intervals only in the preparation window;
clock conversion/stepping is integer-only. Target execution/render cost still
needs hardware profiling, not extrapolation from host timings.

The 20 core and 17 viewer tests, strict portable C compilation, sanitizer clock
tests, formatting/ASCII/diff checks and ESP-IDF build pass. Nothing flashed.
Clock tests include leap/century dates, negative epochs, invalid ranges, exact
fractional boundaries, DST forward/backward events, unfinished retargeting,
in-flight correction without moving workers/kits, evacuation during real rope
work, bounded elapsed-time remainder and repeated deterministic cleanup.

## Complete debris recovery (2026-12-02, committed in a5f378b)

### Solution and visible behavior

The failure was geometric, not a lost-job problem: bridge seed
`0x44b05394719c3d48` has a trolley at y=354 while every bay service node is
at y=372. No flat trolley route reaches any bay. Previously this left 7658
sacks after the day/drain, with a peak of 6878 at one bay.

Each existing below-platform bay now contains a small gravity gate above a
collection hopper, entirely inside its generated rectangle. Workers still bag
and physically carry each collapsed section to that bay. A real queued sack
enters the gate, pauses for 600 ms, drops under integer quadratic gravity for
600 ms, and is credited only on arrival in the bottom collection hopper.
The aggregate recovered-supply ledger is the existing depot loose-masonry
quantity; this is local collection, not an invented path to a remote depot.
Reclaimed stock remains counted and is not deleted or automatically converted
into construction kits.

Unserved bays start discharging immediately. Flat trolley access is cached
once using the existing collection rule. Served bays retain their trolley
operation and use the outlet only above eight queued sacks or after a 60-second
grace period. Active trolley collection takes priority. Queue age resets only
when empty, so never-ending construction cannot keep postponing recovery.
The outlets need no worker, path search, load slot, RNG or reservation and are
independent of minute rollover. No generator/geometry/navigation change,
construction speed increase, crew expansion or clock reset was needed.

Captured a complete native-resolution, 100 ms/frame bridge single-digit
sequence: `build/recovery/bridge_transition.mp4`, with a short close-up
`build/recovery/bay_recovery.gif` and consecutive-frame sheet
`build/recovery/recovery_frames.png`. Inspection covered native full frames at
10, 15 and 22 seconds and consecutive outlet frames around the handoff. Bags
move from worker to tray, through the
opening gate, and into the bottom hopper; no remote steering/teleporting cargo.
Outlets are deliberately tiny relative to workers/digits. Trolleys still carry
real loads in served worlds. The pile display is bounded (two visible waiting
sacks); the inventory count is not capped to the drawing.

### Verification and continuous results

All five prior qualification seeds ran another uninterrupted 24 hours, with
natural minute inputs, ordinary machinery/incidental activity/accidents and
replacement, full replay and 50/1000 ms chunking comparisons. Conservation is
checked every second: created = live debris + waiting stock + outlet cargo +
trolley cargo + recovered. No owner/reference/reservation failure, rejected
minute, evacuation failure, capacity delay or five-minute unchanged-project
stall occurred. No simulation reset, stock deletion or forced completion was
used. The separate final fixed-target drain now requires *all* recovery cargo
to empty, not merely construction slots.

| Family | Single-digit stable <=60 s, before -> after (/1295) | Recovered / created at day cutoff | Via bay outlets | Peak stock per bay | Final drain |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lower route | 1293 -> 1294 | 7524 / 7524 | 927 | 11 | 53 s |
| Split/bridge | 1249 -> 1249 | 7655 / 7655 | 7655 | 3 | 44 s |
| Asymmetric loop | 1275 -> 1274 | 7643 / 7643 | 551 | 8 | 45 s |
| Two towers | 1294 -> 1293 | 7596 / 7596 | 1232 | 11 | 47 s |
| Central machinery | 869 -> 881 | 7009 / 7009 | 225 | 7 | 57 s |

All bay/outlet/trolley cargo is zero at the day cutoffs and after final drains;
the last target still produces additional correctly recovered rubble during
the drain. Aggregate continuous single-digit completion is now 5991/6475
(92.5%), versus 5980/6475 (92.4%). The central world's 68.0% remains a known
construction-logistics outlier, not a recovery backlog. Minor timing/accident
differences in trolley-served worlds are expected because background work has
changed; this is a gameplay correction, not a byte-identical old/new simulation.

A separate bridge run continued for seven uninterrupted days (10080 minute
inputs), including repeated midnights and unfinished rollovers. It recovered
53622/53622 created sacks at the measurement cutoff, all through bay outlets,
with zero pending cargo and a maximum of three queued sacks at any bay. After
the final 44-second fixed-target drain all cargo was again empty. It completed
8780/9071 single-digit windows within a minute (96.8%), 1008 animal stories and
148 deaths/replacements, with zero route failures, capacity delays or detected
ownership/replay/invariant failures. The peak queue did not grow with time.

The separate established 32-root benchmark retains **87/96 (90.6%)** with six
plus relief, and 92/96 with fixed nine. All 480 cases finish; traversal speeds
and construction action durations are unchanged.

Focused site tests drain all 128 bays in 32 accepted worlds, ten outside trolley
reach, with exact conservation and 50/1000 ms replay. They also cover an outlet
already loaded at rollover, trolley grace expiry without available dispatch,
inventory beyond 65535, UINT32_MAX backpressure (including already travelling
sacks), and a genuinely full bay retaining a real worker's carried debris/job.
The previous solo-worker trolley recall test now supplies fresh cargo after
its long rebuild: assuming old stock survives indefinitely is no longer valid.

### Resources, checks and remaining limits

Four six-byte outlet records add 24 B. Nine four-kind inventories widened from
uint16_t to uint32_t add 72 B. Context/snapshot each grow 104 B including the
new outlet-delivery metric and alignment: context 11696 B, state 10760 B,
snapshot 11560 B. World 7688 B, worker 312 B and all entity capacities are
unchanged. World + context + snapshot = 30944 B (+208 B). No allocation or
per-sack physics objects were introduced. Processing is four bounded outlet
updates per 50 ms quantum; no new runtime graph search. Mean host primary-step
CPU was 3.9-5.3 us in the day runs, with p95 below 5 us (same host methodology
as the earlier review); these are not ESP32 CPU measurements.

All 19 core and 13 viewer tests, strict portable C compilation, formatting,
ASCII/diff checks, sanitizer site/five-family one-hour replay tests and full
ESP-IDF build pass. Nothing flashed. Evidence/logs are ignored under
`build/recovery/`; no build output is part of the change.

Inventory is finite: UINT32_MAX recovered stock deliberately blocks incoming
cargo rather than silently dropping it. No downstream reuse/export system is
implemented here. Generator reach probabilities, central-world construction
logistics and final ESP32 renderer/integration remain separate tasks.

## Continuous operation and ESP32 readiness (2026-11-30, historical baseline)

### Qualification method

`building_clock_continuous_tests` starts at stable 23:58 and supplies the next
minute every 60 simulated seconds. It never resets the world/simulation between
minutes. Each world below ran 24 hours before and after optimization, each with
an independent replay. Final primary stepping is 20x50 ms per second, replay
is 1x1000 ms; complete contexts must agree every second and at each time input.
This is 120 primary world-hours per version, plus matching replays, with 1440
minute inputs per world including midnight and unfinished rollovers.

Every second checks scene validity, exact slot counts, section/job/worker
ownership, carried/suspended loads, crane ownership, edge/node reservations
and evacuation failures. A digit held at the same target cannot remain unfinished
for over five minutes. Rapidly superseded minute digits count as throughput
misses, not automatically as deadlocks. A separate final fixed-target drain
(44-60 seconds) checks eventual cleanup without resets or forced completion;
it is excluded from continuous throughput figures. Stored sacks are NOT erased.

No simulation deadlock, stale owner, slot leak, rejected minute input,
evacuation failure or replay mismatch was detected. The five final days include
217 deaths and 217 physical replacements, 716/717 completed animal stories
(one active at the cutoff), 579 crane trips and 761 delivered kits. Existing
crane/trolley machinery remains reusable; parked lifts/rides are not implemented.

### Throughput and game-time bottlenecks

These are WHOLE-clock stability results during single-digit input intervals,
including work left from previous minutes. There are 1295 observed single-digit
windows per world; the first stable minute and final unobserved input are
excluded. First completion is sampled at one-second resolution. P90 >60 means
censored by the next minute, not an invented late completion time.

| Family / seed | Stable within 60 s | Rate | P50 | P90 |
| --- | ---: | ---: | ---: | ---: |
| Lower route `2827ef2c6643fe98` | 1293/1295 | 99.8% | 49 s | 55 s |
| Split/bridge `44b05394719c3d48` | 1249/1295 | 96.4% | 44 s | 52 s |
| Loop `6a09e667f3bcc909` | 1275/1295 | 98.5% | 45 s | 52 s |
| Two towers `811f470770313572` | 1294/1295 | 99.9% | 44 s | 48 s |
| Central machinery `a678d9daf251c133` | 869/1295 | 67.1% | 58 s | >60 s |
| Combined | 5980/6475 | 92.4% | - | - |

Do not hide the central-world outlier behind the aggregate. Fresh read-only
traces for its isolated 7->8 transition show 66.9 s: foundation supply at
28.45 s, first foundation brick at 45.10 s, foundation secured at 47.15 s,
top secured at 64.45 s and stable at 66.90 s. Worker 4 spends 18.85 s travelling,
11.30 s in rope travel and 10.90 s waiting for a rope lane. Worker 5 spends
47.25 s without a pending job. Supply/access journeys, work-front contention
and dependencies limit useful parallel work, rather than a resource leak.
No wider logistics redesign or worker-speed change was made to improve scores.

The established separate 32-root benchmark is unchanged before/after:
87/96 (90.6%) within 60 seconds with six plus relief; fixed nine is 92/96.
All 480 benchmark cases finish without timeouts. Those independent cases reset
between trials and do not replace the uninterrupted qualification above.

### Measured CPU hotspot and optimization

An `-O2 -g -pg` host profile of twelve central-world hours found 2,125,444
route queries, consuming 80.9% of sampled CPU. Of these, 1,833,306 came from
`ensure_digit_temporary_access`, repeatedly checking identical permanent access.
Two per-digit booleans now cache whether that assessment was checked/sufficient,
invalidated on a new incoming plan. These queries exclude temporary/machinery
edges and ignore reservations, so their result depends only on immutable
geometry and that plan. Negative results still execute the existing temporary
structure logic. No evacuation, occupancy or safety work is skipped.

Matched profiling drops to 299,874 route queries (85.9% fewer); total sampled
time falls from about 21.2 to 2.7 seconds. Remaining routing is still the largest
sampled cost. This is not a change to game speed, action lengths or cadence.

The following times measure only the primary simulation call, not replay,
invariant checks or rendering. Each row has 1,728,000 50 ms samples. Host:
AMD Ryzen 9 5900X, GCC `-O2`, assertions enabled, `clock()` overhead included.

| Family | Mean before | Mean after | Maximum after |
| --- | ---: | ---: | ---: |
| Lower route | 12.018 us | 4.452 us | 1631 us |
| Split/bridge | 19.731 us | 3.924 us | 1879 us |
| Loop | 18.698 us | 4.474 us | 1973 us |
| Towers | 18.414 us | 5.792 us | 2966 us |
| Central | 28.451 us | 3.938 us | 1642 us |

At least 95% of optimized calls fall in the 0-5 us bin; route/assignment bursts
remain. Host measurements are not worst-case bounds or ESP32 deadline promises.
All before/after behavioral summaries match: completion timing, utilization
and every recorded counter. All 1083 late-run SDL PNG captures are identical.

### Memory, limits and unresolved risks

The cache fits existing padding. Host/Xtensa sizes remain: world 7688 B,
context 11592 B (including state 10664 B), snapshot 11456 B, worker 312 B.
One world + context + snapshot is 30,736 B before renderer/stacks/buffers;
do not double-count the contained state or place this aggregate on a small
task stack. No production heap allocation or per-brick/particle state was added.

Observed natural-day peaks: workers 9/9, jobs 31/48, loads 8/8, loose debris
23/32, falling sections 15/20, nav nodes 95/112 and edges 101/192. These worlds
used ropes, not temporary structures (0/8); existing tests cover the broader
mechanisms. No capacity delay occurred. The full load pool is real supply
pressure, not automatic justification to increase it.

Xtensa `-O2 -fstack-usage` reports 1200 B own frames for route finding and job
assignment, which can nest. This is not a task stack high-water measurement.
Target CPU, rendering cost and interaction with RGB/PSRAM still need hardware
profiling after application integration; no cycle-rate scaling was assumed.
Only 50 ms versus 1000 ms stepping was qualified here, not arbitrary render
deltas. Keep a fixed simulation cadence separate from LVGL refresh, and retain
any `unconsumed_ms` returned by the bounded step API when integrating time.

The split/bridge trolley is at x=206..286, y=354; all debris service points
are at y=372, x=86,170,312,397. It cannot service those bays. This world recovers
no sacks and retains 7658 stored sacks after the drain, with a per-bay peak of
6878 during the day. These are counted inventory, not leaked load/job slots or
heap growth. Existing uint16 saturation guards prevent wraparound, but eventual
saturation and incomplete visible recovery remain limitations. A manual relay
or a recovery-capable generated route is needed; stock deletion or new
transport behavior was not smuggled into this review. Other worlds empty their
stored sacks. The loop has no natural off-duty accident opportunity in its day;
the other four exercise all 217 deaths/replacements. Frequency is opportunity-
dependent, not a promise of one incident every fifteen minutes.

### Visual review, test correction and reproduction

`--sequence-start-ms` advances the actual viewer without rendering the warm-up,
then captures a short late window. Inspected ordered native-size 500 ms frames
across complete three-minute sequences: loop/central through midnight after
9 h 21 min 30 s, and split/bridge after 23 h 15 min. Rebuilds keep progressing,
the central world visibly falls behind, and bridge sacks remain at real bays.
Some clearing/roof crowding persists. Default rendering is unchanged.

The optimized build exposed an old host-test defect: `memcmp` compared a
statistics struct returned by value, including two unspecified trailing padding
bytes (offsets 30/31 of 32). Every field matched. The test now compares all its
fields explicitly. Full simulation replay remains byte-compared.

Verification: 19/19 core tests, 13/13 viewer tests, five one-hour replay worlds
under ASan/UBSan (leak detection disabled), strict portable-core host/Xtensa
compilation, formatting/ASCII/diff checks and ESP-IDF build pass. The clean
firmware build has existing FreeRTOS-header unused-function warnings, not new
Builders warnings. Nothing was flashed or changed in display/dependency config.

Ignored artifacts are under `build/continuous/`: `final_world*.log` before,
`after_world*.log`, `throughput32*.log`, `gprof*.txt`, `stack_frames.txt`,
`late_sequences.png`, `midnight.mp4`, `central.mp4`, the three PNG directories
and their before/after checksum logs. No generated artifacts are tracked.

```sh
cmake -S components/building_clock/test -B build/building_clock_tests \
  -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_C_FLAGS_DEBUG=-O2 -g'
cmake --build build/building_clock_tests -j
build/building_clock_tests/building_clock_continuous_tests \
  --minutes 1440 --replay --profile-quanta
build/building_clock_tests/building_clock_throughput_tests 32
ctest --test-dir build/building_clock_tests --output-on-failure
```

`--world 0..4` selects a table row. Normal CTest runs ten minutes per world;
day-long qualification is explicit. Renderer/app wiring, live calendar,
minute-ahead scheduling and transport redesign remain deferred. Changes are
uncommitted for review.

## Worker accidents and afterlife: current evaluation

One off-duty, free-handed worker may lose their footing on an actual elevated
platform. A 450 ms reaction precedes the accelerating fall. At the exact impact
timestamp the normal worker disappears and sixteen red pixels erupt upward and
outward. A white winged angel or red horned devil then leaves the screen. Both
are opaque, with animated limbs/accessories; the angel retains a cap/face, and
the devil carries a pitchfork and pointed tail. A physically separate replacement
enters from off-screen, lands at a real safe platform endpoint, and navigates
back to a generated station or accepts construction work when recalled.

Angel artwork selected on 2026-11-29: C from the eight-column full-wing sheet,
with solid dove-like wings, a short white robe and a raised halo. This replaces
the earlier B feather-fan wings, whose gaps looked shredded. All angels now
share the hard-hat silhouette, regardless of the departed worker's cap; living
crew retain both designs. The actual drawing matches C pixel-for-pixel across
all six wing frames and both source-worker appearances. Departure timing and
simulation state are unchanged; all eleven viewer tests pass. Future angel
contact sheets show only the hard-hat row at native size and 4x.

Demon artwork selected on 2026-11-29: winged little-imp B2 with T1's gentle
hooked tail. The fixed tail silhouette rotates at its base using integer angle
tables instead of changing its segment lengths. Cream horns/pitchfork, yellow
eyes and dark-red bat wings match the selected sheet. All twelve tail poses
match the B2/T1 study pixel-for-pixel; all eleven viewer tests pass. No persistent
state, accident timing or simulation behavior changed.

The normal mean interval is 15 simulated minutes with +/-20% variation after
the previous incident finishes. Busy sites and unsafe/no-fall layouts postpone
starts. A private root-derived random stream isolates fate/timing from worker,
construction and animal randomness. Useful work before the fall cancels the
incident; an already falling worker and its replacement/departure continue
safely through new minutes. No worker carrying cargo, on a rope, operating
equipment or assigned active work can be selected.

### Visual inspection

Exported and inspected complete ordered SDL frame sequences at 480x480, with
50 ms consecutive impact/flight frames for both fates and 100 ms sequences
across all five topology families. The splash was initially too thin at native
size; most pixels are now 2x2, with four finer pixels and a brief 7x2 impact
accent. It reaches 36 world units above the surface for an 18-unit body, then
returns under constant gravity. Spread stays on the real landing platform;
pixels vanish shortly after landing, without secondary physics or stains.

Representative seeds and observations:

- `0x6a09e667f3bcc909` (loop): teeter at 800 ms, fall begins at 1250 ms,
  impact at 1640 ms, replacement joined at 3650 ms. The 60-unit drop has eight
  sampled falling frames. The angel finishes at 7600 ms; the devil at 16450 ms.
- `0xa678d9daf251c133` (central route): a 265-unit fall takes 911 ms and shows
  clear acceleration; the devil exits below the date band. Replacement enters
  from the opposite boundary at 3700 ms, not from the impact point.
- `0x44b05394719c3d48` (split/bridge): an upper-platform fall and long angel
  departure remain legible against black space; replacement arrives at 4400 ms.
- `0x811f470770313572` (two towers) and `0x2827ef2c6643fe98` (lower route):
  different platform heights and entry sides produce distinct staging while
  retaining the same compact effect.
- Loop-world rollover at 1350 ms, after takeoff: the fall and departure continue
  while `14:37 -> 14:38` rebuilds. The newcomer enters safely and joins work.

Earlier evaluation artifacts, then untracked under `build/accidents/`:
`heaven.gif`, `hell.gif`, `impact-sheet.png`, `angel-sheet.png`,
`devil-sheet.png`, `worlds.png`, and the `heaven/`, `hell/`, `central/`,
`bridge/`, `towers/`, `lower/` and `rollover/` PNG sequences. These were
inspected as ordered frames/contact strips, not a real-device performance test.
They were deleted in the requested build cleanup; the tools can regenerate
them. Current continuous-review artifacts are listed above.
Use `--scenario accident --afterlife heaven|hell`, or `A` during quiet play;
see the host README for complete commands.

### Verification, performance and limitations

At the accident checkpoint the core suite passed 18/18 and viewer checks 11/11.
Those tests cover
ballistic apex/acceleration, exact impact, opacity/pixel visibility, real entry,
resource refusal/cleanup, repeated replacement, pre-fall cancellation,
rollover during falling and byte-identical simulation/snapshot replay. ASan and
UBSan pass the accident tests (leak detection disabled). Strict portable-core C compilation,
formatting, ASCII and diff checks pass. The ESP-IDF build succeeds using a
repository-local component-manager cache; no dependency or display settings
were changed, and nothing was flashed.

The deterministic 32-root accident batch covers all five families: 20 complete
deaths/departures/replacements, eleven safely cancelled pre-fall incidents,
and one world with no safe opportunity (`0x02ce5c58e42372d7`). Maximum incident
duration is 16.8 seconds. Three repeated automatic incidents produce three real
replacements. In a forced midnight-during-fall test all digits become stable
after 127.2 seconds with clean section/job references and a contributing
replacement. This is a stress test, not normal scheduling during construction.

The established 32-root construction benchmark was rerun: six plus relief
retains 87/96 single-digit cases stable within 60 seconds (90.6%); fixed nine
retains 92/96. Normal incidents begin no earlier than twelve simulated minutes
and never begin during construction, so this checks unchanged scheduler behavior,
not a claim that forcibly removing workers during every rebuild is free.

Measured sizes agree on the host and the installed Xtensa compiler ABI:

| Record | Committed baseline | With accidents | Added |
| --- | ---: | ---: | ---: |
| Worker | 308 B | 312 B | 4 B |
| Incident record | 0 B | 80 B | 80 B |
| Mutable state | 10544 B | 10664 B | 120 B |
| Simulation context | 11456 B | 11592 B | 136 B |
| Scene snapshot | 11336 B | 11456 B | 120 B |

There is no persistent particle/ghost object state or heap allocation. Ordinary
host measurements were approximately 0.14 us to sample all sixteen particles,
0.003 us for a disabled incident update and 0.66 us per active 50 ms update
(including rare entry route queries/reset copies). Actual SDL software drawing
measured about 3.2 us for splash and 4.7 us for spirit per frame including
present at that earlier artwork checkpoint. These are historical host numbers,
not a current-renderer profile or ESP32 timing guarantees. Xtensa
`-Og` reports 416 bytes for the replacement helper's own stack frame; nested
existing route-finding storage is additional.

Remaining limitations are deliberate: one incident at a time, no forced unsafe
fall in layouts without a suitable real landing, no death during critical work,
and a short boundary hop before ordinary on-site navigation. Supernatural
figures can pass in front of structures; workers cannot. The ESP32 renderer
and live-clock application wiring remain deferred. Hardware cost/appearance
therefore still requires later target profiling and artistic acceptance.

## Selected crew appearance

The viewer mixes the original hard-hat worker on even stable worker IDs with
the red flat-cap worker on odd IDs. Six initial workers therefore have three
of each; relief workers follow the same rule. Clothes, face and cap stay with
the worker through job changes, rope work, evacuation and replay. The flat cap
has a separate tilted drinking pose rather than turning into a hard hat.
Both share the existing action animations; the original mixed-design change
added no simulation RAM. Replacement incarnation now alternates the cap design.
At that checkpoint ten viewer CTests passed, including mixed-design checks in
both directions, across jobs and during drinking. The other four builder
studies remain diagnostic previews, not additional in-game worker types.

## Cat and mouse: current checkpoint and ChatGPT report

The headless simulation stages an independent incidental story: cheese drop,
mouse exploration, cat search, pursuit, immediate eating, flashing growth,
startled reversal, mouse pursuit and both animals leaving the screen. Ordinary
starts vary between 9 and 11 simulated minutes apart. A busy site can postpone
the drop without preempting useful work. Minute changes do not cancel the story.

The cheese is dropped 22 design units from a worker where the real platform
permits, with an opposite-side/clamped fallback. It stays there until eaten.
The mouse starts eating upon arrival; the meal lasts 1200 ms, not until the cat
arrives. A separate cosmetic-derived PCG32 stream and cached permanent
walk/climb routes keep the animals independent of construction. They never own
jobs, materials, equipment or worker navigation reservations. No heap objects,
per-particle state, world copies or general collision system are introduced.

The fleeing animal can leap over its pursuer using bounded integer parabolic
offsets from its actual route. Pairwise clearance checks also pause/backstep
the pursuer at takeoff/landing. These are animal-only rules, not worker
collisions. See the ladder correction below for the tested clearance rules.
Both animals use real outer platform endpoints before their
final gravity-driven off-screen leaps.

Selected artwork is the lean grey/purple adult cat with green eyes and C4-D
face (no cream muzzle), and the original mouse with lavender whiskers. The
cat has a curled tail, low hunting pose, alert/sitting ears and a wide-eyed,
backward-looking frightened pose. The mouse retains its original body and
whisker geometry; experimental redesigns are not used. Both climbing tails
flip vertically when descending. All drawing remains small C pixel shapes,
not runtime-loaded reference PNGs or independently simulated particles.
The other face/mouse/builder designs remain host-only review options.

### Ladder-junction clearance correction

Checkpoint `44629bb` failed on root `0x4d8181ffe8648a59` at 31400 ms in cat
pursuit: mouse route contact `(33,112)`, cat `(33,121)`, neither airborne.
The mouse resumed descending immediately after landing, before the cat had
cleared the entrance. The fix checks for an animal already climbing away on
that same ladder and waits for a 24-unit entrance gap. It does not reserve the
whole ladder or add collision physics.

Continuing the formerly aborted batch exposed two related clearance defects.
Sideways jumps now reach 40 rather than 32 units, giving the existing arc body
clearance; pursuers also respect the final descent of an opposing jump. An
animal may continue onto its next real route while airborne instead of stopping
at a short ladder's waypoint and landing on its pursuer. Final story arrival
still waits for landing. No new persistent state, allocations or special-case
seeds were added. Existing crossing/overlap assertions remain unchanged.

Reproduce the test and inspect the specific world:

```sh
build/building_clock_tests/building_clock_animals_tests 32
build/building_clock_viewer/building_clock_viewer \
    --seed 0x4d8181ffe8648a59 --scenario animals
```

Focused landing tests exercise both chase directions and byte-identical replay.
The original world completes in 81.8 seconds; the SDL story test and ordered
native-size junction captures show a clear sideways pass around the climber.
This is evidence for the tested batch, not a proof for every possible seed.

### Fresh verification and resource measurements

On 2026-11-18, the complete 32-root animal batch passed replay, geometry,
builder-isolation, cancellation, frequency and synthetic overtaking checks.
It covered all five topology families: stories 64.8-123.0 s, mean 80.759 s,
at most 20 route queries, at least 19 ladder-edge traversals. The closest cat
during any tested meal remained 32 design units away. Three complete stories
occurred in the 35-minute frequency fixture. Viewer CTests pass 10/10.
The complete core suite also passes 17/17, including the throughput smoke test.
The clearance correction adds zero persistent bytes and leaves builder state
byte-identical to animals-disabled controls across the animal batch.

Animal-checkpoint host ABI sizes, before worker accidents:

| Record | Before animals | Current | Added |
| --- | ---: | ---: | ---: |
| Mutable state | 10160 B | 10544 B | 384 B |
| Simulation context | 11056 B | 11456 B | 400 B |
| Scene snapshot | 10952 B | 11336 B | 384 B |

Each animal actor is 148 B; story state is 384 B; workers remain 308 B.
The simulation increment includes the private PRNG/alignment. Mixed crew
appearance adds no simulation RAM. These are host ABI figures, not a new
ESP32 stack/CPU profile. Earlier pre-evasion measurements (~0.6 us dormant,
~1.2 us active updates and 5-10 us extra drawing per host frame) are historical,
not measurements of this final checkpoint's avoidance logic.

The last full 32-root construction benchmark remains 87/96 single-digit cases
stable within 60 s (90.6%) with six plus relief; fixed nine achieved 92/96.
It was not rerun after the latest bottle/art refinements. Fresh throughput
CTest smoke coverage passes. No worker speeds, construction action durations,
display settings or construction scheduling policies changed in this checkpoint.

`idf.py build` now succeeds. The initial attempt stopped before compilation
because the component manager tried to fetch into its read-only external Git
cache. The user refreshed that cache and reconfigured from a normal terminal;
the subsequent sandbox build completed successfully. No dependency versions or
display configuration were changed, and nothing was flashed.
Strict host and Xtensa core syntax compilation pass, as do clang-format,
ASCII source and diff checks. Extra-strict conversion checks of the entire
viewer still encounter pre-existing load-drawing warnings; its normal warning-
as-error build passes. Hardware performance for this checkpoint remains
unverified. Sanitizers were not rerun for this checkpoint.

### Visual evidence and reproduction

Ignored `build/cat_mouse/` contains selected-art review GIFs, a mixed-crew PNG,
initial whole-story MP4s and phase/clearance traces. The whole-story movies
precede the latest selected faces and evasive landing refinements; the earlier
cat/mouse contact sheets also precede the descending-tail correction. Do not
treat them as final-current visual proof. Intermediate PNG sequence folders
were removed during the requested build cleanup; the host README documents
how to regenerate current sheets and entire sequences from the same code.
Fresh build/test output is saved as `handoff_*` logs in that directory.
The clearance-fix verification uses `junction_*` logs. Current original-seed
SDL phase/jump output and six ordered junction captures are in
`build/cat_mouse/junction_review/`; `junction.png` is the cropped contact sheet.

## Smoking and bottle breaks

The SDL viewer now samples complete gestures from each worker's existing break
timer rather than looping one raised-hand pose. Smoking has two bent-arm draws,
a five-pixel cigarette with a two-pixel red ember, and two exhalations that each
release three distinct puffs. The puffs rise, drift, expand and darken into the
background. Drinking raises a dark-green bottle with a matching green tip and
blue label, bends the elbow, tips the
head/hard hat backward and draws a short intermittent liquid stream. A windup
and over-the-shoulder release lead into a tumbling gravity arc and impact.
Lowering stays at 250 ms; the full throw now takes 125 ms (75 ms windup,
50 ms release swing), half the lowering duration. The recorded release stays
in sync with the hand/bottle, while flight, impact and fragment timing remain
unchanged.
Normal-size arms gesture independently of the nearby bottle, rather
than stretching to reach its pouring/throwing position. Eight rotation masks
retain a chunky bottle body (20-23 visible pixels in every orientation). Four
separate red liquid pixels travel across the wider bottle-to-mouth gap. On
impact the bottle becomes five green/blue pixels, rolling four to eight units
in the throw direction over 750 ms, then disappearing. There is no explosion
or upward spray. The worker's arm
returns to neutral after release.

Bottle landing is derived read-only from actual platform spans and surfaces.
Throwing near an edge can miss the current platform and hit a lower one. The
descending trajectory uses at most eleven integer bisections per platform to
find its first impact, not frame-by-frame physics or stored collision state.
No fake platform is added if the bottle falls out of the world. Social tea
retains its existing cup/flask animation and does not throw reusable cups.

Normal gestures last four seconds. The existing initial idle delay leaves only
three seconds in a worker's first ambient slot; presentation fits the full
gesture into that slot, rather than starting halfway through the drinking
pose. No scheduling, traversal, construction or break durations changed.
Interruptions immediately discard held break-only props. A released bottle now
finishes independently: previously root `6a09e667f3bcc909` worker 5 started useful
work at 3.0 seconds, hiding its shatter after only one frame. A last-release
record retains the real origin, facing and elapsed timestamp (now 2332 ms in
that first compressed ambient slot, previously 2613 ms), without simulating a
bottle or its fragments. The regression checks the remaining rolling-fragment
frames after work resumes, and a separate fixture checks the full smash.
Such releases do not
own jobs, consume material inventory or obstruct evacuation; reset clears them.

Visual review used consecutive 50 ms, native-size frames in two generated
worlds (`6a09e667f3bcc909` and `f9fd2ded6d5b25c6`) and a four-worker fixture with
both facing directions. The white cigarette, red tip and separated smoke
puffs read more clearly than before. The upturned head/bottle and over-shoulder
throw are distinct; the edge fixture visibly hits the lower girder rather than
snapping back to the original platform. The smoke and bottle remain deliberately
small relative to the established workers, not enlarged UI symbols.

Evidence (generated and ignored) is in `build/break_animations/`:
`breaks_after.gif`, `comparison.mp4`, `gestures_native.png`, and
`stable_default.gif`. Follow-up corrections are in `corrected.gif`,
`corrected_gestures.png`, `corrected/` and `corrected_stable/`, inspected against
the user's root screenshots `building_clock_20261117_225338.png`,
`building_clock_20261117_225341.png`, and `building_clock_20261117_225446.png`.
`before/` and `after/` contain the initial full 480x480 frame sequences;
`stable_default/` and `stable_other/` contain actual quiet-site sequences.
The fixture is a render review, not duplicated simulation behavior.
Latest color/ground-roll evidence is `rolling.gif`, `rolling_stable.gif`,
`ground_roll_frames.png`, `rolling/` and `rolling_stable/`.

Four-worker software-canvas rendering measured about 100 us/frame before,
103 after the initial pass, 102 after the arm corrections and 100 after the
ground-roll fix, including clear, platform
drawing and presentation. This is a host CPU measurement, not ESP32 timing.
Worker memory remains 308 B. Fixed release history adds 144 B globally: simulation
state 10160 B and snapshot 10952 B (previously 10016/10808 B). Smoke is bounded to
six samples and fragments to five samples per active release; no heap objects,
PRNG consumption or particle/physics updates were added. The simulation writes
one release record when the existing drinking gesture crosses its release time;
it makes no scheduling, speed or construction changes.

At the earlier bottle-only checkpoint, all 16 simulation tests and four viewer
tests passed. Focused checks cover both
facing directions, gesture phases, gravity/landing, deterministic frame hashes,
read-only drawing, bounded arm reach, bottle thickness through eight rotations,
travelling drops, visible shattering, cycle repetition, tea distinction and real useful-job
interruption during both breaks, including continued fall/roll after interruption.
Firmware build in the first pass was attempted but stopped
before compilation when the component manager tried to write its read-only
cache outside the repository. Hardware/display configuration is unchanged.

The lower-platform bottle impact is implemented and covered by an explicit
edge fixture. Normal break scheduling does not deliberately choose an edge or
outward throw direction, so this is incidental rather than a guaranteed or
frequency-measured gameplay moment.

The remaining sections record earlier milestones. Their benchmark numbers,
memory sizes and artifact paths are historical, not current verification;
some generated artifacts have since been cleaned up. The checkpoint results
above take precedence.

## Functional crane: earlier visual review

The crane is now cyan-blue (47,148,211) with dark blue shadows, distinct from
terracotta masonry and periwinkle platforms. Its cable is always ladder-yellow,
drawn by one foreground path in every phase, including idle and retraction.
The unloaded hook retracts while roof crew unpack; the same crane can then take
another advantageous delivery. Standalone vertical girders are no longer
generated or drawn. Temporary decks retain horizontal beams and explicit
yellow climbing ladders, not blue vertical rails. The crane mast remains.

Its tower/jib extend
to the derived overhead clearance of the generated working range; this is
functional reach, not merely a decorative boom. A trolley, hook, taut outboard
cable and joined one/two-kit sling show the real state machine. Six bricks on
a paired pallet correspond to two three-brick kit records, not duplicate art
pretending to be cargo.

The loader physically collects stock and brings it to the adjacent control
stance, attaches the sling and operates a pendant. Cargo now lands on a supported
roof skid without reserving a receiving builder or a signalling/waiting pose.
Landing unlocks an ordinary unpack job. Stock can wait while the operator and
crane take other work; a builder later performs the unchanged unpacking action.
Builders then take these actual kits onto their
normal rope jobs. A cancelled airborne pallet returns along separate vertical,
horizontal and lowering legs; later couriers can collect its recovered stock.

Review used consecutive 100/200 ms SDL captures correlated with worker/hoist
traces, including complete single, three-digit, midnight and interrupted runs.
Early inspection exposed three semantic defects that were fixed: holding the
main path's control node, chasing the moving cargo horizontally, and moving an
empty hook before an operator arrived. A later review removed the unnecessary
operator hold through roof unpacking. The receiving hands now meet the cargo;
the hook no longer leads the receiver around the scene. Foreground rigging
expresses an outboard hoist, not a new climbable abstract connection.

Current review evidence is in `build/crane_refinement/`: `retract-contact.png`
shows successive loading, lowering and retracting frames; `scene-contact.png`
follows construction into quiet operation. `single/` is a full 65-second
100 ms sequence on v6 root `f9fd2ded6d5b25c6`. `interrupted/` changes the target
mid-flight at 9 seconds; `rollover/` follows a complete multi-digit rebuild on
root `72db14d36a85161a`. The ordered frames show no red/blue cable-color change,
no parked extended cable after delivery and no standalone vertical girders.
Version-6 seeds intentionally produce different layouts from version 5.

Earlier version-5 visual evidence was in `build/builders_crane/`:

- `crane-single.mp4` versus `manual-single.mp4`: same split/bridge root
  `084160217307451e`, 100 seconds, 100 ms frames. `final-crane-contact.png` and
  `final-landing-contact.png` show loaded lift/traverse/landing and six close
  consecutive landing poses; `final-build-contact.png` follows roof stock into
  actual reconstruction and back to quiet activity.
- `crane-interrupted.mp4`, `final-interruption-contact.png`: target change at
  9 seconds during the loaded traverse, safe return and completed new target.
- `crane-rollover.mp4`, `crane-midnight.mp4`: complete 220/240-second sequences;
  ordered overviews are `final-rollover-contact.png` and
  `final-midnight-contact.png`.
- `final-continuous/` (`a678d9daf251c133`), `final-loop/`
  (`44b05394719c3d48`), `final-towers/` (`02ce5c58e42372d7`) and
  `final-central/` (`7bac433ee14d632b`): 100-second sequences spanning the other
  four topology families. The last two correctly prefer manual transport.
  No topology or generator changes were made just to make the crane busier.

Remaining weaknesses: the long top jib is visually prominent; the deliberate
outboard plane allows the sling to pass in front of intervening girders in the
flat image. A future renderer can strengthen depth cues, not invent navigation
or teleport loads. Receiving a large early delivery still ties up one worker
for preparation/signalling, and some busy-roof scheduling choices regress.
Three/four-digit collapse produces the existing crowded temporary assembly
around retreat nodes. The crane is selective rather than continuously animated;
it is intentionally inactive when manual work wins. Lifts and kit-delivery carts
remain future work. See the throughput report for paired gains and regressions.

## Retained living-site improvement

Quiet periods now have shared maintenance kits, girder sweeping and tightening,
tool sorting, clipboard/chalk beam checks, brief two-person drawing reviews and
occasional tea at real platform locations. Kits are fetched, carried and returned;
an urgent interruption leaves a kit where it was put down. Sweepers clean actual
patches instead of making remote dirt disappear. A colleague can inspect a
separate connection while the kit is occupied, rather than waiting in a crowd.
Drawing reviews reserve two positions 24 units apart; a single folded drawing
passes between reaching hands on a shared timer. Meetings time out cleanly and
both workers disperse. Returning crew use nearby existing graph anchors instead
of commuting back across a whole platform. Walk cycles follow displacement;
tool actions follow their local phase rather than a synchronized global cycle.

The earlier living-site portion did not add machinery. Rope construction, individual-brick collapse,
local rubble and loaded trolley recovery remain functional and unchanged. Quiet
rounds stop when reconstruction starts; they are not competing priority-10 jobs.
The old viewer-fed inspection/hammer queue is removed, so the behavior also runs
in the shared headless simulation without a viewer.

### Visual review evidence

Artifacts are repository-local and untracked in `build/builders_living_site/`:

- `before.mp4` and `living-site.mp4`: 180-second before/after on root
  `6a09e667f3bcc909`; `before-contact.png` shows the former sparse activity.
- `stable-0x*/`: full 250 ms sequences for all five families, 180 seconds each;
  seeds are listed in the throughput report. `families-contact.png` compares them.
- `single.mp4`, `rollover.mp4`, `midnight.mp4`: complete 240-second sequences,
  including the return to quiet activity; `unfinished.mp4` advances targets every
  minute without waiting for completion.
- `sweep-sequence.png`: ordered 250 ms frames of a crouching sweeper brushing
  a real girder patch. `plan-sequence.png`: ordered 500 ms frames of a drawing
  review/handoff. `consecutive-50ms.png`, `closeup/` and `twin-closeup/` retain
  finer walking/action frames. Full worker timelines are `0x*-workers.csv`.

Review used ordered consecutive captures and traces, not an assumption that an
MP4 export alone proves the movement. Sweeping/toolbox trips now read clearly;
the folded drawing gives a readable small social moment, with both faces visible.
The lower routes and upper roofs remain active independently in quiet scenes.
Initial inspection found blocked fixed work spots, remote sweeping and an
unsynchronized paper handoff; all three were corrected before final captures.
Construction still visibly preempts rounds, and the site resumes upkeep after
single/multiple digits become stable. Heavy rollovers still have some roof
congestion from the existing logistics/construction system.

Remaining artistic limitations: rounds are deliberately local and can become
repetitive over long frozen-clock runs; a short/narrow platform offers fewer
activity choices. Occasional inactivity reaches 24.75 seconds in one sampled
world, although the other workers remain busy. Walking bodies can briefly
occlude during depth-lane passing. The chalk marks and tool-check gesture are
subtler than the sweeping/tea/drawing actions. Cross-level planned inspections
and richer contextual interactions would be useful later. Functional crane work
is described above; no display-path change is implied.

### Previously committed collapse refinement

The collapse review preserves section-authoritative simulation and adds only
transient per-brick tilts. Failure still spreads spatially from one brick per
section; unreleased bricks stay seated. Moving bricks tilt by at most 30 degrees
and return flat in the same local pile. A first 60-degree preview lost the tiny
brick silhouettes and was reduced. Three pre-rasterized poses, mirrored as
needed, avoid runtime trigonometry and keep the coarse C64 appearance. The
settled helper now draws the pile directly, without recomputing its flight.
There are no per-brick physics entities, collision tests, reservations or heap
allocations. Timing, recovery accounting and throughput are unchanged.

The latest pass connects visible rubble clearing to actual site logistics:
workers bag and carry rubble, drop sacks into generated bays, hand-haul them
onto trolleys and push loaded carts to recovery chutes. Stable crews descend
to fetch the equipment instead of leaving useful ground work indefinitely.
No recovery cargo or inventory is invented for animation. Unpacking and kit
pickup use separate real platform positions, clear of ladder mouths; builders
can rig from a compatible roof pickup instead of retracing the graph anchor.
Opposing walkers briefly turn shoulders and use shallow passing depth lanes.
This improves readability, not general collision avoidance.

Workers are now little hard-hat characters rather than pale markers: three
overall colors, a white-hatted foreman, shaded faces, noses, occasional
moustaches, braces, pockets, gloves and boots. Discrete animation is driven by
semantic simulation time and actual movement, never SDL wall time or random
calls. Pausing freezes poses as well as the world.

- Walks have alternating legs, boots and swinging arms. Climbing alternates
  hands and feet with ladder/rope displacement, so a blocked climber does not
  continue running in place.
- Carriers hold brick baskets; climbers carry them at their back. This avoids
  the old giant brick bundle covering the carrier's head and body.
- Placement reaches from the basket to the actual masonry joint with a held
  brick and trowel. The simulation's brick-seated milestone then makes that
  masonry part of the structure. Securing has a separate overhead hammer swing.
- Unpacking bends the worker over the basket. Clearing uses a swinging shovel;
  inspectors hold a clipboard. Waiting has a look/tap pose, distinct from
  sitting, drinking from a mug, smoking, watching and briefly celebrating a
  completed digit.
- Builders independently control the roof clamp and harness ascender/descender;
  ropes terminate at their harness. A nearby otherwise idle rigger may help at
  a hand-cranked drum, but never owns a prerequisite job or delays a builder.
  Cranking is enabled only by actual ascent/descent displacement in the latest
  simulation quantum, not stationary work, preparation, waiting or shifting.

The uncluttered game scene is now the default; TAB toggles diagnostic status
and lifecycle text. Existing navigation, reservation, hazard, route and location
overlays remain available. The date uses the coarse `DAY DD MON YYYY` format:
weekday/month are warm masonry orange, day/year cool steel blue. The fixed
`FRI 26 OCT 1984` is a viewer demo input, not live date/calendar integration.
The colon currently remains steady.

## Actual coordination and equipment behavior

The shared simulation now supports small local activities on broad continuous
platforms. This is not a second navigation graph: the platform must actually
contain the movement. Quiet positions are chosen deterministically with
22-unit clearance from colleagues and clearance from ladder entrances. They
are limited to 100 units from the navigation anchor on platforms at least 120
units long. No narrow ledge, ladder or abstract temporary connection is used
as a free-space walking area.

Spare workers walk away from a crowded cache before resting. Optional tending
uses an already nearby idle worker on the real roof, creates no new trip or
reservation, and immediately yields to useful work. Mandatory winch-station
excursions and the old half-crew builder cap no longer exist.
Workers on break/trolley excursions physically return to their graph anchor
before beginning another route. They retain broad-area occupancy during the
excursion, and cancellation
does not snap them back. Local return travel is included in evacuation lead
estimates; actual worker safety still gates collapse.

Trolleys now transport actual recovery sacks along generated flat routes.
Operators load up to four using a visible hand line, walk to the correct
handle side, push at unchanged walk speed, and unload at the depot-side chute.
Preemption preserves intermediate progress and cargo; individual 900 ms sack
transfers finish atomically. Stable-clock dispatch fetches equipment through
real routes, and a minute change recalls workers after their current traversal.
Structural-kit deliveries and worker rides are still deferred.

Historically, the stable viewer scenario supplied two low-rate inspection/maintenance
jobs at real site locations instead of an eighteen-job patrol queue. Recovery,
off-duty behavior and all actual job execution remain shared simulation code.
Those two maintenance inputs were viewer demo wiring. The current living-site
simulation replaces them, as described above.

## Historical site and construction storytelling

Depots are little stocked racks, staging areas have timber skids, and debris
service bays are open bins rather than filled UI rectangles. The parked crane
has a trussed tower/jib and cab, now muted blue-purple with darker shadows
rather than yellow, so pale workers/hard hats remain readable against it.
Ladders remain yellow/cream. Its short idle jib is folded/parked; this is
scenery/layout preparation, not crane delivery or lift behavior. Functional
equipment is limited to independent ropes, optional idle winching, temporary
access and loaded rubble recovery.

Temporary ladder/scaffold extent follows actual installation-job progress,
growing from the lower support. Predefined navigation activates only after
installation completes. The old full-height visual appeared even while its
job was pending. Scaffold assembly remains a compressed, section-scale action,
not a simulation of erecting every individual pole.

Falling masonry now separates brick by brick: an initial failure spreads to
nearby bricks while the unreached masonry stays in place. Each brick falls
under integer gravity and remains at its landing position until bagging. The
old rigid-section 45-degree rotation is removed. The crane is lighter muted
blue-purple, nearer the platform palette but still contrasting with hard hats.
Section groups remain internal cleanup units, not giant falling objects.
A fixed sixteen-entry semantic
milestone ring records brick seating, landing, clearing and digit completion.
The renderer derives brief dust/chip feedback from that history. These are
read-only effects, not particle entities, renderer callbacks or extra physics.
Old events can be overwritten without affecting simulation correctness.

## Inspection and artifacts

Current review artifacts are in ignored `build/builders_collapse_review/`:
`before-after.png`, `final-brick-strip.png`, `midnight-collapse.mp4`, and five
`<seed>-story.png` sheets. Each sheet has single/rollover/midnight rows and
columns at 0, 1.5, 2, 2.5, 3.5 and 12 seconds. The `sequences/` directory holds
all 15 complete twelve-second sequences at 50 ms intervals, spanning all five
topology families. Inspection used ordered frames and consecutive-frame strips,
not real-time playback. The brief wave of tilted bricks reads as independent
falling masonry rather than rigid rotating strokes; multi-digit staggering
remains legible and settlement does not relocate the pieces. Piles remain
deliberately shallow/overlapping, and there is no collision or bounce simulation.
See the throughput report for measured savings and the small draw-cost tradeoff.

The latest collapse review is in ignored `build/builders_brick_collapse/`:
`brick-wave-strip.png` shows consecutive 50 ms samples, `single-contact.png`
and `midnight-contact.png` show failure through settlement, and
`single-collapse.mp4` exports the six-second sequence. Single, rollover and
midnight sequences were inspected as ordered frames; no real-time playback
is claimed. The `before/` sequence preserves the prior rigid-section behavior.

Latest artifacts are in ignored `build/builders_site/`: `before-after-20s.png`,
`recovery-and-build.png`, `families-30s.png`, `after-rebuild-recovery.png`,
`bagging-carry-tip-strip.png` and `trolley-loading-strip.png`. The strips cover
consecutive 200 ms samples, including the same sacks leaving the worker,
landing in the bay and being lifted onto the trolley. Complete single,
rollover, midnight, stable and unfinished-minute PNG sequences are under
`final/`, alongside single-digit sequences for the other four topology seeds.
MP4 exports are supplied for interactive playback. Review used ordered frames
and consecutive-frame strips correlated with CSV traces, not real-time movie
playback. Earlier artifact paths below describe the previous visual baseline.

Observed across all five single-digit families, plus full rollover/midnight
sequences on split/bridge, continuous-lower and asymmetric-loop worlds: workers
now approach separate unpacking spots and pick up the kits left there. The
bagging and loading strips make each material transfer traceable. Stable
recovery draws some crew downstairs instead of leaving every worker on the
roof. Empty stable controls keep genuinely empty trolleys parked. Broad passing
has readable depth and a courtesy pose, but roof arrival queues and long rows
of resting crew are still less lively than the intended final game.

Artifacts are repository-local ignored build output, not committed assets.
A build cleanup may remove them. Current motion review is under
`build/builders_independent_ropes/`:

- `single.mp4`: complete 80-second single-digit sequence.
- `rollover.mp4`: 140 seconds of `14:59 -> 15:00`.
- `midnight.mp4`: 180 seconds of collapse/reconstruction.
- `single/`, `rollover/`, `midnight/`, `unfinished/`: full PNG sequences;
  100 ms per single frame, 200 ms for the others.
- `*-storyboard.png` and `descent-placement-strip.png`: ordered sequence and
  consecutive-frame review, including four other topology families.
- `before-after-50s.png`: committed visual baseline versus independent ropes.
- `date-colors-50s.png`: previous color state, including the dark purple crane
  and alternating orange/blue date. Earlier motion movies/previews precede
  these final color-only corrections; do not use their yellow crane or all-
  orange date as the current intended palette.

Historical `4ccb755` visual-pass artifacts are under `build/builders_visual/`:

- `before/`: captures from the executable saved before this pass, same root,
  single/rollover/midnight at 1.9/10/30/50/70 seconds.
- `review/characters.png`: synthetic eight-pose character sheet; not gameplay.
- `review/single.mp4`: complete 80-second single-digit sequence.
- `review/rollover.mp4`: 150 seconds of `14:59 -> 15:00`.
- `review/midnight.mp4`: 280 seconds of midnight collapse and reconstruction.
- `review/unfinished.mp4`: 180 seconds with new targets every 60 seconds.
- `review/stable.mp4`: trolley shunting, maintenance and off-duty activity.
- Each movie has its source PNG sequence at 100 ms intervals. Movies use
  nearest-neighbor scaling, no interpolation or smoothing.
- `review/before-after.png`: the same seed at 50 simulated seconds before/after.
- `review/seed-*-storyboard.png`: complete single-digit sequences from the four
  other topology families (source frames at 200 ms intervals).

The inspection method is ordered full-transition storyboards plus consecutive
frame strips for climbing, carrying, winching, placement and collapse. The
environment does not provide video playback to the agent; movies are exported
for interactive evaluation, not claimed as watched real-time playback.

Observed improvements: hard hats/overalls remain recognizable against masonry;
hands and feet change on ladders; baskets stay with carriers; ropes and winch
drums make support activity legible. The upper work front contains distinct
roles instead of only identical stationary pale figures. Independent ropes
remove dedicated roof partners; helpers no longer crank without vertical
motion. The darker crane improves worker contrast without recoloring ladders.
The trolley provides
a readable activity on the lower route. Construction is more intelligible with
labels disabled, especially when watching a placement hand meet its joint.

Weaknesses at that checkpoint: brief queues still bunch at roof/ladder arrivals.
Passing gestures do not solve all same-direction or stationary-worker overlap.
The parked crane/lift are not active material machinery. Rubble recovery is
section-scale and some bays lack trolley access; their stored sacks remain
visible. Stable crews now have recovery jobs, but the full ambient scheduler
and richer equipment interactions remain future work.

## Historical throughput and resources

An earlier comparison was 89/96 (92.7%) single-digit transitions stable within
60 s, versus 93/96 (96.9%). Visible handling adds some time; worker speeds
were not increased. Mean single-digit times are 52.33/52.54/50.09 s, with
rollover/midnight 99.38/145.18 s. Context grows by 64 bytes to 10,408, state
by 48 to 9,536, workers by four bytes to 304. Entity limits are unchanged.
The old standalone throughput report has been removed; current measured
limits are summarized in the checkpoint section above.

Previous independent-rope baseline (historical):

The 32-root/five-scenario/three-policy benchmark completes all 480 runs without
timeouts or evacuation failures. With six plus relief, single-digit means are
51.10/47.14/50.01 seconds; rollover/midnight means are 92.58/134.02 seconds.
Single-digit fully stable within 60 seconds is **93/96 (96.9%)**; fixed six
achieves the same rate. The original character pass briefly regressed this
metric to 81.3%; it is a historical comparison, not the current result.
No worker/action speed was increased. Optional tending is excluded from useful
contributor counts; old mandatory-tender-inclusive counts are not equivalent.
These figures predate the current checkpoint's benchmark summary above.

Host ABI sizes remain worker 300, mutable state 9,488, context 10,344 bytes;
jobs are 64 and loads 32 bytes. The initial visual pass added 336 context bytes
for worker activities and bounded event history; independent ropes and the
latest palette fixes add no further storage. No simulation heap allocation or
capacity increase. The SDL viewer does not implement the firmware renderer;
no ESP32 rendering frame-rate result is claimed.

## Recorded verification and next review

During implementation, the thirteen host suites and SDL character-animation
test passed, as did all thirteen suites under ASan/UBSan with leak detection
disabled for this environment. The final crane/date edits also passed the
viewer build/animation check and screenshot inspection. These are recorded
results, not tests rerun for a docs-only update. Checks
cover real platform separation, graph-anchor ownership during local movement,
cart push/preemption/position retention, deterministic replay, partial access
erection, event subjects/timestamps and read-only capture. The renderer test
checks that movement/tool animations change software-rendered frame hashes;
it does not replace human visual evaluation. Existing unfinished-rollover and
long-run reconstruction tests remain in place.

Thirty consecutive completed minute changes average 39.49 seconds, maximum
53.25. Twelve scheduled 60-second updates include one unfinished rollover and
finish with no transition-resource leaks. Coverage includes solo rope work,
optional-tender motion/preemption, local station continuity and cancellation.

ESP-IDF builds use the installed 6.1 toolchain, existing managed components and
the repository-local offline dependency adapter from the preceding pass.
Component-manager writes outside the repository are disabled. No dependency,
LCD, LVGL, cache, PSRAM or scheduling configuration was changed, and no flashing
was performed. Strict C11/conversion checks pass for host-compatible runtime
and the new diagnostic tests; broader pre-existing extra-strict viewer/test
warnings are documented in the throughput report. Formatting, ASCII and
whitespace checks pass for changed sources.

Next interactive review should judge the exported sequences at normal speed,
especially cache handoffs and the distinction between placing and securing.
Remaining possible refinements are local supply/work-front placement and useful
material-cart work, not faster workers or decorative machinery presented as
functional. These are observations for review, not an authorization to expand
the feature set. Build/run commands and controls live in
[the host README](../components/building_clock/host/README.md).
