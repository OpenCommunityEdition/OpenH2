#ifndef __ITEMS_H__
#define __ITEMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"

#include <stddef.h>

/* ---------- constants */

enum e_item_datum_flags
{
	_item_in_unit_inventory_bit = 0,
	_item_hidden_in_unit_inventory_bit,
	_item_ever_in_unit_inventory_bit,
	_item_belongs_to_player_bit,
	_item_has_nonzero_angular_velocity_bit,
	_item_on_structure_bit,
	_item_on_object_bit,
	_item_does_not_accelerate_bit,
	_item_infinite_supply_bit,
	k_item_datum_flags_count
};

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

/* What follows the object part in every item. The rested members say what the item lies on: a surface of the structure or
   of an instance when _item_on_structure_bit is set, a node of an object when _item_on_object_bit is. */
struct _item_datum
{
	c_flags_no_init<e_item_datum_flags, unsigned short, k_item_datum_flags_count> flags;
	short detonation_ticks;
	short bsp_index;
	short rested_instanced_geometry_instance_index;
	short rested_surface_index;
	byte rested_surface_flags;
	byte rested_breakable_surface_index;
	short pad;
	byte slow_collision_count;
	byte item_on_rest_node_index;
	long item_on_rest_object_index;
	real_point3d item_rest_object_offset;
	long ignore_object_index;
	long last_relevant_time;
	long inventory_unit_index;
	real_vector3d rotation_axis;
	real rotation_sine;
	real rotation_cosine;
};

struct item_datum
{
	long definition_index;
	_object_datum object;
	_item_datum item;
};

typedef char t_item_datum_layout[
	sizeof(item_datum) == 0x16C &&
	offsetof(item_datum, item) == 0x12C ? 1 : -1];

/* ---------- macros */

#define item_get(index) ((item_datum *)object_get_and_verify_type(index, _object_mask_item))
#define item_try_and_get(index) ((item_datum *)object_try_and_get_and_verify_type(index, _object_mask_item))

/* ---------- prototypes */

void items_initialize(void);
void items_initialize_for_new_map(void);
void item_initialize_for_new_structure_bsp(long item_index);
void items_dispose_from_old_map(void);
void items_dispose(void);
bool item_new(long item_index, object_placement_data *data, bool *out_of_memory);
void item_maintain_z_up(long item_index);
bool item_update(long item_index);
bool dangerous_items_near_player(long *dangerous_object_index);
void item_in_unit_inventory(long item_index, long owner_unit_index);
void item_update_player_inventory(long item_index);
void item_hide_inventory(long item_index);
void item_show_inventory_unattached(long item_index, long owner_unit_index);
void item_show_inventory(long item_index, long owner_unit_index, string_id parent_marker_name, string_id child_marker_name);
bool item_in_hand(long item_index);
void item_accelerate(long item_index, real_vector3d const *acceleration, bool detonates_explosives);
void item_detonate(long item_index);
void item_get_position_even_if_in_inventory(long item_index, real_point3d *position);
bool item_get_position_above_ground(long item_index, real_point3d *position);
void item_mark_relevance(long item_index);

#endif // __ITEMS_H__
