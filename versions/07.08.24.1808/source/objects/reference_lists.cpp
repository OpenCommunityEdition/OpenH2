/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "objects/reference_lists.h"
#include "saved_games/game_state_allocation.h"

#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "..\\objects\\reference_lists.cpp"

enum
{
	k_cache_line_alignment_bits = 5,
	k_cache_line_alignment_size = FLAG(k_cache_line_alignment_bits)
};

/* ---------- macros */

#ifdef _XBOX
#define PREFETCH(address) _mm_prefetch((char const *)(address), _MM_HINT_T0)
#else
#define PREFETCH(address) sse_prefetch(address)
#endif

/* ---------- inline code */

#ifndef _XBOX
inline void sse_prefetch(void const *address)
{
}
#endif

/* ---------- public code */

s_data_array *reference_list_new(char const *name, long payload_size, long maximum_count)
{
	s_data_array *result;
	char buffer[256];

	match_assert(THIS_FILE, 24, payload_size>=0);

	csnzprintf(buffer, NUMBEROF(buffer), "%s reference", name);

	if (payload_size + sizeof(data_reference) == k_cache_line_alignment_size)
	{
		result = data_new(buffer, maximum_count, payload_size + sizeof(data_reference), k_cache_line_alignment_bits, THIS_FILE, 30, g_gamestate_allocation);

		match_assert(THIS_FILE, 31, result);
		match_assert(THIS_FILE, 32, (((dword)result->data) & MASK(k_cache_line_alignment_bits))==0);
	}
	else
	{
		result = data_new(buffer, maximum_count, payload_size + sizeof(data_reference), 0, THIS_FILE, 37, g_gamestate_allocation);

		match_assert(THIS_FILE, 38, result);
	}

	return result;
}

long reference_list_get_next_datum_index(s_data_array *array, long *reference_index)
{
	if (*reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, *reference_index);
		long next_reference_index = reference->next_reference_index;

		if (next_reference_index != NONE)
		{
			PREFETCH(datum_get(array, next_reference_index));
		}

		*reference_index = next_reference_index;

		return reference->datum_index;
	}
	else
	{
		return NONE;
	}
}

long reference_list_get_next_datum_and_payload(s_data_array *array, long *reference_index, long payload_size, void const **out_payload)
{
	if (*reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, *reference_index);
		long next_reference_index = reference->next_reference_index;

		match_assert(THIS_FILE, 83, (size_t)payload_size==array->size-sizeof(struct data_reference));
		match_assert(THIS_FILE, 84, payload_size>0);
		match_assert(THIS_FILE, 85, out_payload);

		*out_payload = offset_pointer(reference, sizeof(data_reference));
		if (next_reference_index != NONE)
		{
			PREFETCH(datum_get(array, next_reference_index));
		}

		*reference_index = next_reference_index;

		return reference->datum_index;
	}
	else
	{
		return NONE;
	}
}

void reference_list_add(s_data_array *array, long *first_reference_index, long datum_index, long payload_size, void const *payload)
{
	match_assert(THIS_FILE, 113, array);
	match_assert(THIS_FILE, 114, first_reference_index);

	if (payload_size > 0)
	{
		match_assert(THIS_FILE, 118, (size_t)payload_size==array->size-sizeof(struct data_reference));
		match_assert(THIS_FILE, 119, payload!=NULL);
	}
	else
	{
		match_assert(THIS_FILE, 123, array->size==sizeof(struct data_reference));
		match_assert(THIS_FILE, 124, payload==NULL);
	}

	long new_reference_index = datum_new(array);
	if (new_reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, new_reference_index);

		reference->datum_index = datum_index;
		reference->next_reference_index = *first_reference_index;
		*first_reference_index = new_reference_index;

		if (payload != NULL)
		{
			void *payload_storage = offset_pointer(reference, sizeof(data_reference));

			csmemcpy(payload_storage, payload, payload_size);
		}
	}
	else
	{
		error(_error_silent, "WARNING: maximum %ss per map (%d) exceeded.", array->name, array->maximum_count);
	}
}

void reference_list_update_payload(s_data_array *array, long *first_reference_index, long datum_index, long payload_size, void const *payload)
{
	long reference_index;
	bool found = false;

	match_assert(THIS_FILE, 162, array);
	match_assert(THIS_FILE, 163, first_reference_index);
	match_assert(THIS_FILE, 164, (size_t)payload_size==array->size-sizeof(struct data_reference));
	match_assert(THIS_FILE, 165, payload!=NULL);

	reference_index = *first_reference_index;

	while (reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, reference_index);
		if (reference->datum_index == datum_index)
		{
			void *payload_storage = offset_pointer(reference, sizeof(data_reference));

			csmemcpy(payload_storage, payload, payload_size);
			found = true;
			break;
		}

		reference_index = reference->next_reference_index;
	}

	match_vassert(THIS_FILE, 184, found, csnzprintf(temporary, NUMBEROF(temporary), "attempt to update payload for invalid element %ld in reference list", datum_index));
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

	match_vassert(THIS_FILE, 211, false, csnzprintf(temporary, NUMBEROF(temporary), "attempt to remove invalid element %ld from reference list", datum_index));
}

bool reference_list_contains(s_data_array *array, long *first_reference_index, long datum_index)
{
	bool contains = false;

	while (*first_reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(array, *first_reference_index);
		if (reference->datum_index == datum_index)
		{
			contains = true;
			break;
		}

		first_reference_index = &reference->next_reference_index;
	}

	return contains;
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

void reference_list_copy(s_data_array *result, s_data_array const *source)
{
	data_copy(source, result);
}

