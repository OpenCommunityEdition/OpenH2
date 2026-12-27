/* ---------- headers */

#include "cseries/system_headers.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cellular_automata2d.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\widgets\\cellular_automata2d.cpp"

#define CELLULAR_AUTOMATA2D_DEFINITION_TAG 'whip'

enum
{
	k_cellular_automata2d_size = 256,
	k_cellular_automata2d_layers = 16,
	k_cells_per_neighborhood = 9,
	k_neighbors_per_cell = 8,
	MAXIMUM_RULES_PER_CA = 16,
	MAXIMUM_STATES_PER_RULE = 16
};

/* ---------- macros */

#define CELL_STATE(rule_index, state_index) (((rule_index) << 4) | (state_index))
#define CELL_STATE_GET_FIRST_OF_RULE(state) ((state) & 0xF0)

/* ---------- structures */

/* The names are copied as a structure is; what the structure is called is a guess. */
struct s_cellular_automata2d_marker
{
	string_id name;
};

struct ca2d_rule_state
{
	char name[32];
	real_rgb_color color;
	short counts_as;
	short pad;
	real initial_placement_weight;
	long unused[6];
	short next_states[k_cells_per_neighborhood];
	short pad2;
};

struct ca2d_rule
{
	char name[32];
	real_rgb_color tint_color;
	long unused[8];
	tag_block states;
};

struct ca2d_definition
{
	short updates_per_second;
	short pad;
	real dead_cell_penalty;
	real live_cell_bonus;
	long unused[20];

	short height_map_width;
	short height_map_height;
	real height_map_cell_width;
	real height_map_height_scale;
	real_vector2d height_map_velocity;
	long unused2[7];
	s_cellular_automata2d_marker height_map_marker;
	unsigned long interpolation_flags;
	real_rgb_color foreground_color;
	real_rgb_color background_color;
	long unused3[19];

	short detail_map_width;
	short detail_map_height;
	real detail_map_cell_width;
	real_vector2d detail_map_velocity;
	long unused4[12];
	s_cellular_automata2d_marker detail_map_marker;
	short detail_texture_width;
	short pad2;
	long unused5[12];
	tag_reference detail_texture;
	long unused6[40];

	tag_block rules;
};

struct cellular_automata2d_cell
{
	byte value;
	byte state;
};

struct cellular_automata2d
{
	real accumulator;
	real update_period;
	byte dead_cell_penalty;
	byte live_cell_bonus;
	cellular_automata2d_cell *cells;
	cellular_automata2d_cell *row_buffer;
	bitmap_data *bitmap;

	unsigned long interpolation_flags;
	real_rgb_color foreground_color;
	real_rgb_color background_color;
	real height_map_cell_width;
	real height_map_height_scale;
	short height_map_width;
	short height_map_height;
	real_vector2d height_map_velocity;
	s_cellular_automata2d_marker height_map_marker;
	real_vector2d height_map_offset;

	byte next_states[k_cellular_automata2d_size][k_cells_per_neighborhood];
	word colors[k_cellular_automata2d_size];
	byte counts_as[k_cellular_automata2d_size];
	byte placement_weights[k_cellular_automata2d_size];

	real detail_map_cell_width;
	short detail_map_width;
	short detail_map_height;
	real_vector2d detail_map_velocity;
	long detail_texture_index;
	short detail_texture_width;
	s_cellular_automata2d_marker detail_map_marker;
	real_vector2d detail_map_offset;
	real_vector2d detail_map_cell_offset;

	bool submitted;
	bool needs_update;
};

/* ---------- prototypes */

static void cellular_automata2d_render_height_map(cellular_automata2d const *ca, real_matrix4x3 const *matrix);
static void cellular_automata2d_render_detail_map(cellular_automata2d const *ca, real_matrix4x3 const *matrix);
static void cellular_automata2d_build_rules(long definition_index, byte (*next_states)[k_cells_per_neighborhood], word *colors, byte *counts_as, byte *placement_weights);
static void cellular_automata2d_update_cells(cellular_automata2d *ca);
static void cellular_automata2d_update_offsets(cellular_automata2d *ca);
static void cellular_automata2d_update_bitmap(cellular_automata2d *ca);
static byte cellular_automata2d_random(void);
static void cellular_automata2d_place_cells(cellular_automata2d *ca, short rule_index);
static void cellular_automata2d_render_height_map_immediate(long object_index, long widget_index);
static void cellular_automata2d_render_detail_map_immediate(long object_index, long widget_index);

/* ---------- globals */

#ifdef TAG_BUILD

extern tag_reference_definition global_bitmap_reference;
extern enum_definition global_rgb_interpolation_flags;

TAG_BLOCK(states_block, MAXIMUM_STATES_PER_RULE, sizeof(struct ca2d_rule_state), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_rgb_color, "color" },
	{ _field_short_integer, "counts as:neighbors" },
	FIELD_PAD(2),
	{ _field_real, "initial placement weight" },
	FIELD_PAD(24),
	{ _field_short_block_index, "zero", &states_block },
	{ _field_short_block_index, "one", &states_block },
	{ _field_short_block_index, "two", &states_block },
	{ _field_short_block_index, "three", &states_block },
	{ _field_short_block_index, "four", &states_block },
	{ _field_short_block_index, "five", &states_block },
	{ _field_short_block_index, "six", &states_block },
	{ _field_short_block_index, "seven", &states_block },
	{ _field_short_block_index, "eight", &states_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(rules_block, MAXIMUM_RULES_PER_CA, sizeof(struct ca2d_rule), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_rgb_color, "tint color" },
	FIELD_PAD(32),
	{ _field_block, "states", &states_block },
	FIELD_TERMINATOR
};

TAG_GROUP(cellular_automata2d, CELLULAR_AUTOMATA2D_DEFINITION_TAG, 1, sizeof(struct ca2d_definition), FLAG(5), NONE, NULL)
{
	FIELD_EXPLANATION("properties", ""),
	{ _field_short_integer, "updates per second:Hz" },
	FIELD_PAD(2),
	{ _field_real, "dead cell penalty" },
	{ _field_real, "live cell bonus" },
	FIELD_PAD(80),
	FIELD_EXPLANATION("height map", ""),
	{ _field_short_integer, "width:cells" },
	{ _field_short_integer, "height:cells" },
	{ _field_real, "cell width:world units" },
	{ _field_real, "height:world units" },
	{ _field_real_vector2d, "velocity:cells/update" },
	FIELD_PAD(28),
	{ _field_old_string_id, "marker" },
	{ _field_long_flags, "interpolation flags", &global_rgb_interpolation_flags },
	{ _field_real_rgb_color, "base color" },
	{ _field_real_rgb_color, "peak color" },
	FIELD_PAD(76),
	FIELD_EXPLANATION("detail map", ""),
	{ _field_short_integer, "width:cells" },
	{ _field_short_integer, "height:cells" },
	{ _field_real, "cell width:world units" },
	{ _field_real_vector2d, "velocity:cells/update" },
	FIELD_PAD(48),
	{ _field_old_string_id, "marker" },
	{ _field_short_integer, "texture width:cells" },
	FIELD_PAD(2),
	FIELD_PAD(48),
	{ _field_tag_reference, "texture", &global_bitmap_reference },
	FIELD_PAD(160),
	{ _field_block, "rules", &rules_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

static cellular_automata2d *global_cellular_automata2d;

static unsigned long cellular_automata2d_random_seed = 'uber';


/* ---------- public code */

long cellular_automata2d_new(long definition_index)
{
	ca2d_definition const *definition = (ca2d_definition const *)tag_get(CELLULAR_AUTOMATA2D_DEFINITION_TAG, definition_index);
	long result = NONE;

	global_cellular_automata2d = (cellular_automata2d *)match_malloc(THIS_FILE, 227, sizeof(cellular_automata2d));

	if (global_cellular_automata2d)
	{
		cellular_automata2d *ca = global_cellular_automata2d;
		bool success = true;

		ca->accumulator = 0.0f;
		ca->update_period = definition->updates_per_second > 0 ? 1.0f / (real)definition->updates_per_second : 0.1f;
		ca->needs_update = true;
		ca->submitted = false;
		ca->dead_cell_penalty = (byte)(definition->dead_cell_penalty * 255.0f);
		ca->live_cell_bonus = (byte)(definition->live_cell_bonus * 255.0f);
		ca->height_map_height_scale = definition->height_map_height_scale;
		ca->interpolation_flags = definition->interpolation_flags;
		ca->foreground_color = definition->foreground_color;
		ca->background_color = definition->background_color;
		ca->height_map_cell_width = definition->height_map_cell_width;
		ca->height_map_height_scale = definition->height_map_height_scale;
		ca->height_map_width = definition->height_map_width;
		ca->height_map_height = definition->height_map_height;
		ca->height_map_velocity = definition->height_map_velocity;
		ca->height_map_marker = definition->height_map_marker;
		ca->height_map_offset.i = ca->height_map_offset.j = 0.0f;
		ca->detail_texture_index = definition->detail_texture.index;
		ca->detail_texture_width = definition->detail_texture_width;
		ca->detail_map_cell_width = definition->detail_map_cell_width;
		ca->detail_map_width = definition->detail_map_width;
		ca->detail_map_height = definition->detail_map_height;
		ca->detail_map_velocity = definition->detail_map_velocity;
		ca->detail_map_marker = definition->detail_map_marker;
		ca->detail_map_offset.i = ca->detail_map_offset.j = 0.0f;

		cellular_automata2d_build_rules(definition_index, ca->next_states, ca->colors, ca->counts_as, ca->placement_weights);

		ca->cells = (cellular_automata2d_cell *)match_malloc(THIS_FILE, 268, k_cellular_automata2d_size * k_cellular_automata2d_size * sizeof(cellular_automata2d_cell));
		ca->row_buffer = (cellular_automata2d_cell *)match_malloc(THIS_FILE, 269, 2 * k_cellular_automata2d_size * sizeof(cellular_automata2d_cell));

		if (ca->cells && ca->row_buffer)
		{
			cellular_automata2d_place_cells(ca, 0);
		}
		else
		{
			success = false;
		}

		ca->bitmap = bitmap_2d_new(k_cellular_automata2d_size, k_cellular_automata2d_size, 0, _bitmap_format_a4r4g4b4, FLAG(_bitmap_linear_bit));

		if (ca->bitmap && rasterizer_bitmap_new(ca->bitmap))
		{
		}
		else
		{
			success = false;
		}

		if (success)
		{
			result = 1;
		}
	}

	return result;
}

void cellular_automata2d_delete(void)
{
	cellular_automata2d *ca = global_cellular_automata2d;

	match_assert(THIS_FILE, 305, ca);

	bitmap_delete(ca->bitmap);
	match_free(THIS_FILE, 308, ca->cells);
	match_free(THIS_FILE, 309, ca->row_buffer);
	match_free(THIS_FILE, 310, ca);
	global_cellular_automata2d = NULL;
}

void cellular_automata2d_submit(long object_index, long widget_index)
{
	cellular_automata2d *ca = global_cellular_automata2d;
	object_marker height_map_marker;
	object_marker detail_map_marker;

	match_assert(THIS_FILE, 323, ca);

	ca->submitted = true;

	object_get_markers_by_string_id(object_index, ca->height_map_marker.name, &height_map_marker, 1);
	rasterizer_widget_submit(object_index, widget_index, &height_map_marker.matrix.position, cellular_automata2d_render_height_map_immediate, "cellular_automata2d heightmap");

	object_get_markers_by_string_id(object_index, ca->detail_map_marker.name, &detail_map_marker, 1);
	rasterizer_widget_submit(object_index, widget_index, &detail_map_marker.matrix.position, cellular_automata2d_render_detail_map_immediate, "cellular_automata2d detailmap");
}

void cellular_automata2d_update(real dt)
{
	cellular_automata2d *ca = global_cellular_automata2d;

	if (ca && ca->submitted)
	{
		bool update = false;

		if (ca->needs_update)
		{
			update = true;
		}
		else
		{
			ca->accumulator += dt;

			if (ca->accumulator > ca->update_period)
			{
				ca->accumulator -= ca->update_period;

				if (ca->accumulator > ca->update_period)
				{
					ca->accumulator = ca->update_period;
				}

				update = true;
			}
		}

		if (update)
		{
			cellular_automata2d_update_cells(ca);
			cellular_automata2d_update_bitmap(ca);
			cellular_automata2d_update_offsets(ca);
			ca->needs_update = false;
		}

		ca->submitted = false;
	}
}

/* ---------- private code */

static void cellular_automata2d_render_height_map_immediate(long object_index, long widget_index)
{
	cellular_automata2d const *ca = global_cellular_automata2d;
	object_marker height_map_marker;

	match_assert(THIS_FILE, 433, ca);

	object_get_markers_by_string_id(object_index, ca->height_map_marker.name, &height_map_marker, 1);
	cellular_automata2d_render_height_map(ca, &height_map_marker.matrix);
}

static void cellular_automata2d_render_height_map(cellular_automata2d const *ca, real_matrix4x3 const *matrix)
{
	rasterizer_widget_begin(
		_rasterizer_widget_type_world_space,
		_rasterizer_widget_blend_mode_alpha_test_vertex_alpha,
		FLAG(_rasterizer_widget_two_sided_bit) | FLAG(_rasterizer_widget_zbuffer_bit) | FLAG(_rasterizer_widget_zbuffer_write_bit));

	bool failed = rasterizer_widget_set_texture_direct(0, ca->bitmap, 0);

	if (failed)
	{
	}
	else
	{
		real_rectangle2d uv_bounds;

		uv_bounds.x0 = ca->height_map_offset.i;
		uv_bounds.x1 = (real)ca->height_map_width / (real)k_cellular_automata2d_size + uv_bounds.x0;
		uv_bounds.y0 = ca->height_map_offset.j;
		uv_bounds.y1 = (real)ca->height_map_height / (real)k_cellular_automata2d_size + uv_bounds.y0;

		short layer_index;

		for (layer_index = k_cellular_automata2d_layers - 1; layer_index >= 1; layer_index--)
		{
			real_point3d world_points[4];
			real_vector2d texture_uvs[4];
			real_argb_color color;
			real layer_fraction = (real)layer_index / (real)(k_cellular_automata2d_layers - 1);

			texture_uvs[0].i = uv_bounds.x0;
			texture_uvs[0].j = uv_bounds.y0;
			texture_uvs[1].i = uv_bounds.x1;
			texture_uvs[1].j = uv_bounds.y0;
			texture_uvs[2].i = uv_bounds.x1;
			texture_uvs[2].j = uv_bounds.y1;
			texture_uvs[3].i = uv_bounds.x0;
			texture_uvs[3].j = uv_bounds.y1;

			world_points[0] = matrix->position;
			point_from_line3d(&world_points[0], &matrix->forward, ((real)ca->height_map_width * ca->height_map_cell_width), &world_points[1]);
			point_from_line3d(&world_points[1], &matrix->left, ((real)ca->height_map_height * ca->height_map_cell_width), &world_points[2]);
			point_from_line3d(&world_points[0], &matrix->left, ((real)ca->height_map_height * ca->height_map_cell_width), &world_points[3]);


			point_from_line3d(&world_points[0], &matrix->up, layer_fraction * ca->height_map_height_scale, &world_points[0]);
			point_from_line3d(&world_points[1], &matrix->up, layer_fraction * ca->height_map_height_scale, &world_points[1]);
			point_from_line3d(&world_points[2], &matrix->up, layer_fraction * ca->height_map_height_scale, &world_points[2]);
			point_from_line3d(&world_points[3], &matrix->up, layer_fraction * ca->height_map_height_scale, &world_points[3]);

			rgb_colors_interpolate(&color.rgb, ca->interpolation_flags, &ca->foreground_color, &ca->background_color, layer_fraction);
			color.alpha = 1.0f;
			rasterizer_widget_set_color(&color);
			rasterizer_widget_set_alpha_test(6, (real)((layer_index << 4) | layer_index) / 255.0f);
			rasterizer_widget_draw_quad(world_points, texture_uvs, NULL, NULL);
		}
	}

	rasterizer_widget_end();
}

static void cellular_automata2d_render_detail_map_immediate(long object_index, long widget_index)
{
	cellular_automata2d const *ca = global_cellular_automata2d;
	object_marker detail_map_marker;

	match_assert(THIS_FILE, 517, ca);

	object_get_markers_by_string_id(object_index, ca->detail_map_marker.name, &detail_map_marker, 1);
	cellular_automata2d_render_detail_map(ca, &detail_map_marker.matrix);
}

static void cellular_automata2d_render_detail_map(cellular_automata2d const *ca, real_matrix4x3 const *matrix)
{
	rasterizer_widget_begin(
		_rasterizer_widget_type_world_space,
		_rasterizer_widget_blend_mode_additive_two_textures,
		FLAG(_rasterizer_widget_two_sided_bit) | FLAG(_rasterizer_widget_zbuffer_bit));

	bool failed = rasterizer_widget_set_texture_direct(0, ca->bitmap, FLAG(_rasterizer_widget_texture_point_sample_bit)) ||
		rasterizer_widget_set_texture(1, ca->detail_texture_index, 0, 0);

	if (failed)
	{
	}
	else
	{
		real_point3d world_points[4];
		real_vector2d texture_uvs[4];
		real_vector2d detail_texture_uvs[4];
		real cell_width = ca->detail_map_cell_width;
		real half_cell_width = cell_width * 0.5f;
		real detail_u = (real)ca->detail_map_width / (real)ca->detail_texture_width;
		real detail_v = (real)ca->detail_map_height / (real)ca->detail_texture_width;
		real detail_cell = 1.0f / (real)ca->detail_texture_width;
		real_rectangle2d uv_bounds;

		uv_bounds.x0 = ca->detail_map_cell_offset.i;
		uv_bounds.x1 = (real)ca->detail_map_width / (real)k_cellular_automata2d_size + uv_bounds.x0;
		uv_bounds.y0 = ca->detail_map_cell_offset.j;
		uv_bounds.y1 = (real)ca->detail_map_height / (real)k_cellular_automata2d_size + uv_bounds.y0;

		short dimension;

		for (dimension = 0; dimension < 3; dimension++)
		{

			short slice_index;
			short integer_u_max;

			switch (dimension)
			{
			case 0:
				integer_u_max = ca->detail_map_width;
				break;
			case 1:
				integer_u_max = ca->detail_map_height;
				break;
			case 2:
				integer_u_max = 1;
				break;
			default:
				match_vassert(THIS_FILE, 573, false, "unreachable");
			}

			for (slice_index = 0; slice_index < integer_u_max; slice_index++)
			{
				real slice0 = (real)slice_index / (real)k_cellular_automata2d_size;
				real slice1 = slice0 + (1.0f / k_cellular_automata2d_size);
				real slice_offset = (real)slice_index * cell_width;

				switch (dimension)
				{
				case 0:
					texture_uvs[0].j = uv_bounds.y0;
					texture_uvs[0].i = uv_bounds.x0 + slice0;
					texture_uvs[1].j = uv_bounds.y1;
					texture_uvs[1].i = uv_bounds.x0 + slice0;
					texture_uvs[2].j = uv_bounds.y1;
					texture_uvs[2].i = uv_bounds.x0 + slice1;
					texture_uvs[3].j = uv_bounds.y0;
					texture_uvs[3].i = uv_bounds.x0 + slice1;
					break;
				case 1:
					texture_uvs[0].i = uv_bounds.x0;
					texture_uvs[0].j = uv_bounds.y0 + slice0;
					texture_uvs[1].i = uv_bounds.x1;
					texture_uvs[1].j = uv_bounds.y0 + slice0;
					texture_uvs[2].i = uv_bounds.x1;
					texture_uvs[2].j = uv_bounds.y0 + slice1;
					texture_uvs[3].i = uv_bounds.x0;
					texture_uvs[3].j = uv_bounds.y0 + slice1;
					break;
				case 2:
					texture_uvs[0].i = uv_bounds.x0;
					texture_uvs[0].j = uv_bounds.y0;
					texture_uvs[1].i = uv_bounds.x1;
					texture_uvs[1].j = uv_bounds.y0;
					texture_uvs[2].i = uv_bounds.x1;
					texture_uvs[2].j = uv_bounds.y1;
					texture_uvs[3].i = uv_bounds.x0;
					texture_uvs[3].j = uv_bounds.y1;
					break;
				}

				switch (dimension)
				{
				case 0:
					detail_texture_uvs[0].i = 0.0f;
					detail_texture_uvs[0].j = 0.0f;
					detail_texture_uvs[1].i = detail_v;
					detail_texture_uvs[1].j = 0.0f;
					detail_texture_uvs[2].i = detail_v;
					detail_texture_uvs[2].j = detail_cell;
					detail_texture_uvs[3].i = 0.0f;
					detail_texture_uvs[3].j = detail_cell;
					break;
				case 1:
					detail_texture_uvs[0].i = 0.0f;
					detail_texture_uvs[0].j = 0.0f;
					detail_texture_uvs[1].i = detail_u;
					detail_texture_uvs[1].j = 0.0f;
					detail_texture_uvs[2].i = detail_u;
					detail_texture_uvs[2].j = detail_cell;
					detail_texture_uvs[3].i = 0.0f;
					detail_texture_uvs[3].j = detail_cell;
					break;
				case 2:
					detail_texture_uvs[0].i = 0.0f;
					detail_texture_uvs[0].j = 0.0f;
					detail_texture_uvs[1].i = detail_u;
					detail_texture_uvs[1].j = 0.0f;
					detail_texture_uvs[2].i = detail_u;
					detail_texture_uvs[2].j = detail_v;
					detail_texture_uvs[3].i = 0.0f;
					detail_texture_uvs[3].j = detail_v;
					break;
				}

				switch (dimension)
				{
				case 0:
					world_points[0] = matrix->position;
					point_from_line3d(&world_points[0], &matrix->left, ((real)ca->detail_map_height * ca->detail_map_cell_width), &world_points[1]);
					point_from_line3d(&world_points[1], &matrix->up, cell_width, &world_points[2]);
					point_from_line3d(&world_points[0], &matrix->up, cell_width, &world_points[3]);
					point_from_line3d(&world_points[0], &matrix->forward, (half_cell_width + slice_offset), &world_points[0]);
					point_from_line3d(&world_points[1], &matrix->forward, (half_cell_width + slice_offset), &world_points[1]);
					point_from_line3d(&world_points[2], &matrix->forward, (half_cell_width + slice_offset), &world_points[2]);
					point_from_line3d(&world_points[3], &matrix->forward, (half_cell_width + slice_offset), &world_points[3]);
					break;
				case 1:
					world_points[0] = matrix->position;
					point_from_line3d(&world_points[0], &matrix->forward, ((real)ca->detail_map_width * ca->detail_map_cell_width), &world_points[1]);
					point_from_line3d(&world_points[1], &matrix->up, cell_width, &world_points[2]);
					point_from_line3d(&world_points[0], &matrix->up, cell_width, &world_points[3]);
					point_from_line3d(&world_points[0], &matrix->left, (half_cell_width + slice_offset), &world_points[0]);
					point_from_line3d(&world_points[1], &matrix->left, (half_cell_width + slice_offset), &world_points[1]);
					point_from_line3d(&world_points[2], &matrix->left, (half_cell_width + slice_offset), &world_points[2]);
					point_from_line3d(&world_points[3], &matrix->left, (half_cell_width + slice_offset), &world_points[3]);
					break;
				case 2:
					world_points[0] = matrix->position;
					point_from_line3d(&world_points[0], &matrix->forward, ((real)ca->detail_map_width * ca->detail_map_cell_width), &world_points[1]);
					point_from_line3d(&world_points[1], &matrix->left, ((real)ca->detail_map_height * ca->detail_map_cell_width), &world_points[2]);
					point_from_line3d(&world_points[0], &matrix->left, ((real)ca->detail_map_height * ca->detail_map_cell_width), &world_points[3]);
					point_from_line3d(&world_points[0], &matrix->up, half_cell_width, &world_points[0]);
					point_from_line3d(&world_points[1], &matrix->up, half_cell_width, &world_points[1]);
					point_from_line3d(&world_points[2], &matrix->up, half_cell_width, &world_points[2]);
					point_from_line3d(&world_points[3], &matrix->up, half_cell_width, &world_points[3]);
					break;
				}

				rasterizer_widget_draw_quad(world_points, texture_uvs, detail_texture_uvs, NULL);
			}
		}
	}

	rasterizer_widget_end();
}

static void cellular_automata2d_build_rules(long definition_index, byte (*next_states)[k_cells_per_neighborhood], word *colors, byte *counts_as, byte *placement_weights)
{
	ca2d_definition const *definition = (ca2d_definition const *)tag_get(CELLULAR_AUTOMATA2D_DEFINITION_TAG, definition_index);

	csmemset(next_states, 0, k_cellular_automata2d_size * k_cells_per_neighborhood);
	csmemset(colors, NONE, k_cellular_automata2d_size * sizeof(word));
	csmemset(counts_as, 0, k_cellular_automata2d_size);
	csmemset(placement_weights, NONE, k_cellular_automata2d_size);

	for (short rule_index = 0; rule_index < definition->rules.count; rule_index++)
	{
		ca2d_rule const *rule = TAG_BLOCK_GET_ELEMENT(&definition->rules, rule_index, ca2d_rule);
		short state_index;

		for (state_index = 0; state_index < rule->states.count; state_index++)
		{
			ca2d_rule_state const *state = TAG_BLOCK_GET_ELEMENT(&rule->states, state_index, ca2d_rule_state);
			byte count = state_index == 0 ? 0 : state->counts_as;

			if (count > k_neighbors_per_cell)
			{
				count = k_neighbors_per_cell;
			}

			counts_as[(rule_index << 4) | state_index] = count;

			colors[(rule_index << 4) | state_index] = (word)(
				(real_to_long_round(rule->tint_color.red * 15.0f * state->color.red) << 8) |
				(real_to_long_round(rule->tint_color.green * 15.0f * state->color.green) << 4) |
				real_to_long_round(rule->tint_color.blue * 15.0f * state->color.blue));

			for (short neighbor_count = 0; neighbor_count <= k_neighbors_per_cell; neighbor_count++)
			{
				next_states[(rule_index << 4) | state_index][neighbor_count] = state->next_states[neighbor_count] == NONE || state->next_states[neighbor_count] == 0 ? 0 : CELL_STATE(rule_index, state->next_states[neighbor_count]);
			}
		}

		real total_weight = 0.0f;
		byte weight = 0;

		for (state_index = 0; state_index < rule->states.count; state_index++)
		{
			ca2d_rule_state const *state = TAG_BLOCK_GET_ELEMENT(&rule->states, state_index, ca2d_rule_state);

			total_weight += state->initial_placement_weight;
		}

		if (total_weight > 0.0f)
		{
			for (state_index = 0; state_index < rule->states.count; state_index++)
			{
				ca2d_rule_state const *state = TAG_BLOCK_GET_ELEMENT(&rule->states, state_index, ca2d_rule_state);

				weight += state->initial_placement_weight * 255.0f / total_weight;

				if (state_index == rule->states.count - 1)
				{
					weight = UNSIGNED_CHAR_MAX;
				}

				placement_weights[(rule_index << 4) | state_index] = weight;
			}
		}
	}
}

static void cellular_automata2d_update_cells(cellular_automata2d *ca)
{
	byte dead_cell_penalty = ca->dead_cell_penalty;
	byte live_cell_bonus = ca->live_cell_bonus;
	byte maximum_value = ~live_cell_bonus;
	byte (*next_states)[k_cells_per_neighborhood] = ca->next_states;
	byte const *counts_as = ca->counts_as;
	cellular_automata2d_cell *cells = ca->cells;
	cellular_automata2d_cell const *cell = cells;
	short x, y;

	for (y = 0; y < k_cellular_automata2d_size; y++)
	{
		cellular_automata2d_cell *new_cell = &ca->row_buffer[(y & 1) * k_cellular_automata2d_size];

		for (x = 0; x < k_cellular_automata2d_size; x++, cell++, new_cell++)
		{
			byte lowest_neighbor_gene = UNSIGNED_CHAR_MAX;
			short neighbor_count = 0;

			for (short neighbor_index = 0; neighbor_index < k_neighbors_per_cell; neighbor_index++)
			{
				cellular_automata2d_cell const *neighbor = &cells[(((y + direction_delta_y[neighbor_index]) & (k_cellular_automata2d_size - 1)) << 8) + ((x + direction_delta_x[neighbor_index]) & (k_cellular_automata2d_size - 1))];
				if (neighbor->state)
				{
					if (lowest_neighbor_gene > neighbor->state)
					{
						lowest_neighbor_gene = neighbor->state;
					}

					neighbor_count += counts_as[neighbor->state];
				}
			}

			if (neighbor_count > k_neighbors_per_cell)
			{
				neighbor_count = k_neighbors_per_cell;
			}

			if (cell->state == 0 && neighbor_count > 0)
			{
				match_assert(THIS_FILE, 808, lowest_neighbor_gene!=SHORT_MAX);

				new_cell->state = next_states[CELL_STATE_GET_FIRST_OF_RULE(lowest_neighbor_gene)][neighbor_count];
			}
			else
			{
				new_cell->state = next_states[cell->state][neighbor_count];
			}

			long value;

			if (new_cell->state == 0)
			{
				value = cell->value < dead_cell_penalty ? 0 : cell->value - dead_cell_penalty;
			}
			else
			{
				value = cell->value >= maximum_value ? maximum_value : cell->value + live_cell_bonus;
			}

			new_cell->value = (byte)value;
		}

		/* A row is written back when the row below no longer needs it. */
		if (y > 0)
		{
			csmemcpy(&cells[(y - 1) * k_cellular_automata2d_size], &ca->row_buffer[((y - 1) & 1) * k_cellular_automata2d_size], k_cellular_automata2d_size * sizeof(cellular_automata2d_cell));
		}
	}

	csmemcpy(&cells[(y - 1) * k_cellular_automata2d_size], &ca->row_buffer[((y - 1) & 1) * k_cellular_automata2d_size], k_cellular_automata2d_size * sizeof(cellular_automata2d_cell));
}

static void cellular_automata2d_update_offsets(cellular_automata2d *ca)
{
	ca->height_map_offset.i = (real)fmod(1.0f + ca->height_map_offset.i + ca->height_map_velocity.i / (real)k_cellular_automata2d_size, 1.0f);
	ca->height_map_offset.j = (real)fmod(1.0f + ca->height_map_offset.j + ca->height_map_velocity.j / (real)k_cellular_automata2d_size, 1.0f);
	ca->detail_map_offset.i = (real)fmod(1.0f + ca->detail_map_offset.i + ca->detail_map_velocity.i / (real)k_cellular_automata2d_size, 1.0f);
	ca->detail_map_offset.j = (real)fmod(1.0f + ca->detail_map_offset.j + ca->detail_map_velocity.j / (real)k_cellular_automata2d_size, 1.0f);
	ca->detail_map_cell_offset.i = (real)floor(ca->detail_map_offset.i * (real)k_cellular_automata2d_size) / (real)k_cellular_automata2d_size;
	ca->detail_map_cell_offset.j = (real)floor(ca->detail_map_offset.j * (real)k_cellular_automata2d_size) / (real)k_cellular_automata2d_size;
}

static void cellular_automata2d_update_bitmap(cellular_automata2d *ca)
{
	word const *colors = ca->colors;
	cellular_automata2d_cell const *cell = ca->cells;
	word *pixel = (word *)ca->bitmap->base_address;
	short x, y;

	for (y = 0; y < k_cellular_automata2d_size; y++)
	{
		for (x = 0; x < k_cellular_automata2d_size; x++, pixel++, cell++)
		{
			*pixel = ((cell->value << 8) & 0xF000) | colors[cell->state];
		}
	}

	rasterizer_bitmap_changed(ca->bitmap);
}

static byte cellular_automata2d_random(void)
{
	cellular_automata2d_random_seed = cellular_automata2d_random_seed * 1664525 + 1013904223;

	return (byte)(cellular_automata2d_random_seed >> 24);
}

static void cellular_automata2d_place_cells(cellular_automata2d *ca, short rule_index)
{
	cellular_automata2d_cell *cell = ca->cells;
	short x, y;

	for (y = 0; y < k_cellular_automata2d_size; y++)
	{
		for (x = 0; x < k_cellular_automata2d_size; x++, cell++)
		{
			cell->value = 0;

			short state_index;
			byte random_value = cellular_automata2d_random();

			for (state_index = 0; state_index < MAXIMUM_STATES_PER_RULE; state_index++)
			{
				if (random_value <= ca->placement_weights[CELL_STATE(rule_index, state_index)])
				{
					cell->state = state_index == 0 ? 0 : CELL_STATE(rule_index, state_index);
					break;
				}
			}
		}
	}
}
