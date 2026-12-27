/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/props.h"
#include "memory/data.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_props.cpp"

/* ---------- globals */

s_data_array *prop_data;
s_data_array *prop_ref_data;
s_data_array *tracking_data;

/* ---------- code */

void props_initialize(void)
{
	prop_data = data_new("prop", 256, sizeof(prop_datum), 0, THIS_FILE, 13, (c_allocation_base *)g_gamestate_allocation);
	prop_ref_data = data_new("prop_ref", 1024, sizeof(prop_ref_datum), 0, THIS_FILE, 14, (c_allocation_base *)g_gamestate_allocation);
	tracking_data = data_new("tracking", 100, sizeof(tracking_datum), 0, THIS_FILE, 15, (c_allocation_base *)g_gamestate_allocation);

	match_assert(THIS_FILE, 17, prop_data);
	match_assert(THIS_FILE, 18, prop_ref_data);
	match_assert(THIS_FILE, 19, tracking_data);
}

void props_initialize_for_new_map(void)
{
	data_make_valid(prop_data);
	data_make_valid(prop_ref_data);
	data_make_valid(tracking_data);
}

void props_dispose(void)
{
}
