/* Host-only review fixtures, not runtime behavior. A always calls the shared
 * artwork. B-H are proposed gestures/choreography on the same logical grid.
 * No proposals in this file are linked into the firmware. */
typedef struct {
    const char* id;
    const char* title;
    unsigned duration_ms;
    const char* choices[7];
} remaining_study_t;

static const remaining_study_t remaining_studies[] = {
    {"W12", "Shovelling and clearing rubble", 1760, {"LOW SCOOP", "LIFT + TIP", "TWO SCOOPS", "BRACE + LIFT", "SIDE SCRAPE", "KNEEL + BAG", "TAMP + SCOOP"}},
    {"W13", "Picking up, staging and transferring", 2400, {"TWO HANDS", "BEND + LIFT", "KNEEL + LIFT", "HAND TO HAND", "SLIDE + LIFT", "HUG + LOWER", "CHECK + PLACE"}},
    {"W14", "Inspection with clipboard", 2400, {"WRITE + LOOK", "POINT + NOTE", "CHIN + CHECK", "TICK BOXES", "MEASURE + NOTE", "READ + NOD", "PENCIL BEHIND EAR"}},
    {"W15", "Completion celebration", 1760, {"FIST PUMP", "TWO FISTS", "HAT TIP", "CLAP", "LITTLE BOW", "VICTORY V", "BOOT STAMP"}},
    {"W16", "Replacement worker entering", 2400, {"WAVE HELLO", "TIP HAT", "CHECK SITE", "STRETCH + ENTER", "TOOLBOX ENTRY", "ROLL SHOULDERS", "WIPE BOOTS"}},
    {"Q8", "Sitting and resting", 3200, {"BOOT SWING", "HANDS ON KNEES", "HEAD NOD", "STRETCH", "HAT OVER EYES", "SCRATCH HEAD", "RUB TIRED ARM"}},
    {"Q9", "Watching nearby activity", 2400, {"SHADE EYES", "HANDS ON HIPS", "CHIN RUB", "POINT + NOD", "LEAN + LOOK", "FOLDED ARMS", "LOOK UP + DOWN"}},
    {"Q10", "Stationary facing changes", 1600, {"HEAD THEN BODY", "SHOULDER CHECK", "HAT TURN", "BOOT PIVOT", "GLANCE + TURN", "LOOK BOTH WAYS", "HALF TURN PAUSE"}},
    {"Q11", "Sweeping a platform", 1760, {"LONG PUSH", "SHORT STROKES", "PULL + PUSH", "TWO HANDS", "EDGE SWEEP", "BRUSH + TAP", "GATHER + PUSH"}},
    {"Q12", "Tightening a girder joint", 1760, {"SHORT WRENCH", "TWO HANDS", "PULL + RESET", "KNEEL + TURN", "LEAN ON WRENCH", "FEEL + TIGHTEN", "QUARTER TURNS"}},
    {"Q13", "Opening toolbox and servicing tools", 3200, {"OIL + WIPE", "CHECK SPANNER", "LIFT + POLISH", "SORT TOOLS", "OPEN + TEST", "TAP + CHECK", "WIPE + REPLACE"}},
    {"Q14", "Paired drawing review and handoff", 4000, {"POINT + PASS", "TRACE ROUTE", "UNFOLD + SHARE", "NOD + PASS", "PENCIL + CHECK", "DISAGREE + NOD", "ROLL + HANDOFF"}},
    {"Q15", "Surveying with notes", 2400, {"SHADE + NOTE", "POINT + WRITE", "MEASURE", "LOOK UP + NOTE", "COUNT + TICK", "SQUINT + NOTE", "PENCIL + CHIN"}},
    {"A3", "Falling - waving-arm follow-up", 1000, {"SMALL WAVES", "OPPOSITE WAVES", "WIDE WAVES", "QUICK WAVES", "ELBOW FLAP", "REACH + WAVE", "OVERHEAD WAVES"}},
    {"A4", "Fatal fall pixel splash", 1200, {"NARROW CROWN", "WIDE CROWN", "STAGGERED DROPS", "TALL CENTER", "SMALL BEADS", "SPLIT CROWN", "CENTRAL BURST"}},
    {"A5", "Angry reaction and approach", 2400, {"FISTS + MARCH", "POINT + MARCH", "HANDS ON HIPS", "HAT ADJUST", "SHOULDER ROLL", "FOOT STAMP", "LOOK + POINT"}},
    {"M1", "Worker drops cheese", 1600, {"PALM RELEASE", "PINCH + DROP", "LOOK + DROP", "POCKET + DROP", "LOWER + LET GO", "CASUAL FLICK", "KNEEL + DROP"}},
    {"E3", "Worker loading and operating crane", 2400, {"TWO-HAND LOAD", "KNEEL + SLING", "CHECK + SIGNAL", "PULL + SIGNAL", "BRACE + PUSH", "HOOK + CHECK", "LOAD + THUMBS UP"}},
    {"E4", "Optional rope winch tending", 1760, {"SMALL CRANK", "TWO HANDS", "LEAN + CRANK", "HAND OVER HAND", "STEADY TURN", "BRACE + TURN", "SHORT PULLS"}},
    {"M2", "Mouse appearing and peeking", 2400, {"NOSE FIRST", "PEEK TWICE", "SNIFF + EMERGE", "EARS FIRST", "PAW + PEEK", "CAUTIOUS STEP", "QUICK PEEK"}},
    {"M3", "Mouse exploring and sniffing", 2400, {"NOSE LOW", "SNIFF PAUSES", "HEAD BOB", "PAW TO NOSE", "SHORT STEPS", "LOOK BACK", "LISTEN + SNIFF"}},
    {"M4", "Mouse running", 1200, {"LOW DASH", "BOUND", "QUICK FEET", "STRETCH + TUCK", "DEEP TUCK", "TAIL FLICK", "EAGER DASH"}},
    {"M5", "Mouse climbing up and down", 1600, {"ALTERNATE PAWS", "TUCKED FEET", "REACH + PULL", "NOSE LEAD", "RUNG PAUSE", "SMALL HOP", "THREE POINTS"}},
    {"M6", "Mouse skid, turn and reaction", 1600, {"PLANT + LEAN", "PAW DRAG + DUST", "LOOK THEN PIVOT", "REAR UP", "TAIL COUNTER", "LOW CROUCH", "TWO BRAKING HOPS"}},
    {"M7", "Mouse eating cheese", 2400, {"HOLD + NIBBLE", "NIBBLE + LOOK BACK", "NOSE IN CHEESE", "TWO BIG BITES", "WIPE + EAR SCRATCH", "BRACE + BITE", "CRUMBS + LICK PAWS"}},
    {"M8", "Mouse flashing transformation", 2400, {"FLASH + STRETCH", "PULSE RINGS", "BRACE + GROW", "EAR POP", "PAW STRETCH", "QUICK FLASHES", "COIL + POP"}},
    {"M9", "Enlarged mouse threatening cat", 1600, {"PAWS UP", "STAMP", "LEAN + ROAR", "TWO PAW SWIPES", "CHEST OUT", "LUNGE + STOP", "POINT + CHARGE"}},
    {"M10", "Cat walking, searching and sniffing", 2400, {"LOW PROWL", "SNIFF PAUSES", "PAW LIFT", "HEAD BOB", "LISTEN + LOOK", "TAIL TWITCH", "SLOW STALK"}},
    {"M11", "Cat notices mouse and hunts", 1600, {"HEAD SNAP", "LOW CROUCH", "PAW FREEZE", "EYES NARROW", "EARS THEN HEAD", "SLOW LEAN", "TAIL + POUNCE"}},
    {"M12", "Cat running and chasing", 1200, {"LOW GALLOP", "BOUND", "QUICK PAWS", "LONG STRIDE", "STALK + DASH", "TAIL LEVEL", "SPRING RUN"}},
    {"M13", "Cat climbing up and down", 1600, {"ALTERNATE PAWS", "TUCKED FEET", "LONG REACH", "HEAD LEAD", "RUNG PAUSE", "HIND LEG PUSH", "THREE POINTS"}},
    {"M14", "Cat startled and fleeing", 1600, {"BACK ARCH", "PAWS UP", "DOUBLE TAKE", "CROUCH + DASH", "EARS FLAT", "TAIL PUFF", "HOP + LOOK BACK"}},
    {"M15", "Pursued animal leaps over pursuer", 1200, {"TUCKED LEAP", "LONG LEAP", "HIGH ARC", "LATE TUCK", "EARLY TUCK", "PAWS FORWARD", "STRETCH LANDING"}},
    {"M16", "Animals running and jumping off site", 2400, {"LOOK BACK EXIT", "LAST BOUND", "LOW EXIT", "LEAP EXIT", "PAW WAVE EXIT", "QUICK EXIT", "DOUBLE BOUND"}},
    {"E1", "Crane pickup, lift, carry and lower", 6400, {"TURNING PULLEY", "SPREADER BEAM", "PENDULUM SWAY", "CARGO BASKET", "TWIN KITS", "TRAILING TAG LINE", "CORNER CHAINS"}},
    {"E5", "Loaded trolley pushing and wheels", 2400, {"TWO-HAND PUSH", "LEAN + PUSH", "SHORT STEPS", "HIGH HANDLE", "SHOULDER PUSH", "BRACE + PUSH", "CHECK LOAD"}},
    {"E6", "Hoisting rubble sack into trolley", 920, {"HAND OVER HAND", "TWO-HAND PULL", "SMALL SWAY", "GUIDE SACK", "BRACE + PULL", "CHECK + HOIST", "TWIN LINE"}},
    {"E7", "Trolley unloading into chute", 920, {"TIP + DROP", "HATCH DROP", "GUIDE SACK", "HANDLE RELEASE", "TWO STAGE TIP", "SLIDE + DROP", "CHECK + RELEASE"}},
    {"E8", "Recovery gate and hopper", 1200, {"SPLIT GATE", "SIDE SLIDE", "TRAPDOOR", "HINGED GATE", "DUST LANDING", "SACK COMPRESS", "TWO LEAVES"}},
    {"E9", "Temporary ladder/scaffold install and removal", 4000, {"RUNG BY RUNG", "TWO SECTIONS", "PULL UP", "EXTEND + LOCK", "CROSS BRACES", "CARRY + RAISE", "DECK THEN RUNG"}},
    {"E12", "Small placement and rubble dust puffs", 1200, {"FINE DUST", "LOW SPREAD", "TINY CLOUD", "TWIN PUFF", "SPARK + DUST", "SHORT PUFF", "SETTLING DUST"}},
    {"E13", "Colon pulse or blink", 2000, {"SECOND BLINK", "SOFT STEPS", "ALTERNATE DOTS", "BRICK FLICKER", "CENTER PULSE", "DOUBLE BEAT", "GENTLE SHIMMER"}},
    {"E2", "Crate landing - cut slings recoil from top", 2400, {"QUICK OUTWARD SNAP", "SOFT SHORT COIL", "WHIP AND FALL", "STAGGERED RELEASE", "INWARD RECOIL", "DOUBLE CURL", "LOOSE GRAVITY DROP"}},
};

static int review_triangle(unsigned t, unsigned duration, int distance) {
    const unsigned p = t % duration;
    return p < duration / 2U ? (int)p * distance * 2 / (int)duration : (int)(duration - p) * distance * 2 / (int)duration;
}

static void review_line(building_clock_surface_t* r, int x1, int y1, int x2, int y2, building_clock_draw_color_t color) {
    set_color(r, color);
    (void)building_clock_draw_line(r, x1, y1, x2, y2);
}

static void review_worker_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned design, unsigned ms);
static void review_animal_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned view, unsigned ms);
static void review_equipment_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned ms);
static void review_pose(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned design, int x, int y, int crouch, int front_x, int front_y, int back_x, int back_y, int foot_lift);

static unsigned remaining_selected_variant(const char* id) {
    static const struct {
        const char* id;
        unsigned variant;
    } choices[] = {
        {"W12", 1}, {"W13", 2}, {"Q8", 7}, {"Q9", 4}, {"Q11", 4}, {"Q12", 1}, {"Q13", 4}, {"Q14", 1}, {"M1", 1}, {"M6", 5}, {"E4", 2}, {"M11", 3}, {"E6", 1}, {"E7", 1}, {"E13", 2},
    };
    for (unsigned i = 0U; i < sizeof(choices) / sizeof(choices[0]); i++)
        if (strcmp(choices[i].id, id) == 0)
            return choices[i].variant;
    return 0U;
}

#include "building_clock_followup_studies.inc"
#include "building_clock_remaining_animals.inc"
#include "building_clock_remaining_equipment.inc"
#include "building_clock_remaining_workers.inc"

static bool save_remaining_studies(const char* directory, const char* only, bool check_only, bool current_only, bool followup) {
    SDL_Surface* stage = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    assert(stage != NULL);
    building_clock_surface_t* actor = building_clock_sdl_surface_create(stage);
    assert(actor != NULL);
    char path[768];
    (void)snprintf(path, sizeof(path), "%s/manifest.tsv", directory);
    FILE* manifest = fopen(path, "w");
    assert(manifest != NULL);
    (void)snprintf(path, sizeof(path), "%s/index.html", directory);
    FILE* html = fopen(path, "w");
    assert(html != NULL);
    fprintf(html,
            "<!doctype html><meta charset=utf-8><title>Builders animation review</title>"
            "<style>body{background:#11131b;color:#eee;font:16px sans-serif;max-width:1180px;margin:2em auto}"
            "a{color:#abd2ff}img{max-width:100%%;height:auto;image-rendering:pixelated}section{margin:3em 0}"
            "nav a{display:inline-block;margin:.4em}</style><h1>%s</h1>"
            "<p>%s Native logical pixels and separate exact 4x views.</p>"
            "<p>These are isolated drawing/choreography fixtures, not construction throughput recordings. "
            "Motion proposals do not change production scheduling, routes or physics.</p><nav>"
            "<a href='../W11_rebound/hammer_W11_rebound.gif'>W11 Hammer (still in review)</a>",
            current_only ? "Implemented Builders work gestures" : "Remaining Builders animation studies",
            current_only ? "Previews of the selected shared artwork." : "Normal speed. A is current shared artwork; B-H are host-only proposals (starred rows are selected).");
    for (unsigned index = 0U; index < sizeof(remaining_studies) / sizeof(remaining_studies[0]); index++) {
        const remaining_study_t* study = &remaining_studies[index];
        if (followup) {
            study = find_followup_study(study->id);
            if (study == NULL)
                continue;
        }
        if (only != NULL && strcmp(only, study->id) != 0)
            continue;
        if (current_only && only == NULL && remaining_selected_variant(study->id) == 0U && strcmp(study->id, "W14") != 0)
            continue;
        fprintf(html, "<a href='#%s'>%s</a>", study->id, study->id);
    }
    fprintf(html, "</nav>");
    unsigned exported = 0U;
    bool unique = true;
    for (unsigned index = 0U; index < sizeof(remaining_studies) / sizeof(remaining_studies[0]); index++) {
        const remaining_study_t* study = &remaining_studies[index];
        if (followup) {
            study = find_followup_study(study->id);
            if (study == NULL)
                continue;
        }
        if (only != NULL && strcmp(only, study->id) != 0)
            continue;
        if (current_only && only == NULL && remaining_selected_variant(study->id) == 0U && strcmp(study->id, "W14") != 0)
            continue;
        const bool machinery = index >= 34U;
        const bool tall = index == 13U || index == 14U || index >= 19U;
        const bool mouse_detail = index == 23U || index == 24U;
        const bool dangling = followup && strcmp(study->id, "Q8") == 0;
        const bool surveying = followup && strcmp(study->id, "Q15") == 0;
        const int crop_h = machinery ? 90 : index == 13U ? 96 : surveying ? 72 : dangling ? 48 : mouse_detail ? 32 : tall ? 80 : 40;
        const int crop_w = machinery ? 144 : 80;
        const int row_h = crop_h * 4 + 20;
        const unsigned row_count = current_only ? 1U : surveying ? 2U : 8U;
        SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1136, 90 + row_h * (int)row_count, 16, SDL_PIXELFORMAT_RGB565);
        assert(canvas != NULL);
        building_clock_surface_t* r = building_clock_sdl_surface_create(canvas);
        assert(r != NULL);
        const unsigned step = 40U;
        uint32_t signatures[8];
        for (unsigned variant = 0U; variant < 8U; variant++)
            signatures[variant] = UINT32_C(2166136261);
        for (unsigned frame = 0U; frame * step < study->duration_ms; frame++) {
            const unsigned ms = frame * step;
            set_color(r, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(r);
            char title[140];
            (void)snprintf(title, sizeof(title), "%s / %s / NORMAL SPEED", study->id, study->title);
            draw_text(r, 10, 10, 1, COLOR_WORKER, title);
            draw_text(r, 10, 28, 1, COLOR_WORKER,
                      current_only                               ? "IMPLEMENTED ARTWORK / NATIVE + SEPARATE EXACT 4X / SHARED RUNTIME DRAWING"
                      : followup && strcmp(study->id, "E2") == 0 ? "A PREVIOUS E2 B / B-H NARROWER RECOIL / NATIVE + SEPARATE EXACT 4X / NO GAMEPLAY CHANGES"
                                                                 : "A CURRENT REFERENCE / B-H HOST-ONLY PROPOSALS / NATIVE + SEPARATE EXACT 4X / NO GAMEPLAY CHANGES");
            draw_text(r, 170, 52, 1, COLOR_LADDER, machinery ? "EQUIPMENT + LOAD" : index >= 19U ? "ANIMAL / RIGHT OR UP" : "HARD HAT / RIGHT");
            if (!machinery)
                draw_text(r, 650, 52, 1, COLOR_LADDER, index >= 19U ? "ANIMAL / LEFT OR DOWN" : "FLAT CAP / LEFT");
            for (unsigned variant = 0U; variant < row_count; variant++) {
                const int top = 80 + (int)variant * row_h;
                char label[64];
                (void)snprintf(label, sizeof(label), "%c%s %s", 'A' + (int)variant, !followup && variant != 0U && variant == remaining_selected_variant(study->id) ? "*" : "",
                               variant == 0U ? (surveying                                  ? "IMPLEMENTED C"
                                                : followup && strcmp(study->id, "E2") == 0 ? "PREVIOUS E2 B"
                                                                                           : "CURRENT / REF")
                                             : study->choices[variant - 1U]);
                draw_text(r, 8, top + row_h / 2, 1, COLOR_WORKER, label);
                for (unsigned view = 0U; view < (machinery ? 1U : 2U); view++) {
                    building_clock_world_t world;
                    building_clock_scene_snapshot_t scene;
                    prepare_break_scene(&scene, &world);
                    scene.state.worker_count = 1U;
                    scene.state.elapsed_ms = ms;
                    scene.state.workers[0].position = (building_clock_point_t){112, 150};
                    scene.worker_presentation_positions[0] = scene.state.workers[0].position;
                    scene.state.workers[0].state = BUILDING_CLOCK_WORKER_IDLE;
                    scene.state.workers[0].state_elapsed_ms = ms;
                    scene.state.workers[0].facing = view == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                    const building_clock_scene_snapshot_t before = scene;
                    const building_clock_world_t world_before = world;
                    building_clock_world_t fixture_world = world;
                    building_clock_scene_snapshot_t fixture = scene;
                    fixture.world = &fixture_world;
                    set_color(actor, COLOR_BACKGROUND);
                    (void)building_clock_draw_clear(actor);
                    if (followup)
                        review_followup_frame(actor, &fixture, study->id, variant, view, ms);
                    else if (index < 19U)
                        review_worker_frame(actor, &fixture, index, variant, view == 0U ? 0U : 3U, ms);
                    else if (index < 34U)
                        review_animal_frame(actor, &fixture, index - 19U, variant, view, ms);
                    else if (strcmp(study->id, "E2") == 0)
                        review_sling_release(actor, &fixture, variant, ms, false);
                    else
                        review_equipment_frame(actor, &fixture, index - 34U, variant, ms);
                    /* Fixtures own copies, never the source scene or world. */
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    assert(memcmp(&world_before, &world, sizeof(world)) == 0);
                    SDL_Rect source = {machinery ? 60 : 76, (index == 13U ? 164 : surveying ? 182 : dangling ? 170 : 154) - crop_h, crop_w, crop_h};
                    for (int sy = source.y; sy < source.y + source.h; sy++) {
                        const uint16_t* pixels = (const uint16_t*)((const uint8_t*)stage->pixels + sy * stage->pitch);
                        for (int sx = source.x; sx < source.x + source.w; sx++)
                            signatures[variant] = (signatures[variant] ^ pixels[sx]) * UINT32_C(16777619);
                    }
                    const int start = 170 + (int)view * 480;
                    SDL_Rect native = {start, top + row_h - crop_h - 8, crop_w, crop_h};
                    SDL_Rect enlarged = {start + crop_w + 12, top + 8, crop_w * 4, crop_h * 4};
                    assert(SDL_BlitScaled(stage, &source, canvas, &native) == 0);
                    assert(SDL_BlitScaled(stage, &source, canvas, &enlarged) == 0);
                }
            }
            (void)snprintf(path, sizeof(path), "%s/%s_%03u.png", directory, study->id, frame);
            if (!check_only)
                assert(save_png(canvas, path));
        }
        fprintf(manifest, "%s\t%s\t%u\n", study->id, study->title, study->duration_ms);
        fprintf(html, "<section id='%s'><h2>%s - %s</h2><p>", study->id, study->id, study->title);
        for (unsigned choice = 0U; !current_only && choice + 1U < row_count; choice++)
            fprintf(html, "%c: %s%s", 'B' + (int)choice, study->choices[choice], choice + 2U == row_count ? "" : " / ");
        fprintf(html, "</p><a href='%s.gif'>Open GIF</a><br><img loading='lazy' src='%s.gif' alt='%s eight-row animation sheet'></section>", study->id, study->id, study->id);
        building_clock_sdl_surface_destroy(r);
        SDL_FreeSurface(canvas);
        printf("%s: %u rows, %u ms normal-speed cycle; %s\n", study->id, row_count, study->duration_ms, check_only ? "checked drawing samples" : "exported PNG frames");
        fflush(stdout);
        for (unsigned variant = 1U; variant < row_count; variant++) {
            for (unsigned earlier = 0U; earlier < variant; earlier++) {
                if (signatures[variant] == signatures[earlier]) {
                    if (followup && earlier == 0U && ((strcmp(study->id, "M7") == 0 && variant == 1U) || (strcmp(study->id, "E1") == 0 && variant == 2U)))
                        continue; /* Installed follow-up now matches the reference. */
                    if (!followup && earlier == 0U && variant == remaining_selected_variant(study->id))
                        continue;
                    printf("%s WARNING identical animation rows %c and %c\n", study->id, 'A' + (int)earlier, 'A' + (int)variant);
                    unique = false;
                }
            }
        }
        if (check_only) {
            printf("%s signatures:", study->id);
            for (unsigned variant = 0U; variant < row_count; variant++)
                printf(" %08" PRIx32, signatures[variant]);
            putchar('\n');
        }
        exported++;
    }
    fprintf(html, "<footer>Reference silhouettes/colors retained. Review status is tracked in docs/building_clock_animation_review.txt.</footer>");
    fclose(manifest);
    fclose(html);
    building_clock_sdl_surface_destroy(actor);
    SDL_FreeSurface(stage);
    assert(exported == (only != NULL ? 1U : current_only ? 16U : followup ? 6U : 43U));
    return !check_only || unique;
}
