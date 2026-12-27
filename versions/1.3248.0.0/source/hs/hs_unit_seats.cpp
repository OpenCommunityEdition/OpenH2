#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/hs_unit_seats.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"

#undef memset
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_unit_seats.cpp"

enum
{
	k_hs_unit_seat_count_bits = 16
};

/* ---------- prototypes */

static bool hs_match_unit_seat_internal(long unit_index, long seat_index, long hs_unit_seat_designator);

/* ---------- code */

long hs_get_unit_seats(long object_index, long hs_unit_seat_designator, e_vehicle_seat_desire seat_desire_type, e_unit_seat_occupancy_type occupancy_type, unit_seat_source *out_unit_seats, long maximum_seat_count)
{
	long matching_seat_count = 0;
	unit_seat_source seat_array_all[64];
	long all_seat_count = unit_get_all_seats(object_index, seat_array_all, NUMBEROF(seat_array_all));

	for (long unit_seat_index = 0; unit_seat_index < all_seat_count && matching_seat_count < maximum_seat_count; unit_seat_index++)
	{
		unit_seat_source const *source = &seat_array_all[unit_seat_index];

		if (hs_match_unit_seat_internal(source->unit_index, source->seat_index, hs_unit_seat_designator))
		{
			bool valid = true;

			switch (seat_desire_type)
			{
			case _vehicle_seat_desire_any_non_driver:
				match_assert(THIS_FILE, 51, source->seat);
				valid = !source->seat->flags.test(_unit_seat_driver_bit);
				break;
			case _vehicle_seat_desire_gunner:
				match_assert(THIS_FILE, 56, source->seat);
				valid = source->seat->flags.test(_unit_seat_gunner_bit);
				break;
			case _vehicle_seat_desire_passenger:
				match_assert(THIS_FILE, 61, source->seat);
				valid = !source->seat->flags.test(_unit_seat_driver_bit) && !source->seat->flags.test(_unit_seat_gunner_bit);
				break;
			case _vehicle_seat_desire_driver:
				match_assert(THIS_FILE, 66, source->seat);
				valid = source->seat->flags.test(_unit_seat_driver_bit);
				break;
			}

			if (valid)
			{
				switch (occupancy_type)
				{
				case _unit_seat_occupied:
					valid = unit_seat_filled(source->unit_index, source->seat_index);
					break;
				case _unit_seat_empty:
					valid = !unit_seat_filled(source->unit_index, source->seat_index);
					break;
				default:
					valid = true;
					break;
				}

				if (valid)
				{
					out_unit_seats[matching_seat_count] = *source;
					matching_seat_count++;
				}
			}
		}
	}

	return matching_seat_count;
}

bool hs_unit_in_seat(long unit_index, long hs_unit_seat_designator)
{
	bool in_matching_seat = false;
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		in_matching_seat = hs_match_unit_seat_internal(unit->object.parent_object_index, unit->unit.parent_seat_index, hs_unit_seat_designator);
	}

	return in_matching_seat;
}

static bool hs_match_unit_seat_internal(long unit_index, long seat_index, long hs_unit_seat_designator)
{
	bool success = false;

	match_assert(THIS_FILE, 127, seat_index>= 0);
	match_assert(THIS_FILE, 128, unit_index!=NONE);

	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
	long unit_definition_index = unit->definition_index;

	match_vassert(THIS_FILE, 131, seat_index<match_assert_return(THIS_FILE, 131, unit_definition_get(unit_definition_index))->unit.seats.count,
		"seat_index<assert_return(unit_definition_get(unit_definition_index))->unit.seats.count");

	if (hs_unit_seat_designator == NONE)
	{
		success = true;
	}
	else
	{
		long seat_mapping_start_index = hs_unit_seat_designator & 0xFFFF;
		long seat_mapping_count = (hs_unit_seat_designator & 0xFFFF0000) >> k_hs_unit_seat_count_bits;

		for (long seat_mapping_offset = 0; seat_mapping_offset < seat_mapping_count; seat_mapping_offset++)
		{
			long seat_mapping_index = seat_mapping_start_index + seat_mapping_offset;
			s_hs_unit_seat_mapping const *seat_mapping = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_unit_seats, seat_mapping_index, s_hs_unit_seat_mapping const);

			match_assert(THIS_FILE, 147, seat_mapping);

			if (seat_mapping->unit_definition_index == unit_definition_index)
			{
				success = seat_mapping->unit_seats.test(seat_index);
				break;
			}
		}
	}

	return success;
}

long hs_encode_unit_seat_mapping(long unit_seat_start_index, long unit_seat_mapping_count)
{
	match_assert(THIS_FILE, 164, IN_RANGE(unit_seat_start_index, 0, k_maximum_hs_unit_seat_mappings-1));
	match_assert(THIS_FILE, 165, IN_RANGE(unit_seat_mapping_count, 0, k_maximum_hs_unit_seat_mappings));
	match_assert(THIS_FILE, 166, unit_seat_start_index+unit_seat_mapping_count<=k_maximum_hs_unit_seat_mappings);

	return (unit_seat_start_index & 0xFFFF) | ((unit_seat_mapping_count << k_hs_unit_seat_count_bits) & 0xFFFF0000);
}

bool hs_get_unit_seats_from_substring(long unit_definition_index, char const *seat_substring, c_static_flags<k_maximum_hs_unit_seats> *out_unit_seats)
{
	match_assert(THIS_FILE, 176, seat_substring);
	match_assert(THIS_FILE, 177, out_unit_seats);
	match_assert(THIS_FILE, 178, unit_definition_index!=NONE);

	bool success = false;
	memset(out_unit_seats, 0, sizeof(*out_unit_seats));

	struct unit_definition const *unit_definition = unit_definition_get(unit_definition_index);
	for (long seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 187, unit_definition)->unit.seats, seat_index, unit_seat);
		char const *seat_label_string = ((c_old_string_id const *)&seat->label)->get_string();

		if (seat_label_string && seat_substring && strstr(seat_label_string, seat_substring))
		{
			out_unit_seats->set(seat_index, true);
			success = true;
		}
	}

	return success;
}
