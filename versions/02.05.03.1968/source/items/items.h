#ifndef __ITEMS_H__
#define __ITEMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- constants */

/* _item_datum.flags */
enum
{
	_item_in_unit_inventory_bit = 0,
	_item_belongs_to_player_bit,
	_item_has_nonzero_angular_velocity_bit,
	_item_on_structure_bit,
	_item_on_object_bit,
	_item_does_not_accelerate_bit,
	NUMBER_OF_ITEM_DATUM_FLAGS
};

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

/* What follows the object part in every item. */
struct _item_datum
{
	unsigned long flags;
	short detonation_ticks;
	short rested_surface_index;
	short bsp_index;
	short pad;
	long ignore_object_index;
	long last_owned_time;
	long item_on_rest_object_index;
	real_point3d item_rest_object_offset;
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

/* ---------- macros */

#define item_get(index) ((item_datum *)object_get_and_verify_type(index, _object_mask_item))
#define item_try_and_get(index) ((item_datum *)object_try_and_get_and_verify_type(index, _object_mask_item))

/* ---------- prototypes */

void items_initialize(void);
void items_initialize_for_new_map(void);
void items_dispose_from_old_map(void);
void items_dispose(void);
bool item_new(long item_index);
void item_delete(long item_index);
bool item_update(long item_index);
bool dangerous_items_near_player(void);
void item_in_unit_inventory(long item_index, long owner_unit_index);
void item_hide_inventory(long item_index);
void item_show_inventory(long item_index, long owner_unit_index, string_id parent_marker_name, string_id child_marker_name);
void item_accelerate(long item_index, real_vector3d const *acceleration, bool detonates_explosives);
void item_detonate(long item_index);
void item_get_position_even_if_in_inventory(long item_index, real_point3d *position);

#endif // __ITEMS_H__
