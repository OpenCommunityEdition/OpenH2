/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/zone.h"
#include "architect/h2alang/h2alang.h"
#include "game/game_globals.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_ai_hint_definitions.cpp"

enum
{
	_user_hint_well_point_jump = 0,
	_user_hint_well_point_climb,
	_user_hint_well_point_hoist,
	k_user_hint_well_point_type_count
};

enum
{
	k_max_object_hint_markers = 32
};

#ifdef TAG_BUILD
#define CLIMB_HINT_COLLISION_FLAGS 0x84000D

enum
{
	_user_hint_bidirectional_bit = 0,
	_user_hint_closed_bit
};

enum
{
	k_max_points_per_flight_hint = 10,
	k_max_flight_hints_per_bsp = 50
};
#endif

#ifdef TAG_BUILD
struct user_hint_jump
{
	short flags;
	short geometry_index;
	short force_jump_height;
	short control_flags;
};

struct user_hint_climb
{
	word flags;
	short geometry_index;
};

struct user_hint_point_v1
{
	real_point3d point;
};

struct user_hint_ray_v1
{
	real_point3d point;
	real_vector3d vector;
};

struct user_hint_line_segment_v1
{
	long flags;
	real_point3d point0;
	real_point3d point1;
};

struct user_hint_parallelogram_v1
{
	long flags;
	real_point3d point0;
	real_point3d point1;
	real_point3d point2;
	real_point3d point3;
};

struct pathfinding_hint_data_v1
{
	short type;
	union
	{
		struct
		{
			long unknown0;
			hint_intersection_data data;
		} intersection;

		struct
		{
			byte unknown0[0x34];
			word destination_sector_index;
		} jump;

		struct
		{
			word sector_index;
			byte unknown2[0x1A];
			short mode;
		} climb;

		long unknown4[21];
	};
	short next_hint;
};
#endif

/* ---------- prototypes */

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);
bool ai_hint_get_vault_height(short height_index, real *min, real *max);
static bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result);
static void render_hoist_hints(long object_index, dword flags, bool active_only);
static void render_vault_hints(long object_index, dword flags, bool active_only);
static void render_mount_hints(long object_index, dword flags, bool active_only);

#ifdef TAG_BUILD
bool create_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_parallelogram *parallelogram, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, short const *jump_height_flags, bool magic_lift, bool report_errors);
static void describe_jump_hint(user_hint_data *user_hints, short hint_index, char *string, long size);
static void describe_climb_hint(user_hint_data *user_hints, short hint_index, char *string, long size);
static void describe_object_hint(long object_index, char *string, long size);
real ai_hint_get_jump_velocity(short height_index);
bool create_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_line_segment *line_segment, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, bool report_errors);
static bool climb_hint_find_wall_normal(real_point3d const *start, real_vector3d const *surface_normal, real_vector3d const *direction, real_vector3d const *vector, real_vector3d *normal, real distance);

/* sector_analysis.cpp and sector_geometry.cpp */
bool sector_is_perch(pathfinding_data *pf_data, firing_position_definition *firing_position, long sector_index);
bool sector_test_ray(pathfinding_data const *pf_data, real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref);

/* sector_environment_objects.cpp */
bool test_environment_object(scenario *scenario, short index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator);
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern enum_definition character_jump_height_enum;
extern char const *character_jump_height_enum_strings[];
extern char const *object_ai_size_enum_strings[];

static bool translate_user_hint_point_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_ray_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_line_segment_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_parallelogram_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

TAG_FLAGS(user_hint_line_segment_flags, 2)
{
	"bidirectional",
	"closed"
};

static tag_field user_hint_point_fields_v1[] =
{
	{ _field_real_point3d, "Point" },
	FIELD_TERMINATOR
};

static tag_field user_hint_point_fields_v2[] =
{
	{ _field_real_point3d, "Point" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set user_hint_point_block_field_sets[] =
{
	TAG_FIELD_SET(user_hint_point_fields_v1, 0, translate_user_hint_point_v1_v2, sizeof(user_hint_point_v1)),
	TAG_FIELD_SET(user_hint_point_fields_v2, 0, NULL, sizeof(struct user_hint_point))
};

static TAG_BLOCK_WITH_FIELD_SETS(user_hint_point_block, "user_hint_point_block", 200, user_hint_point_block_field_sets, NULL, NULL, NULL, NULL);

static tag_field user_hint_ray_fields_v1[] =
{
	{ _field_real_point3d, "Point" },
	{ _field_real_vector3d, "Vector" },
	FIELD_TERMINATOR
};

static tag_field user_hint_ray_fields_v2[] =
{
	{ _field_real_point3d, "Point" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_vector3d, "Vector" },
	FIELD_TERMINATOR
};

static tag_field_set user_hint_ray_block_field_sets[] =
{
	TAG_FIELD_SET(user_hint_ray_fields_v1, 0, translate_user_hint_ray_v1_v2, sizeof(user_hint_ray_v1)),
	TAG_FIELD_SET(user_hint_ray_fields_v2, 0, NULL, sizeof(struct user_hint_ray))
};

static TAG_BLOCK_WITH_FIELD_SETS(user_hint_ray_block, "user_hint_ray_block", 200, user_hint_ray_block_field_sets, NULL, NULL, NULL, NULL);

static tag_field user_hint_line_segment_fields_v1[] =
{
	{ _field_long_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_real_point3d, "Point 0" },
	{ _field_real_point3d, "Point 1" },
	FIELD_TERMINATOR
};

static tag_field user_hint_line_segment_fields_v2[] =
{
	{ _field_long_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_real_point3d, "Point 0" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_point3d, "Point 1" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set user_hint_line_segment_block_field_sets[] =
{
	TAG_FIELD_SET(user_hint_line_segment_fields_v1, 0, translate_user_hint_line_segment_v1_v2, sizeof(user_hint_line_segment_v1)),
	TAG_FIELD_SET(user_hint_line_segment_fields_v2, 0, NULL, sizeof(struct user_hint_line_segment))
};

static TAG_BLOCK_WITH_FIELD_SETS(user_hint_line_segment_block, "user_hint_line_segment_block", 200, user_hint_line_segment_block_field_sets, NULL, NULL, NULL, NULL);

static tag_field user_hint_parallelogram_fields_v1[] =
{
	{ _field_long_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_real_point3d, "Point 0" },
	{ _field_real_point3d, "Point 1" },
	{ _field_real_point3d, "Point 2" },
	{ _field_real_point3d, "Point 3" },
	FIELD_TERMINATOR
};

static tag_field user_hint_parallelogram_fields_v2[] =
{
	{ _field_long_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_real_point3d, "Point 0" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_point3d, "Point 1" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_point3d, "Point 2" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_point3d, "Point 3" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set user_hint_parallelogram_block_field_sets[] =
{
	TAG_FIELD_SET(user_hint_parallelogram_fields_v1, 0, translate_user_hint_parallelogram_v1_v2, sizeof(user_hint_parallelogram_v1)),
	TAG_FIELD_SET(user_hint_parallelogram_fields_v2, 0, NULL, sizeof(struct user_hint_parallelogram))
};

static TAG_BLOCK_WITH_FIELD_SETS(user_hint_parallelogram_block, "user_hint_parallelogram_block", 200, user_hint_parallelogram_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(user_hint_polygon_block, 200, sizeof(struct user_hint_polygon), NULL, NULL, NULL)
{
	{ _field_long_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_block, "Points", &user_hint_point_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(user_hint_well_flags, 1)
{
	"bidirectional"
};

TAG_ENUM(user_hint_well_point_type_enum, 3)
{
	"jump",
	"climb",
	"hoist"
};

TAG_BLOCK(user_hint_well_point_block, 200, sizeof(struct user_hint_well_point), NULL, NULL, NULL)
{
	{ _field_enum, "type", &user_hint_well_point_type_enum },
	FIELD_PAD(2),
	{ _field_real_vector3d, "point" },
	{ _field_short_integer, "reference frame" },
	FIELD_PAD(2),
	{ _field_long_integer, "sector index" },
	{ _field_real_euler_angles2d, "normal" },
	FIELD_TERMINATOR
};

TAG_BLOCK(user_hint_well_block, 200, sizeof(struct user_hint_well), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &user_hint_well_flags },
	{ _field_block, "points", &user_hint_well_point_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(user_hint_flight_point_block, k_max_points_per_flight_hint, sizeof(struct user_hint_flight_point), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "point" },
	FIELD_TERMINATOR
};

TAG_BLOCK(user_hint_flight_block, k_max_flight_hints_per_bsp, sizeof(struct user_flight_hint), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(4),
	{ _field_block, "points", &user_hint_flight_point_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(user_hint_jump_control_flags, 1)
{
	"magic lift"
};

TAG_BLOCK(user_hint_jump_block, 200, sizeof(struct user_hint_jump), NULL, NULL, NULL)
{
	{ _field_word_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_short_block_index, "geometry index*", &user_hint_parallelogram_block },
	{ _field_enum, "force jump height", &character_jump_height_enum },
	{ _field_word_flags, "control flags", &user_hint_jump_control_flags },
	FIELD_TERMINATOR
};

TAG_BLOCK(user_hint_climb_block, 200, sizeof(struct user_hint_climb), NULL, NULL, NULL)
{
	{ _field_word_flags, "Flags", &user_hint_line_segment_flags },
	{ _field_short_block_index, "geometry index*", &user_hint_line_segment_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(user_hint_block, 1, sizeof(struct user_hint_data), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(48),
	{ _field_block, "point geometry", &user_hint_point_block },
	{ _field_block, "ray geometry", &user_hint_ray_block },
	{ _field_block, "line segment geometry", &user_hint_line_segment_block },
	{ _field_block, "parallelogram geometry", &user_hint_parallelogram_block },
	{ _field_block, "polygon geometry", &user_hint_polygon_block },
	FIELD_USELESS_PAD(48),
	{ _field_block, "jump hints", &user_hint_jump_block },
	{ _field_block, "climb hints", &user_hint_climb_block },
	{ _field_block, "well hints", &user_hint_well_block },
	{ _field_block, "flight hints", &user_hint_flight_block },
	FIELD_TERMINATOR
};

TAG_ENUM(pathfinding_hints_hint_type_enum, k_hint_type_count)
{
	"intersection link",
	"jump link",
	"climb link",
	"vault link",
	"mount link",
	"hoist link",
	"wall jump link",
	"breakable floor"
};

static tag_field hints_v1[] =
{
	{ _field_enum, "hint type", &pathfinding_hints_hint_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(84),
	{ _field_short_integer, "Next hint index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field hints_v2[] =
{
	{ _field_enum, "hint type", &pathfinding_hints_hint_type_enum },
	{ _field_short_integer, "Next hint index" },
	{ _field_short_integer, "hint data 0*" },
	{ _field_short_integer, "hint data 1*" },
	{ _field_short_integer, "hint data 2*" },
	{ _field_short_integer, "hint data 3*" },
	{ _field_short_integer, "hint data 4*" },
	{ _field_short_integer, "hint data 5*" },
	{ _field_short_integer, "hint data 6*" },
	{ _field_short_integer, "hint data 7*" },
	FIELD_TERMINATOR
};

static tag_field_set pathfinding_hints_block_field_sets[] =
{
	TAG_FIELD_SET(hints_v1, 0, translate_pathfinding_hint_v1, sizeof(pathfinding_hint_data_v1)),
	TAG_FIELD_SET(hints_v2, 0, translate_pathfinding_hint_v2, sizeof(pathfinding_hint_data)),
	TAG_FIELD_SET(hints_v2, 0, translate_pathfinding_hint_v3, sizeof(pathfinding_hint_data)),
	TAG_FIELD_SET(hints_v2, 0, NULL, sizeof(struct pathfinding_hint_data))
};

TAG_BLOCK_WITH_FIELD_SETS(pathfinding_hints_block, "pathfinding_hints_block", SHORT_MAX, pathfinding_hints_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(special_movement_flags, 7)
{
	"jump",
	"climb",
	"vault",
	"mount",
	"hoist",
	"wall jump",
	"n/a"
};

GLOBAL_TAG_BLOCK(special_movement_block, 1, sizeof(struct special_movement_definition), NULL, NULL, NULL)
{
	{ _field_long_flags, "Special movement 1", &special_movement_flags },
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

char const *g_jump_height_names[k_jump_height_count] =
{
	"down",
	"step",
	"crouch",
	"stand",
	"storey",
	"tower"
};

char const *g_hoist_height_names[k_jump_height_count] =
{
	"step",
	"crouch",
	"stand",
	NULL,
	NULL,
	NULL
};

/* ---------- code */

#ifdef TAG_BUILD

static bool translate_user_hint_point_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(user_hint_point_v1))
	{
		match_assert(THIS_FILE, 139, 0);

		return false;
	}

	user_hint_point_v1 *old_hint = (user_hint_point_v1 *)old_elements;
	user_hint_point *new_hint = (user_hint_point *)new_elements;

	new_hint->point.point = old_hint->point;
	new_hint->point.reference_frame = NONE;

	return true;
}

static bool translate_user_hint_ray_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(user_hint_ray_v1))
	{
		match_assert(THIS_FILE, 193, 0);

		return false;
	}

	user_hint_ray_v1 *old_hint = (user_hint_ray_v1 *)old_elements;
	user_hint_ray *new_hint = (user_hint_ray *)new_elements;

	new_hint->point.point = old_hint->point;
	new_hint->point.reference_frame = NONE;
	new_hint->vector = old_hint->vector;

	return true;
}

static bool translate_user_hint_line_segment_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(user_hint_line_segment_v1))
	{
		match_assert(THIS_FILE, 253, 0);

		return false;
	}

	user_hint_line_segment_v1 *old_hint = (user_hint_line_segment_v1 *)old_elements;
	user_hint_line_segment *new_hint = (user_hint_line_segment *)new_elements;

	new_hint->flags = old_hint->flags;
	new_hint->point0.point = old_hint->point0;
	new_hint->point0.reference_frame = NONE;
	new_hint->point1.point = old_hint->point1;
	new_hint->point1.reference_frame = NONE;

	return true;
}

static bool translate_user_hint_parallelogram_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(user_hint_parallelogram_v1))
	{
		match_assert(THIS_FILE, 323, 0);

		return false;
	}

	user_hint_parallelogram_v1 *old_hint = (user_hint_parallelogram_v1 *)old_elements;
	user_hint_parallelogram *new_hint = (user_hint_parallelogram *)new_elements;

	new_hint->flags = old_hint->flags;
	new_hint->point0.point = old_hint->point0;
	new_hint->point0.reference_frame = NONE;
	new_hint->point1.point = old_hint->point1;
	new_hint->point1.reference_frame = NONE;
	new_hint->point2.point = old_hint->point2;
	new_hint->point2.reference_frame = NONE;
	new_hint->point3.point = old_hint->point3;
	new_hint->point3.reference_frame = NONE;

	return true;
}

static bool translate_pathfinding_hint_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(pathfinding_hint_data_v1))
	{
		match_assert(THIS_FILE, 569, 0);

		return false;
	}

	pathfinding_hint_data_v1 *old_hint = (pathfinding_hint_data_v1 *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	new_hint->type = old_hint->type;
	new_hint->next_hint = old_hint->next_hint;

	switch (new_hint->type)
	{
	case _hint_type_intersection:
		new_hint->intersection.link_index = old_hint->intersection.data.link_index;
		new_hint->intersection.environment_link_index = old_hint->intersection.data.environment_link_index;
		new_hint->intersection.adjacent_object_links[0] = old_hint->intersection.data.adjacent_object_links[0];
		new_hint->intersection.adjacent_object_links[1] = old_hint->intersection.data.adjacent_object_links[1];
		break;
	case _hint_type_jump:
		new_hint->jump.point_index0 = 0;
		new_hint->jump.point_index1 = 1;
		new_hint->jump.point_index2 = 2;
		new_hint->jump.point_index3 = 3;
		new_hint->jump.flags = 0;
		new_hint->jump.destination_sector_index = old_hint->jump.destination_sector_index;
		new_hint->jump.reference_frame0 = NONE;
		new_hint->jump.reference_frame1 = NONE;
		break;
	case _hint_type_climb:
		new_hint->climb.sector_index = old_hint->climb.sector_index;
		new_hint->climb.point_index = 0;
		new_hint->climb.normal_index = 1;
		new_hint->climb.mode = old_hint->climb.mode;
		new_hint->climb.unknown8 = 0;
		break;
	}

	return true;
}

static bool translate_pathfinding_hint_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 1 || old_element_size != sizeof(pathfinding_hint_data))
	{
		match_assert(THIS_FILE, 624, 0);

		return false;
	}

	pathfinding_hint_data *old_hint = (pathfinding_hint_data *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	*new_hint = *old_hint;

	switch (new_hint->type)
	{
	case _hint_type_jump:
		new_hint->jump.reference_frame0 = NONE;
		new_hint->jump.reference_frame1 = NONE;
		new_hint->jump.flags = 0;
		break;
	case _hint_type_climb:
		new_hint->climb.unknown8 = 0;
		break;
	}

	return true;
}

static bool translate_pathfinding_hint_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 2 || old_element_size != sizeof(pathfinding_hint_data))
	{
		match_assert(THIS_FILE, 662, 0);

		return false;
	}

	pathfinding_hint_data *old_hint = (pathfinding_hint_data *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	*new_hint = *old_hint;

	switch (new_hint->type)
	{
	case _hint_type_jump:
		new_hint->jump.flags = 0;
		break;
	case _hint_type_climb:
		new_hint->climb.unknown8 = 0;
		break;
	}

	return true;
}

void create_user_jump_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
	char description[1024];
	user_hint_jump *jump;
	user_hint_parallelogram *parallelogram;
	long parallelogram_index;
	bool force_jump_height = false;
	short flags = 0;

	describe_jump_hint(hint_data, hint_index, description, sizeof(description));
	jump = TAG_BLOCK_GET_ELEMENT(&hint_data->jump_hints, hint_index, user_hint_jump);
	parallelogram_index = jump->geometry_index;

	if (parallelogram_index != NONE)
	{
		parallelogram = TAG_BLOCK_GET_ELEMENT(&hint_data->parallelogram_geometry, parallelogram_index, user_hint_parallelogram);

		match_assert(THIS_FILE, 852, (parallelogram_index >= 0) && (parallelogram_index < hint_data->parallelogram_geometry.count));

		if (jump->force_jump_height > 0)
		{
			/* this height and all above it */
			force_jump_height = true;
			flags = (((FLAG(k_jump_height_count - (jump->force_jump_height - 1)) - 1) << 1) | 1) << (jump->force_jump_height - 1);
		}

		if (!create_jump_hints(pf_data, bsp, parallelogram, description, global_up3d, global_up3d, force_jump_height ? &flags : NULL, TEST_BIT(jump->control_flags, _jump_control_magic_lift_bit), true))
		{
			error(_error_category_design, _error_silent, c_string_resource(2161).c_str(), c_string_converter(description).get_wide());
		}
		else if (TEST_BIT(jump->flags, _user_hint_bidirectional_bit))
		{
			user_hint_parallelogram reverse_parallelogram;

			reverse_parallelogram.flags = parallelogram->flags;
			reverse_parallelogram.point0 = parallelogram->point2;
			reverse_parallelogram.point1 = parallelogram->point3;
			reverse_parallelogram.point2 = parallelogram->point0;
			reverse_parallelogram.point3 = parallelogram->point1;

			if (!create_jump_hints(pf_data, bsp, &reverse_parallelogram, description, global_up3d, global_up3d, force_jump_height ? &flags : NULL, TEST_BIT(jump->control_flags, _jump_control_magic_lift_bit), true))
			{
				error(_error_category_design, _error_silent, c_string_resource(2162).c_str(), c_string_converter(description).get_wide());
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, c_string_resource(2163).c_str(), c_string_converter(description).get_wide());
	}
}

static void describe_jump_hint(user_hint_data *user_hints, short hint_index, char *string, long size)
{
	user_hint_jump *hint = TAG_BLOCK_GET_ELEMENT(&user_hints->jump_hints, hint_index, user_hint_jump);

	if (hint->geometry_index >= 0 && hint->geometry_index < user_hints->parallelogram_geometry.count)
	{
		user_hint_parallelogram *geometry = TAG_BLOCK_GET_ELEMENT(&user_hints->parallelogram_geometry, hint->geometry_index, user_hint_parallelogram);

		csnzprintf(string, size, "jump-hint #%d (%f %f %f, frame #%d)", hint_index, geometry->point0.point.x, geometry->point0.point.y, geometry->point0.point.z, geometry->point0.reference_frame);
	}
	else
	{
		csnzprintf(string, size, "jump-hint #%d (invalid geometry)", hint_index);
	}
}

void create_object_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, long object_index)
{
	char description[1024];
	object_marker marker;
	short marker_index = 1;
	short maximum_marker_index = 10;

	describe_object_hint(object_index, description, sizeof(description));

	/* the markers may have gaps, but not of more than 10 */
	while (marker_index <= maximum_marker_index)
	{
		user_hint_parallelogram parallelogram;
		char namebuf[50];

		if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_jump_%.2da", marker_index)), &marker, 1) > 0)
		{
			maximum_marker_index = marker_index + 10;

			if (dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
			{
				parallelogram.point0.point = marker.matrix.position;
				parallelogram.point0.reference_frame = NONE;
				point_from_line3d(&marker.matrix.position, &marker.matrix.up, marker.radius, &parallelogram.point1.point);
				parallelogram.point1.reference_frame = NONE;

				if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_jump_%.2db", marker_index)), &marker, 1) > 0
					&& dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
				{
					parallelogram.point2.point = marker.matrix.position;
					parallelogram.point2.reference_frame = NONE;
					point_from_line3d(&marker.matrix.position, &marker.matrix.up, marker.radius, &parallelogram.point3.point);
					parallelogram.point3.reference_frame = NONE;

					if (create_jump_hints(pf_data, bsp, &parallelogram, description, global_up3d, global_up3d, NULL, false, false))
					{
						user_hint_parallelogram reverse;

						reverse.point0 = parallelogram.point2;
						reverse.point1 = parallelogram.point3;
						reverse.point2 = parallelogram.point0;
						reverse.point3 = parallelogram.point1;
						create_jump_hints(pf_data, bsp, &reverse, description, global_up3d, global_up3d, NULL, false, false);
					}
				}
			}
		}

		marker_index++;
	}
}

static void describe_object_hint(long object_index, char *string, long size)
{
	real_point3d origin;

	object_get_origin(object_index, &origin);
	csnzprintf(string, size, "object '%s' (%f %f %f)", object_describe(object_index), origin.x, origin.y, origin.z);
}

/* the names of the empty functions follow the order of 2004; of this one and ai_create_user_hints they are guesses */
void mark_aligned_firing_point_sectors(pathfinding_data *pf_data, collision_bsp *bsp)
{
}

short jump_hint_get_height_flags(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3)
{
	bool success = false;
	short flags = 0;

	for (short height_index = 0; height_index < k_jump_height_count; height_index++)
	{
		/* who can jump that far can do it with the greater heights, too */
		if (!success)
		{
			success = ai_hint_test_jump(point0, point1, point2, point3, height_index);
		}
		if (success)
		{
			flags |= FLAG(height_index);
		}
	}

	return flags;
}

bool create_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_parallelogram *parallelogram, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, short const *jump_height_flags, bool magic_lift, bool report_errors)
{
	return true;
}

void create_user_climb_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
	char description[1024];
	user_hint_climb *climb;

	describe_climb_hint(hint_data, hint_index, description, sizeof(description));
	climb = TAG_BLOCK_GET_ELEMENT(&hint_data->climb_hints, hint_index, user_hint_climb);

	if (climb->geometry_index != NONE)
	{
		match_assert(THIS_FILE, 1516, (climb->geometry_index >= 0) && (climb->geometry_index < hint_data->line_segment_geometry.count));

		user_hint_line_segment *line_segment = TAG_BLOCK_GET_ELEMENT(&hint_data->line_segment_geometry, climb->geometry_index, user_hint_line_segment);

		if (!create_climb_hints(pf_data, bsp, line_segment, description, global_up3d, global_up3d, true))
		{
			error(_error_category_design, _error_silent, c_string_resource(2168).c_str(), hint_index);
		}
	}
}

static void describe_climb_hint(user_hint_data *user_hints, short hint_index, char *string, long size)
{
	user_hint_climb *hint = TAG_BLOCK_GET_ELEMENT(&user_hints->climb_hints, hint_index, user_hint_climb);

	if (hint->geometry_index >= 0 && hint->geometry_index < user_hints->line_segment_geometry.count)
	{
		user_hint_line_segment *geometry = TAG_BLOCK_GET_ELEMENT(&user_hints->line_segment_geometry, hint->geometry_index, user_hint_line_segment);

		csnzprintf(string, size, "climb-hint #%d (%f %f %f, frame #%d)", hint_index, geometry->point0.point.x, geometry->point0.point.y, geometry->point0.point.z, geometry->point0.reference_frame);
	}
	else
	{
		csnzprintf(string, size, "climb-hint #%d (invalid geometry)", hint_index);
	}
}

void create_object_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, long object_index)
{
	char description[1024];
	object_marker marker;
	short marker_index = 1;
	short maximum_marker_index = 10;

	describe_object_hint(object_index, description, sizeof(description));

	/* the markers may have gaps, but not of more than 10 */
	while (marker_index <= maximum_marker_index)
	{
		user_hint_line_segment line_segment;
		char namebuf[50];

		if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_climb_%.2da", marker_index)), &marker, 1) > 0)
		{
			maximum_marker_index = marker_index + 10;

			if (dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
			{
				line_segment.point0.point = marker.matrix.position;
				line_segment.point0.reference_frame = NONE;

				if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_climb_%.2db", marker_index)), &marker, 1) > 0
					&& dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
				{
					line_segment.point1.point = marker.matrix.position;
					line_segment.point1.reference_frame = NONE;
					create_climb_hints(pf_data, bsp, &line_segment, description, global_up3d, global_up3d, false);
				}
			}
		}

		marker_index++;
	}
}

bool create_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_line_segment *line_segment, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, bool report_errors)
{
	return true;
}

void user_hint_well_classify_point(user_hint_well *well, short point_index)
{
}

void create_user_well_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
}

void ai_create_user_hints(void)
{
}

bool ai_hint_test_jump(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3, short jump_height)
{
	real_vector3d aim_vector;
	real jump_velocity;
	bool result = true;

	jump_velocity = ai_hint_get_jump_velocity(jump_height);
	if (point0->z > point2->z || (point1 && point3 && point1->z > point3->z))
	{
		real max_jump_down_height = ai_hint_get_max_jump_down_height(jump_height);
		real height = point0->z - point2->z;
		if (point1 && point3)
		{
			height = MAX(height, point1->z - point3->z);
		}
		result = max_jump_down_height == 0.0f || height < max_jump_down_height;
	}
	if (result)
	{
		result = projectile_aim_ballistic(jump_velocity, 1.0f, point0, point2, NULL, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, NULL, NULL);
		if (result && point1 && point3)
		{
			result = projectile_aim_ballistic(jump_velocity, 1.0f, point1, point3, NULL, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, NULL, NULL);
		}
	}
	return result;
}

real ai_hint_get_jump_velocity(short height_index)
{
	real result = 0.0f;

	return result;
}

real ai_hint_get_max_jump_down_height(short height_index)
{
	real result = 0.0f;

	return result;
}

bool ai_hint_get_hoist_height(short height_index, real *min, real *max)
{
	return true;
}

bool ai_hint_hoist_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement)
{
	bool result = false;
	real min;
	real max;
	long hoist_flags = (movement->hint_type_flags & (FLAG(_movement_hint_hoist_crouch_bit) | FLAG(_movement_hint_hoist_stand_bit))) >> _movement_hint_hoist_step_bit;
	for (short height_index = 0; height_index < k_climb_hint_hoist_count; height_index++)
	{
		if (TEST_BIT(hoist_flags, height_index) && ai_hint_get_hoist_height(height_index, &min, &max))
		{
			real deltaz = target->z - source->z;
			result = deltaz >= min && deltaz <= max;
			if (result)
			{
				break;
			}
		}
	}
	return result;
}

bool ai_hint_get_vault_height(short height_index, real *min, real *max)
{
	return true;
}

bool ai_hint_vault_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement)
{
	bool result = false;
	long vault_flags = movement->hint_type_flags & (FLAG(_movement_hint_vault_step_bit) | FLAG(_movement_hint_vault_crouch_bit));
	for (short height_index = 0; height_index < k_vault_height_count; height_index++)
	{
		real min;
		real max;
		if (TEST_BIT(vault_flags, height_index) && ai_hint_get_vault_height(height_index, &min, &max))
		{
			real deltaz = target->z - source->z;
			result = deltaz >= min && deltaz <= max;
			if (result)
			{
				break;
			}
		}
	}
	return result;
}

bool user_hint_get_maneuver_point(long actor_index, path_state *state, pathfinding_data const *pf_data, long hint_index, ai_point3d const *origin, long sector_index, ai_point3d *entry_point_reference, long *entry_sector_reference, ai_point3d *exit_point_reference, long *exit_sector_reference)
{
	bool result = false;
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
	match_assert(THIS_FILE, 2467, entry_sector_reference && entry_point_reference);
	switch (hint->type)
	{
	case _hint_type_jump:
	case _hint_type_wall_jump:
		{
			bool success = false;
			if (origin && hint->jump.point_index0 != NONE && hint->jump.point_index1 != NONE && hint->jump.point_index2 != NONE && hint->jump.point_index3 != NONE)
			{
				real_vector3d rail0;
				real_vector3d rail1;
				real rail_length0;
				real rail_length1;
				real_point3d *point0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
				real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index1, sector_vertex)->point;
				real_point3d *point2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
				real_point3d *point3 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index3, sector_vertex)->point;

				vector_from_points3d(point0, point1, &rail0);
				rail_length0 = normalize3d(&rail0);
				if (rail_length0 > 0.0f)
				{
					vector_from_points3d(point2, point3, &rail1);
					rail_length1 = normalize3d(&rail1);
					if (rail_length1 > 0.0f)
					{
						real d0 = dot_product3d(&rail0, (real_vector3d const *)point0);
						real t = (dot_product3d((real_vector3d const *)&origin->point, &rail0) - d0) / rail_length0;
						if (rail_length0 > 2.0f * state->input.pathfinding_radius)
						{
							real ratio = state->input.pathfinding_radius / rail_length0;
							t = PIN(t, ratio, 1.0f - ratio);
						}
						else
						{
							t = 0.5f;
						}
						point_from_line3d(point0, &rail0, t * rail_length0, &entry_point_reference->point);
						point_from_line3d(point2, &rail1, t * rail_length1, &exit_point_reference->point);
						entry_point_reference->reference_frame = origin->reference_frame;
						exit_point_reference->reference_frame = hint->jump.reference_frame1;
						*entry_sector_reference = sector_index;
						*exit_sector_reference = hint->jump.destination_sector_index;
						success = true;
					}
				}
				if (!success)
				{
					entry_point_reference->point = *point0;
					entry_point_reference->reference_frame = origin->reference_frame;
					*entry_sector_reference = sector_index;
					exit_point_reference->point = *point2;
					exit_point_reference->reference_frame = hint->jump.reference_frame1;
					*exit_sector_reference = hint->jump.destination_sector_index;
				}
				result = true;
			}
		}
		break;
	case _hint_type_hoist:
		{
			bool success = false;
			real_point3d *anchor = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->hoist.point_index1, sector_vertex)->point;
			real_vector3d alignment = *(real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->hoist.normal_index, sector_vertex)->point;
			scale_vector3d(&alignment, -1.0f, &alignment);
			if (actor_index != NONE && ai_hint_find_root_entry_point(actor_index, _string_id_hoist, _string_id_enter, anchor, &alignment, NULL, entry_point_reference, NULL, entry_sector_reference))
			{
				exit_point_reference->point = *anchor;
				exit_point_reference->reference_frame = origin->reference_frame;
				*exit_sector_reference = hint->hoist.sector_index;
				success = true;
			}
			if (!success)
			{
				*entry_point_reference = *origin;
				*entry_sector_reference = sector_index;
				exit_point_reference->point = *anchor;
				exit_point_reference->reference_frame = origin->reference_frame;
				*exit_sector_reference = hint->hoist.sector_index;
			}
			result = true;
		}
		break;
	default:
		break;
	}
	return result;
}

bool ai_hint_marker_valid(object_marker *marker)
{
	bool result = false;
	if (dot_product3d(&marker->matrix.forward, global_up3d) > 0.95f)
	{
		result = true;
	}
	return result;
}

short ai_hint_get_vault_markers(long object_index, object_marker *markers, short max_vault_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_vault_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_vault_step, &markers[current_index], max_vault_hints - current_index);
	}
	if (current_index < max_vault_hints && TEST_BIT(movement_flags, _movement_hint_vault_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_vault_crouch, &markers[current_index], max_vault_hints - current_index);
	}
	return current_index;
}

bool ai_hint_find_vault_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	if (movement_properties)
	{
		object_marker markers[k_max_object_hint_markers];
		short num_markers = 0;
		short best_marker_index = NONE;
		real best_score = k_real_max;
		real_point3d best_point;

		match_assert(THIS_FILE, 2684, marker_ref);
		num_markers = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real_point3d temp_point;
				real_vector3d temp_point_to_actor;
				real temp_dot;
				real temp_distance;
				real temp_score;

				ai_hint_find_closest_point(&markers[marker_index], &actor->input.position.body_position, radius, &temp_point);
				vector_from_points3d(&temp_point, &actor->input.position.body_position, &temp_point_to_actor);
				temp_distance = normalize3d(&temp_point_to_actor);
				temp_dot = fabs(dot_product3d(&temp_point_to_actor, &markers[marker_index].matrix.left));
				temp_score = temp_distance * (3.0f / (1.0f + 2.0f * temp_dot));
				if (temp_score < best_score)
				{
					best_score = temp_score;
					best_marker_index = marker_index;
					best_point = temp_point;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				*point_ref = best_point;
			}
			result = true;
		}
	}
	return result;
}

short ai_hint_get_mount_markers(long object_index, object_marker *markers, short max_mount_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_mount_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_mount_step, &markers[current_index], max_mount_hints - current_index);
	}
	if (current_index < max_mount_hints)
	{
		if (TEST_BIT(movement_flags, _movement_hint_mount_crouch_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_crouch, &markers[current_index], max_mount_hints - current_index);
		}
		if (current_index < max_mount_hints && TEST_BIT(movement_flags, _movement_hint_mount_stand_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_stand, &markers[current_index], max_mount_hints - current_index);
		}
	}
	return current_index;
}

bool ai_hint_find_mount_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	match_assert(THIS_FILE, 2778, marker_ref);
	if (movement_properties)
	{
		object_marker markers[k_max_object_hint_markers];
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;

		num_markers = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real temp_distance_sq = distance_squared3d(&markers[marker_index].matrix.position, &actor->input.position.body_position);
				if (temp_distance_sq < best_distance_sq)
				{
					best_distance_sq = temp_distance_sq;
					best_marker_index = marker_index;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				if (!ai_hint_find_closest_point(marker_ref, &actor->input.position.body_position, radius, point_ref))
				{
					*point_ref = marker_ref->matrix.position;
				}
			}
			result = true;
		}
	}
	return result;
}

short ai_hint_get_hoist_markers(long object_index, object_marker *markers, short max_hoist_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_hoist_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_crouch, &markers[current_index], max_hoist_hints - current_index);
	}
	if (current_index < max_hoist_hints && TEST_BIT(movement_flags, _movement_hint_hoist_stand_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_stand, &markers[current_index], max_hoist_hints - current_index);
	}
	return current_index;
}

bool ai_hint_find_hoist_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	match_assert(THIS_FILE, 2863, marker_ref);
	if (movement_properties)
	{
		object_marker markers[k_max_object_hint_markers];
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;

		num_markers = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real_vector3d height_vector;
				scale_vector3d(&markers[marker_index].matrix.up, markers[marker_index].radius, &height_vector);
				real temp_distance_sq = point_to_line_distance_squared3d(&actor->input.position.body_position, &markers[marker_index].matrix.position, &height_vector);
				if (temp_distance_sq < best_distance_sq)
				{
					best_distance_sq = temp_distance_sq;
					best_marker_index = marker_index;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				if (!ai_hint_find_closest_point(marker_ref, &actor->input.position.body_position, radius, point_ref))
				{
					*point_ref = marker_ref->matrix.position;
				}
			}
			result = true;
		}
	}
	return result;
}

static bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result)
{
	if (marker->radius > 0.0f)
	{
		real_vector3d v;
		vector_from_points3d(&marker->matrix.position, point, &v);
		real t = dot_product3d(&v, &marker->matrix.up);
		t = CLAMP(t, 0.0f, marker->radius);
		if (marker->radius > 2.0f * radius)
		{
			t = CLAMP(t, radius, marker->radius - radius);
		}
		else
		{
			t = CLAMP(t, 0.0f, marker->radius);
		}
		point_from_line3d(&marker->matrix.position, &marker->matrix.up, t, result);
	}
	else
	{
		*result = marker->matrix.position;
	}
	return true;
}

bool ai_hint_find_pill_entry_point(long actor_index, string_id mode_name, string_id state_name, string_id exiting_mode_name, string_id exiting_state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	return true;
}

bool ai_hint_find_root_entry_point(long actor_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	return true;
}

void render_arrow(real_point3d *point, real_vector3d *vector, real length, real_argb_color const *color)
{
	real_point3d center;
	for (short c = 1; c < 4; c++)
	{
		point_from_line3d(point, vector, length - (c * length) / 20.0f, &center);
		render_debug_sphere(true, &center, c * length / 40.0f, color);
	}
	render_debug_vector(true, point, vector, length, color);
}

void render_arrow(real_point3d *point0, real_point3d *point1, real_argb_color const *color)
{
	real_vector3d vector;
	vector_from_points3d(point0, point1, &vector);
	real length = normalize3d(&vector);
	render_arrow(point0, &vector, length, color);
}

void user_hint_render_point(user_hint_point *point)
{
}

void user_hint_render_ray(user_hint_ray *ray)
{
}

void user_hint_render_line_segment(user_hint_line_segment *line_segment)
{
}

void user_hint_render_parallelogram(user_hint_parallelogram *parallelogram)
{
}

void user_hint_render_polygon(user_hint_polygon *polygon)
{
}

void render_well_hint(user_hint_well *well)
{
}

void render_well_hints(pathfinding_data *pf_data)
{
	if (pf_data->user_hints.count > 0)
	{
		user_hint_data *user = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		for (short well_index = 0; well_index < user->well_hints.count; well_index++)
		{
			user_hint_well *well = TAG_BLOCK_GET_ELEMENT(&user->well_hints, well_index, user_hint_well);
			render_well_hint(well);
		}
	}
}

void render_flight_hint(user_flight_hint *flight_hint)
{
	for (short point_index = 0; point_index < flight_hint->points.count; point_index++)
	{
		real_point3d *flight_point0 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index, user_hint_flight_point)->point;
		if (point_index < flight_hint->points.count - 1)
		{
			real_point3d *flight_point1 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index + 1, user_hint_flight_point)->point;
			render_debug_line(true, flight_point0, flight_point1, global_real_argb_yellow);
		}
		render_debug_point(true, flight_point0, 0.1f, global_real_argb_yellow);
	}
}

void render_flight_hints(void)
{
}

void ai_render_user_hints(void)
{
}

void render_jump_hint(pathfinding_data *pf_data, long hint_index)
{
}

void render_climb_hint(pathfinding_data *pf_data, long hint_index)
{
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
	hint_climb_data *climb = &hint->climb;
	if (climb->point_index != NONE)
	{
		real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, climb->point_index, sector_vertex)->point;
		render_debug_sphere(true, point, 0.06f, global_real_argb_blue);
		switch (climb->mode)
		{
		case _climb_hint_mode_in:
			render_debug_string_at_point(point, "climb (in)", global_real_argb_blue);
			break;
		case _climb_hint_mode_default:
			render_debug_string_at_point(point, "climb (defaul)", global_real_argb_blue);
			break;
		case _climb_hint_mode_out:
			render_debug_string_at_point(point, "climb (out)", global_real_argb_blue);
			break;
		case _climb_hint_mode_perch:
			render_debug_string_at_point(point, "climb (perch)", global_real_argb_blue);
			break;
		default:
			break;
		}
	}
}

void render_hoist_hint(pathfinding_data *pf_data, long hint_index)
{
}

void ai_render_hints(void)
{
}

void ai_render_object_hints(bool active_only)
{
	s_object_iterator iterator;
	object_datum *object;
	dword flags = UNSIGNED_SHORT_MAX;

	object_iterator_begin(&iterator, _object_mask_unit | _object_mask_crate, 0);
	while ((object = object_iterator_next(&iterator)) != NULL)
	{
		render_hoist_hints(iterator.index, flags, active_only);
		render_vault_hints(iterator.index, flags, active_only);
		render_mount_hints(iterator.index, flags, active_only);
	}
}

static void render_hoist_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_hoists = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short hoist_index = 0; hoist_index < num_hoists; hoist_index++)
	{
		object_marker *current = &markers[hoist_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_blue);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "H", global_real_argb_blue);
		}
	}
}

static void render_vault_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_vaults = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short vault_index = 0; vault_index < num_vaults; vault_index++)
	{
		object_marker *current = &markers[vault_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_green);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "V", global_real_argb_green);
		}
	}
}

static void render_mount_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_mounts = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short mount_index = 0; mount_index < num_mounts; mount_index++)
	{
		object_marker *current = &markers[mount_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_orange);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "M", global_real_argb_orange);
		}
	}
}

void ai_render_object_properties(void)
{
}

void debug_hints_movement(long actor_index)
{
}

#endif // TAG_BUILD
