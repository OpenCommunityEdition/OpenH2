#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/allocation.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "hs/hs.h"
#include "hs/object_lists.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "objects/reference_lists.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\object_lists.cpp"

enum
{
	MAXIMUM_OBJECT_LISTS_PER_MAP = 48,
	MAXIMUM_LISTED_OBJECTS_PER_MAP = 128
};

/* ---------- types */

struct object_list_header_datum
{
	short identifier;
	word pad;
	short reference_count;
	short count;
	long first_reference_index;
};

/* ---------- globals */

s_data_array *object_list_header_data;
s_data_array *object_list_data;

/* ---------- public code */

void object_lists_initialize(void)
{
	object_list_header_data = data_new("object list header", MAXIMUM_OBJECT_LISTS_PER_MAP, sizeof(object_list_header_datum), 0, THIS_FILE, 45, g_gamestate_allocation);
	object_list_data = reference_list_new("list object", 0, MAXIMUM_LISTED_OBJECTS_PER_MAP);
}

void object_lists_initialize_for_new_map(void)
{
	data_make_valid(object_list_header_data);
	data_make_valid(object_list_data);
}

void object_lists_dispose_from_old_map(void)
{
	data_make_invalid(object_list_header_data);
	data_make_invalid(object_list_data);
}

long object_list_new(void)
{
	long list_index = datum_new(object_list_header_data);

	if (list_index == NONE)
	{
		error(_error_silent, "### WARNING: script object lists getting garbage collected in object_list_new (this is bad for performance)");
		object_list_gc();

		list_index = datum_new(object_list_header_data);
		if (list_index == NONE)
		{
			error(_error_silent, "### WARNING: no more script object lists; something bad will probably happen");
		}
	}

	if (list_index != NONE)
	{
		object_list_header_datum *list = DATUM_GET(object_list_header_data, list_index, object_list_header_datum);

		list->count = 0;
		list->first_reference_index = NONE;
	}

	return list_index;
}

void object_list_delete(long list_index)
{
	if (list_index != NONE)
	{
		object_list_header_datum *list = DATUM_GET(object_list_header_data, list_index, object_list_header_datum);

		match_assert(THIS_FILE, 114, list->reference_count==0);
		reference_list_delete(object_list_data, list->first_reference_index);
		datum_delete(object_list_header_data, list_index);
	}
}

void object_list_add(long object_list_index, long object_index)
{
	object_list_header_datum *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum);

	reference_list_add(object_list_data, &list->first_reference_index, object_index, 0, NULL);
	list->count++;
}

bool object_list_remove(long object_list_index, long object_index)
{
	object_list_header_datum *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum);
	bool removed = false;

	if (reference_list_contains(object_list_data, &list->first_reference_index, object_index))
	{
		reference_list_remove(object_list_data, &list->first_reference_index, object_index);
		match_assert(THIS_FILE, 144, list->count>0);
		list->count--;
		removed = true;
	}

	return removed;
}

long object_list_get_first(long object_list_index, long *reference_index)
{
	long first_object_index = NONE;

	if (object_list_index != NONE)
	{
		object_list_header_datum const *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum const);

		*reference_index = list->first_reference_index;
		first_object_index = object_list_get_next(object_list_index, reference_index);
	}

	return first_object_index;
}

long object_list_get_next(long object_list_index, long *reference_index)
{
	return reference_list_get_next_datum_index(object_list_data, reference_index);
}

void object_list_add_reference(long object_list_index)
{
	if (object_list_index != NONE)
	{
		object_list_header_datum *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum);

		list->reference_count++;
	}
}

void object_list_remove_reference(long object_list_index)
{
	if (object_list_index != NONE)
	{
		object_list_header_datum *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum);

		match_assert(THIS_FILE, 197, list->reference_count>0);
		list->reference_count--;
	}
}

void object_list_gc(void)
{
	long object_list_index;

	for (object_list_index = data_next_index(object_list_header_data, NONE);
		object_list_index != NONE;
		object_list_index = data_next_index(object_list_header_data, object_list_index))
	{
		object_list_header_datum const *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum const);

		if (list->reference_count == 0)
		{
			object_list_delete(object_list_index);
		}
	}
}

short object_list_count(long object_list_index)
{
	short count = 0;

	if (object_list_index != NONE)
	{
		object_list_header_datum const *list = DATUM_GET(object_list_header_data, object_list_index, object_list_header_datum const);

		count = list->count;
	}

	return count;
}

short object_list_count_not_dead(long object_list_index)
{
	short count = 0;

	if (object_list_index != NONE)
	{
		long reference_index;
		long object_index;

		for (object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			object_datum const *object = (object_datum const *)object_get_and_verify_type(object_index, _object_mask_all);

			if (!object->object.damage_flags.test(_object_dead_bit))
			{
				count++;
			}
		}
	}

	return count;
}
