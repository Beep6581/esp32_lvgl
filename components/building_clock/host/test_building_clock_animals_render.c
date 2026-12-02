/* Test and measure the viewer's actual animal art, not duplicate sprites. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#define main building_clock_viewer_main
#include "building_clock_viewer.c"
#undef main
#include <assert.h>

static uint32_t frame_hash(SDL_Surface* surface, unsigned* ink, int* top) {
    uint32_t hash = UINT32_C(2166136261);
    const uint32_t background = SDL_MapRGBA(surface->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
    *ink = 0U;
    *top = surface->h;
    for (int y = 210; y < 247; y++) {
        const uint16_t* row = (const uint16_t*)((const uint8_t*)surface->pixels + y * surface->pitch);
        for (int x = 210; x < 270; x++) {
            hash = (hash ^ row[x]) * UINT32_C(16777619);
            if (row[x] != background) {
                (*ink)++;
                if (y < *top)
                    *top = y;
            }
        }
    }
    return hash;
}

static void check_art(building_clock_surface_t* renderer, SDL_Surface* surface) {
    static const building_clock_animal_pose_t poses[] = {BUILDING_CLOCK_ANIMAL_WALK, BUILDING_CLOCK_ANIMAL_RUN, BUILDING_CLOCK_ANIMAL_CLIMB, BUILDING_CLOCK_ANIMAL_SNIFF};
    for (unsigned cat = 0U; cat < 2U; cat++) {
        for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
            for (int facing = -1; facing <= 1; facing += 2) {
                building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_SEARCH};
                building_clock_animal_t* a = cat != 0U ? &story.cat : &story.mouse;
                *a = (building_clock_animal_t){.position = {240, 240}, .visible = true, .pose = poses[p], .facing = (int8_t)facing, .climb_direction = -1};
                uint32_t first = 0U;
                bool changed = false;
                for (unsigned frame = 0U; frame < 4U; frame++) {
                    a->gait_units = (uint16_t)(frame * 3U);
                    a->pose_elapsed_ms = (uint16_t)(frame * 180U);
                    const building_clock_animal_story_t before = story;
                    set_color(renderer, COLOR_BACKGROUND);
                    (void)building_clock_draw_clear(renderer);
                    if (cat != 0U)
                        draw_cat(renderer, &story);
                    else
                        draw_mouse(renderer, &story);
                    building_clock_sdl_surface_present(renderer);
                    assert(memcmp(&before, &story, sizeof(story)) == 0);
                    unsigned ink;
                    int top;
                    const uint32_t hash = frame_hash(surface, &ink, &top);
                    assert(ink > 20U);
                    if (cat != 0U && poses[p] == BUILDING_CLOCK_ANIMAL_SNIFF)
                        assert(top <= 222); /* Curled upright tail, above the ears. */
                    if (frame == 0U)
                        first = hash;
                    else
                        changed |= hash != first;
                }
                assert(changed);
            }
        }
    }
    unsigned normal = 0U, enlarged = 0U;
    for (unsigned big = 0U; big < 2U; big++) {
        const building_clock_animal_story_t story = {
            .phase = BUILDING_CLOCK_ANIMALS_TRANSFORM, .mouse_enlarged = big != 0U, .mouse = {.position = {240, 240}, .visible = true, .pose = BUILDING_CLOCK_ANIMAL_ROAR, .facing = 1}};
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_mouse(renderer, &story);
        building_clock_sdl_surface_present(renderer);
        int top;
        (void)frame_hash(surface, big != 0U ? &enlarged : &normal, &top);
    }
    assert(enlarged * 10U >= normal * 13U);
    printf("Animal art: walk/run/climb/sniff animate in both directions; transformation footprint %u -> %u pixels; read-only drawing\n", normal, enlarged);
}

static void check_climbing_tails(building_clock_surface_t* renderer, SDL_Surface* surface) {
    for (unsigned cat = 0U; cat < 2U; cat++) {
        for (unsigned big = 0U; big < (cat != 0U ? 1U : 2U); big++) {
            for (int facing = -1; facing <= 1; facing += 2) {
                uint32_t ascending[32][2];
                const int axis = 240 - (cat != 0U ? 8 : big != 0U ? 8 : 4);
                const int left = 240 + (cat != 0U ? 7 : 6);
                for (int direction = -1; direction <= 1; direction += 2) {
                    building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_SEARCH, .mouse_enlarged = big != 0U};
                    building_clock_animal_t* a = cat != 0U ? &story.cat : &story.mouse;
                    *a = (building_clock_animal_t){.position = {240, 240}, .visible = true, .pose = BUILDING_CLOCK_ANIMAL_CLIMB, .facing = (int8_t)facing, .climb_direction = (int8_t)direction};
                    set_color(renderer, COLOR_BACKGROUND);
                    (void)building_clock_draw_clear(renderer);
                    if (cat != 0U)
                        draw_cat(renderer, &story);
                    else
                        draw_mouse(renderer, &story);
                    building_clock_sdl_surface_present(renderer);
                    /* Outermost tail columns exclude the body and paws. */
                    for (int row = 0; row < 32; row++) {
                        const int y = direction < 0 ? axis - 16 + row : axis + 16 - row;
                        const uint16_t* pixels = (const uint16_t*)((const uint8_t*)surface->pixels + y * surface->pitch);
                        for (int column = 0; column < 2; column++) {
                            if (direction < 0)
                                ascending[row][column] = pixels[left + column];
                            else
                                assert(ascending[row][column] == pixels[left + column]);
                        }
                    }
                }
            }
        }
    }
    puts("Climbing tails mirror vertically on descent: cat and both mouse sizes, both facings");
}

static void check_jump_art(building_clock_surface_t* renderer, SDL_Surface* surface) {
    const uint32_t background = SDL_MapRGBA(surface->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
    for (unsigned cat = 0U; cat < 2U; cat++) {
        int tops[3];
        for (unsigned frame = 0U; frame < 3U; frame++) {
            building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_CHASE_CAT, .mouse_enlarged = true};
            building_clock_animal_t* a = cat != 0U ? &story.cat : &story.mouse;
            *a = (building_clock_animal_t){
                .position = {240, 240}, .visible = true, .pose = BUILDING_CLOCK_ANIMAL_RUN, .facing = 1, .jump_elapsed_ms = frame == 1U ? 325U : 0U, .jump_duration_ms = 650U};
            const building_clock_animal_story_t before = story;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            if (cat != 0U)
                draw_cat(renderer, &story);
            else
                draw_mouse(renderer, &story);
            building_clock_sdl_surface_present(renderer);
            tops[frame] = surface->h;
            for (int y = 0; y < surface->h; y++) {
                const uint16_t* row = (const uint16_t*)((const uint8_t*)surface->pixels + y * surface->pitch);
                for (int x = 0; x < surface->w; x++)
                    if (row[x] != background && y < tops[frame])
                        tops[frame] = y;
            }
            assert(memcmp(&before, &story, sizeof(story)) == 0);
        }
        assert(tops[1] <= tops[0] - 30 && tops[2] == tops[0]);
    }
    puts("Both species visibly jump and return to their original height; read-only drawing");
}

static void check_cat_character(building_clock_surface_t* renderer, SDL_Surface* surface, const char* review_directory) {
    static const struct {
        const char* label;
        building_clock_animal_story_phase_t phase;
        building_clock_animal_pose_t pose;
    } poses[] = {
        {"SEARCH", BUILDING_CLOCK_ANIMALS_SEARCH, BUILDING_CLOCK_ANIMAL_WALK},   {"SIT / LOOK", BUILDING_CLOCK_ANIMALS_ALERT, BUILDING_CLOCK_ANIMAL_ALERT},
        {"HUNT", BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, BUILDING_CLOCK_ANIMAL_RUN}, {"NOTICE", BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, BUILDING_CLOCK_ANIMAL_ALERT},
        {"PANIC", BUILDING_CLOCK_ANIMALS_CHASE_CAT, BUILDING_CLOCK_ANIMAL_RUN},  {"CLIMB", BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, BUILDING_CLOCK_ANIMAL_CLIMB},
    };
    const uint32_t background = SDL_MapRGBA(surface->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
    const uint32_t green = SDL_MapRGBA(surface->format, 166U, 222U, 91U, 255U);
    for (unsigned frame = 0U; frame < 16U; frame++) {
        for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
            for (int facing = -1; facing <= 1; facing += 2) {
                building_clock_animal_story_t story = {.phase = poses[p].phase};
                story.cat = (building_clock_animal_t){.position = {240, 240},
                                                      .visible = true,
                                                      .pose = poses[p].pose,
                                                      .facing = (int8_t)facing,
                                                      .climb_direction = -1,
                                                      .gait_units = (uint16_t)(frame * 3U),
                                                      .pose_elapsed_ms = (uint16_t)(frame * 100U)};
                const building_clock_animal_story_t before = story;
                set_color(renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(renderer);
                draw_cat(renderer, &story);
                building_clock_sdl_surface_present(renderer);
                int left = 480, right = 0, top = 480, bottom = 0;
                unsigned green_pixels = 0U;
                for (int y = 210; y < 250; y++) {
                    const uint16_t* row = (const uint16_t*)((const uint8_t*)surface->pixels + y * surface->pitch);
                    for (int x = 210; x < 270; x++) {
                        green_pixels += row[x] == green ? 1U : 0U;
                        if (row[x] == background)
                            continue;
                        if (x < left)
                            left = x;
                        if (x > right)
                            right = x;
                        if (y < top)
                            top = y;
                        if (y > bottom)
                            bottom = y;
                    }
                }
                assert(green_pixels >= 2U);
                assert(right - left + 1 <= 32 && bottom - top + 1 <= 20);
                assert(memcmp(&before, &story, sizeof(story)) == 0);
            }
        }
        if (review_directory == NULL)
            continue;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 10, 1, COLOR_WORKER, "CAT POSES - NATIVE SIZE - BOTH DIRECTIONS");
        for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
            const int y = 65 + (int)p * 65;
            draw_text(renderer, 10, y - 10, 1, COLOR_WORKER, poses[p].label);
            for (unsigned column = 0U; column < 4U; column++) {
                building_clock_animal_story_t story = {.phase = poses[p].phase};
                story.cat = (building_clock_animal_t){.position = {(int16_t)(150 + column * 90U), (int16_t)y},
                                                      .visible = true,
                                                      .pose = poses[p].pose,
                                                      .facing = column % 2U == 0U ? 1 : -1,
                                                      .climb_direction = -1,
                                                      .gait_units = (uint16_t)((frame + column) * 3U),
                                                      .pose_elapsed_ms = (uint16_t)(frame * 100U)};
                draw_cat(renderer, &story);
            }
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/%02u.png", review_directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(surface, path));
    }
    puts("Cat character: green eyes, <=32x20 footprint, both facings and six poses; read-only drawing");
}

static void save_cat_face_sheet(const char* path, unsigned group) {
    static const char* names[] = {"A ORIGINAL", "B SHORT MUZZLE", "C NO CREAM MUZZLE", "D CHEEKS"};
    static const char* eye_names[] = {"C1 TALL / SLIT", "C2 BROAD / SLANTED", "C3 TWO EYES", "C4 WIDE / BRIGHT"};
    static const char* c4_names[] = {"C4-A ROUND", "C4-B LARGER", "C4-C LARGER ROUND", "C4-D SLY / ALERT"};
    static const struct {
        const char* label;
        building_clock_animal_story_phase_t phase;
        building_clock_animal_pose_t pose;
        int8_t facing;
        uint16_t age;
    } poses[] = {
        {"SEARCH", BUILDING_CLOCK_ANIMALS_SEARCH, BUILDING_CLOCK_ANIMAL_WALK, 1, 100U},         {"SITTING", BUILDING_CLOCK_ANIMALS_ALERT, BUILDING_CLOCK_ANIMAL_ALERT, 1, 100U},
        {"HUNT RIGHT", BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, BUILDING_CLOCK_ANIMAL_RUN, 1, 100U}, {"HUNT LEFT", BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, BUILDING_CLOCK_ANIMAL_RUN, -1, 100U},
        {"SCARED", BUILDING_CLOCK_ANIMALS_CHASE_CAT, BUILDING_CLOCK_ANIMAL_RUN, 1, 300U},       {"LOOK BACK", BUILDING_CLOCK_ANIMALS_CHASE_CAT, BUILDING_CLOCK_ANIMAL_RUN, 1, 0U},
    };
    SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, 960, 784, 16, SDL_PIXELFORMAT_RGB565);
    assert(sheet != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(sheet);
    assert(renderer != NULL);
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    draw_text(renderer, 10, 10, 1, COLOR_WORKER, "SAME GAME DRAWING / BODY AND TAIL UNCHANGED / NO MOUTH DRAWN");
    draw_text(renderer, 10, 26, 1, COLOR_WORKER, "EACH CELL: NATIVE SIZE AT LEFT + EXACT 4X PIXELS AT RIGHT");
    for (unsigned face = 0U; face < 4U; face++) {
        const int column = 144 + (int)face * 200;
        draw_text(renderer, column - 10, 50, 1, COLOR_WORKER, group == 2U ? c4_names[face] : group == 1U ? eye_names[face] : names[face]);
        for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
            const int row = 100 + (int)p * 112;
            if (face == 0U)
                draw_text(renderer, 10, row + 12, 1, COLOR_WORKER, poses[p].label);
            building_clock_animal_story_t story = {.phase = poses[p].phase};
            story.cat = (building_clock_animal_t){
                .position = {(int16_t)(column + 16), (int16_t)(row + 32)}, .visible = true, .pose = poses[p].pose, .facing = poses[p].facing, .pose_elapsed_ms = poses[p].age, .gait_units = 3U};
            const building_clock_animal_story_t before = story;
            draw_cat_face_variant(renderer, &story, face + group * 4U);
            assert(memcmp(&before, &story, sizeof(story)) == 0);
            (void)building_clock_sdl_surface_scale(renderer, 4.0f, 4.0f);
            story.cat.position = (building_clock_point_t){(int16_t)((column + 116) / 4), (int16_t)((row + 72) / 4)};
            draw_cat_face_variant(renderer, &story, face + group * 4U);
            (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
        }
    }
    building_clock_sdl_surface_present(renderer);
    assert(save_png(sheet, path));
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(sheet);
    printf("Cat face contact sheet: %s (native and nearest-neighbor 4x)\n", path);
}

/* Experimental art only. Rows are fur, shadow, cream, pink and dark eyes;
 * dots are transparent. No animal behavior or simulation state is duplicated. */
static void draw_mouse_redesign(building_clock_surface_t* renderer, const building_clock_animal_story_t* story, unsigned design) {
    static const char* const shapes[5][9] = {
        {"..fff..ff....", ".fppf.fpf....", "..fff.fff....", "...fffffff...", "..ffffffeff..", ".sfffffffffpp", "ssffffcccf...", ".ssssffff....", "............."},
        {".ffff.ffff...", "fpppf.fpppf..", ".ffff.ffff...", "..ffffffff...", ".sfffccceffc.", "ssfffcccccfpp", ".sssffccccc..", "..ssffffff...", "............."},
        {".............", ".....ff......", "....fpf......", "...fffffff...", ".ssssfffseff.", "sfffffffssfpp", "ssffffffccc..", ".ssssffff....", "............."},
        {"...ffff......", "..fppppf.....", "...ffff......", "..ffffffff...", ".fffffffecff.", "sffffffccccpp", "ssffffccccc..", ".ssssffff....", "............."},
        {"....ff.......", "...fpf.......", "....fff......", "..ssffff.....", ".sfffffffef..", "ssfffffffffpp", ".ssfffffccc..", "..ssssfff....", "............."},
    };
    static const building_clock_draw_color_t coats[5][3] = {
        {{188, 160, 120, 255}, {111, 91, 94, 255}, {236, 216, 169, 255}}, {{150, 165, 181, 255}, {92, 111, 143, 255}, {210, 217, 218, 255}},
        {{112, 115, 143, 255}, {72, 68, 99, 255}, {192, 183, 184, 255}},  {{219, 211, 188, 255}, {160, 149, 144, 255}, {246, 232, 205, 255}},
        {{177, 128, 105, 255}, {105, 83, 99, 255}, {226, 190, 157, 255}},
    };
    assert(design >= 1U && design <= 5U);
    const building_clock_animal_t* a = &story->mouse;
    if (!a->visible)
        return;
    const bool big = story->mouse_enlarged;
    const bool flash = story->phase == BUILDING_CLOCK_ANIMALS_TRANSFORM;
    const building_clock_draw_color_t pink = {225, 149, 151, 255};
    const building_clock_draw_color_t fur =
        flash ? story->phase_elapsed_ms / 100U % 2U == 0U ? (building_clock_draw_color_t){252, 236, 203, 255} : (building_clock_draw_color_t){226, 131, 173, 255} : coats[design - 1U][0];
    const unsigned gait = a->gait_units / 2U % 4U;
    const bool moving = a->pose == BUILDING_CLOCK_ANIMAL_RUN || a->pose == BUILDING_CLOCK_ANIMAL_WALK;
    const int bob = moving && gait == 1U ? -1 : 0;
    const int drop = a->pose == BUILDING_CLOCK_ANIMAL_EAT ? 1 + (int)(a->pose_elapsed_ms / 120U % 2U) : a->pose == BUILDING_CLOCK_ANIMAL_SNIFF ? (int)(a->pose_elapsed_ms / 160U % 2U) : 0;
    const int x = a->position.x, y = a->position.y, d = a->facing;
    for (int row = 0; row < 9; row++) {
        const char* pixels = shapes[design - 1U][row];
        assert(strlen(pixels) == 13U);
        for (int column = 0; column < 13; column++) {
            const char pixel = pixels[column];
            if (pixel == '.')
                continue;
            const building_clock_draw_color_t color = pixel == 'f' ? fur : pixel == 's' ? coats[design - 1U][1] : pixel == 'c' ? coats[design - 1U][2] : pixel == 'p' ? pink : COLOR_BACKGROUND;
            const int left = column + (big ? column / 6 : 0) - (big ? 7 : 6);
            const int width = 1 + (big && (column + 1) % 6 == 0 ? 1 : 0);
            const int top = row + (big ? row / 3 : 0) - (big ? 12 : 9) + bob + (column >= 6 ? drop : 0);
            const int height = 1 + (big && (row + 1) % 3 == 0 ? 1 : 0);
            fill_rect(renderer, x + (d > 0 ? left : -left - width + 1), y + top, width, height, color);
        }
    }
    const int nose_x = x + d * (big ? 7 : 6), nose_y = y - (big ? 6 : 4) + bob + drop;
    draw_mouse_whiskers(renderer, nose_x, nose_y, d, 10U);
    set_color(renderer, pink);
    const int tail_x = x - d * (big ? 14 : 13);
    const int tip_y = y - (design == 2U || design == 5U ? 5 : design == 3U ? 1 : 3) - (int)(gait % 2U);
    (void)building_clock_draw_line(renderer, x - d * (big ? 7 : 6), y - 3 + bob, tail_x + d * 3, y - 2);
    (void)building_clock_draw_line(renderer, tail_x + d * 3, y - 2, tail_x, tip_y);
    const int stride = moving ? (int)gait - 1 : 0;
    fill_rect(renderer, x - 3 - stride, y - 1, big ? 3 : 2, 1, pink);
    fill_rect(renderer, x + 2 + stride, y - 1, big ? 3 : 2, 1, pink);
    if (a->pose == BUILDING_CLOCK_ANIMAL_ROAR) {
        fill_rect(renderer, x + d * 6, y - 7 - (int)(a->pose_elapsed_ms / 220U % 2U), 2, 3, pink);
    }
    if (flash) {
        const int pulse = (int)(story->phase_elapsed_ms / 100U % 3U);
        fill_rect(renderer, x - 12 - pulse, y - 9, 3, 1, COLOR_WORKER_ACTION);
        fill_rect(renderer, x + 11 + pulse, y - 8, 3, 1, COLOR_WORKER_ACTION);
        fill_rect(renderer, x - 1, y - 17 - pulse, 1, 3, COLOR_WORKER_ACTION);
    }
}

static void check_mouse_redesigns(building_clock_surface_t* renderer, SDL_Surface* surface) {
    const uint32_t background = SDL_MapRGBA(surface->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
    static const building_clock_animal_pose_t poses[] = {BUILDING_CLOCK_ANIMAL_RUN, BUILDING_CLOCK_ANIMAL_WALK, BUILDING_CLOCK_ANIMAL_SNIFF, BUILDING_CLOCK_ANIMAL_EAT};
    for (unsigned design = 1U; design <= 5U; design++) {
        for (unsigned big = 0U; big < 2U; big++) {
            for (int facing = -1; facing <= 1; facing += 2) {
                for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
                    building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_CHASE_MOUSE, .mouse_enlarged = big != 0U};
                    story.mouse = (building_clock_animal_t){.position = {240, 240}, .visible = true, .pose = poses[p], .facing = (int8_t)facing, .gait_units = 2U, .pose_elapsed_ms = 150U};
                    const building_clock_animal_story_t before = story;
                    set_color(renderer, COLOR_BACKGROUND);
                    (void)building_clock_draw_clear(renderer);
                    draw_mouse_redesign(renderer, &story, design);
                    building_clock_sdl_surface_present(renderer);
                    int left = 480, right = 0, top = 480, bottom = 0;
                    for (int y = 210; y < 250; y++) {
                        const uint16_t* pixels = (const uint16_t*)((const uint8_t*)surface->pixels + y * surface->pitch);
                        for (int x = 210; x < 270; x++) {
                            if (pixels[x] == background)
                                continue;
                            if (x < left)
                                left = x;
                            if (x > right)
                                right = x;
                            if (y < top)
                                top = y;
                            if (y > bottom)
                                bottom = y;
                        }
                    }
                    assert(right - left + 1 <= (big != 0U ? 28 : 24));
                    assert(bottom - top + 1 <= (big != 0U ? 15 : 11));
                    assert(memcmp(&before, &story, sizeof(story)) == 0);
                }
            }
        }
    }
    puts("Five experimental mouse designs: bounded current-size footprints, both facings/sizes, read-only rendering");
}

/* Kinds: mouse, cat, whisker counts, six colors, short colors, lavender ref,
 * and full experimental mouse designs. */
static void save_animal_sheet(const char* path, unsigned kind, uint32_t elapsed_ms) {
    const bool cat = kind == 1U, whiskers = kind >= 2U;
    static const char* columns[] = {"NORMAL RIGHT", "NORMAL LEFT", "ENLARGED RIGHT", "ENLARGED LEFT"};
    static const char* whisker_columns[] = {"A REFERENCE - ONE", "B TWO TOTAL", "C THREE TOTAL", "D FOUR / SHORT"};
    static const char* six_columns[] = {"A REFERENCE", "B SIX / CREAM", "C SIX / SILVER", "D SIX / LAVENDER"};
    static const char* short_columns[] = {"A REFERENCE", "B SHORT / CREAM", "C SHORT / SILVER", "D SHORT / LAVENDER"};
    static const char* lavender_columns[] = {"A REFERENCE", "B REF / LAVENDER"};
    static const char* design_columns[] = {"A CURRENT", "B FIELD MOUSE", "C BIG EARS", "D BANDIT", "E PALE PET", "F SCRUFFY"};
    static const char* whisker_rows[] = {"WALK RIGHT", "RUN LEFT", "SNIFF", "EAT", "BIG WALK", "BIG RUN LEFT", "BIG SNIFF", "BIG EAT", "FLASH"};
    static const struct {
        const char* label;
        building_clock_animal_pose_t pose;
        int8_t climb_direction;
    } poses[] = {
        {"PEEK", BUILDING_CLOCK_ANIMAL_PEEK, 0},        {"WALK", BUILDING_CLOCK_ANIMAL_WALK, 0}, {"RUN", BUILDING_CLOCK_ANIMAL_RUN, 0},
        {"SNIFF", BUILDING_CLOCK_ANIMAL_SNIFF, 0},      {"EAT", BUILDING_CLOCK_ANIMAL_EAT, 0},   {"CLIMB UP", BUILDING_CLOCK_ANIMAL_CLIMB, -1},
        {"CLIMB DOWN", BUILDING_CLOCK_ANIMAL_CLIMB, 1}, {"ROAR", BUILDING_CLOCK_ANIMAL_ROAR, 0}, {"FLASH", BUILDING_CLOCK_ANIMAL_ROAR, 0},
    };
    const unsigned column_count = kind == 6U ? 6U : cat || kind == 5U ? 2U : 4U;
    SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, 160 + (int)column_count * 200, 928, 16, SDL_PIXELFORMAT_RGB565);
    assert(sheet != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(sheet);
    assert(renderer != NULL);
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    draw_text(renderer, 10, 10, 1, COLOR_WORKER,
              cat          ? "C4-D CAT / ACTUAL GAME DRAWING / POSE REVIEW"
              : kind == 6U ? "MOUSE REDESIGNS / SAME FOOTPRINT / A IS CURRENT LAVENDER REFERENCE"
              : whiskers   ? "MOUSE WHISKERS / SAME POSE AND SIZE IN EVERY COLUMN"
                           : "CURRENT MOUSE / ACTUAL GAME DRAWING / POSE REVIEW");
    draw_text(renderer, 10, 26, 1, COLOR_WORKER, "EACH CELL: NATIVE SIZE AT LEFT + EXACT 4X PIXELS AT RIGHT");
    for (unsigned column = 0U; column < column_count; column++) {
        const int x = 144 + (int)column * 200;
        draw_text(renderer, x - 10, 50, 1, COLOR_WORKER,
                  cat          ? column == 0U ? "RIGHT" : "LEFT"
                  : kind == 6U ? design_columns[column]
                  : kind == 5U ? lavender_columns[column]
                  : kind == 4U ? short_columns[column]
                  : kind == 3U ? six_columns[column]
                  : whiskers   ? whisker_columns[column]
                               : columns[column]);
        for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
            const int y = 96 + (int)p * 92;
            const char* label = whiskers ? whisker_rows[p] : cat && p == 4U ? "SIT / LOOK" : cat && p == 7U ? "SCARED" : cat && p == 8U ? "LOOK BACK" : poses[p].label;
            if (column == 0U)
                draw_text(renderer, 10, y + 12, 1, COLOR_WORKER, label);
            const bool flash = !cat && p == 8U;
            building_clock_animal_story_t story = {.phase = flash ? BUILDING_CLOCK_ANIMALS_TRANSFORM : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE,
                                                   .mouse_enlarged = column >= 2U,
                                                   .phase_elapsed_ms = column < 2U ? elapsed_ms % 600U : 600U + elapsed_ms % 1200U};
            building_clock_animal_t* animal = cat ? &story.cat : &story.mouse;
            *animal = (building_clock_animal_t){.position = {(int16_t)(x + 16), (int16_t)(y + 32)},
                                                .visible = true,
                                                .pose = poses[p].pose,
                                                .facing = column % 2U == 0U ? 1 : -1,
                                                .climb_direction = poses[p].climb_direction,
                                                .pose_elapsed_ms = (uint16_t)elapsed_ms};
            if (whiskers) {
                static const building_clock_animal_pose_t actions[] = {BUILDING_CLOCK_ANIMAL_WALK, BUILDING_CLOCK_ANIMAL_RUN, BUILDING_CLOCK_ANIMAL_SNIFF, BUILDING_CLOCK_ANIMAL_EAT};
                story.mouse_enlarged = p >= 4U;
                story.phase_elapsed_ms = story.mouse_enlarged ? 600U + elapsed_ms % 1200U : elapsed_ms % 600U;
                animal->pose = flash ? BUILDING_CLOCK_ANIMAL_ROAR : actions[p % 4U];
                animal->facing = p % 4U == 1U ? -1 : 1;
            }
            if (cat) {
                if (p < 2U || p == 3U)
                    story.phase = BUILDING_CLOCK_ANIMALS_SEARCH;
                if (p == 4U) {
                    story.phase = BUILDING_CLOCK_ANIMALS_ALERT;
                    animal->pose = BUILDING_CLOCK_ANIMAL_ALERT;
                }
                if (p >= 7U) {
                    story.phase = BUILDING_CLOCK_ANIMALS_CHASE_CAT;
                    animal->pose = BUILDING_CLOCK_ANIMAL_RUN;
                    if (p == 8U)
                        animal->pose_elapsed_ms = (uint16_t)(elapsed_ms % 200U);
                }
            }
            /* Sample gait distance at the current walk/run/climb cadence.
             * These are independent pose fixtures, not a simulated journey. */
            const unsigned unit_ms = animal->pose == BUILDING_CLOCK_ANIMAL_RUN ? (cat ? 8U : 7U) : animal->pose == BUILDING_CLOCK_ANIMAL_CLIMB ? (cat ? 14U : 12U) : cat ? 25U : 18U;
            animal->gait_units = (uint16_t)(elapsed_ms / unit_ms);
            const building_clock_animal_story_t before = story;
            const unsigned whisker_style = column == 0U ? 0U : kind == 5U ? 10U : kind == 4U ? column + 6U : kind == 3U ? column + 3U : column;
            if (cat)
                draw_cat(renderer, &story);
            else if (kind == 6U) {
                if (column == 0U)
                    draw_mouse(renderer, &story);
                else
                    draw_mouse_redesign(renderer, &story, column);
            } else if (whiskers)
                draw_mouse_whisker_variant(renderer, &story, whisker_style);
            else
                draw_mouse(renderer, &story);
            assert(memcmp(&before, &story, sizeof(story)) == 0);
            (void)building_clock_sdl_surface_scale(renderer, 4.0f, 4.0f);
            animal->position = (building_clock_point_t){(int16_t)((x + 116) / 4), (int16_t)((y + 72) / 4)};
            if (cat)
                draw_cat(renderer, &story);
            else if (kind == 6U) {
                if (column == 0U)
                    draw_mouse(renderer, &story);
                else
                    draw_mouse_redesign(renderer, &story, column);
            } else if (whiskers)
                draw_mouse_whisker_variant(renderer, &story, whisker_style);
            else
                draw_mouse(renderer, &story);
            (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
        }
    }
    building_clock_sdl_surface_present(renderer);
    assert(save_png(sheet, path));
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(sheet);
}

static void save_animated_animal_sheets(const char* directory) {
    for (unsigned frame = 0U; frame < 48U; frame++) {
        for (unsigned cat = 0U; cat < 2U; cat++) {
            char path[512];
            const int length = snprintf(path, sizeof(path), "%s/%s_%02u.png", directory, cat != 0U ? "cat" : "mouse", frame);
            assert(length > 0 && (size_t)length < sizeof(path));
            save_animal_sheet(path, cat, frame * 50U);
        }
    }
    printf("Animated animal sheets: 48 frames each at 50 ms in %s\n", directory);
}

static void save_mouse_whisker_sheets(const char* directory, unsigned kind) {
    for (unsigned frame = 0U; frame < 48U; frame++) {
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/mouse_%02u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        save_animal_sheet(path, kind, frame * 50U);
    }
    printf("Mouse whisker sheets: 48 frames at 50 ms in %s\n", directory);
}

static void benchmark_art(building_clock_surface_t* renderer) {
    for (unsigned repeat = 0U; repeat < 3U; repeat++) {
        for (unsigned mode = 0U; mode < 4U; mode++) {
            building_clock_scene_snapshot_t scene = {0};
            building_clock_animal_story_t* s = &scene.state.animals;
            s->phase = mode == 0U ? BUILDING_CLOCK_ANIMALS_DORMANT : mode == 3U ? BUILDING_CLOCK_ANIMALS_TRANSFORM : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
            s->mouse = (building_clock_animal_t){.position = {240, 240}, .facing = 1, .visible = true, .pose = mode == 2U ? BUILDING_CLOCK_ANIMAL_CLIMB : BUILDING_CLOCK_ANIMAL_RUN};
            s->cat = s->mouse;
            s->cat.position.x -= 45;
            s->mouse_enlarged = mode == 3U;
            const clock_t start = clock();
            for (unsigned frame = 0U; frame < 5000U; frame++) {
                s->mouse.gait_units = s->cat.gait_units = (uint16_t)(frame * 3U);
                s->phase_elapsed_ms = (frame * 50U) % 1800U;
                set_color(renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(renderer);
                draw_animals(renderer, &scene);
                building_clock_sdl_surface_present(renderer);
            }
            printf("Animal draw mode=%u repeat=%u %.3f us/frame (480x480 clear/present included)\n", mode, repeat, (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 5000.0);
        }
    }
}

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return 1;
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    building_clock_surface_t* renderer = surface == NULL ? NULL : building_clock_sdl_surface_create(surface);
    if (renderer == NULL)
        return 1;
    check_art(renderer, surface);
    check_climbing_tails(renderer, surface);
    check_jump_art(renderer, surface);
    check_cat_character(renderer, surface, argc == 3 && strcmp(argv[1], "--cat-review") == 0 ? argv[2] : NULL);
    check_mouse_redesigns(renderer, surface);
    if (argc == 3 && strcmp(argv[1], "--cat-faces") == 0)
        save_cat_face_sheet(argv[2], 0U);
    if (argc == 3 && strcmp(argv[1], "--cat-eyes") == 0)
        save_cat_face_sheet(argv[2], 1U);
    if (argc == 3 && strcmp(argv[1], "--cat-c4") == 0)
        save_cat_face_sheet(argv[2], 2U);
    if (argc == 3 && strcmp(argv[1], "--mouse-sheet") == 0)
        save_animal_sheet(argv[2], 0U, 300U);
    if (argc == 3 && strcmp(argv[1], "--animal-sheets") == 0)
        save_animated_animal_sheets(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--mouse-whiskers") == 0)
        save_mouse_whisker_sheets(argv[2], 2U);
    if (argc == 3 && strcmp(argv[1], "--mouse-six-whiskers") == 0)
        save_mouse_whisker_sheets(argv[2], 3U);
    if (argc == 3 && strcmp(argv[1], "--mouse-short-whiskers") == 0)
        save_mouse_whisker_sheets(argv[2], 4U);
    if (argc == 3 && strcmp(argv[1], "--mouse-lavender") == 0)
        save_mouse_whisker_sheets(argv[2], 5U);
    if (argc == 3 && strcmp(argv[1], "--mouse-designs") == 0)
        save_mouse_whisker_sheets(argv[2], 6U);
    if (argc > 1 && strcmp(argv[1], "--benchmark") == 0)
        benchmark_art(renderer);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(surface);
    SDL_Quit();
    return 0;
}
