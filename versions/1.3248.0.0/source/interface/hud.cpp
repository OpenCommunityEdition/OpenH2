#include "mcc/vista.h"

/*
HUD.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "devices/device_controls.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/hud_nav_points.h"
#include "interface/interface.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "items/item_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/main_screenshot.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\hud.cpp"

enum
{
	k_number_of_temporary_hud_reticle_points = 16
};

/* The state text changes when its id does. These are added to the index of the object the text is about. */
enum
{
	_hud_state_text_respawn_failure_combat = 0x1,
	_hud_state_text_respawn_failure_enemies = 0x2,
	_hud_state_text_respawn_failure_moving = 0x4,
	_hud_state_text_respawn_failure_vehicle = 0x8,
	_hud_state_text_switch_to_weapon = 0x10,
	_hud_state_text_pickup_or_dual_wield = 0x20,
	_hud_state_text_swap_or_dual_wield = 0x40,
	_hud_state_text_dual_wield_only = 0x80,
	_hud_state_text_pickup_primary = 0x100,
	_hud_state_text_swap_primary = 0x200,
	_hud_state_text_touch_device = 0x400,
	_hud_state_text_enter_seat = 0x800,
	_hud_state_text_flip_vehicle = 0x1000,
	_hud_state_text_trade_weapon = 0x4000,
	_hud_state_text_boarding_melee = 0x8000,
	_hud_state_text_boarding_grenade = 0x10000
};

/* ---------- prototypes */

void temporary_hud_draw_reticle(real angle, real_argb_color const *color);

/* ---------- globals */

bool disable_hud = false;
bool temporary_hud = false;
hud_globals_definition *hud_globals = NULL;
hud_scripted_globals_definition *hud_scripted_globals = NULL;

/* ---------- code */

void hud_handle_tag_changes(
	void)
{
	hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));
}

void hud_update(
	void)
{
	motion_sensor_update();
	new_hud_update();
	hud_messaging_globals_update();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		hud_update_nav_points(user_index);

		if (hud_scripted_globals->show_hud_messages)
		{
			hud_messaging_update(user_index);
		}
	}
}

void temporary_hud_draw_reticle(
	real angle,
	real_argb_color const *color)
{
	real_point3d points[k_number_of_temporary_hud_reticle_points];
	short point_index;
	real radius = tangent(0.5f * angle) * (1.0f / 16.0f);
	real theta_step = (2.0f * _pi) / k_number_of_temporary_hud_reticle_points;
	real current_theta = 0.0f;

	for (point_index = 0; point_index < k_number_of_temporary_hud_reticle_points; point_index++)
	{
		set_real_point3d(&points[point_index], cosine(current_theta) * radius, sine(current_theta) * radius, -1.0f / 16.0f);
		matrix4x3_transform_point(&render.projection.view_to_world, &points[point_index], &points[point_index]);
		current_theta += theta_step;
	}

	for (point_index = 0; point_index < k_number_of_temporary_hud_reticle_points; point_index++)
	{
		render_debug_line(false, &points[point_index], &points[(point_index + 1) % k_number_of_temporary_hud_reticle_points], color);
	}
}

void hud_load(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_loading_begin : _string_id_hud_loading_end;

		scripted_hud_messages_clear();
		hud_print_message(players_first_active_user(), message);
	}
}

void hud_saving(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_saving_begin : _string_id_hud_saving_end;

		scripted_hud_messages_clear();
		hud_print_message(players_first_active_user(), message);
	}
}

void hud_autosave(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_autosave_begin : _string_id_hud_autosave_end;

		scripted_hud_messages_clear();

		if (begin && hud_globals->checkpoint_sound.index != NONE)
		{
			unspatialized_impulse_sound_new(hud_globals->checkpoint_sound.index, 1.0f);
		}

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				hud_print_message(user_index, message);
			}
		}
	}
}

void hud_dropped_weapon(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE)
	{
		item_definition *item_definition = item_definition_get(item_definition_index);
		match_assert(THIS_FILE, 945, item_definition);

		c_static_wchar_string<512> singular;
		c_static_wchar_string<512> plural;

		hud_get_string(item_definition->item.singular_quantity_message, &singular);
		hud_get_string(item_definition->item.plural_quantity_message, &plural);
		hud_freeze_quantity_message(user_index, singular, plural);
	}
}

void hud_picked_up_weapon(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);

		match_assert(THIS_FILE, 967, item_definition);
		hud_print_message(user_index, item_definition->item.picked_up_message);
	}
}

void hud_picked_up_powerup(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);

		match_assert(THIS_FILE, 983, item_definition);
		hud_print_message(user_index, item_definition->item.picked_up_message);
	}
}

hud_globals_definition const *hud_globals_get(
	void)
{
	return hud_globals;
}

bool scripted_show_hud_help_text(
	bool show)
{
	hud_scripted_globals->show_hud_help_text = show;

	return hud_scripted_globals->show_hud_help_text;
}

bool scripted_show_hud_messages(
	bool show)
{
	hud_scripted_globals->show_hud_messages = show;

	return hud_scripted_globals->show_hud_messages;
}

bool hud_rendering_disabled(
	void)
{
	return screenshot_disable_hud();
}
