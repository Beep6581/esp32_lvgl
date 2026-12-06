# Building Clock host viewer

This SDL2/libpng program runs the same generated worlds, headless simulation
and RGB565 software renderer used by firmware. SDL supplies the window,
nearest-neighbor scaling, input and image export, not a second artwork backend.

Artwork lives in `../building_clock_art.inc`; `../building_clock_render.c`
composes the scene and `../building_clock_raster.c` implements clipped integer
RGB565 primitives. Desktop pose fixtures include the same private artwork to
exercise individual animations. No artwork/animation logic is duplicated.
The existing 5x7 font is now a shared asset under `components/pixel_font`.

`building_clock_render_tests` checks 2401 line directions against SDL's software
rasterizer, clipping/stride guards and 500 deterministic read-only scene frames.
It also compares legacy/new BMP captures after RGB565 conversion:

```sh
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_render_tests before.bmp after.bmp
```

Interactive viewing now interpolates between the same fixed 50 ms simulation
samples. Artwork stays at integer pixel coordinates. Headless captures retain
the original exact-step behavior unless `--interpolate` is supplied. For a
40 FPS diagnostic movie with new halfway poses:

```sh
mkdir -p build/builders_smooth
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario single --interpolate \
    --frame-ms 25 --duration-ms 80000 --sequence build/builders_smooth
ffmpeg -framerate 40 -i build/builders_smooth/%06d.png \
    -c:v libx264 -crf 16 -pix_fmt yuv420p build/builders_smooth.mp4
```

Firmware defaults to 30 ms presentation (33.3 FPS) with 50 ms of interpolation
latency. `CONFIG_BUILDERS_RENDER_PERIOD_MS=25` selects a 40 FPS trial; the
simulation remains at 50 ms in either case. Full redraw remains the desktop
reference. Firmware uses exact command comparisons and 32-pixel dirty tiles.
With `--interpolate`, any positive integer frame interval is supported:
`--frame-ms 30` and FFmpeg `-framerate 1000/30` reproduce the nominal firmware rate.
The incremental renderer must be called only after the old front is reusable.
Its persistent cache belongs to presentation and has no simulation ownership.

The extended render oracle checks 93000 distinct sample/intermediate images
against full redraw over all five families and three rollover scenarios, plus
an identical next image after each one. The overflow CTest uses sixteen command
slots to force a correct full-render fallback:

```sh
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_render_tests --batch
ctest --test-dir build/building_clock_viewer -R 'rgb565' --output-on-failure
```

Firmware integration and hardware metrics are documented in
`docs/building_clock_visual_overhaul.md`. Choose Application -> Clock - Builders
in ESP-IDF menuconfig. Linux controls and screenshot behavior remain unchanged.

## Hardware trace diagnostics

Firmware reports submission/raster/snapshot-lock/buffer-wait timings, simulation
step timings, free heaps and stack headroom every five seconds. A `site:` line
identifies clock time, current/target digits and lifecycle phases in that same
window. These are elapsed wall times, not exclusive CPU utilization or optical
LCD FPS. Simulation window maxima reset after logging; lifetime maxima do not.
Reported backlog is the retained remainder *after* draining a simulation pass,
not the peak lag during a long individual step.

Periodic serial writes run in a separate low-priority task, with a one-record
nonblocking queue, to avoid diagnostic output stalling animation. `damage:`
reports command usage, redrawn/copied tiles, full-render fallbacks and skipped
identical images. `pacing:` measures changed-image submission intervals, not
optical LCD refresh. Quiet frames can be skipped deliberately; correlate long
intervals with `unchanged` and frame-budget overruns. `submit` now counts images
whose actual RGB565 pixels differ from the front buffer. Interpolation latency
is presentation-only and does not change timestamps or transition safety.

With the ESP-IDF Python environment active and no other serial monitor running:

```sh
mkdir -p build/builders_hardware_review
python components/building_clock/host/capture_builders_serial.py \
    --port /dev/ttyACM0 --reset --seconds 100 \
    > build/builders_hardware_review/capture.log
python components/building_clock/host/summarize_builders_serial.py \
    build/builders_hardware_review/capture.log
```

`--reset` explicitly restarts the board using the installed esptool reset API.
Omit it to observe an existing run without sending modem-control commands.
Neither mode flashes firmware. The reader releases the port when it exits.
The summarizer uses only the Python standard library. Completion intervals are
bracketed by five-second observations, not exact event timestamps; first-project
intervals require capture from a demo-clock boot with samples before rollover.
Missing completion before the next target is reported as unknown, not forced.

A separate Linux-only diagnostic counts real route calls and search work in
each 50 ms quantum, without instrumenting firmware or changing simulation:

```sh
cmake --build build/building_clock_viewer --target building_clock_route_profile
build/building_clock_viewer/building_clock_route_profile 0x6a09e667f3bcc909 \
    > build/builders_hardware_review/routes.csv
```

It uses GNU linker wrapping and the same 1984-10-26 14:37:35 continuous clock
input as the hardware single-digit fixture. CSV includes quanta with at least
ten queries; stderr identifies the maximum-query quantum and aggregate work.
`unique_queries` groups matching endpoints, traversal flags and active temporary
mask within a quantum; it does not cache or change any request. Edge examinations
now count outgoing adjacency entries, not the pre-optimization full-edge-list
scans. Separate one-pass validation/index construction is not in that counter.
Host CPU maxima include diagnostic overhead and are not ESP32 timing predictions.

Runtime planning now builds a bounded adjacency index per query and reuses
nearby-worker comparison costs only inside one read-only assignment scan. It
keeps the original node/edge tie ordering; no cross-tick cache or retained
planning state is introduced. See the handoff's planning-latency section for
the measured hardware ablation, stack tradeoff and matched workload results.

## Viewer

The default view is uncluttered. Workers have hard hats, colored overalls and
discrete walk/climb/tool animations; TAB restores seed, timing and lifecycle
labels. Builders control their own ropes, spare crew walk to quiet
spots on broad platforms, and crews bag, carry and recover actual rubble using
loaded site trolleys. Stable-clock recovery jobs fetch equipment through the
normal navigation graph and yield safely to useful construction.
Bay trays also feed visible gravity recovery outlets: unserved bays drain
locally, while trolley-served bays use them only for old or excess stock.
Every sack remains accounted for through collection; no porter steals builders.
Pallets, baskets, bottom-up access erection and bounded site-event feedback
make construction readable without debug text. A cyan-blue crane now carries
real kit pallets when route/crew estimates favor it over manual delivery. Its
loader operates the pendant, cargo lands without a receiving builder, and cancelled
flights return cargo safely. Lifts remain parked; independent builder ropes
and loaded recovery trolleys remain functional.
Quiet crews now fetch shared maintenance kits, sweep actual girder patches,
tighten joints, check tools/beams, meet over a drawing and occasionally take tea.
These are shared simulation activities, not injected viewer jobs. Tools remain
where interrupted workers put them down, and construction/recovery takes priority.

Build and run:

```sh
cmake -S components/building_clock/host -B build/building_clock_viewer
cmake --build build/building_clock_viewer
build/building_clock_viewer/building_clock_viewer --seed 0x6a09e667f3bcc909
```

For a version-6 world where `7 -> 8` uses the crane, run seed `0xf9fd2ded6d5b25c6`.
Add `--no-crane` for identical-world manual delivery. A diagnostic
`--interrupt-at-ms 9000` advances the target once during that seed's loaded
flight; it uses the normal simulation time-input API. Values must be multiples
of 50 ms. `R` repeats the same input sequence, including the interruption.

The cable stays yellow in every phase. After offload it automatically retracts
to the jib and returns horizontally to the loading position, with no crew claim.
Parking there prevents the empty return cost from starving later clock minutes.
Permanent girders are horizontal; vertical access is shown as yellow ladders.
The generator/fallback are version 6, so older seeds have different layouts.

The default scenario is `14:37 -> 14:38`. Command-line scenarios are `stable`,
`single`, `rollover`, `midnight`, `animals`, `accident`, and `continuous` (`unfinished` is an alias). Continuous mode advances
the target every 60 simulated seconds even while construction is incomplete.
Use `--help` or `-h` for all options and interactive controls. Mode `4` selects
continuous time interactively; `M` advances the target minute immediately.

Continuous mode now starts at complete `14:37:00` on the demo date, prepares
the following minute from second 40, evacuates using actual route costs, and
allows new demolition only at rollover. It advances the calendar naturally.
The immediate `single`, `rollover` and `midnight` fixtures still apply a target
immediately, for regression comparisons rather than advance preparation.

Watch a deterministic minute-ahead transition or a year rollover:

```sh
build/building_clock_viewer/building_clock_viewer --seed 0xa678d9daf251c133 \
    --clock-start 2026-12-31T14:37:35
build/building_clock_viewer/building_clock_viewer --seed 0x44b05394719c3d48 \
    --clock-start 2026-12-31T23:59:35
```

`--clock-start` implies continuous mode. Add `--no-preparation` for a matched
control. `--live-clock` instead uses the host's current UTC/local timezone,
including the upcoming offset at a DST boundary; it cannot combine with a fixed
start. Live mode stays at 1x, resynchronizes after pauses/corrections, and is not
a deterministic replay input. `R` resets/resamples live time; `M` exits live mode
to advance a test minute. The portable engine itself never reads system time.
Recorded UTC/offset/elapsed inputs replay deterministically on host/firmware.

```sh
build/building_clock_viewer/building_clock_viewer --seed 0xf9fd2ded6d5b25c6 --scenario continuous
```

Capture a late continuous-time window without exporting hours of warm-up frames.
This advances the same live simulation; it does not restore/reset a checkpoint:

```sh
mkdir -p build/continuous/midnight
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario continuous \
    --sequence-start-ms 33690000 --sequence build/continuous/midnight \
    --duration-ms 180000 --frame-ms 500
```

`--sequence-start-ms` requires `--sequence` and a multiple of 50 ms. The start
is measured from initial simulation time; `--duration-ms` is the captured window
length. This example covers midnight after 9 h 21 min 30 s of actual warm-up.

The headless qualification harness is built separately:

```sh
cmake -S components/building_clock/test -B build/building_clock_tests \
    -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_C_FLAGS_DEBUG=-O2 -g'
cmake --build build/building_clock_tests -j
build/building_clock_tests/building_clock_continuous_tests \
    --minutes 1440 --replay --profile-quanta
```

It runs all five topology families for a day each with natural minute inputs,
replay, ownership checks and a separately reported final fixed-target drain.
`--world 0..4` selects one family. `--profile-quanta` measures primary 50 ms
calls while checking equivalence to replay's 1000 ms calls. CPU numbers are
host-only and include timer overhead. CTest runs a ten-minute-per-world smoke
test; the full day run is explicit. A separate final fixed-target drain now
requires bay, chute and trolley cargo to empty as well as construction slots.
Every second checks complete rubble conservation. See the visual handoff for
the recovery results and remaining central-world throughput limitation.

Reproduce the formerly blocked bridge world over a full week:

```sh
build/building_clock_tests/building_clock_continuous_tests \
    --world 1 --minutes 10080 --replay --profile-quanta
```

The new clock tests cover calendars, DST events, time corrections during actual
delivery/rope work, boundary gating, and continuous replay across every family:

```sh
build/building_clock_tests/building_clock_clock_tests --benchmark
build/building_clock_tests/building_clock_clock_tests 1440
build/building_clock_tests/building_clock_clock_tests 1440 off
```

The benchmark compares an identical 20-second preceding window with preparation
enabled/disabled, then holds each target to measure recognizable/full completion.
The day tests do not hold/reset targets during operation; only a separately
reported final cleanup drain does. Recognition means every project has reached
at least its RECOGNIZABLE lifecycle phase, not that every finishing action ended.

A deterministic screenshot can be made
without opening an interactive window:

```sh
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario rollover \
    --duration-ms 1800 --screenshot build/building-clock.png
```

Run generator-selection diagnostics with:

```sh
build/building_clock_viewer/building_clock_viewer --diagnose 20000
```

Controls:

- `Tab`: status and lifecycle labels (off initially)
- `Space`: run/pause
- `.` or right arrow: advance 50 ms
- `R`: restart an identical replay
- `N`: select the next deterministic root seed
- `0`: stable `14:37`
- `1`: `14:37 -> 14:38`
- `2`: `14:59 -> 15:00`
- `3`: `23:59 -> 00:00`
- `4`: repeated minutes starting at `14:37 -> 14:38`
- `M`: advance the target minute immediately, without resetting the scene
- `C`: cancel/restart the incidental cat-and-mouse story (requires a free-handed worker)
- `A`: request a safe off-duty worker accident (refused during construction)
- `V`: navigation graph and reservations
- `I`: navigation node IDs
- `L`: semantic depot, staging, and debris locations
- `H`: active hazard areas
- `W`: worker routes
- `D`: digit envelopes and work positions
- `S`: save `building_clock_YYYYMMDD_HHMMSS.png` using local time
- `+`/`-`: simulation speed
- `Esc`: quit

The viewer supplies only deterministic time and clock transitions.
Movement, routing, upkeep, reservations, hazards, and collapse all
come from the shared Building Clock component.

## Worker accidents and afterlife

Normal play occasionally lets a free-handed worker slip from a real platform.
Incidents are scheduled about every 12-18 simulated minutes after the previous
one finishes; active construction, hazards, equipment ownership or the absence
of a safe fall postpone them. `A` requests one when safe. `--no-accidents`
disables automatic starts without disabling explicit tests.

Run a complete deterministic accident, with a real elevated-node initial
fixture and either supernatural departure:

```sh
build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario accident --afterlife heaven
build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario accident --afterlife hell
```

`--afterlife auto` is the default. The dedicated scenario logs phase changes,
impact and replacement arrival. Some generated worlds have no safe fall column;
the fixture then reports this instead of inventing geometry. Ordinary play
simply postpones. `R` replays the same world, incident and fate.

The falling worker disappears at impact, a bounded ballistic red splash rises
and settles, and an opaque angel/devil departs. A replacement visibly enters
from outside the screen, hops onto a real boundary platform endpoint, and
follows actual navigation back to a generated station. A new minute can recall
the newcomer to useful work. Before the fall, construction cancels the stumble;
after the fall starts, the departure continues independently of rollover.

Export a full native-resolution sequence (default accident duration 22 seconds):

```sh
mkdir -p build/accidents/example
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario accident --afterlife heaven \
    --sequence build/accidents/example --frame-ms 50
ffmpeg -framerate 20 -i build/accidents/example/%06d.png \
    -c:v libx264 -crf 16 -pix_fmt yuv420p build/accidents/example.mp4
```

The shared simulation's `building_clock_accidents_set_interval()` is the
frequency boundary; no menu/NVS or firmware application wiring is added.

Animated angel studies show current game artwork in column A and earlier
proposals in B-D. All angels now use one hard-hat silhouette, shown at native
size and exact 4x nearest-neighbor scale:

```sh
mkdir -p build/accidents/angel_contact_frames
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_accident_render_tests \
    --angel-sheets build/accidents/angel_contact_frames
ffmpeg -y -framerate 20 -i build/accidents/angel_contact_frames/angel_%02d.png \
    -vf 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/accidents/angel_animated_contact_sheet.gif
```

Use `--angel-b-sheets DIR` instead for feather-fan B as the left reference,
followed by broad-wing, long-feather and bell-robe studies. These are also
preview-only and use the same frame naming and GIF encoding command.

`--angel-full-wing-sheets DIR` exports eight columns: the current angel and
seven wing-only alternatives with solid, connected silhouettes. The selected
in-game design is C (dove wings), with one hard hat; the living crew's mixed
caps are unchanged. Feather detail stays on the outline or uses pale shading,
not black holes. These use the same `angel_%02d.png` GIF encoding workflow.

`--demon-sheets DIR` exports the current in-game demon plus three unused studies
at native size and 4x, as `demon_00.png` through `demon_71.png`. Use the same
20 fps GIF command with `demon_%02d.png` as input. These previews do not alter
the in-game demon, accident scheduling or simulation.

`--demon-b-sheets DIR` exports eight columns: little-imp B as reference,
an all-red version, five wing studies and a larger-horn study. Frame names
and GIF encoding are the same as for `--demon-sheets`; all remain preview-only.

`--demon-tail-sheets DIR` holds winged B2 constant in all eight columns and
compares its original tail against seven tail-only studies. Six rotate fixed
local shapes; the seventh bends fixed-length links. Only the reference keeps
the old stretching motion. This also uses `demon_%02d.png` at 20 fps.

The in-game demon now uses winged B2 with the selected T1 gentle hooked tail.
Its silhouette rotates without stretching; the other tail studies remain unused.

## Cat and mouse

Normal play starts an incidental story approximately every 9-11 simulated
minutes. A free-handed worker drops cheese, a mouse explores, a cat investigates
and chases it, then eating the cheese causes a flashing growth spurt. The bigger
mouse chases the startled cat off a real outer platform, and follows it out.
Minute changes do not interrupt this story. Neither animal claims worker
reservations, material, jobs or equipment.

Start the complete deterministic story immediately:

```sh
build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario animals
```

This starts with stable `14:37`. Add `--cat-mouse` to another scenario to see
the story during construction, for example `--scenario continuous --cat-mouse`.
`R` resets the same world and repeats the forced story. `C` explicitly restarts
it when a free worker can drop cheese. `--no-animals` disables automatic starts
for comparisons; it cannot be combined with a command-line forced story.

Export a complete native-resolution animation:

```sh
mkdir -p build/cat_mouse/example
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario animals \
    --sequence build/cat_mouse/example --frame-ms 100
ffmpeg -framerate 10 -i build/cat_mouse/example/%06d.png \
    -c:v libx264 -crf 16 -pix_fmt yuv420p build/cat_mouse/example.mp4
```

An `animals` sequence defaults to a 240-second upper bound and stops when both
animals have exited; other sequences still honor their requested duration.
`--animal-check` renders an entire story, prints timestamped phase/position
transitions and checks eating, transformation, routing and both exits.
The dedicated visual CTest always exercises the complete story.

Review the current cat poses at their native size in both directions:

```sh
mkdir -p build/cat_mouse/cat_poses
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_animal_render_tests \
    --cat-review build/cat_mouse/cat_poses
```

This exports 16 diagnostic PNG frames, not runtime sprite assets. The cat is
still drawn in C; its appearance adds no persistent simulation state.

Compare face alternatives without running the simulation:

```sh
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_animal_render_tests \
    --cat-faces build/cat_mouse/cat_face_choices.png
```

The contact sheet uses the actual cat drawing function: original face plus
three alternatives, six poses, native size and exact 4x enlargement. It does
not select a new face for the game. Its PNG destination directory must exist.
The game now uses the selected C4-D face. `--cat-eyes FILE.png` previews four
larger-eye/ear alternatives of C. `--cat-c4 FILE.png` previews four further
eye studies retaining C4's ears. Previewing does not select an alternative.
`--mouse-sheet FILE.png` exports the current mouse in nine poses, both sizes
and both directions, with native-size and exact 4x views. No simulation runs
or mouse design changes are needed to produce this sheet.

Animated contact sheets use the selected cat and current mouse, not the old
face alternatives. Export 48 pose frames at 50 ms intervals, then encode:

```sh
mkdir -p build/cat_mouse/pose_frames
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_animal_render_tests \
    --animal-sheets build/cat_mouse/pose_frames
ffmpeg -y -framerate 20 -i build/cat_mouse/pose_frames/cat_%02d.png \
    -vf 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/cat_mouse/cat_animated_contact_sheet.gif
ffmpeg -y -framerate 20 -i build/cat_mouse/pose_frames/mouse_%02d.png \
    -vf 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/cat_mouse/mouse_animated_contact_sheet.gif
```

These are read-only pose/timer fixtures, not complete simulated journeys.
The intermediate PNG directory is disposable after the GIFs are encoded.
`--mouse-whiskers DIR` exports the same 48-frame format for four synchronized
mouse columns: current single whisker, two total, three total, and four short
muted whiskers. Encode `DIR/mouse_%02d.png` with the mouse GIF command above.
This preview does not change the in-game mouse.
`--mouse-six-whiskers DIR` keeps the original reference in column A and gives
columns B-D the same larger pink nose and three whiskers per side, colored
cream, silver and muted lavender respectively. Encoding is the same as above.
`--mouse-short-whiskers DIR` instead keeps the original nose and previews a
shorter single whisker in those three colors, with the same reference column.
`--mouse-lavender DIR` compares the unchanged reference against its original
whisker length recolored lavender; the nose and all geometry are unchanged.
The in-game mouse now uses this original-length lavender whisker.
`--mouse-designs DIR` exports six animated columns: the current lavender
reference plus five new designs at the same bounded size. These experimental
pixel maps live only in the host art test; no new design is selected in-game.

Builder alternatives use the current action animation with different head,
hat, silhouette and clothing designs; column A remains the game worker:

```sh
mkdir -p build/cat_mouse/builder_frames
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests \
    --builder-designs build/cat_mouse/builder_frames
ffmpeg -y -framerate 20 -i build/cat_mouse/builder_frames/builder_%02d.png \
    -vf 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/cat_mouse/builder_designs.gif
```

This exports 80 read-only pose frames at 50 ms intervals. The drinking row
loops the sip, keeping discarded bottles from flying into adjacent columns.
The game mixes the original hard-hat design (A) on even worker IDs with the
flat-cap design (D) on odd IDs. Appearance stays fixed across jobs and replay,
with no new simulation state. The flat cap also has its own drinking tilt.
Other columns remain previews. Intermediate PNGs are disposable.

Semantic replay/geometry/isolation tests and optional host CPU measurements:

```sh
cmake -S components/building_clock/test -B build/building_clock_tests
cmake --build build/building_clock_tests --target building_clock_animals_tests
build/building_clock_tests/building_clock_animals_tests 32
build/building_clock_tests/building_clock_animals_tests --benchmark
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_animal_render_tests --benchmark
```

The 32-root animal test now passes, including the former 31400-ms ladder-entry
overlap on root `0x4d8181ffe8648a59`. Overlap/crossing assertions remain enabled.
Focused tests also cover both chase directions at the entrance. To inspect
the original regression world:

```sh
build/building_clock_viewer/building_clock_viewer \
    --seed 0x4d8181ffe8648a59 --scenario animals
```

Core tests pass 17/17 and viewer tests pass 10/10. See the visual/status report
for verification results and limits; no general collision system was added.

Trace quiet activity without PNG compression/display (CSV every 250 ms):

```sh
cmake --build build/building_clock_viewer --target building_clock_living_trace
build/building_clock_viewer/building_clock_living_trace \
    0x6a09e667f3bcc909 stable 180000 build/living-workers.csv
```

CSV columns are elapsed milliseconds, worker ID, semantic x/y, worker state,
job slot (255 means none), upkeep kind, phase and partner (255 means none).
Kinds/phases are the `building_clock_upkeep_*` enums in the semantic model.
The summary counts explicit jobs/rounds, movement, close pairs and stationary
close pairs. It does not treat a tea round as construction productivity.

Rope builders use brown ropes attached to real overhead platforms and control
their own harness ascenders/descenders. Supply workers bring bundles from the
depot to staging or a reachable roof cache. Builder-controlled beam clamps can
shift suspended builders along a real roof without repeated full retrievals.
Couriers can bring two compatible small kits on one trip. A builder may carry
the next dependent kit and continue on the same rope once its supports are
secured. A nearby idle rigger may assist at a winch, but only while a builder
actually ascends/descends; assistance never owns a job or delays a builder.
Dispatch uses actual route duration and nearby returning/unpacking/clearing crew
rather than unnecessary trips across roofs. Permanent ladders
allow same-direction following at 20-unit spacing; opposing traffic queues.
Busy six-worker crews may admit relief through generated spawns, up to the
existing nine-worker limit. Unassigned crew drink, smoke, rest, or watch; these poses are
interruptible when work becomes available. Permanent and temporary ladders are
still used where needed to reach the roof.

Host throughput measurements (fixed six, fixed nine, and six plus relief):

```sh
cmake -S components/building_clock/test -B build/building_clock_tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build/building_clock_tests
build/building_clock_tests/building_clock_throughput_tests 32
```

The argument is the number of deterministic world roots (1-128). Each root
runs three single-digit changes, a multi-digit rollover, and midnight. An
optional second argument prints a five-second timeline for the first fixture.
Output includes activity-time percentages, navigation/rope-lane waits,
paired deliveries, continued rope sections, relief use and peak job/load slots.
Optional tending is reported separately and excluded from productive counts;
simultaneous masonry work and aggregate stable-within-60s results are included.

Collapse-only CPU and drawing benchmarks (host measurements, not ESP32 FPS):

```sh
cmake --build build/building_clock_tests --target building_clock_collapse_benchmark
build/building_clock_tests/building_clock_collapse_benchmark
cmake --build build/building_clock_viewer --target building_clock_render_benchmark
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_render_benchmark
```

Both optional targets use `-O2` and print three process-CPU-time repetitions.
The geometry benchmark samples all numeral/section fixtures, including partial
construction; the draw benchmark saturates falling/pile capacities on an SDL
software canvas. They do not save PNGs or time file compression. The default
10,000 geometry rounds / 5,000 draw frames can be overridden by one argument.
See `docs/building_clock_visual_overhaul.md` for measured limits and known issues.

## Motion review and character checks

Export every frame of a deterministic sequence (the output directory must
already exist). Frame spacing must be a positive multiple of 50 ms. Exporting
frames and pausing do not advance animation independently of simulation time.

```sh
mkdir -p build/builders_sequence
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --seed 0x6a09e667f3bcc909 --scenario single --duration-ms 80000 \
    --frame-ms 100 --sequence build/builders_sequence
ffmpeg -framerate 10 -i build/builders_sequence/%06d.png \
    -vf scale=960:960:flags=neighbor -c:v libx264 -crf 16 -pix_fmt yuv420p \
    build/builders_sequence.mp4
ctest --test-dir build/building_clock_viewer --output-on-failure
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_viewer \
    --animation-sheet build/builders_characters.png
```

The character check compares software-rendered frame hashes for walk, climb,
carry, hammer, winch, shovel, inspection and unpacking poses. Its sheet is a
synthetic pose review, not a simulated gameplay sequence. See
`docs/building_clock_visual_overhaul.md` for captures, tradeoffs and remaining
limitations. `--animation-check` runs the same checks without writing a sheet.

Smoking now has two hand-to-mouth draws, a red ember and six rising/fading smoke
puffs. Bottle breaks raise and tilt the bottle, tip the head back, show a short
pour, then throw the bottle forward or over the shoulder. Normal-size arms gesture without
stretching to meet the bottle. Its body retains its thickness through eight
rotation poses. The bottle and tip are dark green, the label blue and the four
moving liquid pixels red. It
follows a gravity arc, smashes on the first platform it reaches (possibly a
lower one), and separates into five pixels which roll four to eight units in
the throw direction before disappearing after 750 ms.
The shared tea activity still uses a reusable cup, not a discarded bottle.
Useful work can interrupt any pose; an already released bottle finishes its
fall/ground roll independently. The simulation records one fixed 16-byte
release origin/time/direction per worker (144 bytes total), with no particle
objects or physics updates. Replay/reset clears that history.

Alternate bottle/tea opportunities now become non-drinking activities. Bottle
break counters survive job interruptions; tea is non-alcoholic. After a bottle
release, the worker has eight seconds of restrained upper-body sway when walking
on a platform. Drunken platform walking runs at one-third normal speed until
the eight-second expiry; ladder/rope movement and trolley pushing are unchanged. Safe automatic
accident exposure has double weight during this period, retaining the existing
construction/evacuation exclusions. Standing workers can look around after the
throw; the discarded bottle retains its captured direction. The 1600 ms flight
horizon covers every in-world lower floor before the bottle exits the display.

Eight-row native-pixel/4x animation studies (both facings, separated to avoid overlap):

```sh
mkdir -p build/drinking_review/studies
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests \
    --drinking-studies build/drinking_review/studies
ffmpeg -framerate 20 -i build/drinking_review/studies/throw_%03d.png \
    -filter_complex 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/drinking_review/forward_throws_rows.gif
ffmpeg -framerate 20 -i build/drinking_review/studies/wobble_%03d.png \
    -filter_complex 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 build/drinking_review/drunken_walks_rows.gif
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests --natural-breaks
```

Throw row A is the accepted backward reference; B-H study forward gestures.
Walk row A is the initial restrained sway; B-H are alternatives. These study
variants are presentation-only parameters, not extra worker types or simulation
states. The natural-break diagnostic runs three stable minutes in each family.

Native 480x480 synthetic sequences and a draw-cost measurement can be reproduced
with the test executable (the four-worker fixture includes both facing directions
and a bottle falling from an edge to a lower platform):

```sh
mkdir -p build/builders_breaks
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests build/builders_breaks
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests --benchmark
```

It exports one PNG every 50 ms across a complete four-second gesture. With no
argument it runs timing, landing, deterministic rendering, non-mutation and
useful-work interruption checks, also included in the viewer's CTest suite.

Detailed read-only construction traces, using the same host test build:

```sh
build/building_clock_tests/building_clock_bottleneck_trace single build/builders-single
build/building_clock_tests/building_clock_bottleneck_trace rollover build/builders-rollover
```

These write worker samples, section changes and job changes to three CSV files
per prefix plus a site/cargo CSV, and print milestone/wait summaries to stdout. A final optional root
seed overrides `0x6a09e667f3bcc909`. Diagnostics verify byte-identical replay
against an unsampled control. See
[the current visual/status report](../../../docs/building_clock_visual_overhaul.md)
for measurement caveats, diagnostic limits and remaining bottlenecks.

`building_clock_site_tests` checks whole-sequence sack accounting, loaded
trolley deliveries, separate work spots, cancellation and safe recovery-worker
recall during a generated-world ladder traversal. Recovered loose masonry is
recorded in depot inventory; conversion into replacement kits is not implemented.
