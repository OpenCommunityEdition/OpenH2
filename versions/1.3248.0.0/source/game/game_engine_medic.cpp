#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine_internal.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_engine_medic.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_medic.cpp"

extern s_medic_globals *medic_globals;

class c_medic_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_added(long player_index) const;
	virtual void game_starting() const;
	virtual void update() const;
	virtual bool test_flag(long flag) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

#pragma push_macro("memset")
#undef memset

void c_medic_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;

	match_assert(THIS_FILE, 694, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 695, state_data);

	memset(medic_state_data, 0, sizeof(s_medic_engine_state_data));
	build_global_baseline(&medic_state_data->global_state);
}

#pragma pop_macro("memset")

void c_medic_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 714, update_mask);
	match_assert(THIS_FILE, 715, *update_mask!=0);
	match_assert(THIS_FILE, 716, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 717, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &medic_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_medic_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_state_data->team_bitvectors[team_index] != medic_globals->team_bitvectors[team_index])
			{
				medic_state_data->team_bitvectors[team_index] = medic_globals->team_bitvectors[team_index];
				SET_BIT(actual_update_mask, _simulation_medic_update_team_bitvectors_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_medic_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_medic_engine_state_data const *medic_state_data = (s_medic_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 754, update_mask!=0);
	match_assert(THIS_FILE, 755, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 756, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &medic_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_medic_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_globals->team_bitvectors[team_index] != medic_state_data->team_bitvectors[team_index])
				medic_globals->team_bitvectors[team_index] = medic_state_data->team_bitvectors[team_index];
		}
	}

	return update_success;
}

long c_medic_engine::get_type() const
{
	return _game_engine_type_medic;
}

#pragma push_macro("memset")
#undef memset

bool c_medic_engine::initialize_for_new_map() const
{
	medic_globals = &game_engine_globals->medic_globals;
	memset(medic_globals, 0, sizeof(s_medic_globals));

	return true;
}

#pragma pop_macro("memset")

void c_medic_engine::player_added(long player_index) const
{
}

void c_medic_engine::game_starting() const
{
}

void c_medic_engine::update() const
{
}

bool c_medic_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_medic_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_medic_engine_globals;
}

void c_medic_engine::promote_to_simulation_authority() const
{
}
