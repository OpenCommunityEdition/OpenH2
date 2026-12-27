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

#define THIS_FILE "..\\ai\\ai_hint_definitions.cpp"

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
	word flags;
	short geometry_index;
	short force_jump_height;
	word control_flags;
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
static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix);
static void render_hoist_hints(long object_index, dword flags, bool active_only);
static void render_vault_hints(long object_index, dword flags, bool active_only);
static void render_mount_hints(long object_index, dword flags, bool active_only);

#ifdef TAG_BUILD
bool create_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_parallelogram *parallelogram, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, unsigned long const *jump_height_flags, bool magic_lift, bool report_errors);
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
	user_hint_point_v1 *old_hint = (user_hint_point_v1 *)old_elements;
	user_hint_point *new_hint = (user_hint_point *)new_elements;

	if (version == 0 && old_element_size == sizeof(user_hint_point_v1))
	{
		new_hint->point.point = old_hint->point;
		new_hint->point.reference_frame = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 132, 0);
		return false;
	}

	return true;
}

static bool translate_user_hint_ray_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	user_hint_ray_v1 *old_hint = (user_hint_ray_v1 *)old_elements;
	user_hint_ray *new_hint = (user_hint_ray *)new_elements;

	if (version == 0 && old_element_size == sizeof(user_hint_ray_v1))
	{
		new_hint->point.point = old_hint->point;
		new_hint->point.reference_frame = NONE;
		new_hint->vector = old_hint->vector;
	}
	else
	{
		match_assert(THIS_FILE, 186, 0);
		return false;
	}

	return true;
}

static bool translate_user_hint_line_segment_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	user_hint_line_segment_v1 *old_hint = (user_hint_line_segment_v1 *)old_elements;
	user_hint_line_segment *new_hint = (user_hint_line_segment *)new_elements;

	if (version == 0 && old_element_size == sizeof(user_hint_line_segment_v1))
	{
		new_hint->flags = old_hint->flags;
		new_hint->point0.point = old_hint->point0;
		new_hint->point0.reference_frame = NONE;
		new_hint->point1.point = old_hint->point1;
		new_hint->point1.reference_frame = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 246, 0);
		return false;
	}

	return true;
}

static bool translate_user_hint_parallelogram_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	user_hint_parallelogram_v1 *old_hint = (user_hint_parallelogram_v1 *)old_elements;
	user_hint_parallelogram *new_hint = (user_hint_parallelogram *)new_elements;

	if (version == 0 && old_element_size == sizeof(user_hint_parallelogram_v1))
	{
		new_hint->flags = old_hint->flags;
		new_hint->point0.point = old_hint->point0;
		new_hint->point0.reference_frame = NONE;
		new_hint->point1.point = old_hint->point1;
		new_hint->point1.reference_frame = NONE;
		new_hint->point2.point = old_hint->point2;
		new_hint->point2.reference_frame = NONE;
		new_hint->point3.point = old_hint->point3;
		new_hint->point3.reference_frame = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 316, 0);
		return false;
	}

	return true;
}

static bool translate_pathfinding_hint_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	pathfinding_hint_data_v1 *old_hint = (pathfinding_hint_data_v1 *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	if (version == 0 && old_element_size == sizeof(pathfinding_hint_data_v1))
	{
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
			new_hint->jump.flags = 0;
			new_hint->jump.point_index1 = 1;
			new_hint->jump.point_index2 = 2;
			new_hint->jump.point_index3 = 3;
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
	}
	else
	{
		match_assert(THIS_FILE, 562, 0);
		return false;
	}

	return true;
}

static bool translate_pathfinding_hint_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	pathfinding_hint_data *old_hint = (pathfinding_hint_data *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	if (version == 1 && old_element_size == sizeof(pathfinding_hint_data))
	{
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
	}
	else
	{
		match_assert(THIS_FILE, 617, 0);
		return false;
	}

	return true;
}

static bool translate_pathfinding_hint_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	pathfinding_hint_data *old_hint = (pathfinding_hint_data *)old_elements;
	pathfinding_hint_data *new_hint = (pathfinding_hint_data *)new_elements;

	if (version == 2 && old_element_size == sizeof(pathfinding_hint_data))
	{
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
	}
	else
	{
		match_assert(THIS_FILE, 655, 0);
		return false;
	}

	return true;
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

static void describe_well_hint(user_hint_data *user_hints, short hint_index, char *string, long size)
{
	user_hint_well *well = TAG_BLOCK_GET_ELEMENT(&user_hints->well_hints, hint_index, user_hint_well);

	if (well->points.count > 0)
	{
		user_hint_well_point *point = TAG_BLOCK_GET_ELEMENT(&well->points, 0, user_hint_well_point);

		csnzprintf(string, size, "well-hint #%d (%f %f %f, frame #%d)", hint_index, point->position.point.x, point->position.point.y, point->position.point.z, point->position.reference_frame);
	}
	else
	{
		csnzprintf(string, size, "well-hint #%d (no points)", hint_index);
	}
}

static void describe_object_hint(long object_index, char *string, long size)
{
	real_point3d origin;

	object_get_origin(object_index, &origin);
	csnzprintf(string, size, "object '%s' (%f %f %f)", object_describe(object_index), origin.x, origin.y, origin.z);
}

/* whether an actor climbs or jumps to this point */
void user_hint_well_classify_point(user_hint_well *well, short point_index)
{
	user_hint_well_point *point = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);
	user_hint_well_point *previous_point = NULL;
	real_vector3d previous_normal;
	real_vector3d normal;

	{
		real_vector3d local_normal;

		vector3d_from_euler_angles2d(&local_normal, &point->normal);
		if (!ai_reference_frame_transform_vector(point->position.reference_frame, &local_normal, &normal))
		{
			normal = local_normal;
		}
	}

	if (point_index > 0)
	{
		real_vector3d previous_local_normal;

		previous_point = TAG_BLOCK_GET_ELEMENT(&well->points, point_index - 1, user_hint_well_point);
		vector3d_from_euler_angles2d(&previous_local_normal, &previous_point->normal);
		if (!ai_reference_frame_transform_vector(previous_point->position.reference_frame, &previous_local_normal, &previous_normal))
		{
			previous_normal = previous_local_normal;
		}
	}

	point->type = NONE;

	if (previous_point && point->position.reference_frame == previous_point->position.reference_frame)
	{
		if (dot_product3d(&previous_normal, &normal) > 0.98f || point_index == well->points.count - 1)
		{
			real_point3d position;
			real_point3d previous_position;
			real_vector3d vector;

			ai_point_get_position(&point->position, &position);
			ai_point_get_position(&previous_point->position, &previous_position);
			vector_from_points3d(&previous_position, &position, &vector);
			if (normalize3d(&vector) > 0.0f && fabs(dot_product3d(&vector, global_up3d)) > 0.95)
			{
				point->type = _user_hint_well_point_climb;
			}
		}
	}

	if (point->type == NONE)
	{
		point->type = _user_hint_well_point_jump;
	}
}

void create_user_jump_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
	char description[1024];
	bool force_jump_height = false;
	unsigned long flags = 0;
	user_hint_jump *jump;
	long parallelogram_index;

	describe_jump_hint(hint_data, hint_index, description, sizeof(description));
	jump = TAG_BLOCK_GET_ELEMENT(&hint_data->jump_hints, hint_index, user_hint_jump);
	parallelogram_index = jump->geometry_index;

	if (parallelogram_index != NONE)
	{
		user_hint_parallelogram *parallelogram = TAG_BLOCK_GET_ELEMENT(&hint_data->parallelogram_geometry, parallelogram_index, user_hint_parallelogram);

		match_assert(THIS_FILE, 845, (parallelogram_index >= 0) && (parallelogram_index < hint_data->parallelogram_geometry.count));

		if (jump->force_jump_height > 0)
		{
			/* this height and all above it */
			force_jump_height = true;
			flags = (FLAG(8 - jump->force_jump_height) - 1) << (jump->force_jump_height - 1);
		}

		if (!create_jump_hints(pf_data, bsp, parallelogram, description, global_up3d, global_up3d, force_jump_height ? &flags : NULL, TEST_BIT(jump->control_flags, _jump_control_magic_lift_bit), true))
		{
			error(_error_category_design, _error_silent, "AI WARNING: Unable to create jump hints for %s", description);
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
				error(_error_category_design, _error_silent, "AI WARNING: Unable to create reverse jump hint for %s", description);
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, "AI WARNING: Unable to find parallelogram hint geometry for %s", description);
	}
}

void create_object_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, long object_index)
{
	short marker_index = 1;
	short maximum_marker_index = 10;
	char description[1024];

	describe_object_hint(object_index, description, sizeof(description));

	for (; marker_index <= maximum_marker_index; marker_index++)
	{
		char namebuf[50];
		object_marker marker;

		if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_jump_%.2da", marker_index)), &marker, 1) > 0)
		{
			maximum_marker_index = marker_index + 10;

			if (dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
			{
				user_hint_parallelogram parallelogram;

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
	}
}

short jump_hint_get_height_flags(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3)
{
	bool success = false;
	long flags = 0;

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

	return (short)flags;
}

/* cuts the two rails of a jump at the borders of the sectors, and leaves a hint for each pair of sectors */
bool create_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_parallelogram *parallelogram, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, unsigned long const *jump_height_flags, bool magic_lift, bool report_errors)
{
	bool result = false;
	real_point3d position0;
	real_point3d position1;
	real_point3d position2;
	real_point3d position3;
	ai_point3d start0;
	ai_point3d start1;
	real_vector3d rail0;
	real_vector3d rail1;
	real length0;
	real remaining0;
	real length1;
	short reference_frame0;
	short reference_frame1;
	long sector_index0;
	long sector_index1;
	collision_result collision;

	if (!ai_reference_frame_verify(parallelogram->point0.reference_frame)
		|| !ai_reference_frame_verify(parallelogram->point1.reference_frame)
		|| !ai_reference_frame_verify(parallelogram->point2.reference_frame)
		|| !ai_reference_frame_verify(parallelogram->point3.reference_frame))
	{
		error(_error_silent, "AI WARNING: Tried to generate hints that were attahed to an object located outside the map.");
		goto done;
	}
	result = true;

	ai_point_get_position(&parallelogram->point0, &position0);
	ai_point_get_position(&parallelogram->point1, &position1);
	ai_point_get_position(&parallelogram->point2, &position2);
	ai_point_get_position(&parallelogram->point3, &position3);

	sector_index0 = sector_index_from_point(pf_data, &position0, normal0, &start0, collision);
	{
		ai_point3d end;

		sector_index_from_point(pf_data, &position1, normal0, &end, collision);
		if (end.reference_frame != start0.reference_frame)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "AI WARNING: First rail of jump hint %s must all be on the same reference frame", name);
			}
			result = false;
			goto done;
		}
		reference_frame0 = start0.reference_frame;
		vector_from_points3d(&start0.point, &end.point, &rail0);
		length0 = remaining0 = normalize3d(&rail0);
	}

	sector_index1 = sector_index_from_point(pf_data, &position2, normal1, &start1, collision);
	{
		ai_point3d end;

		sector_index_from_point(pf_data, &position3, normal1, &end, collision);
		if (end.reference_frame != start1.reference_frame)
		{
			if (report_errors)
			{
				error(_error_category_design, _error_silent, "AI WARNING: Second rail of jump hint %s must all be on the same reference frame", name);
			}
			result = false;
			goto done;
		}
		reference_frame1 = start1.reference_frame;
		vector_from_points3d(&start1.point, &end.point, &rail1);
		length1 = normalize3d(&rail1);
	}

	if (sector_index0 == NONE || sector_index1 == NONE)
	{
		goto done;
	}

	if (length0 <= 0.01f && length1 <= 0.01f)
	{
		/* from a point to a point */
		long hint_index = create_hint(pf_data);

		if (hint_index != NONE)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
			sector *sector0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index0, sector);
			sector *sector1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index1, sector);
			long vertex_index0 = create_runtime_vertex();
			long vertex_index1 = create_runtime_vertex();

			if (vertex_index0 != NONE && vertex_index1 != NONE)
			{
				real_point3d *vertex0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index0, sector_vertex)->point;
				real_point3d *vertex1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index1, sector_vertex)->point;

				hint->type = TEST_BIT(sector1->flags, _sector_floor) ? _hint_type_jump : _hint_type_wall_jump;
				*vertex0 = start0.point;
				*vertex1 = start1.point;
				hint->jump.point_index0 = (word)vertex_index0;
				hint->jump.point_index1 = (word)vertex_index0;
				hint->jump.point_index2 = (word)vertex_index1;
				hint->jump.point_index3 = (word)vertex_index1;
				hint->jump.destination_sector_index = (word)sector_index1;
				hint->jump.reference_frame0 = reference_frame0;
				hint->jump.reference_frame1 = reference_frame1;
				hint->jump.control_flags = 0;
				if (magic_lift)
				{
					hint->jump.flags = FLAG(k_jump_height_count) - 1;
					hint->jump.control_flags = FLAG(_jump_control_magic_lift_bit);
				}
				else if (jump_height_flags)
				{
					hint->jump.flags = (char)*jump_height_flags;
				}
				else
				{
					real_point3d position_from;
					real_point3d position_to;

					if (ai_reference_frame_transform_point(reference_frame0, vertex0, &position_from)
						&& ai_reference_frame_transform_point(reference_frame1, vertex1, &position_to))
					{
						hint->jump.flags = (char)jump_hint_get_height_flags(&position_from, &position_from, &position_to, &position_to);
					}
					else
					{
						hint->jump.flags = 0;
					}
				}
				hint->next_hint = sector0->hint_index;
				sector0->hint_index = (short)hint_index;
			}
		}
	}
	else
	{
		while (remaining0 > 0.001f)
		{
			path_collision_result result0;
			long next_sector_index0;
			real remaining1;

			if (sector_index0 == NONE)
			{
				result = false;
				goto done;
			}

			if (!(sector_test_ray(pf_data, &start0.point, sector_index0, &rail0, remaining0, &result0, &next_sector_index0) && result0.t > 0.0f))
			{
				if (ai_debug.naimad_spew && result0.t <= 0.0f)
				{
					error(_error_silent, "AI WARNING: collision_result invalid (t < 0) for jump attach sector");
				}
				goto done;
			}

			remaining1 = result0.t / length0 * length1;
			while (remaining1 > 0.001f)
			{
				path_collision_result result1;
				long next_sector_index1;
				sector *sector0;
				sector *sector1;

				if (sector_index1 == NONE)
				{
					remaining0 = 0.0f;
					result = false;
					break;
				}

				if (!(sector_test_ray(pf_data, &start1.point, sector_index1, &rail1, remaining1, &result1, &next_sector_index1) && result1.t > 0.0f))
				{
					if (ai_debug.naimad_spew && result1.t <= 0.0f)
					{
						error(_error_silent, "AI WARNING: collision_result invalid (t < 0) for jump attach sector");
					}
					goto done;
				}

				sector0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index0, sector);
				sector1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index1, sector);
				if (TEST_BIT(sector0->flags, _sector_walkable) && TEST_BIT(sector1->flags, _sector_walkable))
				{
					long hint_index = create_hint(pf_data);
					pathfinding_hint_data *hint;
					long vertex_index0;
					long vertex_index1;
					long vertex_index2;
					long vertex_index3;
					real_point3d *vertex0;
					real_point3d *vertex1;
					real_point3d *vertex2;
					real_point3d *vertex3;

					if (hint_index == NONE)
					{
						goto done;
					}

					hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
					vertex_index0 = create_runtime_vertex();
					vertex_index1 = create_runtime_vertex();
					vertex_index2 = create_runtime_vertex();
					vertex_index3 = create_runtime_vertex();
					if (vertex_index0 == NONE || vertex_index1 == NONE || vertex_index2 == NONE || vertex_index3 == NONE)
					{
						goto done;
					}

					vertex0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index0, sector_vertex)->point;
					vertex1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index1, sector_vertex)->point;
					vertex2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index2, sector_vertex)->point;
					vertex3 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index3, sector_vertex)->point;

					hint->type = TEST_BIT(sector1->flags, _sector_floor) ? _hint_type_jump : _hint_type_wall_jump;
					*vertex0 = start0.point;
					point_from_line3d(&start0.point, &rail0, length0 * (result1.t / length1), &start0.point);
					*vertex1 = start0.point;
					*vertex2 = start1.point;
					*vertex3 = result1.point;
					hint->jump.point_index0 = (word)vertex_index0;
					hint->jump.point_index1 = (word)vertex_index1;
					hint->jump.point_index2 = (word)vertex_index2;
					hint->jump.point_index3 = (word)vertex_index3;
					hint->jump.destination_sector_index = (word)sector_index1;
					hint->jump.reference_frame0 = reference_frame0;
					hint->jump.reference_frame1 = reference_frame1;
					hint->jump.control_flags = 0;
					if (magic_lift)
					{
						hint->jump.flags = FLAG(k_jump_height_count) - 1;
						hint->jump.control_flags = FLAG(_jump_control_magic_lift_bit);
					}
					else if (jump_height_flags)
					{
						hint->jump.flags = (char)*jump_height_flags;
					}
					else
					{
						real_point3d corner0;
						real_point3d corner1;
						real_point3d corner2;
						real_point3d corner3;

						if (ai_reference_frame_transform_point(reference_frame0, vertex0, &corner0)
							&& ai_reference_frame_transform_point(reference_frame0, vertex1, &corner1)
							&& ai_reference_frame_transform_point(reference_frame1, vertex2, &corner2)
							&& ai_reference_frame_transform_point(reference_frame1, vertex3, &corner3))
						{
							hint->jump.flags = (char)jump_hint_get_height_flags(&corner0, &corner1, &corner2, &corner3);
						}
						else
						{
							hint->jump.flags = 0;
						}
					}
					hint->next_hint = sector0->hint_index;
					sector0->hint_index = (short)hint_index;
				}
				else
				{
					point_from_line3d(&start0.point, &rail0, length0 * (result1.t / length1), &start0.point);
				}

				if (next_sector_index1 != NONE
					&& !TEST_BIT(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, next_sector_index1, sector)->flags, _sector_walkable))
				{
					goto done;
				}

				if (result1.collision)
				{
					sector_index1 = next_sector_index1;
				}
				start1.point = result1.point;
				remaining1 -= result1.t;
			}

			if (next_sector_index0 != NONE
				&& !TEST_BIT(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, next_sector_index0, sector)->flags, _sector_walkable))
			{
				goto done;
			}

			remaining0 -= result0.t;
			sector_index0 = next_sector_index0;
			start0.point = result0.point;
		}
	}

done:
	return result;
}

void create_user_climb_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
	char description[1024];
	user_hint_climb *climb;

	describe_climb_hint(hint_data, hint_index, description, sizeof(description));
	climb = TAG_BLOCK_GET_ELEMENT(&hint_data->climb_hints, hint_index, user_hint_climb);

	if (climb->geometry_index != NONE)
	{
		match_assert(THIS_FILE, 1504, (climb->geometry_index >= 0) && (climb->geometry_index < hint_data->line_segment_geometry.count));

		user_hint_line_segment *line_segment = TAG_BLOCK_GET_ELEMENT(&hint_data->line_segment_geometry, climb->geometry_index, user_hint_line_segment);

		if (!create_climb_hints(pf_data, bsp, line_segment, description, global_up3d, global_up3d, true))
		{
			error(_error_category_design, _error_silent, "AI WARNING: Unable to create climb hint for climb %i", hint_index);
		}
	}
}

void create_object_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, long object_index)
{
	short marker_index = 1;
	short maximum_marker_index = 10;
	char description[1024];

	describe_object_hint(object_index, description, sizeof(description));

	/* the markers may have gaps, but not of more than 10 */
	for (; marker_index <= maximum_marker_index; marker_index++)
	{
		char namebuf[50];
		object_marker marker;

		if (object_get_markers_by_string_id(object_index, string_id_exists(csnzprintf(namebuf, sizeof(namebuf), "hint_climb_%.2da", marker_index)), &marker, 1) > 0)
		{
			maximum_marker_index = marker_index + 10;

			if (dot_product3d(&marker.matrix.forward, global_up3d) >= 0.9f)
			{
				user_hint_line_segment line_segment;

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
	}
}

void create_user_well_hint(pathfinding_data *pf_data, user_hint_data *hint_data, collision_bsp *bsp, short hint_index)
{
	char name[1024];
	user_hint_well *well;

	describe_well_hint(hint_data, hint_index, name, sizeof(name));
	well = TAG_BLOCK_GET_ELEMENT(&hint_data->well_hints, hint_index, user_hint_well);

	for (short point_index = 0; point_index < well->points.count; point_index++)
	{
		user_hint_well_point *point = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);
		collision_result collision;
		real_point3d position;
		real_vector3d local_normal;
		real_vector3d normal;

		ai_point_get_position(&point->position, &position);
		vector3d_from_euler_angles2d(&local_normal, &point->normal);
		if (!ai_reference_frame_transform_vector(point->position.reference_frame, &local_normal, &normal))
		{
			normal = local_normal;
		}

		point->sector_index = sector_index_from_point(pf_data, &position, &normal, &point->position, collision);
		if (LINK_NULL(point->sector_index))
		{
			return;
		}

		user_hint_well_classify_point(well, point_index);

		if (point_index == 0)
		{
			sector *point_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, point->sector_index, sector);

			/* a well that begins on a wall */
			if (point_sector->flags & _sector_wall_mask)
			{
				long pathfinding_hint_index = create_hint(pf_data);

				if (pathfinding_hint_index != NONE)
				{
					pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, pathfinding_hint_index, pathfinding_hint_data);
					long vertex_index = create_runtime_vertex();
					long normal_index = create_runtime_vertex();

					if (normal_index != NONE)
					{
						real_point3d *vertex = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index, sector_vertex)->point;
						real_vector3d *normal_vertex = (real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, normal_index, sector_vertex)->point;

						*vertex = point->position.point;
						*normal_vertex = local_normal;
						hint->type = _hint_type_climb;
						hint->climb.mode = _climb_hint_mode_perch;
						hint->climb.sector_index = (word)point->sector_index;
						hint->climb.point_index = (word)vertex_index;
						hint->climb.normal_index = (word)normal_index;
						hint->climb.unknown8 = 0;
						hint->next_hint = point_sector->hint_index;
						point_sector->hint_index = (short)pathfinding_hint_index;
					}
				}
			}
		}
	}

	for (short point_index = 1; point_index < well->points.count; point_index++)
	{
		user_hint_well_point *point0 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index - 1, user_hint_well_point);
		user_hint_well_point *point1 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);
		real_vector3d local_normal0;
		real_vector3d local_normal1;
		real_vector3d normal0;
		real_vector3d normal1;

		vector3d_from_euler_angles2d(&local_normal0, &point0->normal);
		vector3d_from_euler_angles2d(&local_normal1, &point1->normal);
		if (!ai_reference_frame_transform_vector(point0->position.reference_frame, &local_normal0, &normal0))
		{
			normal0 = local_normal0;
		}
		if (!ai_reference_frame_transform_vector(point1->position.reference_frame, &local_normal1, &normal1))
		{
			normal1 = local_normal1;
		}

		switch (point1->type)
		{
		case _user_hint_well_point_jump:
		case _user_hint_well_point_hoist:
			{
				user_hint_parallelogram parallelogram;

				parallelogram.point0 = point0->position;
				parallelogram.point1 = point0->position;
				parallelogram.point2 = point1->position;
				parallelogram.point3 = point1->position;
				if (!create_jump_hints(pf_data, bsp, &parallelogram, name, &normal0, &normal1, NULL, false, true))
				{
					return;
				}
			}
			break;
		case _user_hint_well_point_climb:
			{
				user_hint_line_segment line_segment;

				line_segment.point0 = point0->position;
				line_segment.point1 = point1->position;
				create_climb_hints(pf_data, bsp, &line_segment, name, &normal0, &normal1, true);
			}
			break;
		}
	}
}

/* follows the wall from the lower to the upper end of the line, and leaves a hint in every sector on the way */
bool create_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_line_segment *line_segment, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, bool report_errors)
{
	bool result = true;
	long top_normal_index = NONE;
	long bottom_normal_index = NONE;
	long top_sector_index = NONE;
	long bottom_sector_index = NONE;
	long top_vertex_index = NONE;
	long bottom_vertex_index = NONE;
	real_vector3d horizontal;
	real_vector3d vertical;
	real_vector3d normal_vector;
	real_point3d point;
	real_point3d position;
	real horizontal_distance;
	real vertical_distance;
	real remaining_distance;
	long sector_index;
	long wall_sector_index;
	long normal_index = NONE;
	sector *start_sector;
	sector *wall_sector;

	if (line_segment->point0.reference_frame != line_segment->point1.reference_frame)
	{
		if (report_errors)
		{
			error(_error_category_design, _error_silent, "AI WARNING: %s Climb hints may not cross reference frames", name);
		}

		result = false;
	}
	else if (!ai_reference_frame_verify(line_segment->point0.reference_frame) || !ai_reference_frame_verify(line_segment->point1.reference_frame))
	{
		if (report_errors)
		{
			error(_error_category_design, _error_silent, "AI WARNING: %s Climb hint attached to object that is currently disconnected from the bsp!", name);
		}

		result = false;
	}
	else
	{
		real_vector3d vector;

		vector_from_points3d(&line_segment->point0.point, &line_segment->point1.point, &vector);
		horizontal = vector;
		horizontal.k = 0.0f;
		vertical = vector;
		vertical.i = 0.0f;
		vertical.j = 0.0f;
		horizontal_distance = normalize3d(&horizontal);
		vertical_distance = normalize3d(&vertical);
		if (normalize3d(&vector) > 0.0f && vertical_distance > 0.0f)
		{
			collision_result collision;

			point = line_segment->point0.point;
			ai_point_get_position(&line_segment->point0, &position);
			sector_index = sector_index_from_point(pf_data, &position, normal0, NULL, collision);
			if (LINK_NULL(sector_index))
			{
				if (report_errors)
				{
					error(_error_category_design, _error_silent, "AI WARNING: %s Climb hint has invalid start", name);
				}

				result = false;
			}
			else
			{
				start_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
				if (start_sector->flags & _sector_wall_mask)
				{
					scale_vector3d(normal0, -1.0f, &horizontal);
				}

				if (climb_hint_find_wall_normal(&point, normal0, &vertical, &horizontal, &normal_vector, vertical_distance * 0.25f))
				{
					real_point3d wall_point;

					remaining_distance = vertical_distance;
					match_assert_valid_real_vector3d_axes2(THIS_FILE, 1649, (real_vector3d *)&normal_vector, global_up3d);

					if (TEST_BIT(start_sector->flags, _sector_floor))
					{
						path_collision_result floor_result;
						sector_link *link;
						long hint_index;
						long vertex_index;
						pathfinding_hint_data *hint;

						if (horizontal_distance > 0.0f
							&& pathfinding_test_ray2d(pf_data, &point, sector_index, NONE, &horizontal, horizontal_distance, &floor_result)
							&& floor_result.collision
							&& floor_result.link_index != UNSIGNED_SHORT_MAX)
						{
							point = floor_result.point;
							sector_index = floor_result.sector_index;
							start_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
							link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, floor_result.link_index, sector_link);
							wall_sector_index = link->sectors[0] == sector_index ? link->sectors[1] : link->sectors[0];
							if (!LINK_NULL(wall_sector_index))
							{
								wall_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, wall_sector_index, sector);
								if (!(wall_sector->flags & _sector_wall_mask))
								{
									link_constructor *floor_link = link_constructor_get(floor_result.link_index);

									if (floor_link->intersection_sector_index != NONE)
									{
										wall_sector_index = floor_link->intersection_sector_index;
										wall_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, wall_sector_index, sector);
									}
								}

								wall_point = point;
								if (wall_sector->flags & _sector_wall_mask)
								{
									hint_index = create_hint(pf_data);
									if (hint_index != NONE)
									{
										hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
										vertex_index = create_runtime_vertex();
										normal_index = create_runtime_vertex();
										if (vertex_index != NONE && normal_index != NONE)
										{
											real_point3d *vertex;
											real_vector3d *normal;

											vertex = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index, sector_vertex)->point;
											normal = (real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, normal_index, sector_vertex)->point;
											hint->type = _hint_type_climb;
											hint->climb.sector_index = (word)wall_sector_index;
											hint->climb.mode = _climb_hint_mode_in;
											*vertex = point;
											hint->climb.point_index = (word)vertex_index;
											hint->climb.normal_index = (word)normal_index;
											hint->next_hint = start_sector->hint_index;
											start_sector->hint_index = (short)hint_index;
											*normal = normal_vector;

											bottom_vertex_index = vertex_index;
											bottom_sector_index = sector_index;
											bottom_normal_index = normal_index;
										}
									}
								}
							}
						}
					}
					else if (start_sector->flags & _sector_wall_mask)
					{
						normal_index = create_runtime_vertex();
						if (normal_index != NONE)
						{
							*(real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, normal_index, sector_vertex)->point = normal_vector;
						}

						wall_sector_index = sector_index;
						wall_sector = start_sector;
						wall_point = point;
					}

					if (normal_index != NONE)
					{
						short wall_flags = wall_sector->flags & _sector_wall_mask;
						bool finished = false;
						path_collision_result wall_result;
						long next_sector_index;

						while (sector_test_ray(pf_data, &wall_point, wall_sector_index, &vertical, remaining_distance + 0.05, &wall_result, &next_sector_index))
						{
							sector *next_sector;
							long hint_index;
							long vertex_index;
							pathfinding_hint_data *hint;

							if (!wall_result.collision)
							{
								next_sector_index = wall_sector_index;
							}
							else
							{
								wall_sector_index = next_sector_index;
							}

							if (LINK_NULL(wall_sector_index))
							{
								result = false;
								break;
							}

							next_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, wall_sector_index, sector);
							if (!TEST_BIT(next_sector->flags, _sector_floor) && (next_sector->flags & _sector_wall_mask) != wall_flags)
							{
								result = false;
								break;
							}

							hint_index = create_hint(pf_data);
							if (hint_index == NONE)
							{
								result = false;
								break;
							}

							hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
							vertex_index = create_runtime_vertex();
							if (vertex_index == NONE)
							{
								result = false;
								break;
							}

							real_point3d *vertex = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_index, sector_vertex)->point;

							hint->type = _hint_type_climb;
							*vertex = wall_result.point;
							hint->climb.sector_index = (word)next_sector_index;
							hint->climb.point_index = (word)vertex_index;
							hint->climb.normal_index = (word)normal_index;
							hint->next_hint = wall_sector->hint_index;
							wall_sector->hint_index = (short)hint_index;

							if (!wall_result.collision)
							{
								hint->climb.mode = _climb_hint_mode_perch;
								finished = true;
								break;
							}
							else if (TEST_BIT(next_sector->flags, _sector_floor))
							{
								hint->climb.mode = _climb_hint_mode_out;
								top_vertex_index = vertex_index;
								top_sector_index = next_sector_index;
								top_normal_index = normal_index;
								finished = true;
								break;
							}
							else
							{
								hint->climb.mode = _climb_hint_mode_default;
								wall_sector_index = next_sector_index;
								wall_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, next_sector_index, sector);
								wall_point = wall_result.point;
								remaining_distance -= wall_result.t;
							}
						}

						if (!finished)
						{
							result = false;
						}
					}
				}
			}

			/* a climb from floor to floor that is not too high can be hoisted, too */
			if (result && bottom_vertex_index != NONE && top_vertex_index != NONE
				&& !LINK_NULL(bottom_sector_index) && !LINK_NULL(top_sector_index)
				&& bottom_normal_index != NONE && top_normal_index != NONE)
			{
				short hoist_flags = 0;
				real_point3d *bottom = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, bottom_vertex_index, sector_vertex)->point;
				real_point3d *top = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, top_vertex_index, sector_vertex)->point;
				real height = top->z - bottom->z;

				for (short height_index = 0; height_index < k_climb_hint_hoist_count; height_index++)
				{
					real min;
					real max;

					if (ai_hint_get_hoist_height(height_index, &min, &max) && height >= min && height <= max)
					{
						hoist_flags |= FLAG(height_index);
					}
				}

				if (hoist_flags > 0)
				{
					long hint_index = create_hint(pf_data);

					if (hint_index != NONE)
					{
						pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
						sector *bottom_sector;

						hint->type = _hint_type_hoist;
						hint->hoist.sector_index = (word)top_sector_index;
						hint->hoist.point_index0 = (word)bottom_vertex_index;
						hint->hoist.point_index1 = (word)top_vertex_index;
						hint->hoist.normal_index = (word)top_normal_index;
						hint->hoist.flags = hoist_flags;
						bottom_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, bottom_sector_index, sector);
						hint->next_hint = bottom_sector->hint_index;
						bottom_sector->hint_index = (short)hint_index;
					}
				}
			}
		}
	}

	return result;
}

#endif

bool ai_hint_test_jump(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3, short jump_height)
{
	bool result = true;
	real_vector3d aim_vector;
	real jump_velocity = ai_hint_get_jump_velocity(jump_height);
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
	s_game_globals *game_globals = scenario_get_game_globals();
	if (height_index >= 0 && height_index < k_jump_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		result = sglobals->jump_speeds[height_index];
	}
	return result;
}

real ai_hint_get_max_jump_down_height(short height_index)
{
	real result = 0.0f;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (height_index >= 0 && height_index < k_jump_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		result = sglobals->jump_down_heights[height_index];
	}
	return result;
}

bool ai_hint_get_hoist_height(short height_index, real *min, real *max)
{
	bool result = false;
	s_game_globals *game_globals = scenario_get_game_globals();
	match_assert(THIS_FILE, 2318, min);
	match_assert(THIS_FILE, 2319, max);
	if (height_index >= 0 && height_index < k_climb_hint_hoist_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		*min = sglobals->climb_ranges[height_index][0];
		*max = sglobals->climb_ranges[height_index][1];
		result = true;
	}
	return result;
}

bool ai_hint_hoist_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement)
{
	real max;
	bool result = false;
	real min;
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
	bool result = false;
	s_game_globals *game_globals = scenario_get_game_globals();
	match_assert(THIS_FILE, 2367, min);
	match_assert(THIS_FILE, 2368, max);
	if (height_index >= 0 && height_index < k_vault_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		*min = sglobals->vault_ranges[height_index][0];
		*max = sglobals->vault_ranges[height_index][1];
		result = true;
	}
	return result;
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
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2423, pf_data)->hints, hint_index, pathfinding_hint_data);
	match_assert(THIS_FILE, 2430, entry_sector_reference && entry_point_reference);
	match_assert(THIS_FILE, 2432, hint);
	switch (hint->type)
	{
	case _hint_type_jump:
	case _hint_type_wall_jump:
		{
			bool success = false;
			if (origin && hint->jump.point_index0 != static_cast<unsigned short>(NONE) && hint->jump.point_index1 != static_cast<unsigned short>(NONE) && hint->jump.point_index2 != static_cast<unsigned short>(NONE) && hint->jump.point_index3 != static_cast<unsigned short>(NONE))
			{
				real_vector3d rail0;
				real_point3d *point0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2451, pf_data)->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
				real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2452, pf_data)->sector_vertices, hint->jump.point_index1, sector_vertex)->point;
				real_point3d *point2 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2453, pf_data)->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
				real_point3d *point3 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2454, pf_data)->sector_vertices, hint->jump.point_index3, sector_vertex)->point;
				real_vector3d rail1;
				real rail_length0;
				real rail_length1;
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
			real_point3d *anchor = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2510, pf_data)->sector_vertices, hint->hoist.point_index1, sector_vertex)->point;
			real_vector3d alignment = *(real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2511, pf_data)->sector_vertices, hint->hoist.normal_index, sector_vertex)->point;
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
	case _hint_type_climb:
		{
			match_assert(THIS_FILE, 2556, hint->climb.mode == _climb_hint_mode_in);
			real_vector3d *normal = (real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&_assert_return(state->pathfinding_data, "state->pathfinding_data", THIS_FILE, 2558)->sector_vertices, hint->climb.normal_index, sector_vertex)->point;
			real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&_assert_return(state->pathfinding_data, "state->pathfinding_data", THIS_FILE, 2559)->sector_vertices, hint->climb.point_index, sector_vertex)->point;
			match_assert(THIS_FILE, 2561, point);
			path_collision_result collision_result;
			exit_point_reference->point = *point;
			exit_point_reference->reference_frame = origin->reference_frame;
			*exit_sector_reference = sector_index;
			if (ai_hint_find_root_entry_point(actor_index, _string_id_climb, _string_id_attach, point, normal, NULL, entry_point_reference, NULL, entry_sector_reference))
			{
			}
			else
			{
				pathfinding_test_ray2d(state->pathfinding_data, point, sector_index, NONE, normal, 0.2f, &collision_result);
				entry_point_reference->point = collision_result.point;
				entry_point_reference->reference_frame = origin->reference_frame;
				*entry_sector_reference = collision_result.sector_index;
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
		real_point3d best_point;
		short num_markers = 0;
		short best_marker_index = NONE;
		real best_score = k_real_max;
		object_marker markers[k_max_object_hint_markers];
		match_assert(THIS_FILE, 2648, marker_ref);
		num_markers = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real_vector3d temp_point_to_actor;
				real temp_dot;
				real_point3d temp_point;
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
	match_assert(THIS_FILE, 2742, marker_ref);
	if (movement_properties)
	{
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;
		object_marker markers[k_max_object_hint_markers];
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
	match_assert(THIS_FILE, 2827, marker_ref);
	if (movement_properties)
	{
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;
		object_marker markers[k_max_object_hint_markers];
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

static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix)
{
	bool result = false;
	real_matrix4x3 root_animation_matrix;
	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, mode_name, state_name, false, 3, &root_animation_matrix))
	{
		real_matrix4x3 anchor_matrix;
		matrix4x3_from_point_and_vectors(&anchor_matrix, anchor_point, anchor_alignment, global_up3d);
		matrix4x3_multiply(&anchor_matrix, &root_animation_matrix, world_root_matrix);
		result = true;
	}
	return result;
}

bool ai_hint_find_pill_entry_point(long actor_index, string_id mode_name, string_id state_name, string_id exiting_mode_name, string_id exiting_state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	real_matrix4x3 world_root_matrix;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_root_matrix))
	{
		real_matrix4x3 pose_matrix;
		if (unit_animation_build_root_matrix_by_seat_and_state(actor->meta.unit_index, exiting_mode_name, exiting_state_name, false, 3, &pose_matrix))
		{
			real_matrix4x3 inverse_pose_matrix;
			real_matrix4x3 result_matrix;
			matrix4x3_inverse(&pose_matrix, &inverse_pose_matrix);
			matrix4x3_multiply(&world_root_matrix, &inverse_pose_matrix, &result_matrix);
			if (point_ref)
			{
				*point_ref = result_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = result_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &result_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	return result;
}

bool ai_hint_find_root_entry_point(long actor_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	if (actor_index != NONE)
	{
		real_matrix4x3 world_matrix;
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_matrix))
		{
			if (point_ref)
			{
				*point_ref = world_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = world_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &world_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	else
	{
		if (point_ref)
		{
			*point_ref = *anchor_point;
		}
		if (alignment_ref)
		{
			*alignment_ref = *anchor_alignment;
		}
		if (sector_ref || ai_point_ref)
		{
			long sector = sector_index_from_point(global_pathfinding_data_get(), anchor_point, ai_point_ref);
			if (sector_ref)
			{
				*sector_ref = sector;
			}
		}
		result = true;
	}
	return result;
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
	real_point3d world_point;
	ai_point_get_position(&point->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "point", global_real_argb_blue);
}

void user_hint_render_ray(user_hint_ray *ray)
{
	real_point3d world_point;
	ai_point_get_position(&ray->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_arrow(&world_point, &ray->vector, 1.0f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "ray", global_real_argb_blue);
}

void user_hint_render_line_segment(user_hint_line_segment *line_segment)
{
	real_point3d world_point0;
	real_point3d world_point1;
	ai_point_get_position(&line_segment->point0, &world_point0);
	ai_point_get_position(&line_segment->point1, &world_point1);
	render_debug_sphere(true, &world_point0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &world_point1, 0.06f, global_real_argb_blue);
	render_debug_line(true, &world_point0, &world_point1, global_real_argb_yellow);
	{
		real_point3d guide_point;
		if (world_point0.z < world_point1.z)
		{
			guide_point = world_point0;
			guide_point.z = world_point1.z;
			render_debug_line(true, &world_point0, &guide_point, global_real_argb_white);
		}
		else
		{
			guide_point = world_point1;
			guide_point.z = world_point0.z;
			render_debug_line(true, &world_point1, &guide_point, global_real_argb_white);
		}
	}
}

void user_hint_render_parallelogram(user_hint_parallelogram *parallelogram)
{
	real_point3d wp0;
	real_point3d wp1;
	real_point3d wp2;
	real_point3d wp3;
	real_point3d mean;
	ai_point_get_position(&parallelogram->point0, &wp0);
	ai_point_get_position(&parallelogram->point1, &wp1);
	ai_point_get_position(&parallelogram->point2, &wp2);
	ai_point_get_position(&parallelogram->point3, &wp3);
	render_debug_sphere(true, &wp0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp1, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp2, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp3, 0.06f, global_real_argb_blue);
	render_debug_line(true, &wp0, &wp1, global_real_argb_blue);
	render_debug_line(true, &wp2, &wp3, global_real_argb_blue);
	render_arrow(&wp0, &wp2, global_real_argb_yellow);
	render_arrow(&wp1, &wp3, global_real_argb_yellow);
	add_vectors3d((real_vector3d const *)&wp0, (real_vector3d const *)&wp1, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp2, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp3, (real_vector3d *)&mean);
	scale_vector3d((real_vector3d const *)&mean, 0.25f, (real_vector3d *)&mean);
	render_debug_string_at_point(&mean, "parallelogram", global_real_argb_blue);
}

void user_hint_render_polygon(user_hint_polygon *polygon)
{
	real_point3d center = *global_origin3d;
	real_point3d prev_point;
	if (polygon->points.count < 2)
	{
		return;
	}
	for (short i = 0; i < polygon->points.count; i++)
	{
		user_hint_point *hint_point = TAG_BLOCK_GET_ELEMENT(&polygon->points, i, user_hint_point);
		real_point3d world_point;
		user_hint_render_point(hint_point);
		ai_point_get_position(&hint_point->point, &world_point);
		if (i > 0)
		{
			render_debug_line(true, &world_point, &prev_point, global_real_argb_blue);
		}
		prev_point = world_point;
		add_vectors3d((real_vector3d const *)&center, (real_vector3d const *)&world_point, (real_vector3d *)&center);
	}
	{
		real_point3d first_point;
		ai_point_get_position(&TAG_BLOCK_GET_ELEMENT(&polygon->points, 0, user_hint_point)->point, &first_point);
		render_debug_line(true, &first_point, &prev_point, global_real_argb_blue);
	}
	scale_vector3d((real_vector3d const *)&center, 1.0f / (real)polygon->points.count, (real_vector3d *)&center);
	render_debug_string_at_point(&center, "polygon", global_real_argb_blue);
}

void render_well_hint(user_hint_well *well)
{
	match_assert(THIS_FILE, 3262, well);
	for (short point_index = 1; point_index < well->points.count; point_index++)
	{
		user_hint_well_point *point_data1 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);
		user_hint_well_point *point_data0 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index - 1, user_hint_well_point);
		real_point3d point0;
		real_point3d point1;
		ai_point_get_position(&point_data0->position, &point0);
		ai_point_get_position(&point_data1->position, &point1);
		render_arrow(&point0, &point1, global_real_argb_blue);
		if (point_data1->type == _user_hint_well_point_climb)
		{
			real_point3d guide_point = point0;
			guide_point.z = point1.z;
			render_debug_line(true, &point0, &guide_point, global_real_argb_blue);
		}
#ifdef TAG_BUILD
		if (point_data1->type >= 0 && point_data1->type < k_user_hint_well_point_type_count)
		{
			render_debug_string_at_point(&point1, user_hint_well_point_type_enum_strings[point_data1->type], global_real_argb_blue);
		}
#endif
	}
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
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data && pf_data->user_hints.count > 0)
	{
		user_hint_data *user = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		for (short flight_hint_index = 0; flight_hint_index < user->flight_hints.count; flight_hint_index++)
		{
			user_flight_hint *flight_hint = TAG_BLOCK_GET_ELEMENT(&user->flight_hints, flight_hint_index, user_flight_hint);
			render_flight_hint(flight_hint);
		}
	}
}

void ai_render_user_hints(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data && pf_data->user_hints.count > 0)
	{
		user_hint_data *hints = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		for (short point_index = 0; point_index < hints->point_geometry.count; point_index++)
		{
			user_hint_render_point(TAG_BLOCK_GET_ELEMENT(&hints->point_geometry, point_index, user_hint_point));
		}
		for (short ray_index = 0; ray_index < hints->ray_geometry.count; ray_index++)
		{
			user_hint_render_ray(TAG_BLOCK_GET_ELEMENT(&hints->ray_geometry, ray_index, user_hint_ray));
		}
		for (short line_segment_index = 0; line_segment_index < hints->line_segment_geometry.count; line_segment_index++)
		{
			user_hint_render_line_segment(TAG_BLOCK_GET_ELEMENT(&hints->line_segment_geometry, line_segment_index, user_hint_line_segment));
		}
		for (short parallelogram_index = 0; parallelogram_index < hints->parallelogram_geometry.count; parallelogram_index++)
		{
			user_hint_render_parallelogram(TAG_BLOCK_GET_ELEMENT(&hints->parallelogram_geometry, parallelogram_index, user_hint_parallelogram));
		}
		for (short polygon_index = 0; polygon_index < hints->polygon_geometry.count; polygon_index++)
		{
			user_hint_render_polygon(TAG_BLOCK_GET_ELEMENT(&hints->polygon_geometry, polygon_index, user_hint_polygon));
		}
		render_well_hints(pf_data);
		render_flight_hints();
	}
}

void render_jump_hint(pathfinding_data *pf_data, long hint_index)
{
	real_point3d destination_point0;
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3389, pf_data)->hints, hint_index, pathfinding_hint_data);
	match_assert(THIS_FILE, 3393, hint);
	if (hint->jump.point_index0 != static_cast<unsigned short>(NONE) && hint->jump.point_index1 != static_cast<unsigned short>(NONE) && hint->jump.point_index2 != static_cast<unsigned short>(NONE) && hint->jump.point_index3 != static_cast<unsigned short>(NONE))
	{
		real_point3d point0;
		real_point3d point1;
		real_point3d point2;
		real_point3d point3;
		ai_point3d ai_point0;
		ai_point3d ai_point1;
		ai_point3d ai_point2;
		ai_point3d ai_point3;
		ai_point0.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3403, pf_data)->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
		ai_point1.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3404, pf_data)->sector_vertices, hint->jump.point_index1, sector_vertex)->point;
		ai_point2.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3405, pf_data)->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
		ai_point3.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3406, pf_data)->sector_vertices, hint->jump.point_index3, sector_vertex)->point;
		ai_point0.reference_frame = hint->jump.reference_frame0;
		ai_point1.reference_frame = hint->jump.reference_frame0;
		ai_point2.reference_frame = hint->jump.reference_frame1;
		ai_point3.reference_frame = hint->jump.reference_frame1;
		ai_point_get_position(&ai_point0, &point0);
		ai_point_get_position(&ai_point1, &point1);
		ai_point_get_position(&ai_point2, &point2);
		ai_point_get_position(&ai_point3, &point3);
		render_debug_sphere(true, &point0, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point1, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point2, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point3, 0.06f, global_real_argb_blue);
		render_debug_line(true, &point0, &point1, global_real_argb_blue);
		render_debug_line(true, &point2, &point3, global_real_argb_blue);
		render_arrow(&point0, &point2, global_real_argb_yellow);
		render_arrow(&point1, &point3, global_real_argb_yellow);
		add_vectors3d((real_vector3d const *)&point0, (real_vector3d const *)&point1, (real_vector3d *)&destination_point0);
		add_vectors3d((real_vector3d const *)&destination_point0, (real_vector3d const *)&point2, (real_vector3d *)&destination_point0);
		add_vectors3d((real_vector3d const *)&destination_point0, (real_vector3d const *)&point3, (real_vector3d *)&destination_point0);
		scale_vector3d((real_vector3d const *)&destination_point0, 0.25f, (real_vector3d *)&destination_point0);
		ai_debug_drawstack_setup(&destination_point0);
		for (short height_index = 0; height_index < k_jump_height_count; height_index++)
		{
			if (TEST_BIT(hint->jump.flags, height_index))
			{
				render_debug_string_at_point(ai_debug_drawstack(), g_jump_height_names[height_index], global_real_argb_blue);
				break;
			}
		}
		render_debug_string_at_point(ai_debug_drawstack(), "jump", global_real_argb_blue);
	}
}

void render_climb_hint(pathfinding_data *pf_data, long hint_index)
{
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3452, pf_data)->hints, hint_index, pathfinding_hint_data);
	hint_climb_data *climb = &hint->climb;
	if (climb->point_index != static_cast<unsigned short>(NONE))
	{
		real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3457, pf_data)->sector_vertices, climb->point_index, sector_vertex)->point;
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
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3482, pf_data)->hints, hint_index, pathfinding_hint_data);
	hint_hoist_data *hoist = &hint->hoist;
	if (hoist->point_index0 != static_cast<unsigned short>(NONE) && hoist->point_index1 != static_cast<unsigned short>(NONE))
	{
		real_point3d *point0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3489, pf_data)->sector_vertices, hoist->point_index0, sector_vertex)->point;
		real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3490, pf_data)->sector_vertices, hoist->point_index1, sector_vertex)->point;
		real_point3d midpoint;
		add_vectors3d((real_vector3d const *)point0, (real_vector3d const *)point1, (real_vector3d *)&midpoint);
		scale_vector3d((real_vector3d const *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
		render_arrow(point0, point1, global_real_argb_blue);
		ai_debug_drawstack_setup(&midpoint);
		for (short height_index = 0; height_index < k_climb_hint_hoist_count; height_index++)
		{
			if (TEST_BIT(hoist->flags, height_index))
			{
				render_debug_string_at_point(ai_debug_drawstack(), g_hoist_height_names[height_index], global_real_argb_blue);
			}
		}
		render_debug_string_at_point(ai_debug_drawstack(), "hoist", global_real_argb_blue);
	}
}

void ai_render_hints(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data)
	{
		for (long hint_index = 0; hint_index < pf_data->hints.count; hint_index++)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
			switch (hint->type)
			{
			case _hint_type_jump:
			case _hint_type_wall_jump:
				render_jump_hint(pf_data, hint_index);
				break;
			case _hint_type_climb:
				render_climb_hint(pf_data, hint_index);
				break;
			case _hint_type_hoist:
				render_hoist_hint(pf_data, hint_index);
				break;
			default:
				break;
			}
		}
		for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
			if (TEST_BIT(link->flags, _sector_link_leanable_wall))
			{
				real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
				render_debug_line(true, p0, p1, global_real_argb_green);
				real_vector3d link_vector;
				vector_from_points3d(p0, p1, &link_vector);
				real length = normalize3d(&link_vector);
				if (length > 0.0f)
				{
					real_point3d center;
					if (TEST_BIT(link->flags, _sector_link_leanable_start_corner))
					{
						point_from_line3d(p0, &link_vector, 0.05f, &center);
						render_debug_sphere(true, &center, 0.05f, global_real_argb_green);
					}
					if (TEST_BIT(link->flags, _sector_link_leanable_end_corner))
					{
						point_from_line3d(p0, &link_vector, length - 0.05f, &center);
						render_debug_sphere(true, &center, 0.05f, global_real_argb_green);
					}
				}
			}
		}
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

void ai_render_object_hints(bool active_only)
{
	s_object_iterator iterator;
	dword flags = UNSIGNED_SHORT_MAX;
	object_iterator_begin(&iterator, _object_mask_unit | _object_mask_crate, 0);
	while (object_datum *object = object_iterator_next(&iterator))
	{
		render_hoist_hints(iterator.index, flags, active_only);
		render_vault_hints(iterator.index, flags, active_only);
		render_mount_hints(iterator.index, flags, active_only);
	}
}

void ai_render_object_properties(void)
{
#ifdef TAG_BUILD
	s_object_iterator iterator;
	object_datum *object;

	object_iterator_begin(&iterator, _object_mask_biped | _object_mask_vehicle | _object_mask_crate, 0);
	while ((object = object_iterator_next(&iterator)) != NULL)
	{
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (definition->object.ai_properties.count > 0)
		{
			object_ai_properties *properties = TAG_BLOCK_GET_ELEMENT(&definition->object.ai_properties, 0, object_ai_properties);
			char string[200];

			ai_debug_drawstack_setup(&object->object.bounding_sphere_center);
			render_debug_string_at_point(
				ai_debug_drawstack(),
				csnzprintf(string, sizeof(string), "leap size: %s", character_jump_height_enum_strings[properties->leap_jump_speed]),
				global_real_argb_blue);
			render_debug_string_at_point(ai_debug_drawstack(), object_ai_size_enum_strings[properties->ai_size], global_real_argb_blue);
		}
	}
#endif
}

void debug_hints_movement(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	if (actor_debug->dynamic_hint_valid)
	{
		if (actor_debug->smash)
		{
			object_datum *object = (object_datum *)object_try_and_get_and_verify_type(actor_debug->dynamic_hint_object_index, _object_mask_all);
			if (object)
			{
				render_debug_sphere(true, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, global_real_argb_red);
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "smash", global_real_argb_red);
			}
		}
		else
		{
			real_point3d disc_point = actor_debug->dynamic_hint_marker_point;
			disc_point.z = actor->input.position.body_position.z + 0.1f;
			real_point3d offset;
			point_from_line3d(&actor_debug->dynamic_hint_marker_point, global_up3d, 0.05f, &offset);
			render_debug_sphere(true, &actor_debug->dynamic_hint_marker_point, 0.15f, global_real_argb_red);
			render_debug_vector(true, &offset, &actor_debug->dynamic_hint_marker_alignment, 0.3f, global_real_argb_red);
			render_debug_circle(true, &disc_point, global_up3d, actor_debug->dynamic_hint_radius, global_real_argb_red);
			switch (actor_debug->dynamic_hint_type)
			{
			case _hint_type_vault:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "vault", global_real_argb_red);
				break;
			case _hint_type_hoist:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "hoist", global_real_argb_red);
				break;
			default:
				break;
			}
		}
	}
}

#ifdef TAG_BUILD

/* the wall that is climbed: its normal, without the vertical part */
static bool climb_hint_find_wall_normal(real_point3d const *start, real_vector3d const *surface_normal, real_vector3d const *direction, real_vector3d const *vector, real_vector3d *normal, real distance)
{
	bool result = false;
	real_point3d point;
	collision_result collision;

	point_from_line3d(start, surface_normal, 0.05f, &point);
	point_from_line3d(&point, direction, distance, &point);

	if (collision_test_vector(CLIMB_HINT_COLLISION_FLAGS, &point, vector, NONE, NONE, &collision))
	{
		*normal = collision.plane.n;
		normal->k = 0.0f;
		if (normalize3d(normal) > 0.0f)
		{
			result = true;
		}
	}

	return result;
}

void mark_aligned_firing_point_sectors(pathfinding_data *pf_data, collision_bsp *bsp)
{
	scenario *scenario = global_scenario_get();

	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

		if (zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
		{
			for (short point_index = 0; point_index < zone->firing_points.count; point_index++)
			{
				firing_position_definition *firing_point = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, point_index, firing_position_definition);

				if (ai_reference_frame_verify(firing_point->position.reference_frame))
				{
					real_point3d position;
					real_vector3d local_normal;
					real_vector3d normal;
					collision_result collision;
					long sector_index;

					ai_point_get_position(&firing_point->position, &position);
					vector3d_from_euler_angles2d(&local_normal, &firing_point->normal);
					if (!ai_reference_frame_transform_vector(firing_point->position.reference_frame, &local_normal, &normal))
					{
						normal = local_normal;
					}

					sector_index = sector_index_from_point(pf_data, &position, &normal, NULL, collision);
					if (sector_index != NONE && sector_is_perch(pf_data, firing_point, sector_index))
					{
						sector_constructor_get(sector_index)->perch = true;
					}
				}
			}
		}
	}
}

void ai_create_user_hints(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data && pf_data->user_hints.count > 0)
	{
		user_hint_data *user_hints = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		collision_bsp *bsp = global_collision_bsp_get();
		long object_indices[2000];
		scenario *scenario;
		long object_count;

		for (short i = 0; i < user_hints->jump_hints.count; i++)
		{
			create_user_jump_hint(pf_data, user_hints, bsp, i);
		}
		for (short i = 0; i < user_hints->climb_hints.count; i++)
		{
			create_user_climb_hint(pf_data, user_hints, bsp, i);
		}
		for (short i = 0; i < user_hints->well_hints.count; i++)
		{
			create_user_well_hint(pf_data, user_hints, bsp, i);
		}

		scenario = global_scenario_get();
		object_count = find_runtime_environment_objects(scenario, object_indices, NUMBEROF(object_indices));
		for (short i = 0; i < object_count; i++)
		{
			long index = i;
			short object_type;
			collision_model_bsp_iterator iterator;

			if (object_indices[index] != NONE
				&& test_environment_object(scenario, (short)index, object_indices[index], global_structure_bsp_index, &object_type, &iterator)
				&& object_type == 1)
			{
				create_object_jump_hints(pf_data, bsp, object_indices[index]);
				create_object_climb_hints(pf_data, bsp, object_indices[index]);
			}
		}

		mark_aligned_firing_point_sectors(pf_data, bsp);
	}
}

#endif // TAG_BUILD
