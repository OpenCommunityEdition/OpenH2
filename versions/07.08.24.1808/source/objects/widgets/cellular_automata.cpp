/* ---------- headers */

#include "cseries/system_headers.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/texture_page.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cellular_automata.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\widgets\\cellular_automata.cpp"

#define CELLULAR_AUTOMATA_DEFINITION_TAG 'devo'

enum
{
	k_minimum_cells_per_dimension = 3,
	k_maximum_cells_per_dimension = 128,
	k_initial_bitmap_size = 512,
	k_neighbor_directions = 26,
	k_neighbors_per_search = 8,
	k_random_directions = 256 + k_neighbors_per_search - 1,
	k_maximum_infection_gene_difference = 2
};

/* ---------- structures */

/* The name is copied as a structure is; what the structure is called is a guess. */
struct s_cellular_automata_marker
{
	string_id name;
};

struct ca_definition
{
	short updates_per_second;
	short x_count;
	short y_count;
	short z_count;
	real x_spacing;
	real y_spacing;
	real z_spacing;
	long unused[8];
	s_cellular_automata_marker marker;

	real cell_birth_chance;
	long unused2[8];
	long cell_gene_mutates_1_in;
	long virus_gene_mutates_1_in;
	long unused3[8];

	short infected_cell_lifespan[2];
	short minimum_infection_age;
	short pad;
	real cell_infection_chance;
	real infection_threshold;
	long unused4[8];

	real new_cell_filled_chance;
	real new_cell_infected_chance;
	long unused5[8];

	real detail_texture_change_chance;
	long unused6[8];
	short detail_texture_width;
	short pad2;
	tag_reference detail_texture;
	long unused7[8];
	tag_reference mask_bitmap;
	long unused8[60];
};

/* The age of a cell is 0 when it is empty, and negative when it is infected: then it counts up to its death. */
struct cellular_automata_cell
{
	byte genes[2];
	char age;
	byte virus_gene;
};

struct cellular_automata_layer
{
	long pixel_offset;
	real u0;
	real u1;
	real v0;
	real v1;
	real detail_u0;
	real detail_u1;
	real detail_v0;
	real detail_v1;
};

struct cellular_automata_dimension
{
	short width;
	short height;
	cellular_automata_layer layers[k_maximum_cells_per_dimension + 1];
};

struct cellular_automata
{
	real accumulator;
	real update_period;
	real x_size;
	real y_size;
	real z_size;
	real x_spacing;
	real y_spacing;
	real z_spacing;
	short x_count;
	short y_count;
	short z_count;
	long last_x;
	long last_y;
	long last_z;
	long last_row_offset;
	long cells_per_plane;
	long last_plane_offset;
	long cell_count;

	char minimum_infection_age;
	byte infection_threshold;
	short unused;
	byte cell_infection_chance;
	byte cell_birth_chance;
	unsigned long cell_gene_mutates_1_in;
	unsigned long virus_gene_mutates_1_in;
	byte new_cell_filled_chance;
	byte new_cell_infected_chance;
	byte infected_cell_lifespan[2];

	short layer_counts[3];
	cellular_automata_cell *cells;
	cellular_automata_cell *plane_buffer;
	bitmap_data *bitmap;

	byte detail_texture_change_chance;
	short detail_texture_width;
	real detail_texture_cell_size;
	long detail_texture_index;
	long mask_bitmap_index;
	s_cellular_automata_marker marker;
	bool needs_update;

	cellular_automata_dimension dimensions[3];
};

struct cellular_automata_direction
{
	char x;
	char y;
	char z;
	char pad;
};

/* ---------- prototypes */

static void cellular_automata_render(cellular_automata const *ca, real_point3d const *position, real_vector3d const *forward, real_vector3d const *left, real_vector3d const *up);
static cellular_automata_cell const *cellular_automata_get_neighbor(cellular_automata const *ca, cellular_automata_cell const *cell, short x, short y, short z, short direction_index);
static word cellular_automata_get_pixel(cellular_automata_cell const *cell, cellular_automata_cell const *previous_cell);
static byte cellular_automata_random(void);
static byte cellular_automata_random_boolean(void);
static byte cellular_automata_random_chance(byte chance);
static byte cellular_automata_mutate_gene(byte gene);
static byte cellular_automata_random_range(byte lower_bound, byte upper_bound);
static void cellular_automata_build_bit_counts(void);
static char cellular_automata_count_bits(byte value);
static void cellular_automata_render_immediate(long object_index, long widget_index);
static void cellular_automata_update_cell(cellular_automata const *ca, cellular_automata_cell const *cell, cellular_automata_cell *new_cell, short x, short y, short z);
static void cellular_automata_place_cells(cellular_automata *ca);
static void cellular_automata_build_random_directions(void);
static void cellular_automata_update_bitmap(cellular_automata *ca);
static void cellular_automata_update_cells(cellular_automata *ca);

/* ---------- globals */

static char global_bit_counts[256];
static char global_random_directions[k_random_directions];
static cellular_automata *global_cellular_automata;
static bool global_ca_submitted;
static bool global_ca_initialized;
static bool global_ca_render_ground_only;
static unsigned long global_virus_gene_counter;
static unsigned long global_father_gene_counter;
static unsigned long global_mother_gene_counter;

static cellular_automata_direction global_neighbor_directions[k_neighbor_directions] =
{
	{ -1, -1, -1 },
	{ 1, 1, 0 },
	{ 1, 1, 1 },
	{ 0, 1, -1 },
	{ -1, 1, 1 },
	{ 0, 0, 1 },
	{ 1, 0, 1 },
	{ -1, -1, 1 },
	{ -1, 1, -1 },
	{ 1, -1, -1 },
	{ -1, 1, 0 },
	{ 0, -1, 1 },
	{ 1, 0, -1 },
	{ 0, 1, 1 },
	{ -1, 0, 0 },
	{ 1, -1, 0 },
	{ 1, -1, 1 },
	{ 1, 1, -1 },
	{ -1, 0, -1 },
	{ 0, 1, 0 },
	{ -1, -1, 0 },
	{ 1, 0, 0 },
	{ 0, -1, 0 },
	{ -1, 0, 1 },
	{ 0, 0, -1 },
	{ 0, -1, -1 }
};

#ifdef TAG_BUILD

extern tag_reference_definition global_bitmap_reference;

TAG_GROUP(cellular_automata, CELLULAR_AUTOMATA_DEFINITION_TAG, 2, sizeof(struct ca_definition), FLAG(5), NONE, NULL)
{
	FIELD_EXPLANATION("parameters", ""),
	{ _field_short_integer, "updates per second:Hz" },
	{ _field_short_integer, "x (width):cells" },
	{ _field_short_integer, "y (depth):cells" },
	{ _field_short_integer, "z (height):cells" },
	{ _field_real, "x (width):world units" },
	{ _field_real, "y (depth):world units" },
	{ _field_real, "z (height):world units" },
	FIELD_PAD(32),
	{ _field_old_string_id, "marker" },
	FIELD_EXPLANATION("cell birth", ""),
	{ _field_real_fraction, "cell birth chance:[0,1]" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("gene mutation", ""),
	{ _field_long_integer, "cell gene mutates 1 in:times" },
	{ _field_long_integer, "virus gene mutations 1 in:times" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("cell infection", ""),
	{ _field_short_integer_bounds, "infected cell lifespan:updates#the lifespan of a cell once infected" },
	{ _field_short_integer, "minimum infection age:updates#no cell can be infected before it has been alive this number of updates" },
	FIELD_PAD(2),
	{ _field_real_fraction, "cell infection chance:[0,1]" },
	{ _field_real_fraction, "infection threshold:[0,1]#0.0 is most difficult for the virus, 1.0 means any virus can infect any cell" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("initial state", ""),
	{ _field_real_fraction, "new cell filled chance:[0,1]" },
	{ _field_real_fraction, "new cell infected chance:[0,1]" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("detail texture", ""),
	{ _field_real_fraction, "detail texture change chance:[0,1]" },
	FIELD_PAD(32),
	{ _field_short_integer, "detail texture width:cells#the number of cells repeating across the detail texture in both dimensions" },
	FIELD_PAD(2),
	{ _field_tag_reference, "detail texture", &global_bitmap_reference },
	FIELD_EXPLANATION("mask texture", ""),
	FIELD_PAD(32),
	{ _field_tag_reference, "mask bitmap", &global_bitmap_reference },
	FIELD_PAD(240),
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

static unsigned long cellular_automata_random_seed = 'blam';

/* ---------- public code */

void cellular_automata_initialize(void)
{
	cellular_automata_build_random_directions();
	cellular_automata_build_bit_counts();
	global_cellular_automata = (cellular_automata *)match_malloc(THIS_FILE, 211, sizeof(cellular_automata));
}

void cellular_automata_dispose(void)
{
	if (global_cellular_automata)
	{
		match_free(THIS_FILE, 223, global_cellular_automata);
	}
}

void cellular_automata_initialize_for_new_map(void)
{
	global_ca_initialized = false;
}

void cellular_automata_dispose_from_old_map(void)
{
	if (global_ca_initialized)
	{
		cellular_automata_delete(1);
	}
}

long cellular_automata_new(long definition_index)
{
	struct ca_definition const *ca_definition = (struct ca_definition const *)tag_get(CELLULAR_AUTOMATA_DEFINITION_TAG, definition_index);
	cellular_automata *ca = global_cellular_automata;
	long result = NONE;

	if (!global_ca_initialized)
	{
		match_assert(THIS_FILE, 255, ca_definition);

		short bitmap_size = k_initial_bitmap_size;
		bool success = true;
		texture_page *page;
		long texture_indices[3][k_maximum_cells_per_dimension];

		ca->accumulator = 0.0f;
		ca->update_period = ca_definition->updates_per_second > 0 ? 1.0f / (real)ca_definition->updates_per_second : 0.1f;
		ca->x_count = PIN(ca_definition->x_count, k_minimum_cells_per_dimension, k_maximum_cells_per_dimension);
		ca->last_x = ca->x_count - 1;
		ca->y_count = PIN(ca_definition->y_count, k_minimum_cells_per_dimension, k_maximum_cells_per_dimension);
		ca->last_y = ca->y_count - 1;
		ca->z_count = PIN(ca_definition->z_count, k_minimum_cells_per_dimension, k_maximum_cells_per_dimension);
		ca->last_z = ca->z_count - 1;
		ca->last_row_offset = ca->x_count * ca->last_y;
		ca->cells_per_plane = ca->x_count * ca->y_count;
		ca->last_plane_offset = ca->cells_per_plane * ca->last_z;
		ca->cell_count = ca->z_count * ca->cells_per_plane;
		ca->layer_counts[0] = ca->x_count;
		ca->layer_counts[1] = ca->y_count;
		ca->layer_counts[2] = ca->z_count;
		ca->x_spacing = ca_definition->x_spacing;
		ca->y_spacing = ca_definition->y_spacing;
		ca->z_spacing = ca_definition->z_spacing;
		ca->x_size = (real)ca->x_count * ca->x_spacing;
		ca->y_size = (real)ca->y_count * ca->y_spacing;
		ca->z_size = (real)ca->z_count * ca->z_spacing;
		ca->needs_update = true;
		ca->cell_gene_mutates_1_in = ca_definition->cell_gene_mutates_1_in;
		ca->virus_gene_mutates_1_in = ca_definition->virus_gene_mutates_1_in;
		ca->detail_texture_change_chance = (byte)(ca_definition->detail_texture_change_chance * 255.0f);
		ca->cell_infection_chance = (byte)(ca_definition->cell_infection_chance * 255.0f);
		ca->cell_birth_chance = (byte)(ca_definition->cell_birth_chance * 255.0f);
		ca->new_cell_filled_chance = (byte)(ca_definition->new_cell_filled_chance * 255.0f);
		ca->new_cell_infected_chance = (byte)(ca_definition->new_cell_infected_chance * 255.0f);
		ca->infected_cell_lifespan[0] = (byte)ca_definition->infected_cell_lifespan[0];
		ca->infected_cell_lifespan[1] = (byte)ca_definition->infected_cell_lifespan[1];
		ca->minimum_infection_age = (char)ca_definition->minimum_infection_age;
		ca->infection_threshold = (byte)(ca_definition->infection_threshold * 8.0f);
		ca->detail_texture_width = ca_definition->detail_texture_width;
		ca->detail_texture_cell_size = 1.0f / (real)ca->detail_texture_width;
		ca->detail_texture_index = ca_definition->detail_texture.index;
		ca->mask_bitmap_index = ca_definition->mask_bitmap.index;
		ca->marker = ca_definition->marker;

		page = texture_page_new(0, bitmap_size, bitmap_size, 1);

		if (page)
		{
			for (short dimension = 0; dimension < 3; dimension++)
			{
				switch (dimension)
				{
				case 0:
					ca->dimensions[dimension].width = ca->y_count;
					ca->dimensions[dimension].height = ca->z_count;
					break;
				case 1:
					ca->dimensions[dimension].width = ca->z_count;
					ca->dimensions[dimension].height = ca->x_count;
					break;
				case 2:
					ca->dimensions[dimension].width = ca->x_count;
					ca->dimensions[dimension].height = ca->y_count;
					break;
				}

				for (short layer_index = 0; layer_index <= ca->layer_counts[dimension]; layer_index++)
				{
					texture_indices[dimension][layer_index] = texture_page_texture_new(page, ca->dimensions[dimension].width, ca->dimensions[dimension].height, true);
					match_assert(THIS_FILE, 350, texture_indices[dimension][layer_index]!=NONE);
				}
			}

			/* the smallest bitmap that holds all layers */
			while (texture_page_resize(page, bitmap_size >> 1, bitmap_size >> 1))
			{
				bitmap_size = bitmap_size >> 1;
			}

			real size = (real)bitmap_size;

			for (short dimension = 0; dimension < 3; dimension++)
			{
				for (short layer_index = 0; layer_index <= ca->layer_counts[dimension]; layer_index++)
				{
					texture_page_texture const *texture = texture_page_texture_get(page, texture_indices[dimension][layer_index]);
					cellular_automata_layer *layer = &ca->dimensions[dimension].layers[layer_index];

					layer->pixel_offset = texture->y * bitmap_size + texture->x;
					layer->u0 = (real)texture->x / size;
					layer->v0 = (real)texture->y / size;
					layer->u1 = (real)(texture->x + texture->width) / size;
					layer->v1 = (real)(texture->y + texture->height) / size;
				}
			}

			texture_page_delete(page);
		}
		else
		{
			success = false;
		}

		ca->cells = (cellular_automata_cell *)match_malloc(THIS_FILE, 392, ca->cell_count * sizeof(cellular_automata_cell));
		ca->plane_buffer = (cellular_automata_cell *)match_malloc(THIS_FILE, 393, 2 * ca->cells_per_plane * sizeof(cellular_automata_cell));

		if (ca->cells && ca->plane_buffer)
		{
			cellular_automata_place_cells(ca);
		}
		else
		{
			success = false;
		}

		ca->bitmap = bitmap_2d_new(bitmap_size, bitmap_size, 0, _bitmap_format_r5g6b5, FLAG(_bitmap_linear_bit));

		if (ca->bitmap && rasterizer_bitmap_new(ca->bitmap))
		{
		}
		else
		{
			error(_error_silent, "### ERROR cellular automata failed to initialize");
			success = false;
		}

		if (success)
		{
			global_ca_initialized = true;
			result = 1;
		}
	}

	return result;
}

void cellular_automata_delete(long cellular_automata_index)
{
	match_assert(THIS_FILE, 429, global_ca_initialized);

	match_free(THIS_FILE, 431, global_cellular_automata->cells);
	match_free(THIS_FILE, 432, global_cellular_automata->plane_buffer);
	global_ca_initialized = false;
}

void cellular_automata_submit(long object_index, long widget_index)
{
	object_marker marker;

	global_ca_submitted = true;
	object_get_markers_by_string_id(object_index, global_cellular_automata->marker.name, &marker, 1);
	rasterizer_widget_submit(object_index, widget_index, &marker.matrix.position, cellular_automata_render_immediate, "cellular_automata");
}

void cellular_automata_update(real dt)
{
	if (global_ca_initialized && global_ca_submitted)
	{
		bool update = false;

		if (global_cellular_automata->needs_update)
		{
			update = true;
		}
		else
		{
			global_cellular_automata->accumulator += dt;

			if (global_cellular_automata->accumulator > global_cellular_automata->update_period)
			{
				global_cellular_automata->accumulator -= global_cellular_automata->update_period;

				if (global_cellular_automata->accumulator > global_cellular_automata->update_period)
				{
					global_cellular_automata->accumulator = global_cellular_automata->update_period;
				}

				update = true;
			}
		}

		if (update)
		{
			cellular_automata_update_cells(global_cellular_automata);
			cellular_automata_update_bitmap(global_cellular_automata);
			global_cellular_automata->needs_update = false;
		}

		global_ca_submitted = false;
	}
}

/* ---------- private code */

static void cellular_automata_render_immediate(long object_index, long widget_index)
{
	object_marker marker;

	object_get_markers_by_string_id(object_index, global_cellular_automata->marker.name, &marker, 1);
	cellular_automata_render(global_cellular_automata, &marker.matrix.position, &marker.matrix.forward, &marker.matrix.left, &marker.matrix.up);
}

static void cellular_automata_render(cellular_automata const *ca, real_point3d const *position, real_vector3d const *forward, real_vector3d const *left, real_vector3d const *up)
{
	rasterizer_widget_begin(
		_rasterizer_widget_type_world_space,
		_rasterizer_widget_blend_mode_additive_two_textures,
		FLAG(_rasterizer_widget_two_sided_bit) | FLAG(_rasterizer_widget_zbuffer_bit));

	short dimension_index;
	bool failed = rasterizer_widget_set_texture_direct(0, ca->bitmap, FLAG(_rasterizer_widget_texture_point_sample_bit)) ||
		rasterizer_widget_set_texture(1, ca->detail_texture_index, 0, 0);

	if (failed)
	{
	}
	else
	{
		for (dimension_index = 0; dimension_index < 3; dimension_index++)
		{
			real_point3d layer_points[4];
			real_vector3d const *normal;
			real layer_offset;
			real layer_offset_delta;
			short layer_index;

			layer_points[0] = *position;

			switch (dimension_index)
			{
			case 0:
				normal = forward;
				layer_offset = 0.0f;
				layer_offset_delta = ca->x_spacing;
				point_from_line3d(&layer_points[0], left, (ca->y_size), &layer_points[1]);
				point_from_line3d(&layer_points[1], up, (ca->z_size), &layer_points[2]);
				point_from_line3d(&layer_points[0], up, (ca->z_size), &layer_points[3]);
				break;
			case 1:
				normal = left;
				layer_offset = 0.0f;
				layer_offset_delta = ca->y_spacing;
				point_from_line3d(&layer_points[0], up, (ca->z_size), &layer_points[1]);
				point_from_line3d(&layer_points[1], forward, (ca->x_size), &layer_points[2]);
				point_from_line3d(&layer_points[0], forward, (ca->x_size), &layer_points[3]);
				break;
			case 2:
				normal = up;
				layer_offset = 0.0f;
				layer_offset_delta = ca->z_spacing;
				point_from_line3d(&layer_points[0], forward, (ca->x_size), &layer_points[1]);
				point_from_line3d(&layer_points[1], left, (ca->y_size), &layer_points[2]);
				point_from_line3d(&layer_points[0], left, (ca->y_size), &layer_points[3]);
				break;
			}

			for (layer_index = 0; layer_index <= ca->layer_counts[dimension_index]; layer_index++, layer_offset += layer_offset_delta)
			{
				cellular_automata_layer const *layer = &ca->dimensions[dimension_index].layers[layer_index];

				if (global_ca_render_ground_only && !(dimension_index == 2 && layer_index == 0))
				{
					continue;
				}

				real_point3d points[4];
				real_vector2d cell_texture_uvs[4];
				real_vector2d detail_texture_uvs[4];

				for (short point_index = 0; point_index < 4; point_index++)
				{
					point_from_line3d(&layer_points[point_index], normal, layer_offset, &points[point_index]);
				}

				cell_texture_uvs[0].i = layer->u0;
				cell_texture_uvs[0].j = layer->v0;
				cell_texture_uvs[1].i = layer->u1;
				cell_texture_uvs[1].j = layer->v0;
				cell_texture_uvs[2].i = layer->u1;
				cell_texture_uvs[2].j = layer->v1;
				cell_texture_uvs[3].i = layer->u0;
				cell_texture_uvs[3].j = layer->v1;
				detail_texture_uvs[0].i = layer->detail_u0;
				detail_texture_uvs[0].j = layer->detail_v0;
				detail_texture_uvs[1].i = layer->detail_u1;
				detail_texture_uvs[1].j = layer->detail_v0;
				detail_texture_uvs[2].i = layer->detail_u1;
				detail_texture_uvs[2].j = layer->detail_v1;
				detail_texture_uvs[3].i = layer->detail_u0;
				detail_texture_uvs[3].j = layer->detail_v1;
				rasterizer_widget_draw_quad(points, cell_texture_uvs, detail_texture_uvs, NULL);
			}
		}
	}

	rasterizer_widget_end();
}

/* The cells wrap around at the sides of the box. */
static cellular_automata_cell const *cellular_automata_get_neighbor(cellular_automata const *ca, cellular_automata_cell const *cell, short x, short y, short z, short direction_index)
{
	cellular_automata_direction const *direction = &global_neighbor_directions[global_random_directions[direction_index]];
	cellular_automata_cell const *result = cell;

	switch (direction->x)
	{
	case 1:
		result = x == ca->last_x ? result - ca->last_x : result + 1;
		break;
	case -1:
		result = x == 0 ? result + ca->last_x : result - 1;
		break;
	}

	switch (direction->y)
	{
	case 1:
		result = y == ca->last_y ? result - ca->last_row_offset : result + ca->x_count;
		break;
	case -1:
		result = y == 0 ? result + ca->last_row_offset : result - ca->x_count;
		break;
	}

	switch (direction->z)
	{
	case 1:
		result = z == ca->last_z ? result - ca->last_plane_offset : result + ca->cells_per_plane;
		break;
	case -1:
		result = z == 0 ? result + ca->last_plane_offset : result - ca->cells_per_plane;
		break;
	}

	match_assert(THIS_FILE, 960, result!=cell);

	return result;
}

/* the color of the face between two cells */
static word cellular_automata_get_pixel(cellular_automata_cell const *cell, cellular_automata_cell const *previous_cell)
{
	cellular_automata_cell const *visible_cell;

	if (previous_cell && (!cell || (cell->age == 0 && previous_cell->age != 0) || (cell->age < 0 && previous_cell->age >= 0)))
	{
		cellular_automata_cell const *temporary_cell = cell;

		cell = previous_cell;
		previous_cell = temporary_cell;
	}

	if (cell->age == 0)
	{
		visible_cell = NULL;
	}
	else if (!previous_cell || previous_cell->age == 0 || (previous_cell->age < 0 && cell->age >= 0))
	{
		visible_cell = cell;
	}
	else
	{
		visible_cell = NULL;
	}

	if (!visible_cell)
	{
		return 0;
	}
	else if (visible_cell->age < 0)
	{
		return (word)((MIN(-visible_cell->age, 15) << 11) | ((((visible_cell->virus_gene << 1) ^ (visible_cell->virus_gene >> 4)) & 0xF) << 5));
	}
	else if (TEST_FLAG(visible_cell->genes[0], 7))
	{
		return (word)(((((visible_cell->genes[1] >> 4) ^ visible_cell->genes[1]) & 0xF) << 11) | (((visible_cell->genes[0] & 0xF) | 0x30) << 5) | ((visible_cell->genes[0] >> 4) & 0xF));
	}
	else
	{
		return (word)(((((visible_cell->genes[1] >> 4) ^ visible_cell->genes[1]) & 0xF) << 11) | (((visible_cell->genes[0] >> 3) & 0x1F) << 5) | ((visible_cell->genes[0] & 7) | 0x18));
	}
}

static byte cellular_automata_random(void)
{
	cellular_automata_random_seed = cellular_automata_random_seed * 1664525 + 1013904223;

	return (byte)(cellular_automata_random_seed >> 24);
}

static byte cellular_automata_random_boolean(void)
{
	return cellular_automata_random() & 1;
}

static byte cellular_automata_random_chance(byte chance)
{
	return cellular_automata_random() < chance;
}

static byte cellular_automata_mutate_gene(byte gene)
{
	return gene ^ (1 << (cellular_automata_random() & 7));
}

static byte cellular_automata_random_range(byte lower_bound, byte upper_bound)
{
	return lower_bound + (((upper_bound - lower_bound) * cellular_automata_random()) >> 8);
}

static void cellular_automata_build_bit_counts(void)
{
	for (short value = 0; value <= UNSIGNED_CHAR_MAX; value++)
	{
		short bits;
		short bit_count = 0;

		for (bits = value; bits; bits = bits >> 1)
		{
			if (bits & 1)
			{
				bit_count = bit_count + 1;
			}
		}

		global_bit_counts[value] = (char)bit_count;
	}
}

static char cellular_automata_count_bits(byte value)
{
	return global_bit_counts[value];
}

static void cellular_automata_update_cell(cellular_automata const *ca, cellular_automata_cell const *cell, cellular_automata_cell *new_cell, short x, short y, short z)
{
	*new_cell = *cell;

	if (new_cell->age == 0)
	{
		/* The mask leaves cells out: nothing grows there. */
		if (new_cell->genes[0] != UNSIGNED_CHAR_MAX && cellular_automata_random_chance(ca->cell_birth_chance))
		{
			cellular_automata_cell const *cell0 = NULL;
			cellular_automata_cell const *cell1;
			short first_direction = cellular_automata_random();

			for (short neighbor_index = 0; neighbor_index < k_neighbors_per_search; neighbor_index++)
			{
				cellular_automata_cell const *neighbor = cellular_automata_get_neighbor(ca, cell, x, y, z, first_direction + neighbor_index);

				if (neighbor->age != 0 && neighbor->age >= 0)
				{
					if (!cell0)
					{
						cell0 = neighbor;
						cell1 = NULL;
					}
					else if (!cell1)
					{
						cell1 = neighbor;
						break;
					}
				}
			}

			if (cell0 && cell1 && !TEST_FLAG(cell1->genes[0], 7))
			{
				cellular_automata_cell const *temporary_cell = cell0;

				cell0 = cell1;
				cell1 = temporary_cell;
			}

			if (cell0)
			{
				bool valid = false;
				byte gene0;
				byte gene1;

				if (TEST_FLAG(cell0->genes[0], 7))
				{
					gene0 = cell0->genes[0];
					gene1 = cell0->genes[0];
					valid = true;
				}
				else if (cell1)
				{
					gene0 = cellular_automata_random_boolean() ? cell0->genes[0] : cell0->genes[1];
					gene1 = cellular_automata_random_boolean() ? cell1->genes[0] : cell1->genes[1];
					valid = true;
				}

				if (valid)
				{
					if (global_mother_gene_counter++ % ca->cell_gene_mutates_1_in == 0)
					{
						gene0 = cellular_automata_mutate_gene(gene0);
					}

					if (global_father_gene_counter++ % ca->cell_gene_mutates_1_in == 0)
					{
						gene1 = cellular_automata_mutate_gene(gene1);
					}

					if (cellular_automata_random_boolean())
					{
						new_cell->genes[0] = gene0;
						new_cell->genes[1] = gene1;
					}
					else
					{
						new_cell->genes[0] = gene1;
						new_cell->genes[1] = gene0;
					}

					new_cell->age = 1;
				}
			}
		}
	}
	else if (new_cell->age < 0)
	{
		new_cell->age = new_cell->age + 1;

		if (new_cell->age == 0)
		{
			new_cell->virus_gene = 0;
			new_cell->genes[1] = 0;
			new_cell->genes[0] = 0;
		}
	}
	else
	{
		if (new_cell->age < SCHAR_MAX)
		{
			new_cell->age = new_cell->age + 1;
		}

		if (new_cell->age > ca->minimum_infection_age && cellular_automata_random_chance(ca->cell_infection_chance))
		{
			cellular_automata_cell const *infected_neighbor = NULL;
			short first_direction = cellular_automata_random();

			for (short neighbor_index = 0; neighbor_index < k_neighbors_per_search; neighbor_index++)
			{
				cellular_automata_cell const *neighbor = cellular_automata_get_neighbor(ca, cell, x, y, z, first_direction + neighbor_index);

				if (neighbor->age < 0)
				{
					infected_neighbor = neighbor;
					break;
				}
			}

			if (infected_neighbor)
			{
				byte virus_gene = global_virus_gene_counter++ % ca->virus_gene_mutates_1_in == 0 ? cellular_automata_mutate_gene(infected_neighbor->virus_gene) : infected_neighbor->virus_gene;

				if (cellular_automata_count_bits(new_cell->genes[0] ^ virus_gene) <= k_maximum_infection_gene_difference)
				{
					new_cell->age = -cellular_automata_random_range(ca->infected_cell_lifespan[0], ca->infected_cell_lifespan[1]);
					new_cell->virus_gene = virus_gene;
				}
			}
		}
	}
}

static void cellular_automata_place_cells(cellular_automata *ca)
{
	bitmap_data *mask = NULL;
	cellular_automata_cell *cell = ca->cells;
	short x, y, z;

	if (ca->mask_bitmap_index != NONE)
	{
		bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(ca->mask_bitmap_index, 0, 0);

		if (bitmap &&
			bitmap->format == _bitmap_format_y8 &&
			!TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit) &&
			texture_cache_bitmap_load(bitmap, 0.0f) &&
			bitmap->base_address)
		{
			mask = bitmap;
		}
	}

	for (z = 0; z < ca->z_count; z++)
	{
		for (y = 0; y < ca->y_count; y++)
		{
			for (x = 0; x < ca->x_count; x++, cell++)
			{
				long height = ca->z_count;

				if (mask && x < mask->width && y < mask->height)
				{
					byte mask_value = *(byte const *)bitmap_2d_address(mask, x, y, 0);

					height = real_to_long_round((real)(ca->z_count * mask_value) / 255.0f);
				}

				if (z >= height)
				{
					cell->genes[0] = cell->genes[1] = cell->virus_gene = UNSIGNED_CHAR_MAX;
					cell->age = 0;
				}
				else
				{
					cell->genes[0] = 0x80;
					cell->genes[1] = 0x80;
					cell->virus_gene = 0;
					cell->age = !cellular_automata_random_chance(ca->new_cell_filled_chance) ?
						0 :
						(!cellular_automata_random_chance(ca->new_cell_infected_chance) ? 1 : -cellular_automata_random_range(ca->infected_cell_lifespan[0], ca->infected_cell_lifespan[1]));
				}
			}
		}
	}
}

/* A search takes eight directions in a row, starting anywhere: none may occur twice in them. */
static void cellular_automata_build_random_directions(void)
{
	for (short index = 0; index < k_random_directions; index++)
	{
		bool unique;

		do
		{
			global_random_directions[index] = cellular_automata_random() % NUMBEROF(global_neighbor_directions);
			unique = true;

			for (short previous_index = MAX(0, index - k_neighbors_per_search); previous_index < index; previous_index++)
			{
				if (global_random_directions[previous_index] == global_random_directions[index])
				{
					unique = false;
				}
			}
		}
		while (!unique);
	}
}

static void cellular_automata_update_bitmap(cellular_automata *ca)
{
	short dimension_index;
	short layer_index;

	for (dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		for (layer_index = 0; layer_index <= ca->layer_counts[dimension_index]; layer_index++)
		{
			cellular_automata_layer *layer = &ca->dimensions[dimension_index].layers[layer_index];

			if (ca->needs_update || cellular_automata_random_chance(ca->detail_texture_change_chance))
			{
				layer->detail_u0 = (real)(cellular_automata_random() % ca->detail_texture_width) * ca->detail_texture_cell_size;
				layer->detail_v0 = (real)(cellular_automata_random() % ca->detail_texture_width) * ca->detail_texture_cell_size;
				layer->detail_u1 = (real)ca->dimensions[dimension_index].width * ca->detail_texture_cell_size + layer->detail_u0;
				layer->detail_v1 = (real)ca->dimensions[dimension_index].height * ca->detail_texture_cell_size + layer->detail_v0;
			}
		}
	}

	word *pixels = (word *)ca->bitmap->base_address;
	short pixels_per_row = (short)(bitmap_mipmap_get_row_pitch(ca->bitmap, 0) >> 1);
	short x, y, z;

	for (x = 0; x <= ca->x_count; x++)
	{
		for (z = 0; z < ca->z_count; z++)
		{
			word *pixel = &pixels[ca->dimensions[0].layers[x].pixel_offset + z * pixels_per_row];
			cellular_automata_cell const *cell = x == ca->x_count ? NULL : &ca->cells[x + z * ca->cells_per_plane];
			cellular_automata_cell const *previous_cell = x == 0 ? NULL : &ca->cells[(x - 1) + z * ca->cells_per_plane];

			for (y = 0; y < ca->y_count; y++)
			{
				*pixel++ = cellular_automata_get_pixel(cell, previous_cell);

				if (cell)
				{
					cell += ca->x_count;
				}

				if (previous_cell)
				{
					previous_cell += ca->x_count;
				}
			}
		}
	}

	for (y = 0; y <= ca->y_count; y++)
	{
		for (x = 0; x < ca->x_count; x++)
		{
			word *pixel = &pixels[ca->dimensions[1].layers[y].pixel_offset + x * pixels_per_row];
			cellular_automata_cell const *cell = y == ca->y_count ? NULL : &ca->cells[y * ca->x_count + x];
			cellular_automata_cell const *previous_cell = y == 0 ? NULL : &ca->cells[(y - 1) * ca->x_count + x];

			for (z = 0; z < ca->z_count; z++)
			{
				*pixel++ = cellular_automata_get_pixel(cell, previous_cell);

				if (cell)
				{
					cell += ca->cells_per_plane;
				}

				if (previous_cell)
				{
					previous_cell += ca->cells_per_plane;
				}
			}
		}
	}

	for (z = 0; z <= ca->z_count; z++)
	{
		for (y = 0; y < ca->y_count; y++)
		{
			word *pixel = &pixels[ca->dimensions[2].layers[z].pixel_offset + y * pixels_per_row];
			cellular_automata_cell const *cell = z == ca->z_count ? NULL : &ca->cells[z * ca->cells_per_plane + y * ca->x_count];
			cellular_automata_cell const *previous_cell = z == 0 ? NULL : &ca->cells[(z - 1) * ca->cells_per_plane + y * ca->x_count];

			for (x = 0; x < ca->x_count; x++)
			{
				*pixel++ = cellular_automata_get_pixel(cell, previous_cell);

				if (cell)
				{
					cell++;
				}

				if (previous_cell)
				{
					previous_cell++;
				}
			}
		}
	}

	rasterizer_bitmap_changed(ca->bitmap);
}

static void cellular_automata_update_cells(cellular_automata *ca)
{
	bool all_empty = true;
	bool none_infected = true;
	cellular_automata_cell const *cell = ca->cells;
	short x, y, z;

	for (z = 0; z < ca->z_count; z++)
	{
		cellular_automata_cell *new_cell = &ca->plane_buffer[(z & 1) * ca->cells_per_plane];

		for (y = 0; y < ca->y_count; y++)
		{
			for (x = 0; x < ca->x_count; x++, cell++, new_cell++)
			{
				cellular_automata_update_cell(ca, cell, new_cell, x, y, z);

				if (cell->age != 0)
				{
					all_empty = false;
				}

				if (cell->age < 0)
				{
					none_infected = false;
				}
			}
		}

		/* A plane is written back when the plane above no longer needs it. */
		if (z > 0)
		{
			csmemcpy(
				&ca->cells[(z - 1) * ca->cells_per_plane],
				&ca->plane_buffer[((z - 1) & 1) * ca->cells_per_plane],
				ca->cells_per_plane * sizeof(cellular_automata_cell));
		}
	}

	csmemcpy(
		&ca->cells[ca->last_z * ca->cells_per_plane],
		&ca->plane_buffer[(ca->last_z & 1) * ca->cells_per_plane],
		ca->cells_per_plane * sizeof(cellular_automata_cell));

	if (all_empty || none_infected)
	{
		cellular_automata_place_cells(ca);
	}
}
