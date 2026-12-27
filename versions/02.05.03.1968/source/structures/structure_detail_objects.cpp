/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_detail_objects.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/detail_object_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structure_detail_objects.cpp"

#define DEBUG_DETAIL_OBJECT_POINT_SIZE 0.1f
#define DEBUG_DETAIL_OBJECT_ALPHA 0.3f

/* ---------- prototypes */

static detail_object_runtime_data *get_player_view_datum(long player_view_index);
static real calculate_world_from_cell_index_and_offset(real cell, real offset);
static detail_object_cell_definition *get_lower_bound_cell(detail_object_cell_definition *begin, detail_object_cell_definition *end, detail_object_cell_coord *key);
static bool key_compare_cells_lower_bound(detail_object_cell_coord *key, detail_object_cell_definition *cell);
static detail_object_cell_definition *get_upper_bound_cell(detail_object_cell_definition *begin, detail_object_cell_definition *end, detail_object_cell_coord *key);
static bool key_compare_cells_upper_bound(detail_object_cell_coord *key, detail_object_cell_definition *cell);

/* ---------- globals */

bool debug_detail_objects;

static detail_object_global_runtime_data *detail_object_global_runtime_data;
static bool fudge_vector;
static real fudge_offset;
static real final_offset;

/* ---------- public code */

void structure_detail_objects_initialize(void)
{
	detail_object_global_runtime_data = (struct detail_object_global_runtime_data *)game_state_malloc("structure detail objects", NULL, sizeof(*detail_object_global_runtime_data));
	detail_object_global_runtime_data->default_z_reference_vector.i = 0.0f;
	detail_object_global_runtime_data->default_z_reference_vector.j = 0.0f;
	detail_object_global_runtime_data->default_z_reference_vector.k = 1.0f;
	detail_object_global_runtime_data->default_z_reference_vector.l = 0.0f;

	match_assert(THIS_FILE, 101, detail_object_global_runtime_data);
}

void structure_detail_objects_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 109, detail_object_global_runtime_data);
	csmemset(detail_object_global_runtime_data, 0, sizeof(*detail_object_global_runtime_data));
	structure_detail_objects_flush();
}

void structure_detail_objects_dispose_from_old_map(void)
{
	return;
}

void structure_detail_objects_dispose(void)
{
	return;
}

void structure_detail_objects_flush(void)
{
	get_player_view_datum(0)->last_cell_coord.initialized = false;
}

static detail_object_runtime_data *get_player_view_datum(long player_view_index)
{
	match_assert(THIS_FILE, 86, player_view_index==0);

	return &detail_object_global_runtime_data->player_data;
}

void structure_render_detail_objects(void)
{
	if (render_globals.player_window_count == 1 && render.player_window_index == 0)
	{
		structure_detail_object_data *detail_object_data = global_structure_bsp_get()->detail_object_data.count ?
			TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->detail_object_data, 0, structure_detail_object_data) :
			NULL;
		detail_object_runtime_data *runtime_data = get_player_view_datum(render.player_window_index);
		detail_object_cell_coord coord =
		{
			(short)real_to_long_round(render.camera.position.x / DETAIL_OBJECT_CELL_SIZE - 0.5f),
			(short)real_to_long_round(render.camera.position.y / DETAIL_OBJECT_CELL_SIZE - 0.5f),
			(short)real_to_long_round(render.camera.position.z / DETAIL_OBJECT_CELL_SIZE - 0.5f)
		};

		if (TEST_FLAG(detail_object_data->flags, _structure_detail_object_data_valid_bit))
		{
			rasterizer_detail_objects_begin();

			if (coord.x != runtime_data->last_cell_coord.x ||
				coord.y != runtime_data->last_cell_coord.y ||
				coord.z != runtime_data->last_cell_coord.z ||
				!runtime_data->last_cell_coord.initialized ||
				TEST_FLAG(detail_object_data->flags, _structure_detail_object_data_dirty_bit))
			{
				short cell_x_offset;
				short cell_y_offset;
				unsigned long valid_layers = 0;
				short next_cell_index[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE] = { 0 };

				SET_FLAG(detail_object_data->flags, _structure_detail_object_data_dirty_bit, false);
				runtime_data->last_cell_coord = coord;
				runtime_data->last_cell_coord.initialized = true;

				for (cell_x_offset = -1; cell_x_offset <= 1; cell_x_offset++)
				{
					for (cell_y_offset = -1; cell_y_offset <= 1; cell_y_offset++)
					{
						detail_object_cell_definition *begin = TAG_BLOCK_GET_ELEMENT(&detail_object_data->cells, 0, detail_object_cell_definition);
						detail_object_cell_definition *end = TAG_BLOCK_GET_ELEMENT(&detail_object_data->cells, detail_object_data->cells.count - 1, detail_object_cell_definition) + 1;
						detail_object_cell_definition *lower_bound_cell = NULL;
						detail_object_cell_definition *upper_bound_cell = NULL;

						{
							detail_object_cell_coord key = { coord.x - cell_x_offset, coord.y - cell_y_offset, coord.z };

							key.z -= 1;
							lower_bound_cell = get_lower_bound_cell(begin, end, &key);
							key.z += 3;
							upper_bound_cell = get_upper_bound_cell(begin, end, &key) - 1;
							key.z = coord.z;

							if (lower_bound_cell->cell_x == key.x &&
								lower_bound_cell->cell_y == key.y &&
								upper_bound_cell->cell_x == key.x &&
								upper_bound_cell->cell_y == key.y)
							{
								detail_object_cell_definition *cell = lower_bound_cell;

								match_assert(THIS_FILE, 199, lower_bound_cell<=upper_bound_cell);
								upper_bound_cell++;

								while (cell < upper_bound_cell)
								{
									if (abs(key.z - cell->cell_z) <= 1)
									{
										short layer_index;
										long detail_object_index = 0;
										short count_index = 0;

										valid_layers |= cell->valid_layers;

										for (layer_index = 0; layer_index < MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE; layer_index++)
										{
											if (TEST_FLAG(cell->valid_layers, layer_index))
											{
												detail_object_cell_data *cell_data = &runtime_data->cells[layer_index][next_cell_index[layer_index]++];

												cell_data->cell_x = cell->cell_x;
												cell_data->cell_y = cell->cell_y;
												cell_data->cell_z = cell->cell_z + cell->offset_z / (real)DETAIL_OBJECT_CELL_GRANULARITY;
												cell_data->first_detail_object_index = cell->start_index + detail_object_index;
												cell_data->detail_object_count = *TAG_BLOCK_GET_ELEMENT(&detail_object_data->detail_objects_counts, cell->count_index + count_index, word);
												cell_data->z_reference_vector = detail_object_data->detail_object_z_reference_vectors.count ?
													TAG_BLOCK_GET_ELEMENT(&detail_object_data->detail_object_z_reference_vectors, cell->count_index + count_index, real_vector4d) :
													&detail_object_global_runtime_data->default_z_reference_vector;
												detail_object_index += cell_data->detail_object_count;
												count_index++;
											}
										}
									}

									cell++;
								}
							}
						}
					}
				}

				{
					short layer_index;
					short used_layer_count = 0;

					runtime_data->view_data.layer_count = 0;
					runtime_data->view_data.layers = runtime_data->layers;

					for (layer_index = 0; layer_index < MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE; layer_index++)
					{
						if (TEST_FLAG(valid_layers, layer_index) && next_cell_index[layer_index])
						{
							detail_object_layer_data *layer = &runtime_data->layers[used_layer_count++];

							layer->cells = runtime_data->cells[layer_index];
							layer->cell_count = next_cell_index[layer_index];
							layer->collection_definition_index = layer_index;
							runtime_data->view_data.layer_count++;
						}
					}

					rasterizer_detail_objects_rebuild_vertices(&runtime_data->view_data);
				}
			}

			rasterizer_detail_objects_draw(&runtime_data->view_data);
			rasterizer_detail_objects_end();
		}
	}
}

void detail_object_offset(real offset)
{
	final_offset = offset;
	fudge_offset = offset - fudge_offset;
	fudge_vector = true;
}

void render_debug_detail_objects(void)
{
	if (render_globals.player_window_count == 1 && render.player_window_index == 0 && debug_detail_objects)
	{
		structure_detail_object_data *data = global_structure_bsp_get()->detail_object_data.count ?
			TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->detail_object_data, 0, structure_detail_object_data) :
			NULL;
		detail_object_runtime_data *runtime_data = get_player_view_datum(render.player_window_index);

		if (debug_detail_objects)
		{
			short layer_index;

			for (layer_index = 0; layer_index < runtime_data->view_data.layer_count; layer_index++)
			{
				short cell_index;
				detail_object_layer_data *layer = &runtime_data->layers[layer_index];

				for (cell_index = 0; cell_index < layer->cell_count; cell_index++)
				{
					long detail_object_index;
					detail_object_cell_data *cell = &layer->cells[cell_index];
					bool out_of_range = false;

					if (fudge_vector)
					{
						((real_vector4d *)cell->z_reference_vector)->l += fudge_offset / DETAIL_OBJECT_CELL_SIZE;
					}

					for (detail_object_index = 0; detail_object_index < cell->detail_object_count; detail_object_index++)
					{
						detail_object *detail_object = TAG_BLOCK_GET_ELEMENT(&data->detail_objects, cell->first_detail_object_index + detail_object_index, struct detail_object);
						real_vector4d point_vector;
						real_point3d obj_pos;

						point_vector.i = detail_object->position[0];
						point_vector.j = detail_object->position[1];
						point_vector.k = detail_object->position[2];
						point_vector.l = DETAIL_OBJECT_CELL_GRANULARITY;
						obj_pos.x = calculate_world_from_cell_index_and_offset(cell->cell_x, detail_object->position[0]);
						obj_pos.y = calculate_world_from_cell_index_and_offset(cell->cell_y, detail_object->position[1]);
						obj_pos.z = calculate_world_from_cell_index_and_offset(cell->cell_z, dot_product4d(&point_vector, cell->z_reference_vector));

						if (obj_pos.z > (cell->cell_z + 1.0f) * DETAIL_OBJECT_CELL_SIZE || cell->cell_z * DETAIL_OBJECT_CELL_SIZE > obj_pos.z)
						{
							out_of_range = true;
						}

						OLD_render_debug_point(true, &obj_pos, DEBUG_DETAIL_OBJECT_POINT_SIZE, global_real_argb_red);
					}

					{
						real_rectangle3d box;

						box.x0 = (real)(cell->cell_x * DETAIL_OBJECT_CELL_SIZE);
						box.x1 = (real)(cell->cell_x * DETAIL_OBJECT_CELL_SIZE + DETAIL_OBJECT_CELL_SIZE);
						box.y0 = (real)(cell->cell_y * DETAIL_OBJECT_CELL_SIZE);
						box.y1 = (real)(cell->cell_y * DETAIL_OBJECT_CELL_SIZE + DETAIL_OBJECT_CELL_SIZE);
						box.z0 = cell->cell_z * DETAIL_OBJECT_CELL_SIZE;
						box.z1 = (cell->cell_z + 1.0f) * DETAIL_OBJECT_CELL_SIZE;
						OLD_render_debug_box_outline(true, &box, global_real_argb_blue);

						if (out_of_range)
						{
							real_argb_color color = *global_real_argb_grey;

							color.alpha = DEBUG_DETAIL_OBJECT_ALPHA;
							OLD_render_debug_box_outline(true, &box, &color);
						}
					}
				}
			}
		}

		fudge_vector = false;
		fudge_offset = final_offset;
	}
}

/* ---------- private code */

static real calculate_world_from_cell_index_and_offset(real cell, real offset)
{
	return (offset / DETAIL_OBJECT_CELL_GRANULARITY + cell) * DETAIL_OBJECT_CELL_SIZE;
}

static detail_object_cell_definition *get_lower_bound_cell(detail_object_cell_definition *begin, detail_object_cell_definition *end, detail_object_cell_coord *key)
{
	long length = end - begin;

	while (length > 0)
	{
		long half_length = length / 2;
		detail_object_cell_definition *middle = begin + half_length;

		if (key_compare_cells_lower_bound(key, middle))
		{
			begin = ++middle;
			length -= half_length + 1;
		}
		else
		{
			length = half_length;
		}
	}

	return begin;
}

static bool key_compare_cells_lower_bound(detail_object_cell_coord *key, detail_object_cell_definition *cell)
{
	return cell->cell_x < key->x ||
		cell->cell_x == key->x && (cell->cell_y < key->y || cell->cell_y == key->y && cell->cell_z < key->z);
}

static detail_object_cell_definition *get_upper_bound_cell(detail_object_cell_definition *begin, detail_object_cell_definition *end, detail_object_cell_coord *key)
{
	long length = end - begin;

	while (length > 0)
	{
		long half_length = length / 2;
		detail_object_cell_definition *middle = begin + half_length;

		if (!key_compare_cells_upper_bound(key, middle))
		{
			begin = ++middle;
			length -= half_length + 1;
		}
		else
		{
			length = half_length;
		}
	}

	return begin;
}

static bool key_compare_cells_upper_bound(detail_object_cell_coord *key, detail_object_cell_definition *cell)
{
	return cell->cell_x > key->x ||
		cell->cell_x == key->x && (cell->cell_y > key->y || cell->cell_y == key->y && cell->cell_z > key->z);
}
