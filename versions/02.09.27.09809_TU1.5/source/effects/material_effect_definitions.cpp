/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/material_effect_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\material_effect_definitions.cpp"

/* ---------- public code */

e_effect_type get_collision_material_effect_type_from_sweetener_size(long sweetener_size)
{
	match_assert(THIS_FILE, 818, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));

	return (e_effect_type)(sweetener_size + _material_effect_collision_small);
}
