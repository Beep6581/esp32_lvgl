#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Semantic design-space dimensions. These are not framebuffer dimensions. */
#define BUILDING_CLOCK_WORLD_WIDTH 480
#define BUILDING_CLOCK_WORLD_HEIGHT 480
#define BUILDING_CLOCK_DIGIT_COUNT 4

/* Generated-world safety limits from the design specification. */
#define BUILDING_CLOCK_MAX_PLATFORM_SPANS 18
#define BUILDING_CLOCK_MAX_LADDERS 10
#define BUILDING_CLOCK_MAX_MAJOR_SUPPORTS 4
#define BUILDING_CLOCK_MAX_CRANES 1
#define BUILDING_CLOCK_MAX_LIFTS 1
#define BUILDING_CLOCK_MAX_CART_ROUTES 2
#define BUILDING_CLOCK_MAX_MATERIAL_DEPOTS 1
#define BUILDING_CLOCK_MAX_DEBRIS_BAYS 4
#define BUILDING_CLOCK_MAX_STAGING_AREAS 8
#define BUILDING_CLOCK_MAX_WORKER_SPAWNS 10
#define BUILDING_CLOCK_MAX_TEMP_ATTACHMENT_SETS 8
#define BUILDING_CLOCK_MAX_NAV_NODES 112
#define BUILDING_CLOCK_MAX_NAV_EDGES 192

/* Small per-world limits needed to bound nested generated records. */
#define BUILDING_CLOCK_MAX_CART_ROUTE_STOPS 8
#define BUILDING_CLOCK_MAX_LIFT_STOPS 6
#define BUILDING_CLOCK_MAX_DIGIT_ACCESS_POINTS 8
#define BUILDING_CLOCK_MAX_SAFE_RETREAT_NODES 4
#define BUILDING_CLOCK_MAX_ATTACHMENT_ANCHORS 4
#define BUILDING_CLOCK_MAX_ATTACHMENT_CONNECTIONS 4

/* Mutable simulation safety limits. */
#define BUILDING_CLOCK_MAX_DIGIT_SECTIONS 10
#define BUILDING_CLOCK_MAX_WORKERS 9
#define BUILDING_CLOCK_MAX_JOBS 48
#define BUILDING_CLOCK_MAX_TEMP_STRUCTURES BUILDING_CLOCK_MAX_TEMP_ATTACHMENT_SETS
#define BUILDING_CLOCK_MAX_FALLING_SECTIONS 20
#define BUILDING_CLOCK_MAX_DEBRIS_PIECES 32
#define BUILDING_CLOCK_MAX_LOADS 8
#define BUILDING_CLOCK_RECENT_SITE_EVENTS 16
#define BUILDING_CLOCK_MAX_CARTS 2
#define BUILDING_CLOCK_MAX_HAZARDS BUILDING_CLOCK_DIGIT_COUNT
#define BUILDING_CLOCK_MAX_WORKER_ROUTE_NODES BUILDING_CLOCK_MAX_NAV_NODES
#define BUILDING_CLOCK_MAX_WORKER_ROUTE_EDGES (BUILDING_CLOCK_MAX_WORKER_ROUTE_NODES - 1U)
#define BUILDING_CLOCK_MAX_ANIMAL_ROUTE_EDGES (BUILDING_CLOCK_MAX_NAV_NODES - 1U)

#define BUILDING_CLOCK_INVALID_ID UINT8_MAX
#define BUILDING_CLOCK_INVALID_EDGE_ID UINT16_MAX

typedef struct {
    int16_t x;
    int16_t y;
} building_clock_point_t;

typedef struct {
    int16_t x;
    int16_t y;
    uint16_t width;
    uint16_t height;
} building_clock_rect_t;

typedef struct {
    int16_t x;
    int16_t y;
} building_clock_vector_t;

typedef enum {
    BUILDING_CLOCK_SUPPORT_TOWER = 0,
    BUILDING_CLOCK_SUPPORT_FRAME,
    BUILDING_CLOCK_SUPPORT_BRACE,
} building_clock_support_kind_t;

typedef struct {
    int16_t x_start;
    int16_t x_end;
    int16_t surface_y;
    uint32_t support_mask;
} building_clock_platform_t;

typedef struct {
    int16_t x;
    int16_t top_y;
    int16_t bottom_y;
    uint8_t top_platform_id;
    uint8_t bottom_platform_id;
} building_clock_ladder_t;

typedef struct {
    building_clock_support_kind_t kind;
    building_clock_rect_t bounds;
    uint32_t platform_mask;
} building_clock_major_support_t;

typedef enum {
    BUILDING_CLOCK_NAV_SOURCE_PLATFORM = 0,
    BUILDING_CLOCK_NAV_SOURCE_LADDER,
    BUILDING_CLOCK_NAV_SOURCE_CART_ROUTE,
    BUILDING_CLOCK_NAV_SOURCE_LIFT,
    BUILDING_CLOCK_NAV_SOURCE_DIGIT_ACCESS,
    BUILDING_CLOCK_NAV_SOURCE_STAGING_AREA,
    BUILDING_CLOCK_NAV_SOURCE_DEPOT,
    BUILDING_CLOCK_NAV_SOURCE_DEBRIS_BAY,
    BUILDING_CLOCK_NAV_SOURCE_MACHINERY,
    BUILDING_CLOCK_NAV_SOURCE_SPAWN,
    BUILDING_CLOCK_NAV_SOURCE_TEMP_ATTACHMENT,
} building_clock_nav_source_kind_t;

typedef enum {
    BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT = 0,
    BUILDING_CLOCK_NAV_NODE_PLATFORM_JUNCTION,
    BUILDING_CLOCK_NAV_NODE_LADDER_TOP,
    BUILDING_CLOCK_NAV_NODE_LADDER_BOTTOM,
    BUILDING_CLOCK_NAV_NODE_CART_STOP,
    BUILDING_CLOCK_NAV_NODE_LIFT_STOP,
    BUILDING_CLOCK_NAV_NODE_DIGIT_WORK,
    BUILDING_CLOCK_NAV_NODE_STAGING,
    BUILDING_CLOCK_NAV_NODE_DEPOT,
    BUILDING_CLOCK_NAV_NODE_DEBRIS,
    BUILDING_CLOCK_NAV_NODE_MACHINERY_CONTROL,
    BUILDING_CLOCK_NAV_NODE_SPAWN,
    BUILDING_CLOCK_NAV_NODE_SAFE_WAITING,
    BUILDING_CLOCK_NAV_NODE_TEMP_ATTACHMENT,
} building_clock_nav_node_kind_t;

typedef struct {
    building_clock_nav_node_kind_t kind;
    building_clock_point_t position;
    building_clock_nav_source_kind_t source_kind;
    uint8_t source_id;
    /* Index within the source: endpoint, stop, access point, or anchor. */
    uint8_t source_point_id;
} building_clock_nav_node_t;

typedef enum {
    BUILDING_CLOCK_NAV_EDGE_WALK = 0,
    BUILDING_CLOCK_NAV_EDGE_CLIMB,
    BUILDING_CLOCK_NAV_EDGE_RIDE_CART,
    BUILDING_CLOCK_NAV_EDGE_RIDE_LIFT,
    BUILDING_CLOCK_NAV_EDGE_TEMP_CONNECTION,
} building_clock_nav_edge_kind_t;

/* Worker bodies are 17 units tall; keep a small gap when following. */
#define BUILDING_CLOCK_LADDER_SPACING 20U
#define BUILDING_CLOCK_LADDER_COLUMN_CLEARANCE 12

typedef enum {
    BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL = 1U << 0,
    BUILDING_CLOCK_NAV_EDGE_ALLOW_LARGE_LOAD = 1U << 1,
    BUILDING_CLOCK_NAV_EDGE_REQUIRES_TEMP_STRUCTURE = 1U << 2,
} building_clock_nav_edge_flag_t;

typedef struct {
    uint8_t from_node_id;
    uint8_t to_node_id;
    building_clock_nav_edge_kind_t kind;
    /* The generated platform, ladder, route, lift, or attachment used. */
    building_clock_nav_source_kind_t source_kind;
    uint8_t source_id;
    uint16_t traversal_cost;
    uint8_t capacity;
    uint8_t flags;
    uint8_t temp_attachment_set_id;
} building_clock_nav_edge_t;

typedef struct {
    uint8_t node_count;
    building_clock_nav_node_t nodes[BUILDING_CLOCK_MAX_NAV_NODES];
    uint16_t edge_count;
    building_clock_nav_edge_t edges[BUILDING_CLOCK_MAX_NAV_EDGES];
} building_clock_nav_graph_t;

typedef struct {
    building_clock_rect_t area;
    uint8_t access_node_id;
} building_clock_depot_t;

typedef struct {
    building_clock_rect_t area;
    uint8_t access_node_id;
    uint8_t assigned_digit_mask;
} building_clock_debris_bay_t;

typedef struct {
    building_clock_rect_t area;
    uint8_t access_node_id;
    uint8_t assigned_digit_mask;
} building_clock_staging_area_t;

typedef struct {
    building_clock_point_t position;
    uint8_t nav_node_id;
} building_clock_worker_spawn_t;

typedef enum {
    BUILDING_CLOCK_DIGIT_ACCESS_LOWER = 0,
    BUILDING_CLOCK_DIGIT_ACCESS_LEFT,
    BUILDING_CLOCK_DIGIT_ACCESS_RIGHT,
    BUILDING_CLOCK_DIGIT_ACCESS_UPPER,
    BUILDING_CLOCK_DIGIT_ACCESS_MACHINERY,
    BUILDING_CLOCK_DIGIT_ACCESS_STAGING,
} building_clock_digit_access_kind_t;

typedef struct {
    building_clock_digit_access_kind_t kind;
    building_clock_point_t position;
    uint8_t nav_node_id;
} building_clock_digit_access_t;

typedef struct {
    building_clock_rect_t envelope;
    building_clock_rect_t work_halo;
    building_clock_rect_t hazard_area;
    /* Local ground where collapsed masonry lands before workers clear it. */
    building_clock_rect_t collapse_catch_area;
    uint8_t debris_bay_id;
    uint8_t access_count;
    building_clock_digit_access_t access[BUILDING_CLOCK_MAX_DIGIT_ACCESS_POINTS];
    uint8_t safe_retreat_node_count;
    uint8_t safe_retreat_node_ids[BUILDING_CLOCK_MAX_SAFE_RETREAT_NODES];
} building_clock_digit_work_area_t;

typedef enum {
    BUILDING_CLOCK_TEMP_STRUCTURE_SCAFFOLD = 0,
    BUILDING_CLOCK_TEMP_STRUCTURE_PLATFORM,
    BUILDING_CLOCK_TEMP_STRUCTURE_LADDER,
} building_clock_temp_structure_kind_t;

typedef struct {
    uint8_t from_node_id;
    uint8_t to_node_id;
    building_clock_nav_edge_kind_t edge_kind;
    uint16_t traversal_cost;
    uint8_t capacity;
    bool allow_large_load;
} building_clock_temp_connection_t;

typedef struct {
    building_clock_temp_structure_kind_t kind;
    uint8_t assigned_digit_mask;
    building_clock_rect_t allowed_area;
    uint8_t anchor_count;
    building_clock_point_t anchors[BUILDING_CLOCK_MAX_ATTACHMENT_ANCHORS];
    uint8_t connection_count;
    building_clock_temp_connection_t connections[BUILDING_CLOCK_MAX_ATTACHMENT_CONNECTIONS];
} building_clock_temp_attachment_set_t;

typedef struct {
    building_clock_point_t position;
    uint8_t nav_node_id;
} building_clock_route_stop_t;

typedef struct {
    uint8_t stop_count;
    building_clock_route_stop_t stops[BUILDING_CLOCK_MAX_CART_ROUTE_STOPS];
} building_clock_cart_route_t;

typedef struct {
    building_clock_point_t base_position;
    building_clock_point_t home_hook_position;
    building_clock_rect_t working_area;
    uint8_t operator_node_id;
} building_clock_crane_layout_t;

typedef struct {
    building_clock_point_t position;
    uint8_t nav_node_id;
} building_clock_lift_stop_t;

typedef struct {
    int16_t x;
    uint8_t operator_node_id;
    uint8_t stop_count;
    building_clock_lift_stop_t stops[BUILDING_CLOCK_MAX_LIFT_STOPS];
} building_clock_lift_layout_t;

typedef struct {
    uint64_t root_seed;
    uint64_t world_layout_seed;
    uint64_t candidate_seed;
    uint64_t construction_scheduling_seed;
    uint64_t worker_behavior_seed;
    uint64_t cosmetic_seed;
    uint32_t generator_version;
    uint16_t generation_attempt;
} building_clock_replay_metadata_t;

typedef enum {
    BUILDING_CLOCK_TOPOLOGY_CONTINUOUS_LOWER_BRANCHES = 0,
    BUILDING_CLOCK_TOPOLOGY_SPLIT_LOWER_RAISED_BRIDGE,
    BUILDING_CLOCK_TOPOLOGY_ASYMMETRIC_LOOP,
    BUILDING_CLOCK_TOPOLOGY_TWIN_TOWERS,
    BUILDING_CLOCK_TOPOLOGY_CENTRAL_ROUTE_MACHINERY,
    BUILDING_CLOCK_TOPOLOGY_COUNT,
} building_clock_topology_family_t;

/* Filled by generation, then treated as immutable by validation and runtime. */
typedef struct {
    building_clock_replay_metadata_t replay;
    building_clock_topology_family_t topology_family;
    building_clock_rect_t colon_envelope;
    building_clock_rect_t date_band;

    uint8_t platform_count;
    building_clock_platform_t platforms[BUILDING_CLOCK_MAX_PLATFORM_SPANS];
    uint8_t ladder_count;
    building_clock_ladder_t ladders[BUILDING_CLOCK_MAX_LADDERS];
    uint8_t major_support_count;
    building_clock_major_support_t major_supports[BUILDING_CLOCK_MAX_MAJOR_SUPPORTS];

    uint8_t crane_count;
    building_clock_crane_layout_t cranes[BUILDING_CLOCK_MAX_CRANES];
    uint8_t lift_count;
    building_clock_lift_layout_t lifts[BUILDING_CLOCK_MAX_LIFTS];
    uint8_t cart_route_count;
    building_clock_cart_route_t cart_routes[BUILDING_CLOCK_MAX_CART_ROUTES];

    uint8_t depot_count;
    building_clock_depot_t depots[BUILDING_CLOCK_MAX_MATERIAL_DEPOTS];
    uint8_t debris_bay_count;
    building_clock_debris_bay_t debris_bays[BUILDING_CLOCK_MAX_DEBRIS_BAYS];
    uint8_t staging_area_count;
    building_clock_staging_area_t staging_areas[BUILDING_CLOCK_MAX_STAGING_AREAS];
    uint8_t worker_spawn_count;
    building_clock_worker_spawn_t worker_spawns[BUILDING_CLOCK_MAX_WORKER_SPAWNS];

    building_clock_digit_work_area_t digit_work_areas[BUILDING_CLOCK_DIGIT_COUNT];
    uint8_t temp_attachment_set_count;
    building_clock_temp_attachment_set_t temp_attachment_sets[BUILDING_CLOCK_MAX_TEMP_ATTACHMENT_SETS];

    /* Derived from candidate geometry before complete validation. */
    building_clock_nav_graph_t navigation;
} building_clock_world_t;

typedef enum {
    BUILDING_CLOCK_DIGIT_STABLE = 0,
    BUILDING_CLOCK_DIGIT_PREPARING,
    BUILDING_CLOCK_DIGIT_EVACUATING,
    BUILDING_CLOCK_DIGIT_COLLAPSING,
    BUILDING_CLOCK_DIGIT_SETTLING,
    BUILDING_CLOCK_DIGIT_CLEARING,
    BUILDING_CLOCK_DIGIT_FOUNDATION,
    BUILDING_CLOCK_DIGIT_STRUCTURE,
    BUILDING_CLOCK_DIGIT_RECOGNIZABLE,
    BUILDING_CLOCK_DIGIT_FINISHING,
    BUILDING_CLOCK_DIGIT_COMPLETE,
} building_clock_digit_lifecycle_t;

typedef enum {
    BUILDING_CLOCK_SECTION_FOUNDATION = 0,
    BUILDING_CLOCK_SECTION_TOP_BEAM,
    BUILDING_CLOCK_SECTION_MIDDLE_BEAM,
    BUILDING_CLOCK_SECTION_UPPER_LEFT_PIER,
    BUILDING_CLOCK_SECTION_UPPER_RIGHT_PIER,
    BUILDING_CLOCK_SECTION_LOWER_LEFT_PIER,
    BUILDING_CLOCK_SECTION_LOWER_RIGHT_PIER,
    BUILDING_CLOCK_SECTION_CORNER_OR_DIAGONAL,
    BUILDING_CLOCK_SECTION_FINISHING_OR_INFILL,
} building_clock_section_kind_t;

typedef enum {
    BUILDING_CLOCK_SECTION_ABSENT = 0,
    BUILDING_CLOCK_SECTION_STAGED,
    BUILDING_CLOCK_SECTION_IN_TRANSIT,
    BUILDING_CLOCK_SECTION_PLACED,
    BUILDING_CLOCK_SECTION_SECURED,
    BUILDING_CLOCK_SECTION_FAILED,
    BUILDING_CLOCK_SECTION_FALLING,
    BUILDING_CLOCK_SECTION_DEBRIS,
} building_clock_section_status_t;

typedef struct {
    building_clock_section_kind_t kind;
    building_clock_section_status_t status;
    uint16_t dependency_mask;
    uint8_t assigned_job_id;
    uint16_t progress_per_mille;
} building_clock_section_state_t;

typedef struct {
    uint8_t numeral;
    uint8_t section_count;
    building_clock_section_state_t sections[BUILDING_CLOCK_MAX_DIGIT_SECTIONS];
} building_clock_digit_structure_t;

typedef struct {
    uint8_t current_digit;
    uint8_t target_digit;
    building_clock_digit_lifecycle_t lifecycle;
    building_clock_digit_structure_t outgoing;
    building_clock_digit_structure_t incoming;
    uint32_t transition_delay_ms;
    uint32_t evacuation_lead_ms;
    uint32_t lifecycle_elapsed_ms;
    uint32_t reconstruction_elapsed_ms;
    uint8_t finishing_job_id;
    bool finishing_complete;
    /* Permanent access depends only on immutable geometry and this plan. */
    bool permanent_rope_access_checked;
    bool permanent_rope_access_ready;
} building_clock_digit_state_t;

typedef enum {
    BUILDING_CLOCK_WORKER_ROLE_GENERAL = 0,
    BUILDING_CLOCK_WORKER_ROLE_BUILDER,
    BUILDING_CLOCK_WORKER_ROLE_RIGGER,
    BUILDING_CLOCK_WORKER_ROLE_OPERATOR,
    BUILDING_CLOCK_WORKER_ROLE_CLEARER,
    BUILDING_CLOCK_WORKER_ROLE_INSPECTOR,
} building_clock_worker_role_t;

typedef enum {
    BUILDING_CLOCK_WORKER_CAN_BUILD = 1U << 0,
    BUILDING_CLOCK_WORKER_CAN_RIG = 1U << 1,
    BUILDING_CLOCK_WORKER_CAN_OPERATE = 1U << 2,
    BUILDING_CLOCK_WORKER_CAN_CLEAR = 1U << 3,
    BUILDING_CLOCK_WORKER_CAN_INSPECT = 1U << 4,
    BUILDING_CLOCK_WORKER_CAN_CARRY_LARGE = 1U << 5,
} building_clock_worker_capability_t;

typedef enum {
    BUILDING_CLOCK_WORKER_IDLE = 0,
    BUILDING_CLOCK_WORKER_CHOOSE_JOB,
    BUILDING_CLOCK_WORKER_WALK,
    BUILDING_CLOCK_WORKER_CLIMB,
    BUILDING_CLOCK_WORKER_RIDE,
    BUILDING_CLOCK_WORKER_CARRY,
    BUILDING_CLOCK_WORKER_PUSH,
    BUILDING_CLOCK_WORKER_WAIT,
    BUILDING_CLOCK_WORKER_YIELD_OR_TURN,
    BUILDING_CLOCK_WORKER_INSPECT,
    BUILDING_CLOCK_WORKER_HAMMER,
    BUILDING_CLOCK_WORKER_OPERATE_MACHINERY,
    BUILDING_CLOCK_WORKER_CLEAR_DEBRIS,
    BUILDING_CLOCK_WORKER_AVOID_DANGER,
    BUILDING_CLOCK_WORKER_FINISH_JOB,
    BUILDING_CLOCK_WORKER_CELEBRATE,
    BUILDING_CLOCK_WORKER_SMOKE,
    BUILDING_CLOCK_WORKER_DRINK,
    BUILDING_CLOCK_WORKER_REST,
    BUILDING_CLOCK_WORKER_WATCH,
} building_clock_worker_state_kind_t;

typedef enum {
    BUILDING_CLOCK_FACING_LEFT = 0,
    BUILDING_CLOCK_FACING_RIGHT,
} building_clock_facing_t;

typedef enum {
    BUILDING_CLOCK_WORKER_PRESENT = 0,
    BUILDING_CLOCK_WORKER_ACCIDENT,
    BUILDING_CLOCK_WORKER_ABSENT,
    BUILDING_CLOCK_WORKER_ENTERING,
} building_clock_worker_presence_t;

typedef enum {
    BUILDING_CLOCK_WORKER_ROUTE_NONE = 0,
    BUILDING_CLOCK_WORKER_ROUTE_JOB,
    BUILDING_CLOCK_WORKER_ROUTE_IDLE_EGRESS,
    BUILDING_CLOCK_WORKER_ROUTE_EVACUATION,
    BUILDING_CLOCK_WORKER_ROUTE_SITE_ENTRY,
    BUILDING_CLOCK_WORKER_ROUTE_PREPOSITION,
    BUILDING_CLOCK_WORKER_ROUTE_RETALIATION,
} building_clock_worker_route_purpose_t;

typedef enum {
    BUILDING_CLOCK_ROPE_NONE = 0,
    BUILDING_CLOCK_ROPE_ALIGN,
    BUILDING_CLOCK_ROPE_DESCEND,
    BUILDING_CLOCK_ROPE_WORK,
    BUILDING_CLOCK_ROPE_ASCEND,
    BUILDING_CLOCK_ROPE_RETURN,
    /* A roof-mounted travelling pulley controlled by the suspended builder. */
    BUILDING_CLOCK_ROPE_SHIFT,
} building_clock_rope_phase_t;

/* A bounded work excursion from a graph node on an actual overhead platform.
 * The graph remains immutable; the worker must return before routing again. */
typedef struct {
    building_clock_rope_phase_t phase;
    building_clock_point_t anchor;
    building_clock_point_t work_position;
    uint8_t platform_id;
    uint8_t brick_index;
    /* Actual vertical displacement during the last simulation quantum. */
    bool moved_vertically;
    bool returning;
    uint32_t motion_remainder_ms;
} building_clock_rope_t;

typedef enum {
    BUILDING_CLOCK_PLATFORM_NONE = 0,
    BUILDING_CLOCK_PLATFORM_WALK_OUT,
    BUILDING_CLOCK_PLATFORM_REST,
    BUILDING_CLOCK_PLATFORM_RETURN,
    BUILDING_CLOCK_PLATFORM_CART_APPROACH,
    BUILDING_CLOCK_PLATFORM_CART_PUSH,
    BUILDING_CLOCK_PLATFORM_CART_TRANSFER,
    BUILDING_CLOCK_PLATFORM_WORK_APPROACH,
    BUILDING_CLOCK_PLATFORM_WORK,
    BUILDING_CLOCK_PLATFORM_PICKUP_APPROACH,
    BUILDING_CLOCK_PLATFORM_PICKUP,
    BUILDING_CLOCK_PLATFORM_UPKEEP,
} building_clock_platform_activity_phase_t;

typedef enum {
    BUILDING_CLOCK_UPKEEP_NONE = 0,
    BUILDING_CLOCK_UPKEEP_SWEEP,
    BUILDING_CLOCK_UPKEEP_TIGHTEN,
    BUILDING_CLOCK_UPKEEP_CHECK_TOOLS,
    BUILDING_CLOCK_UPKEEP_PLAN,
    BUILDING_CLOCK_UPKEEP_TEA,
    BUILDING_CLOCK_UPKEEP_SURVEY,
} building_clock_upkeep_kind_t;

typedef enum {
    BUILDING_CLOCK_UPKEEP_FETCH = 0,
    BUILDING_CLOCK_UPKEEP_PICK_UP,
    BUILDING_CLOCK_UPKEEP_APPROACH,
    BUILDING_CLOCK_UPKEEP_WORK,
    BUILDING_CLOCK_UPKEEP_RETURN_TOOL,
    BUILDING_CLOCK_UPKEEP_PUT_DOWN,
} building_clock_upkeep_phase_t;

/* One portable maintenance kit per suitable permanent platform. A dropped kit
 * stays where it was put down; its next user must fetch it there. No inventory
 * or material-recovery accounting is manufactured by quiet-site activities. */
typedef struct {
    building_clock_point_t home;
    building_clock_point_t tool_position;
    uint16_t wear_elapsed_ms;
    uint8_t owner_worker_id;
    uint8_t dust_mask;
    uint8_t loose_joint;
    uint8_t rounds_completed;
    bool enabled;
} building_clock_upkeep_station_t;

typedef enum {
    BUILDING_CLOCK_BALANCE_NONE = 0,
    BUILDING_CLOCK_BALANCE_STUMBLE,
    BUILDING_CLOCK_BALANCE_BOTTLE_BODY,
    BUILDING_CLOCK_BALANCE_BOTTLE_HEAD,
} building_clock_balance_cause_t;

typedef struct {
    uint64_t started_ms;
    uint16_t duration_ms; /* Zero when inactive. The interrupted action remains owned. */
    uint8_t cause;
    int8_t direction;
    bool fall_pending;
} building_clock_balance_t;

typedef struct {
    building_clock_worker_role_t preferred_role;
    uint16_t capabilities;
    building_clock_worker_state_kind_t state;
    building_clock_point_t position;
    building_clock_facing_t facing;
    uint8_t current_job_id;
    uint8_t carried_load_id;
    uint8_t carried_debris_id;
    /* Broad-platform depth lane during a brief face-to-face passing manoeuvre.
     * Zero normally; ladders and suspended ropes never have passing lanes. */
    int8_t passing_side;
    bool recovery_recalled;
    /* Optional local assistance, never a job or traversal prerequisite. */
    uint8_t tended_builder_id;
    uint8_t current_node_id;
    uint8_t destination_node_id;
    uint16_t reserved_edge_id;
    uint8_t reserved_destination_node_id;
    uint8_t route_node_count;
    uint8_t route_edge_count;
    uint8_t route_node_index;
    building_clock_worker_route_purpose_t route_purpose;
    uint8_t evacuation_digit_id;
    uint8_t route_node_ids[BUILDING_CLOCK_MAX_WORKER_ROUTE_NODES];
    uint8_t route_edge_ids[BUILDING_CLOCK_MAX_WORKER_ROUTE_EDGES];
    uint16_t edge_progress_per_mille;
    uint8_t action_phase;
    uint8_t observed_digit_id; /* Idle WATCH target; INVALID means no active work. */
    uint32_t state_elapsed_ms;
    uint32_t behavior_timer_ms;
    /* Absolute simulation time: wobbling and one-third walking speed until then. */
    uint64_t drunk_until_ms;
    bool throw_forward;
    uint8_t incidental_kind; /* Event kind + 1; zero means no claimed activity. */
    uint16_t incidental_elapsed_ms;
    building_clock_balance_t balance;
    building_clock_rope_t rope;
    /* A local break, material handoff or trolley task on the current broad
     * platform. Return physically to the graph anchor before routing again. */
    building_clock_point_t platform_activity_position;
    uint8_t platform_activity_phase; /* building_clock_platform_activity_phase_t */
    uint8_t platform_motion_remainder_ms;
    uint8_t site_activity; /* building_clock_upkeep_kind_t */
    uint8_t site_phase;    /* building_clock_upkeep_phase_t */
    uint8_t site_station_id;
    uint8_t site_partner_id;
    uint16_t site_elapsed_ms;
    uint8_t presence;    /* building_clock_worker_presence_t; unavailable slots keep their IDs. */
    uint8_t incarnation; /* Replacement appearance, not a new reservation owner. */
} building_clock_worker_t;

typedef enum {
    BUILDING_CLOCK_JOB_STAGE_MATERIAL = 0,
    BUILDING_CLOCK_JOB_CARRY_MATERIAL,
    BUILDING_CLOCK_JOB_PUSH_CART,
    BUILDING_CLOCK_JOB_OPERATE_CRANE,
    BUILDING_CLOCK_JOB_OPERATE_LIFT,
    BUILDING_CLOCK_JOB_INSTALL_TEMP_LADDER,
    BUILDING_CLOCK_JOB_INSTALL_TEMP_PLATFORM,
    BUILDING_CLOCK_JOB_REMOVE_TEMP_STRUCTURE,
    BUILDING_CLOCK_JOB_REMOVE_SUPPORT,
    BUILDING_CLOCK_JOB_CLEAR_DEBRIS,
    BUILDING_CLOCK_JOB_PLACE_SECTION,
    BUILDING_CLOCK_JOB_SECURE_SECTION,
    BUILDING_CLOCK_JOB_INSPECT,
    BUILDING_CLOCK_JOB_PATROL,
    BUILDING_CLOCK_JOB_CELEBRATE,
} building_clock_job_kind_t;

typedef enum {
    BUILDING_CLOCK_JOB_UNUSED = 0,
    BUILDING_CLOCK_JOB_PENDING,
    BUILDING_CLOCK_JOB_RESERVED,
    BUILDING_CLOCK_JOB_ACTIVE,
    BUILDING_CLOCK_JOB_BLOCKED,
    BUILDING_CLOCK_JOB_COMPLETE,
    BUILDING_CLOCK_JOB_CANCELLED,
} building_clock_job_status_t;

typedef enum {
    BUILDING_CLOCK_MATERIAL_LOOSE_MASONRY = 0,
    BUILDING_CLOCK_MATERIAL_STRUCTURAL_SECTION,
    BUILDING_CLOCK_MATERIAL_SCAFFOLD,
    BUILDING_CLOCK_MATERIAL_TOOL,
    BUILDING_CLOCK_MATERIAL_KIND_COUNT,
    BUILDING_CLOCK_MATERIAL_NONE = UINT8_MAX,
} building_clock_material_kind_t;

typedef enum {
    BUILDING_CLOCK_MACHINERY_NONE = 0,
    BUILDING_CLOCK_MACHINERY_CART,
    BUILDING_CLOCK_MACHINERY_CRANE,
    BUILDING_CLOCK_MACHINERY_LIFT,
} building_clock_machinery_kind_t;

typedef enum {
    BUILDING_CLOCK_JOB_SUBJECT_NONE = 0,
    BUILDING_CLOCK_JOB_SUBJECT_LOAD,
    BUILDING_CLOCK_JOB_SUBJECT_DEBRIS,
    BUILDING_CLOCK_JOB_SUBJECT_TEMP_STRUCTURE,
    BUILDING_CLOCK_JOB_SUBJECT_DIGIT_SECTION,
    BUILDING_CLOCK_JOB_SUBJECT_CART,
    BUILDING_CLOCK_JOB_SUBJECT_CRANE,
    BUILDING_CLOCK_JOB_SUBJECT_LIFT,
} building_clock_job_subject_kind_t;

/*
 * object_id identifies a load, debris item, temporary structure, or machinery
 * slot. digit_id and section_id are used only for a digit-section subject.
 */
typedef struct {
    building_clock_job_subject_kind_t kind;
    uint8_t object_id;
    uint8_t digit_id;
    uint8_t section_id;
} building_clock_job_subject_t;

typedef struct {
    building_clock_job_kind_t kind;
    building_clock_job_status_t status;
    building_clock_job_subject_t subject;
    uint8_t priority;
    uint8_t source_node_id;
    uint8_t target_node_id;
    bool source_action_complete;
    building_clock_material_kind_t required_material;
    building_clock_machinery_kind_t required_machinery_kind;
    uint8_t required_machinery_id;
    uint16_t required_worker_capabilities;
    uint32_t action_duration_ms;
    uint64_t earliest_start_elapsed_ms;
    uint64_t desired_completion_elapsed_ms;
    uint8_t reserved_worker_id;
} building_clock_job_t;

typedef enum {
    BUILDING_CLOCK_TEMP_STRUCTURE_UNUSED = 0,
    BUILDING_CLOCK_TEMP_STRUCTURE_PLANNED,
    BUILDING_CLOCK_TEMP_STRUCTURE_BUILDING,
    BUILDING_CLOCK_TEMP_STRUCTURE_ACTIVE,
    BUILDING_CLOCK_TEMP_STRUCTURE_REMOVING,
} building_clock_temp_structure_status_t;

typedef struct {
    building_clock_temp_structure_kind_t kind;
    building_clock_temp_structure_status_t status;
    uint8_t attachment_set_id;
    uint8_t assigned_job_id;
    uint16_t worker_occupancy_mask;
    uint16_t progress_per_mille;
} building_clock_temp_structure_t;

typedef struct {
    /* Reclaimed material accumulates across continuous operation, not minutes. */
    uint32_t quantity[BUILDING_CLOCK_MATERIAL_KIND_COUNT];
} building_clock_material_inventory_t;

typedef struct {
    uint16_t elapsed_ms;
    uint16_t waiting_ms;
    bool carrying_sack;
    /* Immutable reach assessment, populated once from the generated routes. */
    bool trolley_accessible;
} building_clock_recovery_chute_t;

typedef enum {
    BUILDING_CLOCK_LOAD_UNUSED = 0,
    BUILDING_CLOCK_LOAD_AT_DEPOT,
    BUILDING_CLOCK_LOAD_STAGED,
    BUILDING_CLOCK_LOAD_CARRIED,
    BUILDING_CLOCK_LOAD_ON_CART,
    BUILDING_CLOCK_LOAD_SUSPENDED,
    BUILDING_CLOCK_LOAD_PLACED,
    BUILDING_CLOCK_LOAD_CONSUMED,
    /* Safely on a receiving platform, detached but not yet unpacked. */
    BUILDING_CLOCK_LOAD_LANDED,
} building_clock_load_status_t;

typedef struct {
    building_clock_material_kind_t material_kind;
    building_clock_load_status_t status;
    uint16_t quantity;
    uint16_t placement_progress_per_mille;
    building_clock_point_t position;
    uint8_t digit_id;
    uint8_t section_id;
    uint8_t location_id;
    /* Actual delivery/pickup node; a roof cache may serve a staging area. */
    uint8_t access_node_id;
    uint8_t carrier_worker_id;
    /* Optional second small bundle; links are one level deep, never chains. */
    uint8_t companion_load_id;
    building_clock_machinery_kind_t machinery_kind;
    uint8_t machinery_id;
} building_clock_load_t;

typedef enum {
    BUILDING_CLOCK_DEBRIS_UNUSED = 0,
    BUILDING_CLOCK_DEBRIS_FALLING,
    BUILDING_CLOCK_DEBRIS_SETTLED,
    BUILDING_CLOCK_DEBRIS_RECOVERABLE,
    BUILDING_CLOCK_DEBRIS_RESERVED,
    BUILDING_CLOCK_DEBRIS_CARRIED,
    BUILDING_CLOCK_DEBRIS_CLEARED,
} building_clock_debris_status_t;

typedef struct {
    building_clock_debris_status_t status;
    building_clock_material_kind_t material_kind;
    building_clock_point_t position;
    building_clock_vector_t velocity;
    uint8_t source_digit_id;
    uint8_t source_section_id;
    uint8_t debris_bay_id;
    uint8_t reserved_worker_id;
    /* Retain a compact pile recipe until bagging. section_kind stores a
     * building_clock_section_kind_t; drift follows position.x, not extra state. */
    uint8_t section_kind;
    uint8_t source_numeral;
    uint16_t masonry_progress_per_mille;
} building_clock_debris_t;

typedef struct {
    building_clock_section_kind_t section_kind;
    building_clock_point_t start_position;
    building_clock_point_t landing_position;
    building_clock_point_t position;
    uint16_t progress_per_mille;
    uint8_t source_digit_id;
    uint8_t source_section_id;
    uint8_t source_numeral;
    uint8_t failure_brick_id;
    /* Amount of masonry present when an unfinished section failed. */
    uint16_t masonry_progress_per_mille;
    uint8_t target_debris_bay_id;
    uint32_t elapsed_ms;
    uint32_t duration_ms;
} building_clock_falling_section_t;

typedef enum {
    BUILDING_CLOCK_CART_PARKED = 0,
    BUILDING_CLOCK_CART_LOADING,
    BUILDING_CLOCK_CART_MOVING,
    BUILDING_CLOCK_CART_UNLOADING,
    BUILDING_CLOCK_CART_WAITING,
} building_clock_cart_status_t;

typedef struct {
    building_clock_cart_status_t status;
    uint8_t route_id;
    uint8_t current_stop_id;
    uint8_t target_stop_id;
    uint16_t route_progress_per_mille;
    uint16_t load_mask;
    uint8_t operator_worker_id;
    /* Recovery sacks, separate from structural-section load slots. */
    uint8_t rubble_sacks;
    uint8_t pickup_bay_id;
    int8_t push_direction;
    int16_t destination_x;
    uint16_t transfer_elapsed_ms;
} building_clock_cart_t;

typedef enum {
    BUILDING_CLOCK_CRANE_IDLE = 0,
    BUILDING_CLOCK_CRANE_SLEWING,
    BUILDING_CLOCK_CRANE_LOWERING,
    BUILDING_CLOCK_CRANE_WAITING_FOR_ATTACHMENT,
    BUILDING_CLOCK_CRANE_LIFTING,
    BUILDING_CLOCK_CRANE_CARRYING,
    BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION,
    BUILDING_CLOCK_CRANE_RETURNING, /* Empty hook retracts and returns to loading; no crew claim. */
    BUILDING_CLOCK_CRANE_WAITING_FOR_UNLOAD,
} building_clock_crane_status_t;

typedef struct {
    building_clock_crane_status_t status;
    building_clock_point_t hook_position;
    building_clock_point_t target_position;
    uint8_t suspended_load_id;
    uint8_t operator_worker_id;
    uint16_t movement_progress_per_mille;
    /* A two-kit sling operates outboard of platform fronts. The layout's
     * working_area bounds service surfaces, not the empty overhead clearance.
     * The loader/operator walks real routes; roof crew unpack at delivery. */
    building_clock_point_t pickup_position;
    building_clock_point_t delivery_position;
    building_clock_point_t stock_position;
    uint16_t returned_kits;
    int16_t travel_y;
    uint16_t motion_remainder_ms;
    uint8_t operator_job_id;
    uint8_t delivery_job_id;
    bool abort_requested;
    bool returning_cargo;
    uint64_t load_attached_ms; /* Absolute simulation time; continuous across lift/carry/lower. */
    /* Last delivery survives load-slot reuse; slings settle at this position. */
    uint64_t load_released_ms;
    building_clock_point_t released_load_position;
    bool released_load_paired;
} building_clock_crane_t;

typedef enum {
    BUILDING_CLOCK_LIFT_IDLE = 0,
    BUILDING_CLOCK_LIFT_CALLED,
    BUILDING_CLOCK_LIFT_MOVING,
    BUILDING_CLOCK_LIFT_LOADING,
    BUILDING_CLOCK_LIFT_UNLOADING,
} building_clock_lift_status_t;

typedef struct {
    building_clock_lift_status_t status;
    uint8_t current_stop_id;
    uint8_t target_stop_id;
    uint16_t worker_occupancy_mask;
    uint16_t load_mask;
    uint16_t movement_progress_per_mille;
} building_clock_lift_t;

typedef enum {
    BUILDING_CLOCK_HAZARD_DIGIT_COLLAPSE = 0,
    BUILDING_CLOCK_HAZARD_FALLING_LOAD,
    BUILDING_CLOCK_HAZARD_MACHINERY,
} building_clock_hazard_kind_t;

typedef struct {
    building_clock_hazard_kind_t kind;
    building_clock_rect_t area;
    uint8_t source_digit_id;
    uint8_t safe_node_count;
    uint8_t safe_node_ids[BUILDING_CLOCK_MAX_SAFE_RETREAT_NODES];
} building_clock_hazard_t;

typedef enum {
    BUILDING_CLOCK_COLON_OFF = 0,
    BUILDING_CLOCK_COLON_ON,
    BUILDING_CLOCK_COLON_PULSING,
} building_clock_colon_status_t;

typedef struct {
    building_clock_colon_status_t status;
    uint16_t phase_per_mille;
} building_clock_colon_state_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
} building_clock_date_t;

typedef struct {
    bool active;
    uint8_t hour;
    uint8_t minute;
    uint8_t prepared_mask;
    uint8_t evacuating_mask;
    uint8_t added_hazard_mask;
    uint16_t positioned_worker_mask;
    uint64_t boundary_elapsed_ms;
    uint64_t next_evacuation_check_ms;
} building_clock_preparation_t;

typedef enum {
    BUILDING_CLOCK_SITE_NO_EVENT = 0,
    BUILDING_CLOCK_SITE_BRICK_SEATED,
    BUILDING_CLOCK_SITE_RUBBLE_LANDED,
    BUILDING_CLOCK_SITE_RUBBLE_CLEARED,
    BUILDING_CLOCK_SITE_DIGIT_COMPLETED,
} building_clock_site_event_kind_t;

/* Bounded semantic milestones, not particles or drawing commands. Consumers
 * may show dust, play a sound, or inspect history without changing simulation. */
typedef struct {
    uint64_t elapsed_ms;
    building_clock_point_t position;
    uint8_t kind;
    uint8_t digit_id;
} building_clock_site_event_t;

/* One last physical release per worker, not an independently simulated bottle.
 * Keeping the origin/time lets a renderer finish the fall after the worker
 * resumes useful work. A zero direction means no release has occurred. */
typedef struct {
    uint64_t elapsed_ms;
    building_clock_point_t origin;
    int8_t direction; /* Travels opposite this sign: captured at release, unaffected by later turns. */
    uint8_t hit_kind; /* NONE or BOTTLE_BODY/HEAD from building_clock_balance_cause_t. */
    uint8_t hit_worker_id;
    uint8_t hit_incarnation;     /* The victim, not a future replacement in the same slot. */
    uint8_t thrower_incarnation; /* Captured at release, not inferred from a reused slot. */
    uint16_t hit_age_ms;
    building_clock_point_t hit_position;
} building_clock_bottle_throw_t;

typedef struct {
    uint64_t next_start_ms;
    uint32_t started, recovered, interrupted, falls, bottle_hits, head_hits;
    uint16_t risk_fraction;
} building_clock_balance_events_t;

typedef enum {
    BUILDING_CLOCK_RETALIATION_IDLE = 0,
    BUILDING_CLOCK_RETALIATION_RECOVER,
    BUILDING_CLOCK_RETALIATION_ANGRY,
    BUILDING_CLOCK_RETALIATION_APPROACH,
    BUILDING_CLOCK_RETALIATION_STRIKE,
    BUILDING_CLOCK_RETALIATION_FALL,
} building_clock_retaliation_phase_t;

/* One rare interaction. Routes/reservations still belong to the workers. */
typedef struct {
    uint64_t started_ms;
    uint32_t phase_elapsed_ms;
    uint32_t started, completed, cancelled;
    uint8_t phase;
    uint8_t attacker_id, thrower_id;
    uint8_t attacker_incarnation, thrower_incarnation;
    uint8_t repetitions;
} building_clock_retaliation_t;

typedef enum {
    BUILDING_CLOCK_ANIMALS_DORMANT = 0,
    BUILDING_CLOCK_ANIMALS_DROP,
    BUILDING_CLOCK_ANIMALS_WAIT_MOUSE,
    BUILDING_CLOCK_ANIMALS_EXPLORE,
    BUILDING_CLOCK_ANIMALS_SEARCH,
    BUILDING_CLOCK_ANIMALS_ALERT,
    BUILDING_CLOCK_ANIMALS_CHASE_MOUSE,
    BUILDING_CLOCK_ANIMALS_EAT,
    BUILDING_CLOCK_ANIMALS_TRANSFORM,
    BUILDING_CLOCK_ANIMALS_STARTLED,
    BUILDING_CLOCK_ANIMALS_CHASE_CAT,
    BUILDING_CLOCK_ANIMALS_EXIT,
} building_clock_animal_story_phase_t;

typedef enum {
    BUILDING_CLOCK_ANIMAL_HIDDEN = 0,
    BUILDING_CLOCK_ANIMAL_PEEK,
    BUILDING_CLOCK_ANIMAL_WALK,
    BUILDING_CLOCK_ANIMAL_RUN,
    BUILDING_CLOCK_ANIMAL_CLIMB,
    BUILDING_CLOCK_ANIMAL_SNIFF,
    BUILDING_CLOCK_ANIMAL_SKID,
    BUILDING_CLOCK_ANIMAL_EAT,
    BUILDING_CLOCK_ANIMAL_ALERT,
    BUILDING_CLOCK_ANIMAL_ROAR,
    BUILDING_CLOCK_ANIMAL_EXIT_JUMP,
} building_clock_animal_pose_t;

/* Two incidental animals, never reservation owners or construction entities.
 * Only the current route is cached; stepping does not search the graph. */
typedef struct {
    building_clock_point_t position;
    building_clock_point_t local_target;
    building_clock_animal_pose_t pose;
    uint8_t node_id;
    uint8_t route_edge_count;
    uint8_t route_index;
    uint8_t route_edge_ids[BUILDING_CLOCK_MAX_ANIMAL_ROUTE_EDGES];
    uint8_t waypoint;
    uint16_t edge_elapsed_ms;
    uint16_t edge_duration_ms;
    uint16_t pause_ms;
    uint16_t pose_elapsed_ms;
    uint16_t gait_units;
    uint16_t jump_elapsed_ms; /* Zero when grounded; position remains the route contact point. */
    uint16_t jump_duration_ms;
    int8_t jump_side; /* Zero: platform jump. -1/+1: leap around a ladder. */
    int8_t facing;
    int8_t climb_direction;
    bool visible;
    bool local_walk;
} building_clock_animal_t;

typedef struct {
    building_clock_animal_story_phase_t phase;
    uint64_t next_start_ms;
    uint64_t started_ms;
    uint32_t elapsed_ms;
    uint32_t phase_elapsed_ms;
    uint32_t mouse_delay_ms;
    uint32_t sequences_started;
    uint32_t sequences_completed;
    uint32_t routes_planned;
    uint32_t route_failures;
    uint16_t ladders_used;
    uint16_t mouse_jumps;
    uint16_t cat_jumps;
    uint8_t animals_exited;
    uint8_t dropper_worker_id;
    uint8_t cheese_platform_id;
    uint8_t cheese_node_id;
    uint8_t exit_node_id;
    uint8_t exit_platform_id;
    int8_t exit_direction;
    uint8_t waypoints[6];
    building_clock_point_t cheese_position;
    building_clock_point_t drop_origin;
    bool cheese_present;
    bool mouse_enlarged;
    building_clock_animal_t mouse;
    building_clock_animal_t cat;
} building_clock_animal_story_t;

typedef enum {
    BUILDING_CLOCK_ACCIDENT_IDLE = 0,
    BUILDING_CLOCK_ACCIDENT_APPROACH,
    BUILDING_CLOCK_ACCIDENT_STUMBLE,
    BUILDING_CLOCK_ACCIDENT_FALL,
    BUILDING_CLOCK_ACCIDENT_AFTERMATH,
} building_clock_accident_phase_t;

typedef enum {
    BUILDING_CLOCK_DEATH_FALL = 0,
    BUILDING_CLOCK_DEATH_RETALIATION,
} building_clock_death_cause_t;

/* One bounded incident. Splash particles and departures are sampled from this
 * record, not independently simulated entities. Entry uses a real graph node. */
typedef struct {
    uint64_t next_start_ms;
    uint32_t elapsed_ms;
    uint32_t approach_ms;
    uint32_t fall_ms;
    uint32_t impact_ms;
    uint32_t seed;
    uint32_t started;
    uint32_t deaths;
    uint32_t replacements;
    uint32_t aborted;
    uint16_t risk_fraction; /* Q16 fractional ms of additional drunken exposure. */
    building_clock_point_t start;
    building_clock_point_t ledge;
    building_clock_point_t impact;
    building_clock_point_t entry;
    int16_t impact_left;
    int16_t impact_right;
    uint32_t entry_elapsed_ms;
    uint8_t phase; /* building_clock_accident_phase_t */
    uint8_t cause; /* building_clock_death_cause_t; only falls produce a splash. */
    uint8_t worker_id;
    uint8_t entry_node_id;
    uint8_t appearance;
    int8_t direction;
    bool heaven;
    bool replacement_joined;
} building_clock_accident_t;

/* Mutable runtime state. It owns no generated-world geometry. */
typedef struct {
    uint64_t elapsed_ms;
    bool clock_initialized;
    uint8_t current_hour;
    uint8_t current_minute;
    uint8_t target_hour;
    uint8_t target_minute;
    building_clock_digit_state_t digits[BUILDING_CLOCK_DIGIT_COUNT];
    building_clock_colon_state_t colon;
    building_clock_date_t date;
    building_clock_preparation_t preparation;
    uint8_t next_site_event;
    building_clock_site_event_t recent_site_events[BUILDING_CLOCK_RECENT_SITE_EVENTS];

    /* Stable roster slots, including temporarily absent workers. Presence
     * determines the active workforce; slots are never compacted on death. */
    uint8_t worker_count;
    building_clock_worker_t workers[BUILDING_CLOCK_MAX_WORKERS];
    building_clock_bottle_throw_t bottle_throws[BUILDING_CLOCK_MAX_WORKERS];
    building_clock_balance_events_t balance_events;
    building_clock_retaliation_t retaliation;
    building_clock_animal_story_t animals;
    building_clock_accident_t accident;
    /* Slots mirror platform IDs; disabled slots do not own equipment. */
    building_clock_upkeep_station_t upkeep[BUILDING_CLOCK_MAX_PLATFORM_SPANS];

    /*
     * Referenced slots are reused only after their status becomes UNUSED.
     * Each used count is the number of non-UNUSED slots, not an array end.
     */
    uint8_t used_job_slot_count;
    building_clock_job_t jobs[BUILDING_CLOCK_MAX_JOBS];
    uint8_t used_temp_structure_slot_count;
    building_clock_temp_structure_t temp_structures[BUILDING_CLOCK_MAX_TEMP_STRUCTURES];

    building_clock_material_inventory_t depot_inventory[BUILDING_CLOCK_MAX_MATERIAL_DEPOTS];
    building_clock_material_inventory_t staging_inventory[BUILDING_CLOCK_MAX_STAGING_AREAS];
    /* Bagged rubble awaits a trolley or the bay's gravity recovery outlet.
     * A sack in a chute is owned there, not also counted in bay stock. */
    uint16_t recovery_sacks[BUILDING_CLOCK_MAX_DEBRIS_BAYS];
    building_clock_recovery_chute_t recovery_chutes[BUILDING_CLOCK_MAX_DEBRIS_BAYS];
    uint8_t used_load_slot_count;
    building_clock_load_t loads[BUILDING_CLOCK_MAX_LOADS];
    uint8_t used_debris_slot_count;
    building_clock_debris_t debris[BUILDING_CLOCK_MAX_DEBRIS_PIECES];
    uint8_t falling_section_count;
    building_clock_falling_section_t falling_sections[BUILDING_CLOCK_MAX_FALLING_SECTIONS];

    /* Machinery arrays mirror immutable world slots and are never compacted. */
    uint8_t cart_count;
    building_clock_cart_t carts[BUILDING_CLOCK_MAX_CARTS];
    uint8_t crane_count;
    building_clock_crane_t cranes[BUILDING_CLOCK_MAX_CRANES];
    uint8_t lift_count;
    building_clock_lift_t lifts[BUILDING_CLOCK_MAX_LIFTS];
    uint8_t hazard_count;
    building_clock_hazard_t hazards[BUILDING_CLOCK_MAX_HAZARDS];
} building_clock_simulation_state_t;

#ifdef __cplusplus
}
#endif
