#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "input/input_abstraction.h"

// Input action IDs belong to the MCC host. The function name is inferred.
long mcc_action_to_game_control(byte action)
{
	long control = 127;

	switch (action)
	{
	case 0: control = _button_jump; break;
	case 1:
	case 56:
	case 65: control = _button_switch_grenade; break;
	case 2: control = _button_pick_up_primary_weapon; break;
	case 3: control = _button_reload; break;
	case 4: control = _button_switch_weapon; break;
	case 5: control = _button_melee_attack; break;
	case 7: control = _button_throw_grenade; break;
	case 8: control = _button_fire; break;
	case 9: control = _button_crouch; break;
	case 10: control = _button_scope_zoom; break;
	case 11: control = _button_scope_zoom_in; break;
	case 12: control = _button_scope_zoom_out; break;
	case 13: control = _button_pick_up_secondary_weapon; break;
	case 15: control = _button_banshee_bomb; break;
	case 16: control = _extended_button_move_forward; break;
	case 17: control = _extended_button_move_backward; break;
	case 18: control = _extended_button_strafe_left; break;
	case 19: control = _extended_button_strafe_right; break;
	case 20: control = _button_show_scoreboard; break;
	case 21: control = _button_brake; break;
	case 22: control = _button_trick; break;
	case 24: control = _button_vehicle_secondary_fire; break;
	case 49: control = _button_dual_wield_secondary_fire; break;
	case 61: control = _button_ping_navpoints; break;
	case 6:
	case 64: control = _button_flashlight; break;
	}

	return control;
}

// These two helpers use the same ID groups. The specific kind of ID
// and the original names are unknown.
long mcc_normalize_group_id(long id)
{
	switch (id)
	{
	case 14:
	case 19:
	case 23:
	case 31:
	case 34:
	case 44:
	case 48:
	case 52:
		return 16;
	case 15:
	case 21:
	case 24:
	case 28:
	case 32:
	case 35:
	case 43:
	case 49:
	case 51:
		return 17;
	case 16:
	case 20:
	case 25:
	case 27:
	case 33:
	case 36:
	case 45:
	case 50:
		return 18;
	case 17:
	case 22:
	case 26:
	case 30:
	case 37:
	case 46:
		return 19;
	default:
		return id;
	}
}

void mcc_get_group_id_range(long group, long *first, long *last)
{
	switch (group)
	{
	case 0:
		*first = 14;
		*last = 17;
		break;
	case 1:
		break;
	case 2:
		*first = 23;
		*last = 26;
		break;
	case 3:
		*first = 27;
		*last = 30;
		break;
	case 7:
	case 22:
		*first = 31;
		*last = 33;
		break;
	case 4:
		*first = 43;
		*last = 47;
		break;
	case 15:
		*first = 48;
		*last = 49;
		break;
	case 16:
		*first = 18;
		*last = 22;
		break;
	case 14:
		*first = 34;
		*last = 38;
		break;
	case 5:
		*first = 50;
		*last = 52;
		break;
	default:
		*first = NONE;
		*last = NONE;
		break;
	}
}
