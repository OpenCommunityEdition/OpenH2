#ifndef __DETAIL_OBJECT_DEFINITIONS_H__
#define __DETAIL_OBJECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DETAIL_OBJECT_COLLECTION_DEFINITION_TAG 'dobc'

enum
{
	DETAIL_OBJECT_CELL_SIZE = 8,
	DETAIL_OBJECT_CELL_GRANULARITY = 255,
	MAXIMUM_DETAIL_OBJECT_CELLS_PER_AXIS = 3,
	MAXIMUM_DETAIL_OBJECT_CELLS_PER_FRAME = 27,
	MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE = 32,
	MAXIMUM_DETAIL_OBJECT_CELLS_PER_STRUCTURE = 262144,
	MAXIMUM_DETAIL_OBJECTS_PER_STRUCTURE = 2097152
};

enum
{
	MAXIMUM_DETAIL_OBJECT_TYPES_PER_COLLECTION = 16,
	MAXIMUM_DETAIL_OBJECT_SPRITES_PER_COLLECTION = 128
};

/* detail_object_collection_definition.collection_type */
enum
{
	_detail_object_collection_screen_facing = 0,
	_detail_object_collection_viewer_facing,
	NUMBER_OF_DETAIL_OBJECT_COLLECTION_TYPES
};

/* detail_object_type_definition.flags */
enum
{
	_detail_object_type_unused0_bit = 0,
	_detail_object_type_unused1_bit,
	_detail_object_type_interpolate_color_in_hsv_bit,
	_detail_object_type_more_colors_bit,
	NUMBER_OF_DETAIL_OBJECT_TYPE_FLAGS
};

enum
{
	_structure_detail_object_data_valid_bit = 0,
	_structure_detail_object_data_dirty_bit,
	NUMBER_OF_STRUCTURE_DETAIL_OBJECT_DATA_FLAGS
};

/* ---------- macros */

#define detail_object_collection_definition_get(index) ((detail_object_collection_definition *)tag_get(DETAIL_OBJECT_COLLECTION_DEFINITION_TAG, index))

/* ---------- types */

struct detail_object_type_definition
{
	char name[32];
	byte sequence_index;
	byte flags;
	byte first_frame_index;
	byte frame_count;
	real color_override_factor;
	long unused1[2];
	real near_fade_distance;
	real far_fade_distance;
	real size;
	long unused3[1];
	real_rgb_color color_min;
	real_rgb_color color_max;
	pixel32 color_ambient;
	long unused2[1];
};

struct detail_object_collection_definition
{
	short collection_type;
	word pad;
	real global_z_offset;
	long unused1[11];
	tag_reference map; /* bitmap_group */
	tag_block type_definitions; /* detail_object_type_definition */
	long unused2[12];
};

struct detail_object_cell_definition
{
	short cell_x;
	short cell_y;
	short cell_z;
	short offset_z;
	unsigned long valid_layers;
	long start_index;
	long count_index;
	long unused[3];
};

struct detail_object
{
	byte position[3];
	byte data;
	word color;
};

struct detail_object_count
{
	short count;
};

struct structure_detail_object_data
{
	tag_block cells; /* detail_object_cell_definition */
	tag_block detail_objects; /* detail_object */
	tag_block detail_objects_counts; /* detail_object_count */
	tag_block detail_object_z_reference_vectors; /* real_vector4d */
	byte flags;
	byte pad[3];
};

struct detail_object_cell_data
{
	long first_detail_object_index;
	long detail_object_count;
	short cell_x;
	short cell_y;
	real cell_z;
	long internal__first_vertex_index;
	real_vector4d const *z_reference_vector;
};

struct detail_object_layer_data
{
	detail_object_cell_data *cells;
	short cell_count;
	short collection_definition_index;
};

struct detail_object_view_data
{
	detail_object_layer_data *layers;
	short layer_count;
	short pad;
};

struct detail_object_cell_coord
{
	short x;
	short y;
	short z;
	bool initialized;
};

struct detail_object_runtime_data
{
	detail_object_cell_data cells[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE][MAXIMUM_DETAIL_OBJECT_CELLS_PER_FRAME];
	detail_object_layer_data layers[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE];
	detail_object_view_data view_data;
	detail_object_cell_coord last_cell_coord;
};

struct detail_object_global_runtime_data
{
	detail_object_runtime_data player_data;
	real_vector4d default_z_reference_vector;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
struct scenario;

void postprocess_detail_objects(scenario *scenario, structure_detail_object_data *detail_object_data);

/* ---------- globals */

extern tag_reference_definition global_detail_object_collection_reference;
extern tag_block_definition global_detail_object_cells_block;
extern tag_block_definition global_detail_object_block;
extern tag_block_definition global_detail_object_counts_block;
extern tag_block_definition global_z_reference_vector_block;
#endif

#endif // __DETAIL_OBJECT_DEFINITIONS_H__
