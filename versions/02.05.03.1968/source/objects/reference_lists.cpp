/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/reference_lists.h"

#include "cseries/cseries_errors.h"
#include "saved_games/game_state.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\reference_lists.cpp"

/* ---------- public code */

s_data_array *reference_list_new(char const *name, long maximum_count)
{
	char buffer[256];

	sprintf(buffer, "%s reference", name);

	s_data_array *result = game_state_data_new(buffer, maximum_count, sizeof(data_reference));

	return result;
}

void reference_list_delete(s_data_array *array, long first_reference_index)
{
	while (first_reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, first_reference_index);
		long next_reference_index = reference->next_reference_index;

		datum_delete(array, first_reference_index);

		first_reference_index = next_reference_index;
	}
}

long reference_list_get_next_datum_index(s_data_array *array, long *reference_index)
{
	if (*reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, *reference_index);

		*reference_index = reference->next_reference_index;

		return reference->datum_index;
	}

	return NONE;
}

void reference_list_add(s_data_array *array, long *first_reference_index, long datum_index)
{
	long new_reference_index = datum_new(array);

	if (new_reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, new_reference_index);

		reference->datum_index = datum_index;
		reference->next_reference_index = *first_reference_index;
		*first_reference_index = new_reference_index;
	}
	else
	{
		error(_error_silent, "WARNING: maximum %ss per map (%d) exceeded.", array->name, array->maximum_count);
	}
}

void reference_list_remove(s_data_array *array, long *first_reference_index, long datum_index)
{
	while (*first_reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, *first_reference_index);

		if (reference->datum_index == datum_index)
		{
			long next_reference_index = reference->next_reference_index;

			datum_delete(array, *first_reference_index);
			*first_reference_index = next_reference_index;

			return;
		}

		first_reference_index = &reference->next_reference_index;
	}

	match_vassert(THIS_FILE, 92, false, csprintf(temporary, "attempt to remove invalid element %ld from reference list", datum_index));
}

void reference_list_copy(s_data_array *result, s_data_array const *source)
{
	data_copy(source, result);
}
