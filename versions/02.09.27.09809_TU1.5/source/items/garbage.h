#ifndef __GARBAGE_H__
#define __GARBAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/items.h"

/* ---------- types */

struct _garbage_datum
{
	long destroy_time;
};

struct garbage_datum
{
	long definition_index;
	_object_datum object;
	_item_datum item;
	_garbage_datum garbage;
};

/* ---------- macros */

#define garbage_get(index) ((garbage_datum *)object_get_and_verify_type(index, _object_mask_garbage))
#define garbage_try_and_get(index) ((garbage_datum *)object_try_and_get_and_verify_type(index, _object_mask_garbage))

/* ---------- prototypes */

bool garbage_new(long garbage_index, object_placement_data *data, bool *out_of_memory);

#endif // __GARBAGE_H__
