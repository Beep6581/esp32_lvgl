# Building Clock Simulation Specification

Status: approved design direction plus current implementation notes.
Reviewed on `buildclock`, 2026-12-06, after shared-renderer/firmware integration
checkpoint `d05ac7b`, planning optimization `0720cc8` and presentation `081d506`,
with the drinking/throwing refinement described below.

## Current implementation and ChatGPT handoff

Read this document for architecture/design and the
[visual overview and ChatGPT report](building_clock_visual_overhaul.md) for
current measurements, known failures and presentation review. The standalone
throughput document has been removed. Diagnostic commands are also in the host
README.
Requirements expressed as future goals are not claims of implemented behavior.

- Implemented: version-6 generation/validation/selection, bounded navigation,
  reservations and spaced permanent-ladder following, workers/jobs/material
  kits, complete collapse/rebuild, safe unfinished rollover, semantic snapshots
  and the SDL2 viewer. Builders manage their own ropes; tending is optional.
- Runtime routes now use a query-local adjacency index, preserving the original
  weighted search and node/edge tie ordering. Assignment scans reuse one primary
  route plus a bounded table of nearby-worker comparison costs. No retained
  cache, model/capacity changes or scheduling-policy changes were introduced.
  See the visual report's planning-latency section for measured worst-case gains
  and the additional stack requirement.
- Presentation now supports exact dirty-tile rendering and interpolation between
  consecutive 50 ms semantic snapshots. Firmware defaults to 30 ms presentation
  (33.3 FPS) with one quantum of display latency. Neither route decisions nor
  simulation stepping, movement speeds, work durations or random streams change.
- Bottle and tea breaks now occur on alternate opportunities. Released bottles
  have forward/backward ballistic throws independent of later worker turns.
  An absolute eight-second post-bottle expiry drives platform-walking sway and
  one-third normal walking speed, and doubles applicable safe automatic-accident
  exposure without relaxing construction/evacuation exclusions. Ladder/rope
  speeds and action durations remain unchanged. Recoverable balance loss and
  simulation-owned bottle contacts are implemented; see the incident policy below.
  See the visual report for hardware results, memory costs and limitations.
- Stable-site behavior now belongs to the simulation, not viewer-fed jobs:
  shared maintenance kits, actual dust patches, girder servicing, beam checks,
  brief paired drawing reviews and tea stops. These bounded platform excursions
  yield to recovery, construction and hazards without teleporting workers/tools.
- The accepted one-third drunken-walking-speed baseline scores 86/96 (89.6%)
  single-digit rebuilds stable within 60 seconds with six plus relief. Adding
  bottle reactions scores 85/96 (88.5%); one 59.55-second case becomes 61.60
  seconds when its loaded section installer pauses after a hit. The existing
  90% extended-test assertion is retained and fails on both runs. Earlier
  87/96, 89/96 and 93/96 figures are historical. Automatic fatal accidents
  cannot begin during construction; physical hits can pause work safely.
  This is not a guarantee for arbitrary worlds or multi-digit changes.
- Functional equipment: self-managed rope clamps/harnesses, optional idle
  winching, installed temporary access and worker-operated rubble trolleys.
  Clearing bags rubble, carries it to real bays, then loaded trolleys deliver
  sacks to recovery chutes. Each bay also has a gravity outlet into a recovery
  collection hopper within its existing footprint. Unserved bays drain there;
  served bays give trolleys priority before draining old/excess stock. Stable
  crews fetch equipment through real routes.
  A worker-operated crane now competes with manual kit delivery using route,
  hoist and loading estimates. No receiving builder is required to land real kits
  on roof receiving trestles; manual transport remains the default/fallback.
  Lifts, structural-kit cart delivery and worker rides remain deferred.
- The current `idf.py build` succeeds with a repository-local component cache;
  installed dependencies and hardware configuration were not changed.
  Building Clock now has a separate firmware app mode and a shared RGB565
  renderer. The device was flashed and runs at about 20 submission FPS in
  serial profiling; the user confirmed the on-device artwork looks good.
  Extended transition measurements and planning-latency findings are in the
  visual report. Other modes remain available.
  A portable UTC/local-calendar controller now supplies minute-ahead forecasts,
  route-derived advance evacuation and boundary-only retargeting. The viewer's
  continuous mode uses it; --live-clock samples host time/zone, --clock-start
  supplies deterministic civil inputs. Immediate single/rollover fixtures remain.
- The latest accepted presentation keeps short/wide masonry digits and the C64
  workers, uses a cyan-blue crane with a consistently yellow hoist cable, and colors weekday/month orange and
  day/year steel blue. `ref/mockup4.png` remains the aesthetic reference.
- Preserve deterministic replay, fixed storage, actual generated routes, safe
  evacuation, and the existing display configuration. Next work requires its
  own task; do not treat older diagnostic recommendations as an active request.
- The independent cat-and-mouse story, selected C4-D grey/purple cat, original
  lavender-whiskered mouse and mixed hard-hat/flat-cap crew are implemented.
  All 20 core tests, nineteen viewer/diagnostic tests and the 32-root animal regression pass. See the
  visual report for the ladder-clearance correction and verification limits.
  Bottle throwing now takes 125 ms after the unchanged 250 ms lowering motion;
  actual release timing follows the shared animation constants.
- Rare worker accidents and physical replacement are implemented. Their private
  deterministic stream does not consume construction/animal randomness. See the
  accident model below and the visual report for measured costs and limitations.
- Five representative worlds each passed 24 continuous simulated hours before
  and after a measured permanent-rope-access optimization, with byte-identical
  replay and no detected ownership/slot leaks or stalled unchanged projects.
  Whole-clock stability in single-digit minutes is 5980/6475 (92.4%) combined,
  but the central-world outlier is only 67.1%. The separate established 32-root
  benchmark remains 87/96 (90.6%). See the visual report for seeds, definitions,
  timing distributions and subsequent recovery correction; do not conflate the
  two benchmarks or treat the aggregate as a per-world guarantee.
- Permanent rope-access sufficiency is cached per incoming digit plan. It
  depends only on immutable geometry and permanent routes, not occupancy,
  temporary edges or machinery. A target/plan change invalidates it. Failed
  assessments still use the normal temporary-access lifecycle. Two booleans
  occupy existing per-digit padding; context/state/snapshot sizes are unchanged.
- The current core suite is 20 tests; viewer/diagnostic suite is 19. The optimized-build
  transition-statistics test now compares fields instead of struct padding.
  Simulation replay still compares complete contexts. Firmware build passes;
  hardware startup/transition metrics are recorded, not full qualification. Calendar/clock behavior is
  now host-tested through the same portable controller intended for firmware.

Minute-ahead timing results and the deliberately exposed tradeoffs are in the
latest section of the visual report. The matched isolated batch improves
100/111 -> 104/111 single-digit <=60 s completions; it is not the same population
as the established 87/96 benchmark. Day-long aggregate stability improves
5977/6475 -> 6031/6475, but one lower-route fixture regresses and the central
fixture remains below 90%. Do not infer universal completion guarantees.

Continuous checks retain simulation state between natural minute updates;
they do not reset workers, refill resources or force completion. Background
activities/accidents use their ordinary scheduling. Only a separately reported
post-day drain holds the last target to verify eventual active-resource cleanup.
Bagged bay stock is inventory, not cleared loose-debris slots. The bridge world's
unserved bays previously accumulated 7658 sacks/day despite no active-slot leak.
The 2026-12-02 recovery outlets correct this: a day in each family and a separate
seven-day bridge run check conservation, bounded backlog and eventual emptying
without resetting state. See the visual handoff for exact counts and limits.

### Worker accidents and roster lifetime

Worker array indices remain stable reservation/job IDs. `worker_count` counts
allocated roster slots, not the currently available workforce. A slot's presence
is PRESENT, ACCIDENT, ABSENT or ENTERING; only PRESENT workers receive ordinary
work, count as usable crew, participate in occupancy spacing or require digit
evacuation. A replacement reuses the cleaned slot and increments `incarnation`
for its appearance. Slots are never compacted on death.

One `building_clock_accident_t` holds the current incident, timing, geometry,
seed and counters. The bounded phase sequence is APPROACH -> STUMBLE -> FALL ->
AFTERMATH -> IDLE. Victims must be free-handed, off-duty and outside equipment,
rope, route and active job ownership. Interrupted maintenance puts its shared
tool down normally. Node/edge reservations and terminal job ownership references
are released before approach; loads, rubble and equipment are never abandoned.

The worker walks at the existing speed to an actual nearby platform end, reacts
for 450 ms, then falls under integer gravity onto the nearest real lower surface.
The fall column must avoid all digit hazard envelopes. Drops require at least
48 world units. No invisible floor or geometry repair is introduced. If useful
work or a rollover arrives before the fall, the incident cancels and the worker
walks back through the existing platform-return behavior. A fall already begun
continues; its column and replacement entry are safe from digit collapse.

At impact the worker becomes unavailable. Sixteen transient red pixels are
sampled from initial velocities, deterministic release delays and constant
gravity; the highest rises 36 units for an 18-unit body. There is no per-particle
state, allocation, collision loop or secondary physics. After 900 ms an opaque
angel rises or an opaque devil descends; integer geometry provides the position,
and the viewer supplies wings, limbs and accessories. These are presentation
samples of the semantic event, not simulation entities.

At impact +1400 ms a replacement starts when a safe, free permanent endpoint
near the screen boundary is available. It visibly hops from off-screen onto
that endpoint over 650 ms, holding the landing reservation. It then follows real
permanent navigation to the slot's generated worker station. Construction may
recall this return route at a graph node. A blocked entry waits rather than
teleporting. The departed worker's spirit may still be visible while the new
worker contributes; they are not the same worker reappearing at the impact site.

`building_clock_accidents_set_interval()` configures the mean interval, varied
by +/-20%; zero disables automatic incidents. The default is 15 simulated
minutes after the previous incident completes. Busy/no-safe-fall opportunities
postpone a start by one second. `building_clock_accidents_trigger()` requests a
safe incident immediately, with automatic, heaven or hell fate, and returns
false without mutation when none is possible. Stream ID 5 derives from the
accepted world's root seed. These APIs remain independent of SDL/LVGL/RTC.

### Recoverable balance and bottle contacts

`building_clock_incidents_set_policy()` configures a site-wide spontaneous
balance opportunity every 120 seconds, varied +/-20%, a 2000-3000 ms recovery,
a ten-unit edge distance, and conditional fall probabilities of 120/1000 for
a stumble and 650/1000 for a bottle hit. Zero interval disables spontaneous
starts; bottle contacts have their own enable flag. Explicit test triggers
remain available. Starts select unladen free workers on real platforms during
quiet periods, not construction or minute-ahead preparation.

A balance record temporarily pauses the existing action/route, retaining its
job, cargo and reservations. It does not create another worker state machine.
Hazards/evacuation and advance preparation interrupt the reaction. Bottle hits
may pause a busy worker, but fatal falls still require all existing accident
safety conditions: no owned work/cargo/equipment, no critical construction,
and a genuine near-edge fall column with a safe lower impact surface. A worker
gripping a ladder/rope struggles in place and retains the grip. If conditions
become unsafe before a pending fall, recovery wins. Failed recoveries reuse
the existing gravity, splash, afterlife and physical replacement sequence.

The simulation samples the shared ballistic bottle trajectory at bounded 5 ms
intervals within each 50 ms quantum, interpolating the same broad-platform
worker anchors used for drawing. Small head/body rectangles identify the first
contact before the first actual platform landing. The source cannot hit itself.
The release record latches victim slot/incarnation, head/body kind, impact age
and position once; drawing stops that bottle and shows its impact/fragments.
These are coarse anatomical contacts, not sprite-pixel collision masks. No
per-particle state, allocation or general physics system is introduced.

Drunkenness doubles spontaneous exposure/selection, not its conditional fall
chance as well. A physical hit has no random initiation, so only its conditional
fall chance doubles, capped at 950/1000 to preserve possible recovery. Legacy
direct fatal accidents retain their existing separate exposure rule. Head and
body hits are distinct records. Rare head-hit retaliation is implemented below.

### Rare retaliation

One bounded interaction record can remember the head-hit worker and the actual
thrower, with both roster incarnations. The thrower's incarnation is captured
when the bottle is released, so neither an old projectile nor a pending grudge
can target a replacement in the same slot. The default opportunity is 20/1000
qualifying head contacts, configured by `retaliation_per_mille` in the incident
policy; zero disables new opportunities. Body hits never initiate retaliation.

The sequence waits for balance recovery, then requires quiet conditions and
both original workers free of jobs, cargo, ropes, equipment and active routes.
It releases incidental upkeep/tool claims, holds the thrower in place, shows a
700 ms anger reaction, and approaches over real platforms and existing permanent
walk/climb routes. Machinery rides are not assumed available. The final approach
keeps the figures 10-16 units apart. No runtime connections are invented.

Striking uses 7-21 deterministic repetitions at 240 ms each, followed by an
800 ms fall/bleed pose. The platform death then enters the existing single
accident aftermath, opaque angel/demon and physical replacement flow. Knife,
flinches and blood are derived presentation, not simulated weapon/particle
entities. No persistent health or generic combat system is introduced.

Construction, preparation, hazards, identity/presence changes, occupation or
another balance reaction cancel before death. Unreachable approaches and a
30-second overall timeout also cancel. Occupied edges finish through normal
navigation and release their reservations. Interrupted nonfatal poses do not
leave a persistent injury. Once death is committed, replacement/afterlife must
finish even if a minute changes. Retaliation has no drunkenness multiplier.
Normal accident/balance probabilities and one-third drunken walking are intact.

Version 6 removes generated standalone vertical support girders and their
drawing code. Platforms/girders are horizontal; yellow ladders provide vertical
worker access, including ladders with horizontal temporary decks. The crane
mast remains functional equipment, not a walkable girder. Existing semantic
support slots are empty; geometry is not repaired after validation.

This document defines the generated construction world, clock transition
simulation, workers, jobs, materials, machinery, validation, and deterministic
seed behavior for the building clock. It deliberately does not define a
graphics backend, sprite or tile format, framebuffer strategy, dirty-region
algorithm, color encoding, or display synchronization method.

The existing particle clock remains a separate mode. The building clock should
be introduced as a separate application mode so that it can be developed and
tested without changing the particle clock or the display path.

## 1. Design goals

The simulation should produce a small, coherent 1984-style platform and
construction game which happens to display the time.

The important properties are:

- The world is generated once at boot and remains fixed until reboot.
- Different boots should normally produce meaningfully different levels.
- The time occupies fixed, protected digit envelopes.
- Permanent generated geometry must not obstruct those envelopes.
- Workers, debris, loads, temporary ladders, and temporary scaffolding may
  intentionally enter digit envelopes while construction is in progress.
- Workers use the actual generated platforms and ladders rather than a separate
  invented navigation layout.
- Construction activity continues during stable minutes.
- Digit changes are physical collapse and reconstruction events.
- Simulation cost and entity counts remain bounded.
- A logged fixed seed reproduces a world and its behavior in both the simulator
  and firmware.

## 2. Existing project integration

The project already has useful high-level clock infrastructure:

- mutually exclusive application modes;
- a clock task driven by elapsed time;
- `time()` and `localtime_r()` based local-time handling;
- minute and second change detection;
- a separation between simulation state and presentation;
- deterministic pseudo-random behavior; and
- runtime performance logging.

The building clock should reuse those concepts. It should not reuse the
particle mask or extend the particle engine into an unrelated game simulation.

The intended project-owned modules are conceptually:

- world generation and validation;
- navigation graph construction;
- building-clock simulation;
- a renderer-neutral scene snapshot; and
- a portable RGB565 renderer and separate desktop/firmware presentation adapters.

These are specific parts of the building clock, not a generic game framework.

## 3. Coordinate regions and invariants

The simulation uses the 480 by 480 display as its design space. The current
short, wide masonry clock reserves these regions:

| Region | Initial placement | Rule |
| --- | --- | --- |
| Hour tens | x 45-122, y 170-313 | Permanent generated geometry excluded |
| Hour units | x 132-209, y 170-313 | Permanent generated geometry excluded |
| Colon | x 222-257, y 170-313 | Permanent generated geometry excluded |
| Minute tens | x 270-347, y 170-313 | Permanent generated geometry excluded |
| Minute units | x 357-434, y 170-313 | Permanent generated geometry excluded |
| Date band | x 0-479, y 420-479 | All generated geometry excluded |

Each digit also has a work halo immediately outside its envelope. The halo may
contain permanent access nodes and attachment points, but permanent platforms
must not cross the numeral face.

The exclusion rule applies only to permanent generated level geometry.
Intentional construction activity may enter a digit envelope, including:

- workers;
- carried material;
- crane hooks and suspended loads;
- falling and settled debris;
- temporary platforms and scaffolding;
- temporary ladders; and
- carts or lifts where a generated route permits them.

Temporary objects must still be removed when their job is complete and must not
permanently obscure an unchanged digit.

## 4. Fixed-capacity world description

The generated world is immutable after startup. Use explicit fixed-capacity
arrays and counts rather than runtime allocation or generic containers.

Current compile-time safety limits are:

| Item | Maximum |
| --- | ---: |
| Permanent platform spans | 18 |
| Permanent ladders | 10 |
| Side towers or major supports | 4 |
| Cranes | 1 |
| Lifts | 1 |
| Cart routes | 2 |
| Material depots | 1 |
| Debris bays | 4 |
| Staging areas | 8 |
| Worker spawn points | 10 |
| Temporary scaffold attachment sets | 8 |
| Navigation nodes | 112 |
| Navigation edges | 192 |

These are safety bounds, not targets. A normal world should be substantially
sparser.

The world description contains semantic geometry and relationships:

- platform spans and their walkable surfaces;
- ladders and the surfaces they connect;
- machinery positions and working ranges;
- cart routes and stops;
- depot, debris, staging, and spawn areas;
- per-digit work-access locations;
- temporary-structure attachment locations;
- navigation nodes and edges derived from the geometry; and
- the accepted seed, attempt number, and generator version.

It contains no renderer-owned data.

## 5. Procedural generation grammar

Generation uses hidden topology families as constraints, not visibly fixed
templates. A topology family defines only relationships such as "there is a
lower route connecting both clock halves" or "the crane side has upper access."
It does not prescribe exact coordinates or lengths.

Useful topology families include:

- a continuous lower service route with two asymmetric upper branches;
- two lower routes connected by a raised bridge;
- an asymmetric loop with one tall side tower;
- two side towers joined by staggered interior ledges; and
- a low central route with machinery access from one upper side.

For each candidate world, the generator performs these steps:

1. Choose a topology family.
2. Choose compatible vertical levels within safe bands.
3. Generate platform spans with randomized endpoints and gaps.
4. Assign left/right machinery, depot, and rubble responsibilities.
5. Place ladders or a lift so adjacent route levels are connected.
6. Place staging areas and digit work-access points.
7. Generate cart routes on suitable continuous spans.
8. Place worker spawn points on safe, connected surfaces.
9. Add a bounded amount of optional scaffolding and support structure.
10. Run inexpensive preliminary geometry and composition checks.
11. Derive the navigation graph from the resulting geometry.
12. Run complete read-only validation, including reachability and construction
    access checks.

Compatible choices should be randomized independently where possible:

- platform height within a permitted band;
- span length and side inset;
- ladder position along a span;
- left or right crane placement;
- crane reach and staging assignment;
- depot and rubble-bay side assignments;
- one or two cart routes;
- staging-area ordering;
- support style and spacing;
- spawn distribution; and
- optional ledges and scaffold anchors.

The generator should avoid merely selecting one of a few recognizable screens.
Repeated boots should change the silhouette, major routes, vertical rhythm, and
machinery balance while still looking intentionally designed.

## 6. Seed model

Use one root seed for a boot and derive independent deterministic streams for:

- world layout;
- construction scheduling;
- worker behavior; and
- cosmetic incidental events.

Separating the streams prevents an added worker gesture from unexpectedly
changing the generated level.

Normal operation uses a fresh boot seed. Debug operation accepts an explicit
seed. The following values must be logged:

- root seed;
- generator version;
- accepted generation attempt; and
- derived behavior seed, if it is independently configurable.

A world is reproducible with matching source revision, root seed, generator
version and attempt. Historical generator algorithms are not retained behind
the version argument; checking out their matching code is necessary to replay
older layouts. Behavioral replay also needs matching simulation code and the
same initial state and ordered time/input sequence. When generation rules
change incompatibly, increment the generator version.

Candidate attempts are derived deterministically from the root seed and attempt
number. Rejecting a candidate therefore remains reproducible.

The Building Clock uses PCG32 for stream stepping. It has small state, uses only
defined fixed-width unsigned integer operations, and is inexpensive enough for
layout and behavior decisions on ESP32-S3. It is not used for cryptography.
SplitMix64's finalizer derives stable per-purpose seeds from the root seed and
numeric stream identifiers. Each purpose owns a separate PCG32 state, so draws
from one stream do not change another stream.

Normal boot seed selection reads one 64-bit root seed with ESP-IDF's
`esp_fill_random()`. A fixed-seed configuration bypasses that entropy read for
replay. Application-mode wiring and logging are deliberately deferred.

## 7. World validation

Complete validation is a separate read-only pass over a candidate whose
navigation graph has already been derived. It returns an explicit failure
reason. Inexpensive geometry and composition checks may reject clearly invalid
candidates before graph derivation. Any candidate rejected by complete
validation is discarded and regenerated from another derived seed; it must not
be patched into validity.

### 7.1 Geometry checks

- Every object lies inside the screen design space.
- Permanent geometry does not intersect digit envelopes or the date band.
- Platform spans have useful length and valid support relationships.
- Ladders terminate on real walkable surfaces.
- Machinery does not overlap another permanent object incompatibly.
- Debris bays have free falling space above them.
- Temporary attachment points connect to valid permanent structure.
- All item counts remain below their fixed capacities.

### 7.2 Readability and composition checks

- The four digit envelopes and colon remain visually separated.
- No permanent route crosses a numeral face.
- No dense wall of supports fills the central negative space.
- The upper skyline contains at least one substantial open region.
- Optional decoration stays subordinate to clock masonry.
- The date band remains completely clear.
- Generated geometry leaves a configured minimum proportion of the available
  construction area as black negative space.

The negative-space check measures permanent world geometry only. Temporary
construction may make an active area busier for a limited time.

### 7.3 Navigation checks

- All worker spawns belong to the main connected navigation component.
- The depot, staging areas, debris bays, and machinery controls are reachable.
- Every digit has reachable lower, side, and upper work positions.
- Every debris bay has a route to the depot or a material exit.
- Every cart stop connects to a worker route.
- Narrow ladders and platforms have valid waiting or turn-around nodes.
- A worker can retreat from each digit hazard zone to a safe node.

### 7.4 Construction checks

- Each digit can receive material from at least one staging area.
- Each upper digit section is reachable by ladder, lift, crane, or a valid
  temporary scaffold chain.
- Crane-dependent jobs lie within the generated crane working range.
- Every temporary scaffold sequence has a valid build and removal route.
- Debris from one digit cannot settle in another digit's required foundation.

### 7.5 Retry and fallback

World selection runs at most four normal candidate attempts, numbered zero
through three. Each attempt is independently derived from the requested root
seed, generator version, and attempt number, then passes through preliminary
validation, navigation derivation, and complete validation. Selection records
the stage and explicit reason for every rejected attempt so application wiring
can log the diagnostics without coupling generation to ESP logging.

If all four normal attempts fail, selection runs root seed
`2`, generator version 5, attempt 0 through that same pipeline.
Version 5 connects bridges to both roofs, distributes real boot spawns across
upper/lower work areas, and gives permanent/predefined temporary ladder columns
explicit clearance. All permanent platforms must belong to the usable graph.
Version 4 added the richer connected service-ledge and roof-bridge grammar;
version 3 introduced the short, wide digit geometry and connected upper-step
grammar, and version 2 introduced debris-aware lower-support placement.
This combination is a known-valid instance of the normal generator grammar,
not a separately hand-authored level. If it stops passing after an intentional
generator or validation change, the fallback configuration must be updated to
another verified grammar instance. A failed fallback is a hard error and no
candidate world is returned.

## 8. Navigation model

The navigation graph is derived from each candidate's generated geometry before
complete validation. An accepted world retains that derived graph.

Node types include:

- platform endpoint;
- platform junction;
- ladder top or bottom;
- cart stop;
- lift stop;
- digit work position;
- staging position;
- depot position;
- debris position;
- machinery control position;
- spawn position;
- safe waiting position; and
- temporary scaffold attachment position.

Edge types include walk, climb, ride, and temporary connection. Edges record
direction, traversal cost, capacity, and whether carrying a large load is
allowed.

Route finding occurs when a worker accepts or must replan a job, not on every
simulation update. It uses fixed-capacity Dijkstra search over the generated
graph and the stored traversal costs. Equal-cost choices prefer fewer edges,
then the lower predecessor node ID, then the lower edge ID. Selection of the
next equal-cost search node uses the lower node ID. This makes routing stable
across host and ESP32 builds without relying on pointer or incidental iteration
order. A route contains at most 112 nodes and 111 edges.

Route requests explicitly choose whether cart and lift topology may be planned.
Finding such a route does not mean the machinery is ready or that traversal is
instantaneous; the retained ride-edge ID lets the later worker state machine
wait for and reserve the machinery. Large-load requests exclude every edge not
marked as load-capable.

Until the cart and lift runtime state machines exist, the first worker layer
sets `allow_machinery_edges` to false. A destination reachable only through a
ride edge is therefore topologically connected but remains pending rather than
being assigned to a worker that cannot execute the route.

Runtime navigation stores fixed owner bit masks for every graph edge and node.
Edge capacity comes directly from the immutable graph and constrains traversal.
Node occupancy is a separate semantic rule: ordinary platform, junction,
ladder-end, staging, depot, debris, and spawn nodes allow the full bounded crew;
safe-waiting, digit-work, machinery-control, and temporary-attachment nodes are
capacity one; cart stops allow two workers; and lift stops allow three. A
limited ladder therefore does not make its platform endpoints capacity one.
Permanent ladders permit same-direction following with at least 20 design
units between 17-unit worker bodies. Opposing traffic waits until the ladder
is empty. Admission and progress enforce spacing separately from the bounded
reservation owner mask; the graph's ladder capacity is the crew limit, not an
invitation for workers to overlap. Short temporary-access segments retain
capacity-one traversal and exclusive work landings.

Acquiring an already-owned resource is idempotent. Before movement, all workers
that are ready to depart release their source-node occupancy. They then request
the route edge and destination node in ascending stable worker-ID order. If the
destination is unavailable, the edge reservation is rolled back and the worker
waits. This avoids hold-and-wait cycles while keeping contention deterministic.
Workers with ready compatible work at their current station stay for it before
idle egress. Otherwise workers leaving exclusive work points move to the nearest
ordinary crew-capacity node before becoming idle. Explicit per-owner release
and full reservation reset support cancellation cleanup. These conflicts create useful
unscripted-looking behavior without general collision avoidance.

The scene snapshot assigns stable design-space presentation positions when
multiple workers share exactly the same broad platform location. Capacity-one
work points, ladders, machinery controls, and temporary attachment points are
never spread this way; narrow points remain exclusive and permanent ladders
use actual spaced traversal positions. This
keeps broad-area crews individually legible without changing logical occupancy
or adding continuous collision physics.

Broad platforms also support bounded local activities: quiet breaks, separate
unpacking/pickup spots and loaded recovery trolleys along existing flat cart
routes. These require an actual continuous platform, not an invented navigation
connection. Workers retain broad-area anchor ownership and physically return
before routing to new work. Optional rope helpers do not create a separate
excursion or displace crew: they assist only from an already nearby position.
Narrow nodes/ledges and ladder traversal keep their normal reservations.
Local return travel contributes to evacuation lead time, and collapse still
waits for actual safety. A preempted trolley retains its intermediate progress
and cargo. Recovery workers finish the current edge/ladder or individual sack
transfer before yielding. Brief broad-platform passing uses directional depth
lanes and a shoulder-turn pose; it is not continuous collision avoidance.

The semantic state includes a fixed sixteen-entry history of brick seating,
debris landing/clearing and digit completion. These timestamped world events
may drive presentation feedback without adding renderer-owned particles or
changing simulation behavior. Overwriting old history is deterministic and
does not affect jobs or physical state.

Temporary structures add only predefined validated edges. Each temporary access
set has permanent upper and lower endpoints plus intermediate work-level
anchors. Navigation derives one temporary edge between each adjacent pair, so
vertical movement follows a real ladder or the ladder inside a scaffold rather
than one abstract full-height connection. Removing a temporary structure first
requires that no worker is using its nodes or edges. Runtime navigation owns an
attachment activation mask and includes a temporary edge only when both the
route request permits temporary connections and that attachment is active. The
immutable world graph is never modified.

## 9. Clock and digit state

The simulation stores four current digits, four target digits, and a colon
state. Each digit has an independent lifecycle:

1. `STABLE`
2. `PREPARING`
3. `EVACUATING`
4. `COLLAPSING`
5. `SETTLING`
6. `CLEARING`
7. `FOUNDATION`
8. `STRUCTURE`
9. `RECOGNIZABLE`
10. `FINISHING`
11. `COMPLETE`

Unchanged digits remain stable. A changed digit retains its old construction
plan through collapse and its new plan through reconstruction.

Digits are visually made from many bricks but simulated as a bounded set of
structural sections. Possible semantic sections are:

- foundation or base course;
- top beam;
- middle beam;
- upper-left and upper-right piers;
- lower-left and lower-right piers;
- corner or diagonal sections; and
- small finishing or infill sections.

Each numeral has a section dependency plan. The plan need not look like a
seven-segment display. Several ready sections may be built in different valid
orders, allowing variation between transitions.

A section can be absent, staged, in transit, placed, secured, failed, falling,
or debris. A few loose bricks may accompany a section for visual character, but
the simulation does not account for every brick.

The first transition layer accepts an explicit HH:MM value without depending
on an RTC or operating system. The first value establishes four stable digits.
A later value starts `PREPARING` only for changed positions, retains the old
numeral in `outgoing`, and creates an absent structural plan for the target in
`incoming`. Changed digits now continue through clearing, dependency-ordered
reconstruction, inspection, `COMPLETE`, and promotion back to `STABLE`.
Another target can arrive during any phase. Only digits whose target changes
cancel obsolete work. During reconstruction, the actual installed masonry
prefix becomes the outgoing structure, including partially placed sections;
absent and staged sections do not suddenly become solid. An existing collapse
continues with its original section identity and trajectories while its next
target changes. Unchanged digit projects retain their work. Old local rubble
remains for clearing. Collapsing an unfinished structure still requires safe
evacuation, including rope retrieval by suspended workers.

### Rope work and crew coordination

Rope access is a bounded worker-owned excursion from an existing graph node on
a real overhead platform. The platform must span the work, and the descent
columns must not cross another permanent platform. Routing reaches that node;
the worker then positions the anchor along the same continuous surface,
descends and places masonry within a small horizontal reach. A builder-controlled
travelling beam clamp can reposition the suspended builder along the same roof;
it cannot leave that platform or sweep through another occupied rope lane.
Blocked crossings require roof retrieval. Returning to the graph node precedes normal
routing. Rope state is semantic and included in the scene snapshot. Cancellation
retrieves the worker without teleporting them to the roof. Ropes do not mutate
the immutable graph or enable arbitrary shortcuts between platforms.

Every builder uses a self-managed harness ascender/descender, including in
multi-worker crews. No belay job, assigned tender or half-crew builder limit
is required. Actual work-position capacities and rope lanes still constrain
parallel construction. An otherwise idle rigger may assist at a nearby roof
winch without reserving a job or moving to a new station. Assistance has no
effect on rope speed or availability, yields to useful work immediately, and
cranks only after actual ascent/descent displacement in the current quantum.
Preparation, stationary work, blocked movement and horizontal repositioning
do not trigger winching. Temporary ladder/scaffold
installation is omitted only when permanent routes can also deliver workers
from staging to every required overhead position.

Delivery is a separate job, including a four-second staging action. Where a
section has usable overhead access, couriers deliver to a real roof cache and
builders pick up there. Each load records its actual pickup node separately
from its associated staging area. One project may use the existing eight load
slots; simultaneous projects have at most three each within that shared limit.
Delivery dispatch counts other deliveries, not builders, and permits up to
four concurrent deliveries at a broad cache (never exceeding node capacity).
Local workers continue ready jobs at the same station before idle egress;
clearing dispatch also considers nearby clearers about to finish, avoiding
unnecessary roof-to-ground trips.
Nearby available workers are preferred, but only when they can reach the job.

A courier may deliver two compatible small kits together, with one four-second
unpacking/staging action. Each kit retains a separate stable load slot and
section identity; there are no unbounded bundle chains. Paired kits serve the
same actual roof surface and are deposited at the same pickup node. A builder
may pack one additional staged kit for an adjacent dependent section on that
same rope-accessible platform. The second kit stays physically with the worker.
Once the first section is secured, a new placement job can continue from the
current suspended position, retaining its self-managed rope. Dependencies are
checked again at that handoff; no new material is delivered remotely. Cancelling
or recycling shared delivery/placement jobs clears every owning section reference.

Side piers own their footing bricks and depend on their local supports rather
than every preceding tier. This opens independent center/left/right work fronts
without changing numeral silhouettes. Secured sections become usable before
their builders finish retrieving ropes; promotion waits for all owning jobs.
Pacing minima form cumulative milestones from the start of clearing rather
than fresh idle holds after each late phase.

Crews initialized with six or more workers admit relief at generated spawn
locations when the crew is busy and at least two jobs are pending. Admission is
checked at 1500 ms intervals and uses the existing nine-worker capacity. Smaller
test crews remain fixed. `simulation.crew_limit = initial_count` disables relief
for comparisons. No movement or action speed was increased. Idle workers retain
their interruptible watching, drinking, smoking, and resting activities.

Visible brick order follows narrow vertical strips from lower to upper courses.
Placement progress records the installed prefix, so the same geometry is used
by rope work, the viewer, and interrupted collapse. No independent brick physics
is introduced. The throughput correction and its remaining limitations are
recorded in the [visual report](building_clock_visual_overhaul.md). The older
96.9% result predates subsequent site handling changes; the last full measured
single-digit <=60-second rate is 90.6%. Minute input remains independent of
completion, including outliers.

## 10. Build pacing

Pacing is data, not scattered transition constants. A pacing profile defines:

- preparation start during the preceding minute;
- evacuation start;
- collapse duration;
- settling duration;
- debris-clearing target;
- foundation target;
- first-recognizable target;
- major-completion target; and
- finishing target.

The intended artistic minute choreography is below. The portable clock
controller now forecasts the following civil minute from second 40. Quiet,
stable digits may stage their actual next-plan kits in advance; unfinished
projects retain their sole incoming plan and continue until evacuation. This
table remains an artistic target, not a hard completion guarantee.

| Milestone | Target |
| --- | --- |
| Begin staging next parts | second 40-45 of preceding minute |
| Begin evacuation | second 56-58 |
| Collapse | first 2-3 seconds after rollover |
| Settle and assess | through second 5-6 |
| Clear debris and establish base | through second 14-18 |
| First recognizable structure | near second 28-32 |
| Major construction complete | near second 42-46 |
| Finishing work complete | near second 52-56 |

The scheduler should create jobs toward these milestones. The implemented
reconstruction uses real job completion plus the minimum phase timings below;
it does not directly place sections merely because a timer expired.

If work is behind schedule, the simulation may:

- omit optional carrying trips;
- combine several loose pieces into a prefabricated load;
- source a section from an off-screen delivery point; or
- cancel decorative inspection jobs.

It should not teleport visible workers or run them at implausible speed. If work
is ahead, workers inspect, hammer, wait, or prepare future material.

Multi-digit transitions stagger collapses by a short configurable interval and
increase crews and equipment use. They do not multiply entity counts without a
fixed bound.

The headless profile keeps all timing in one data record. Evacuation is not a
fixed observation timeout: before a target is scheduled, the simulation can
report the required lead time from actual worker-to-retreat routes. The lead is
the longest traversal duration plus a fixed safety margin and a bounded
per-worker contention allowance. Scheduling the target activates its hazard so
evacuation can start during preparation. Collapse waits for both the computed
deadline and actual worker safety, so unexpected contention delays collapse
rather than allowing it to pass through a worker.

The current reconstruction profile reserves minimum phase durations of 5
seconds for clearing, 5 seconds for foundation work, 10 seconds for lower and
middle structure, 10 seconds for upper recognizable structure, and 4 seconds
for finishing. These are centralized pacing values; section readiness and job
completion, not elapsed time alone, advance the lifecycle.

Advance preparation is separate state, not an early HH:MM change. Its next
hour/minute, monotonic boundary, prepared/evacuating masks and ground-crew mask
are snapshot-visible. A stable digit's incoming plan can describe future kits
while its outgoing masonry and actual target remain unchanged. Two nearby
idle ground workers are reserved before courier dispatch, use actual graph
routes to lower/right access positions, then watch the impending work. Roof
workers are not sent down against supply traffic just to fill this allowance.
The shared eight-load pool bounds preparation; no extra kits or workers are
invented. Current construction outranks advance positioning, and advance work
interrupts optional upkeep safely.

Once per second during the window, the scheduler queries actual evacuation
costs. When remaining time is within that lead plus one check interval it
activates only changed-digit hazards, interrupts unsafe placement/inspection,
and holds those projects' lifecycle progression while workers retreat/retrieve
ropes. Other projects continue. Existing falling masonry still falls. New
demolition is impossible before the forecast's monotonic boundary; at that
boundary the normal set_time path adopts prepared kits or the actual unfinished
structure. Normal preparation/stagger/safety checks still apply after rollover,
and collapse waits for actual safety even if evacuation was late.

Cancelling a forecast removes only hazards it introduced. A source/time-zone
correction detaches future kits rather than deleting them: deliveries finish at
their real supported cache as unclaimed LANDED stock, later reused in place.
Normal retargeting likewise keeps manual kit deliveries and rubble recovery
meaningful. Cancelled safe travellers finish their current edge before releasing
its reservations; active crane cancellation keeps its existing safe-offload
policy. Partial masonry progress survives evacuation/correction and resumption.

## 11. Job system

Jobs are small explicit records in a fixed-capacity queue. A job contains:

- type;
- priority;
- optional material source navigation node;
- target navigation node;
- associated digit and section, if any;
- required material or equipment;
- earliest start and desired completion milestone;
- required worker capability;
- bounded action duration;
- reservation owner; and
- current status.

Job categories include:

- stage material;
- carry material;
- push cart;
- operate crane or lift;
- install temporary ladder or platform;
- remove temporary structure;
- remove support;
- clear debris;
- place section;
- secure or hammer section;
- inspect;
- patrol; and
- celebrate.

Construction, evacuation, and hazard jobs override ambient jobs. Idle workers
select compatible work using priority, executable route duration and stable
job-slot ID. Nearby available or soon-free local crew are preferred. There is
no random perturbation of assignment scores in the current implementation.

One job should usually create one clear visible action. Avoid long monolithic
jobs which secretly script an entire transition.

## 12. Worker state model

Each worker stores a role preference, current job, current and destination
navigation nodes, route progress, facing, carried item, pose/action phase, and
short behavior timers.

Worker states are:

- idle;
- choose job;
- walk;
- climb;
- ride;
- carry;
- push;
- wait;
- yield or turn around;
- inspect;
- hammer;
- operate machinery;
- clear debris;
- avoid danger;
- finish job;
- celebrate;
- smoke;
- drink;
- rest; and
- watch.

State transitions are stepped and readable. Walking and action poses use short
loops, abrupt direction changes, and brief pauses. Construction jobs override
ambient personality events.

Additional low-rate incidental events remain design ideas, not all implemented:

- impatience while waiting for a ladder;
- watching a nearby worker or collapse;
- briefly taking a wrong branch and correcting course;
- yielding on a narrow platform;
- dropping a small non-critical piece;
- inspecting finished work twice; or
- giving a short satisfied gesture.

Incidental events have strict time limits and cannot block milestone-critical
work.

### Implemented incidental cat-and-mouse story

`building_clock_animals.c` owns a separate fixed-capacity story in semantic
simulation state. A private PCG32 stream is initialized from the world's
cosmetic seed; consuming it cannot perturb worker, scheduling or transition
random streams. The normal start-to-start interval is 9-11 simulated minutes.
If no free-handed worker stands on a suitable platform, starting is postponed
without assigning or preempting worker work.

The phases are drop, delay, mouse exploration, cat search, notice, cat pursuit,
eating, flashing growth, startled reaction, reversed pursuit and exit. The
cheese is dropped about 22 design units away, clamped/flipped to the real
platform, and retains that position until eaten. Eating starts immediately on
arrival and lasts 1200 ms, without waiting for the cat. Minute rollovers
do not cancel the story. Explicit cancellation/reset hides both animals and
clears their cached routes without touching any construction resources.

Animals use only existing permanent walk/climb geometry. Setup finds its
connected component and selects varied real waypoints. Route changes use the
existing bounded route finder with temporary and machinery edges disabled;
only each current edge-ID sequence is cached. Routes are queried at bounded
waypoint/avoidance changes, not searched continuously for every animation frame.
There are no worker reservations, runtime ladder additions or allocations.
Two-animal clearance checks can trigger deterministic evasive jumps for the
fleeing actor and pauses/backsteps for its pursuer. Ladder entry waits for a
24-unit gap behind another animal climbing away. The sideways jump arc reaches
40 units; a pursuer respects an opposing animal's final descent. These rules
do not affect workers. Intermediate route waypoints can be crossed while
airborne; final arrival still waits for landing.
Local sniff/eating stances stay on their real platform and physically walk
back to graph anchors before further travel. The cat enters away from the
cheese and flees away from the enlarged mouse. Both leave through an existing
outer platform endpoint, followed by a short gravity-driven off-screen leap,
not a fictitious walkable surface over a gap.

The existing scene snapshot copies all animal positions, poses, gait counters,
facing, climb directions and story timing. The SDL viewer derives paws, ears,
heads, tails, cheese bites and transformation flashes without writing back to
simulation state. Worker drop gestures are presentation only; the story never
changes worker jobs, inventories, scheduling, navigation ownership or equipment.

The public boundary is `building_clock_animals_init/trigger/cancel/step`, plus
`building_clock_animal_jump_offset` for deterministic semantic displacement
from the actor's real route contact point during a leap.
`step` is owned by the existing fixed-quantum simulation loop, not a separate
wall-clock task. Trigger returns false while active or when no eligible worker
can drop cheese. Viewer `--scenario animals` provides a quiet immediate test;
`--cat-mouse` combines it with other scenarios, and `C` explicitly restarts it.
There is no automatic continuous test loop in ordinary play.

The two actors and story occupy 384 bytes on the measured host ABI; the
simulation context grows by 400 bytes including its independent PRNG and
alignment. The snapshot grows by 384 bytes. Each 148-byte actor caches at most
`MAX_NAV_NODES - 1` one-byte edge IDs;
the existing route finder provides bounded temporary query workspace. No
per-animal copy of the world or reservation table is maintained.

The original clearance regression, root `0x4d8181ffe8648a59`, now completes
without the 31400-ms ladder-entry overlap. Focused tests cover both fleeing
animals; all 32 batch roots pass the unchanged overlap/crossing assertions and
builder-isolation checks. See the visual report for observations and limits.

The headless worker layer implements patrol, inspect, clear-debris,
temporary-access installation, section transport, placement, and
secure/hammer jobs. A section job first routes to its staging source, marks the
prefabricated load carried, then routes to the real digit work point. Placement
and securing are consecutive visible actions owned by the same stable job,
which avoids an artificial second commute without collapsing them into one
instant state change. Idle workers choose compatible pending jobs by priority,
then executable route duration, then stable job-slot ID. Routes retain both
node and edge IDs so parallel edge semantics remain unambiguous. Cart and lift edges remain
topologically visible but are not immediately traversable until their later
machinery state machines exist.

## 13. Hazards and debris

Each collapsing digit activates a predefined hazard volume and safe retreat
nodes from the generated world.

An active hazard is a simulation rule rather than a display flag. Pending jobs
inside it are cancelled, active routes that enter or cross it are interrupted,
and new ordinary routes crossing it are not assigned. Workers in danger release
job and traversal reservations and use permanent, currently traversable routes
toward the generated retreat nodes. Safety routes never assume that a cart or
lift is immediately available. Transition cancellation clears section and
temporary-structure job-owner references before a stable job slot can be
recycled.

Collapse keeps bounded structural-section groups for scheduling and cleanup,
but the visible masonry falls as individual bricks:

- supports fail first;
- one brick in each failed section detaches first;
- failure spreads outward to neighboring bricks;
- bricks fall individually under coarse integer gravity, without rigid section rotation;
- pieces settle into a local catch area below the failed masonry; and
- settled debris becomes clearing jobs.

The initial collapse implementation fails foundation and lower supports first,
then middle, upper, and top sections. Each active falling-section record stores
its source digit/section/numeral, installed masonry prefix, failure-origin brick,
start and pile reference positions, elapsed time, duration and service debris bay.
The renderer-neutral `building_clock_falling_bricks()` helper derives up to 24
individual brick trajectories without allocating per-brick runtime entities or
consuming random values. Spatial distance from the initial failure determines
detach delay in the first third of the existing fall window. Each brick then
accelerates downward and settles within the digit's catch geometry. Drift remains
limited and neighboring bricks remain seated until failure reaches them.
Settling retains one semantic debris record per section, including the masonry
recipe. `building_clock_debris_bricks()` reproduces exactly those final brick
positions until a worker bags the pile. The settled helper now computes those
positions directly, rather than sampling a completed fall. Its saved recipe is
only section kind, numeral and installed prefix (four bytes): drift follows the
semantic pile position, and the initial failure brick is irrelevant after landing.
Transient samples use normalized release phases and Q8 gravity, with one wide
division per section rather than repeated wide division per brick. Small derived
tilts return flat at settlement; no independent angular state is stored.
The debris-bay association identifies
later worker transport, not a remote destination for falling masonry. Collapse
timing limits and entity capacities are unchanged; whole-section rotation is gone.

Workers inside a hazard volume immediately suspend non-safety work and route to
a safe node. Nearby workers may stop and watch after reaching safety.

Typical population goals and hard dynamic limits are:

| Item | Typical normal goal | Hard maximum (any scenario) |
| --- | ---: | ---: |
| Workers | 6 | 9 |
| Falling structural sections | 8 | 20 |
| Loose debris pieces | 16 | 32 |
| Carried or suspended loads | 4 | 8 |
| Carts | 1 | 2 |

The model also bounds jobs at 48 and temporary structures at eight. Six is an
initial crew size, not a single-digit cap; eligible six-worker crews may admit
relief up to nine. Normal-population goals in this table are not extra runtime
capacity checks.

The exact limits can be reduced after profiling without changing simulation
rules.

## 14. Material lifecycle

Material accounting is approximate but visually connected.

The simulation tracks small bounded quantities such as available loose bricks,
recoverable sections, staged loads, and depot stock. It does not require strict
conservation.

Typical flow is:

1. A collapsed section becomes debris.
2. A clearing worker marks part of it recoverable.
3. Recovered material moves to a cart, depot, or staging area.
4. A required section becomes available as a prefabricated load.
5. Workers or machinery move that load to the digit.
6. Placement and securing jobs complete the section.

Current clearing walks to a platform work spot, bags rubble and carries the
same debris record to its generated service bay. Bagged cargo no longer blocks
foundation clearance, but its job and ownership persist until delivery. A
cancelled carrier puts the sack down for reassignment. Bay stocks and trolley
cargo remain explicit bounded state. Each below-platform bay includes a gravity
gate and collection hopper inside its generated rectangle, requiring no new
walkable geometry or graph nodes. The gate takes one actually delivered sack,
holds it visibly for 600 ms, then releases it down the outlet for 600 ms. Only
arrival in the collection hopper credits recovered masonry. This is local
collection, not an invisible worker relay to a distant depot. The existing
depot loose-masonry quantity is the aggregate recovered-supply ledger; this
change does not spawn kits from that stock or claim physical conservation of
prefabricated kit supply.

Trolley reach is assessed once from the same flat-surface and route-span rule
used for collection. Unserved bays discharge immediately. Served bays discharge
when more than eight sacks wait, or after 60 seconds with queued stock. An
actively collecting trolley has priority. The age threshold persists until the
queue empties so continuous construction cannot indefinitely postpone recovery.
An outlet needs no worker/reservation/load slot and continues safely through
rollovers and accidents. One sack per bay is in flight, owned by a six-byte
record (elapsed time, wait age, cargo flag, immutable trolley reach flag).

Depot/staging inventory quantities are now uint32_t. Full recovered inventory
retains trolley/chute cargo until capacity is available; a full uint16_t bay
retains the clearing worker's sack and job instead of deleting it. Counts are
finite and backpressure is explicit, not silent saturation/disposal. Continuous
tests check created = live debris + bay stock + chute cargo + cart cargo +
recovered on every simulated second, plus replay and ownership invariants.
Small section-labeled brick kits originate at the actual depot, whose stock
can be replenished without strict conservation. Couriers carry them to staging
or a reachable roof cache and unpack them. Builders pick up those physical kits
and carry them to section-appropriate permanent, temporary or rope work
positions. The load retains its destination section identity. During placement
it remains with the worker while
the destination section's visible brick group is progressively revealed and
the carried bundle diminishes; only then is the load consumed and the section
marked placed for the securing action. This keeps the visible cause and result
connected without pretending that one worker carried a full beam vertically or
requiring strict conservation or individually simulated bricks.

If the required material would miss its pacing milestone, an off-screen supply
delivery may provide it. This is preferable to making workers visibly cheat.

## 15. Machinery

Machinery layouts and state records are generated as part of the level.
The crane now has a bounded functional state machine. Lift operation remains
planned; lifts are parked and worker routing still excludes machinery rides.

A crane can be idle, slewing, lowering, waiting for attachment, lifting,
carrying, lowering at destination, or returning. Its jobs are limited to its
validated working range.

### Implemented crane transport

`choose_crane_delivery()` compares an ordinary staged-kit courier job with a
crane alternative. It uses actual hazard-safe walking/climbing routes, existing
ladder occupancy, source-to-controls travel, empty-hook positioning, loading,
loaded hoist/trolley travel and normal unpacking. It requires a 1.2-second
benefit margin plus a small operating allowance, for either single or paired kits. It never
waits for another kit to fill a sling. Unavailable equipment, insufficient reach,
no spare job slot or poor estimated benefit leave the manual
job intact. No worker speed or existing construction action is shortened.

The original courier carries actual kits from their source to the generated
crane controls, moves to an adjacent loading stance and operates the pendant.
Only then may the motor move the empty hook. The additional unpack job is
BLOCKED and owns no worker while cargo travels. Landing makes it PENDING;
a builder may unpack later using the unchanged four-second action. The crane
does not wait for a receiving builder. It lifts, traverses and lowers on separate axes,
using integer motor timing. The operator releases the path node while standing
beside the controls, so a machinery control point cannot block the main route.

The existing generated working rectangle defines service-surface reach. Its
crane tower/jib clearance is derived above that rectangle; pickup and destination
must be real supported locations inside it. The sling travels outboard of girder
fronts, a coarse 2.5D convention: it is not moving through the walking-plane
platform collision volume or creating a new worker navigation connection. The
viewer draws foreground rigging and roof receiving trestles accordingly. The
generator, immutable graph and geometry are unchanged.

Ownership is courier -> suspended sling -> `LOAD_LANDED` -> unpacked/staged kit
-> normal builder. A safely landed pallet is detached immediately; neither the
crane nor its operator waits through unpacking. Obsolete landed kits remain at
their real location and can be reassigned before new supply slots are allocated.
In-flight cancellation instead retains cargo until a safe return to the loading
area. Recovered kit stock there becomes an actual subsequent manual/crane supply
source. Cancellation before pickup refunds only the stock at the original source.
Receiver cancellation during an edge finishes that edge before releasing the
terminal job slot. This prevents cargo deletion, stale section owners and slot
reuse beneath a worker. It does not redesign every pre-existing cancellation
case elsewhere in the simulation.

After offload, `CRANE_RETURNING` retracts the empty hook vertically to clearance
then returns the trolley horizontally to its loading position without retaining
a worker/job/cargo claim. It then returns to IDLE for further
deliveries. This is an automatic motor cycle initiated by offload, not an
invisible operator doing new loading work. Cancellation after landing follows
the same retraction path; aborts before landing first return the cargo safely.

`simulation.crane_enabled` defaults true; false prevents new dispatch only and
never abandons an in-flight lift. The viewer's `--no-crane` flag exposes the same
switch for identical-world A/B tests. `--interrupt-at-ms` injects one target-minute
change through the normal input API for reproducible visual interruption checks.
There is still only one crane, at most two kits per sling and one extra delivery
job per operation. Existing worker, load, job and navigation capacities remain.

A cart can be parked, loading, moving between route stops, unloading, or waiting
for a blocked route.

A lift can be idle, called, moving, loading, or unloading. Workers and loads
reserve it like a narrow navigation edge.

Only machinery present in the generated level may receive jobs. Construction
plans must always have a validated alternative for required work.

Implemented now: builders operate their own ropes and travelling clamps;
otherwise idle nearby workers may assist only during actual ascent/descent.
Workers collect up to four actual rubble sacks, hand-haul them out of service
bays, push the loaded trolley at unchanged walk speed and unload one sack at
a time (900 ms per transfer). Empty trips occur only to collect known cargo.
Idle local workers can do this during construction. Stable-clock low-priority
cart jobs fetch a trolley through the existing graph, avoiding a permanently
idle roof crew above unfinished ground logistics. New time or useful work
recalls the operator safely. Structural kits and worker rides remain deferred.

## 16. Normal-minute behavior

This section includes the broader ambient design target. The current shared
simulation owns interruptible local upkeep rounds as well as autonomous rubble
recovery. The viewer no longer injects two artificial maintenance jobs.

`building_clock_upkeep.c` owns quiet rounds. Suitable permanent platforms have
one portable kit, a small tool tray/flask, bounded dust patches and joint-service
state. Slots mirror platform IDs; no permanent geometry, graph nodes, job slots,
material inventory or renderer objects are added. Workers fetch/carry/return
kits, sweep an actual patch, tighten joints, check tools or inspect another beam
while the kit is occupied. An occasional nearby colleague can join a drawing
review or tea stop at two claimed positions 24 units apart. A bounded rendezvous
timeout releases both workers if the meeting cannot happen. Start times differ
by worker and round/travel history; there is no shared global pose playlist for
these activities. Dirt/service needs recur on staggered 30-second timers; these
are stylized upkeep needs, not structural damage or recoverable rubble.

An active round retains an ordinary broad graph reservation. Motion remains on
that real continuous platform, at the existing 12 ms/unit walk speed. On finish
or interruption it reserves the nearest existing broad node on the same surface,
releases its previous reservation, then physically walks to the new anchor
before routed travel. This avoids retracing a whole platform without inventing
connections. Busy colleagues' work positions and ladder mouths are excluded
when choosing destinations. Broad-platform passing uses the existing depth lane
and a shoulder turn; it is not continuous collision physics.

Any digit transition recalls all quiet rounds before hazard handling. Compatible
pending jobs (including recovery) also preempt. Tools are put down at their actual
location, paired claims are released, and returning workers become available
without completing the abandoned round. Subsequent workers fetch dropped kits
where they lie. Tool pickup, work and return phases are explicit semantic state
and are included in snapshots. All six phases have interruption/replay tests.

The upkeep subsystem does not itself predict future targets; the separate clock
controller now does. Quiet activities deliberately remain local, and yield to
advance preparation as well as digit reconstruction. Cross-level rounds and independent ambient work during a
partially active transition remain potential refinements, not implemented APIs.

At least three clear activities should normally be visible:

- one worker transporting or staging material;
- one worker inspecting or maintaining structure; and
- one worker moving between useful areas or operating machinery.

Other workers may patrol, clear old material, build temporary access, prepare
the next known transition, or pause for a short personality action.

The simulation knows the next minute's digits, so it can prepare only relevant
parts. Preparation should become more obvious when several digits will change.

## 17. Transition scenarios

The scenario descriptions express intended final choreography. The current
viewer exercises all three complete collapse/rebuild lifecycles, but supplies
targets immediately rather than pre-staging during the preceding minute, and
operates cranes opportunistically but not lifts or structural-kit carts. Current measured timings and
unfinished-rollover results are in the throughput report.

### 17.1 14:37 to 14:38

Only the minute-units crew becomes urgent. A lower-left or lower-loop section
for the future eight is staged during the preceding minute. Workers evacuate the
seven, remove a support, and let its upper/right structure fall into its local
catch area. One worker clears while another transports the new
section. The eight becomes recognizable near the middle of the minute. Other
workers continue ambient work elsewhere using that boot's generated routes.

### 17.2 14:59 to 15:00

Three digits change. The preceding minute stages two zero structures and parts
for the hour-unit five. The generated depot, crane, carts, and staging areas are
used according to their actual positions. The three collapses are slightly
staggered. Separate crews work in parallel, sharing machinery through jobs and
reservations. The site is visibly busier, but the unchanged hour-tens digit
remains intact.

### 17.3 23:59 to 00:00

All four digits change. Preparation begins early in the preceding minute. The
maximum worker crew appears, staging areas fill, and machinery remains active.
At midnight, collapses run in a rapid stagger rather than one simultaneous
screen-wide event. Two broad crews work from opposite sides of the generated
world and share central routes where required. All four zeros progress through
foundation, side, and top stages together so they become recognizable at roughly
the same point. The date line changes at the local date boundary and remains
clear throughout.

## 18. Date and colon

The date is formatted exactly as:

`DAY DD MON YYYY`

Weekday and month use the warm masonry color role. Day number and year use the
cool steel color role. The snapshot exposes semantic calendar fields in
`state.date`; formatting and these color choices belong to the presentation
adapter, not the simulation. Immediate fixtures retain the fixed demo date;
continuous operation advances the full Gregorian calendar, including weekday,
month/year rollover and leap days. --clock-start selects a deterministic date;
--live-clock reads host UTC and its configured local zone. Date changes at the
actual local boundary even while outgoing digits are still being demolished.

The colon remains a stable spatial anchor. Its state may pulse once per second
using a restrained mechanical or lamp-like action. It does not participate in
minute collapse jobs.

The current viewer draws two steady masonry dots; a one-second pulse remains
optional future presentation work.

## 19. Renderer-neutral scene snapshot

`building_clock_scene_capture()` exposes a bounded read-only snapshot containing
semantic objects:

- accepted immutable world description;
- current and target time digits;
- per-digit phase and structural-section states;
- temporary structures;
- worker positions, facing, action, and carried items;
- last bottle-release origin, facing and timestamp per worker, so an already
  thrown bottle can finish independently after work/evacuation interrupts a break;
- deterministic broad-area worker presentation positions;
- debris positions and motion state;
- carts, crane, lift, and suspended loads;
- material quantities visible at depots and staging areas;
- colon state; and
- calendar fields for presentation-side date formatting/color roles.

The accepted world remains immutable and is referenced by the snapshot. Mutable
simulation state, navigation reservations, and diagnostic metrics are copied so
the consumer sees one coherent scene and cannot mutate simulation ownership by
editing its copy. Snapshot storage is supplied by the caller; capture performs
no allocation.

Bottle releases are fixed 16-byte records (144 bytes for nine worker slots), not
entities with per-frame physics. They are written only on release and reset
with the simulation. Presentation derives the flight, impact and short rolling
fragments from that initial condition and semantic elapsed time. They do not
participate in material/debris accounting, reservations or job scheduling.

The snapshot does not contain pixels, draw callbacks, sprite formats, tile
indices, framebuffer pointers, or dirty regions. The shared software renderer
now interprets this snapshot into caller-owned RGB565 pixels on both Linux and
ESP32. Artwork, animation calculations, font and layering are shared; SDL only
provides desktop presentation/export/controls. The firmware app adapter owns
tasks, system-time input and safe presentation, not gameplay or artwork.

The initial firmware renderer redraws the entire reusable back buffer. No
dirty-region optimization, extra full-screen image, antialiasing, alpha
blending, per-brick allocation or hardware-specific simulation state is added.
Simulation uses its existing 50 ms cadence in a separate task, retains elapsed
backlog and never waits on LCD presentation. Snapshot extraction holds a mutex
only for the coherent copy, not drawing or frame-completion waits.

The immutable world and render snapshot occupy 19280 B in a startup PSRAM
allocation. Mutable simulation and ISR/task bookkeeping stay internal. Two
8192 B task stacks are separate from this storage. The existing display driver
still owns both RGB565 framebuffers and both unchanged 40-line bounce buffers.
See the visual report for the memory review, instrumentation and hardware
verification limitations.

## 20. Update model and time discontinuities

The low-level simulation still accepts explicit hour/minute targets. Above it,
building_clock_clock.h provides a portable UTC/calendar and forecast boundary:

- building_clock_epoch_ms / building_clock_local_time convert Gregorian civil
  fields and signed 64-bit Unix milliseconds (years 1..9999, Sunday=0).
- building_clock_clock_sync initializes real digits/calendar or supplies an
  external time correction without advancing simulation elapsed time.
- building_clock_clock_step advances accepted elapsed time and UTC together,
  splitting exactly at minute boundaries and preserving the 1000 ms work cap.
- building_clock_clock_schedule_offset supplies one known future DST/zone offset
  change; the following minute is forecast with the correct offset.

Offsets are whole-minute amounts in seconds, within +/-18 hours; leap seconds
are not modeled. Time-zone rules belong to the time source, not a second zone
database inside the game. The SDL adapter samples libc's host zone for current
and next-minute offsets. No RTC, network, FreeRTOS or libc time dependence is
introduced into the portable component. Firmware source/wiring remain deferred.

Zero the clock controller, initialize the simulation, then synchronize its first
UTC sample. Ordinary ticks need only clock_step. Apply new UTC samples when
correcting the clock: changes up to two seconds inside the same civil minute
adjust the forecast deadline without cancelling useful deliveries. Larger,
backward or offset changes cancel/recompute the forecast and safely retarget
the physical site. The wall source may jump; simulation elapsed time never
jumps, rewinds, or forces action completion. A correction does not synthesize
worker activity for an outage or replay intervening minute changes. Retain any
unconsumed elapsed time already submitted to clock_step; do not both replay an
old wall-time interval and synchronize it a second time as a new correction.

state.target_hour/minute is the latest actual civil-minute project, while
state.current_hour/minute denotes the fully assembled clock. Future forecasts
have their own fields. Consumers needing actual UTC/calendar use the controller,
not the potentially unfinished assembled digit values.

Updates are bounded so a long task delay cannot cause unbounded physics or job
processing. Character pose changes should retain an intentionally stepped
old-game cadence even if simulation updates occur more frequently.

The initial headless step boundary accepts at most 1000 milliseconds per call.
It returns explicit requested, processed, and unconsumed durations. The caller
retains and resubmits `unconsumed_ms`, so elapsed time is bounded without being
silently discarded. Accepted time is processed in 50-millisecond deterministic
quanta, with a fixed limit on state transitions performed by one worker in one
quantum.

At initial startup, the current digits begin complete. Workers then enter normal
activity. This avoids replaying a minute transition every boot.

A normal minute uses forecast/staging/evacuation followed by the full lifecycle.
Large forward/backward changes and DST use the same safe physical retargeting,
not the earlier proposed force-complete commissioning shortcut. Completed or
partial masonry, existing falls and recoverable stock remain real. Only obsolete
digit work changes; unchanged projects continue. This deliberately preserves
physical continuity instead of resetting workers, clearing real debris, replaying
missed minutes or claiming immediate correctness of fully assembled digits.

## 21. Performance properties

The generator and full validator run only at startup.

Runtime work should be proportional to bounded active entities:

- workers;
- jobs;
- active structural sections;
- debris pieces; and
- machinery.

Runtime rules:

- no per-frame dynamic allocation;
- no repeated procedural generation;
- no full-world path search every frame;
- no pairwise all-entity collision system;
- no strict per-brick material simulation; and
- no simulation behavior dependent on full-screen pixel count.

If profiling requires reduced complexity, lower optional debris, incidental
worker behavior, and ambient crew count before removing the core construction
choreography.

## 22. Test and acceptance plan

### Generator tests

- Generate a large sequence of seeds in the host simulator.
- Require every accepted world to pass the same firmware validator.
- Confirm failed candidates reproduce with seed, version, and attempt number.
- Confirm fixed seeds produce byte-for-byte equivalent semantic worlds.
- Check that valid worlds are normally found within the attempt budget.
- Measure variation in crane side, route topology, platform heights, ladder
  positions, depot side, staging order, and spawn distribution.
- Review batches of generated worlds to ensure topology families are not
  visually obvious templates.

### Simulation tests

- Run stable minutes for several simulated hours without deadlock.
- Exercise every single-digit transition.
- Exercise 14:37 to 14:38, 14:59 to 15:00, and 23:59 to 00:00.
- Confirm workers can evacuate every digit hazard zone.
- Confirm construction reaches each pacing milestone.
- Confirm temporary routes are never removed while occupied.
- Confirm large forward and backward time jumps recover safely.
- Replay identical seeds and time input and compare event logs.

### Visual acceptance

- Digits dominate the scene despite generated variation.
- Permanent geometry never obscures digit readability.
- Temporary activity may enter the digits but remains purposeful.
- Reboots produce meaningfully different silhouettes and routes.
- The world looks designed rather than uniformly random.
- Stable minutes remain alive without becoming noisy.
- Multi-digit changes scale visibly while remaining bounded.

## 23. Implementation sequence

Steps 1-14 and the initial renderer in step 15 are implemented, with subsequent
visual/throughput refinements. Initial and transition hardware profiling in
step 15 are recorded; longer target qualification and final artistic acceptance
remain. The UTC/calendar and advance scheduler are wired to existing system
time in firmware; acquiring that time over network/RTC, full machinery coverage
and final minute choreography are not implied complete by this sequence.

1. Define the fixed-capacity semantic world and simulation data structures.
2. Implement deterministic seed streams and boot/debug seed selection.
3. Implement constrained candidate geometry and preliminary checks.
4. Derive navigation graphs from candidate geometry.
5. Implement complete read-only validation and whole-candidate rejection.
6. Implement deterministic retry and validated grammar-fallback selection.
7. Test generation, validation, reproducibility, variation, and navigation on
   the host.
8. Implement bounded route finding and navigation reservations.
9. Implement the first headless worker/job, movement, action, and contention
   layer.
10. Implement preparation, evacuation, semantic collapse, settling, and the
    post-collapse clearing handoff.
11. Define the renderer-neutral scene snapshot and evaluate the current world
    and collapse behavior in the host viewer.
12. Implement the first reconstruction, material transport, and temporary
    access behavior; retain machinery traversal for a later refinement.
13. Verify deterministic reconstruction and rollovers without
    graphics.
14. Integrate the building clock as a separate application mode.
15. Implement and profile the renderer only after its direction is ready.

This sequence keeps procedural generation and game behavior testable without
disturbing the current display work.
