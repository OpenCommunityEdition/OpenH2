/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\units\\unit_definitions.cpp"

/* ---------- public code */

long unit_definition_get_active_hud_index(unit_definition const *unit_definition, bool in_multiplayer)
{
	long hud_index = NONE;

	return hud_index;
}

long unit_definition_get_seat_active_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	long hud_index = NONE;

	return hud_index;
}

long unit_definition_get_active_new_hud_index(unit_definition const *unit_definition, bool in_multiplayer)
{
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	hud_index = (short)MIN(hud_index, unit_definition->unit.new_hud_interfaces.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.new_hud_interfaces, hud_index, unit_hud_reference)->hud.index;

	return result;
}

long unit_definition_get_seat_active_new_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	hud_index = (short)MIN(hud_index, seat->new_hud_interfaces.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&seat->new_hud_interfaces, hud_index, unit_hud_reference)->hud.index;

	return result;
}

unit_seat *unit_definition_find_seat(unit_definition *definition, string_id seat_label)
{
	long total_seats = definition->unit.seats.count;

	for (long seat_index = 0; seat_index < total_seats; seat_index++)
	{
		unit_seat *this_seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, seat_index, unit_seat);

		if (this_seat->label == seat_label)
		{
			return this_seat;
		}
	}

	return NULL;
}
