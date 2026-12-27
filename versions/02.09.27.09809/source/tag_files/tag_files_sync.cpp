/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_files_sync.h"

#ifdef TAG_BUILD
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_rumble.h"
#include "interface/hud.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "math/random_math.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "sound/game_sound_deterministic.h"
#include "sound/game_sound_player_effects.h"
#include "sound/sound_manager.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* what has to happen again when the tags that have changed are loaded; the names are inferred */
enum
{
	_tag_sync_reload_map_bit = 0,
	_tag_sync_rebuild_havok_environment_bit
};

enum
{
	k_tag_sync_havok_game_state_flags = FLAG(_flush_physics_environment_bit) |
		FLAG(_flush_networking_bit) |
		FLAG(_doesnt_effect_location_after_death_bit) |
		FLAG(_dont_cancel_pending_game_save_bit)
};

/* ---------- types */

/* The names of these two and of the functions of tag_files_sync_pc.cpp are inferred. */
struct s_changed_tag
{
	unsigned long group_tag;
	char name[256];
};

class c_changed_tag_iterator
{
public:
	virtual void reset() = 0;
	virtual bool next() = 0;
	virtual bool get(s_changed_tag *changed_tag) = 0;
};

/* ---------- prototypes */

void tag_files_sync_platform_initialize(void);
void tag_files_sync_platform_dispose(void);
void tag_files_sync_platform_idle(void);
bool tag_files_sync_platform_tags_changed(void);
void tag_files_sync_platform_begin(void);
c_changed_tag_iterator *tag_files_sync_platform_iterator_new(void);
void tag_files_sync_platform_iterator_delete(c_changed_tag_iterator *iterator);
void tag_files_sync_platform_end(void);
void animation_cache_prepare_for_tag_reload(void);
bool animation_cache_recover_from_tag_reload(void);

void first_person_weapons_reset_animations(void);
void game_engine_handle_tag_changes(void);
void tags_clear_reloaded_flags(void);
bool tag_needs_reloading(long tag_index);
void user_interface_prepare_for_tag_reload(void);
void user_interface_recover_from_tag_load(void);

static void tag_files_sync_prepare_for_reload(unsigned long flags);
static void tag_files_sync_recover_from_reload(unsigned long flags);

/* ---------- public code */

void tag_files_sync_initialize(void)
{
	tag_files_sync_platform_initialize();
}

void tag_files_sync_dispose(void)
{
	tag_files_sync_platform_dispose();
}

static void tag_files_sync_prepare_for_reload(
	unsigned long flags)
{
	animation_cache_prepare_for_tag_reload();
	if (game_in_progress())
	{
		sound_manager_prepare_for_tag_reload();
		rumble_clear_all_now();
	}
	tags_clear_reloaded_flags();
	if (game_in_progress())
	{
		havok_save_to_game_state(TEST_BIT(flags, _tag_sync_rebuild_havok_environment_bit) ? k_tag_sync_havok_game_state_flags : 0);
		user_interface_prepare_for_tag_reload();
	}
	editor_prepare_for_tag_reload(TEST_BIT(flags, _tag_sync_reload_map_bit));
}

static void tag_files_sync_recover_from_reload(
	unsigned long flags)
{
	if (game_in_progress())
	{
		main_status("last_tag_sync", "time %d", game_time_get());
	}
	else
	{
		main_status("last_tag_sync", "out of game");
	}

	progress_disable_callbacks(true);
	random_seed_allow_use();

	bool success = animation_cache_recover_from_tag_reload();
	if (success && game_in_progress())
	{
		if (TEST_BIT(flags, _tag_sync_reload_map_bit))
		{
			main_game_reload_map(global_structure_bsp_index_get());
		}
		game_sound_deterministic_handle_tag_reload();
		game_sound_player_effects_handle_tag_reload();
		game_engine_handle_tag_changes();
		hud_handle_tag_changes();
		objects_handle_tag_changes();
		first_person_weapons_reset_animations();
		effects_handle_tag_changes();
		sound_manager_handle_tag_reload();
		structure_decals_reset();
	}
	tags_clear_reloaded_flags();
	if (game_in_progress())
	{
		havok_load_from_game_state(TEST_BIT(flags, _tag_sync_rebuild_havok_environment_bit) ? k_tag_sync_havok_game_state_flags : 0);
		user_interface_recover_from_tag_load();
	}
	editor_handle_tag_reload(TEST_BIT(flags, _tag_sync_reload_map_bit));

	progress_disable_callbacks(false);
	random_seed_disallow_use();

	if (!success)
	{
		error(_error_log, "Reloading tags failed. The game must abort.");
		error(_error_log, "Reboot xbox and try 'tool xsync-recache-failed-tags'");
		main_halt_and_display_errors();
	}
}

#endif // TAG_BUILD

void tag_files_sync_idle(void)
{
#ifdef TAG_BUILD
	tag_files_sync_platform_idle();
	if (tag_files_sync_platform_tags_changed())
	{
		tag_files_sync_platform_begin();

		unsigned long flags = 0;

		c_changed_tag_iterator *changed_tags = tag_files_sync_platform_iterator_new();
		if (changed_tags != NULL)
		{
			c_tag_marker tag_marker;

			while (changed_tags->next())
			{
				s_changed_tag changed_tag;

				if (changed_tags->get(&changed_tag))
				{
					long changed_tag_index = tag_loaded(changed_tag.group_tag, changed_tag.name);
					if (changed_tag_index != NONE)
					{
						tag_group_dependencies_mark_tag_for_reload(changed_tag_index, &tag_marker);
					}
				}
			}
			tag_files_sync_platform_iterator_delete(changed_tags);
		}

		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, NONE);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (tag_needs_reloading(tag_index))
			{
				unsigned long group_tag = tag_get_group_tag(tag_index);

				if (TEST_BIT(tag_group_get(group_tag)->flags, _tag_group_is_part_of_scenario_bit))
				{
					SET_BIT(flags, _tag_sync_reload_map_bit, true);
				}
				if (havok_must_rebuild_environtment_when_tag_of_this_group_changes(group_tag))
				{
					SET_BIT(flags, _tag_sync_rebuild_havok_environment_bit, true);
				}
			}
		}

		tag_files_sync_prepare_for_reload(flags);
		if (!TEST_BIT(flags, _tag_sync_reload_map_bit))
		{
			tag_group_dependencies_reload_changed_tags((e_tag_reload_stage)0);
		}
		tag_files_sync_recover_from_reload(flags);
		tag_files_sync_platform_end();
		main_time_reset();
	}
#endif
}
