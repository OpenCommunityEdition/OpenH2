#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "game/game.h"
#include "game/game_time.h"
#include "input/controllers.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_storage.cpp"

enum e_user_interface_storage_type
{
	_user_interface_storage_type_none = 0,
	_user_interface_storage_type_player_profile,
	_user_interface_storage_type_game_variant,
	k_user_interface_storage_type_count
};

enum e_user_interface_storage_work_pool_state
{
	_user_interface_storage_work_pool_state_working = 0,
	_user_interface_storage_work_pool_state_done
};

enum
{
	k_maximum_tracked_storage_contexts = 8,
	k_ui_storage_short_timeout_ms = 500,
	k_ui_storage_work_pool_long_message_ms = 1000,
	k_ui_storage_long_timeout_ms = 3000
};

/* ---------- types */

struct s_user_interface_storage_context : public s_saved_game_io_completion
{
	c_enum<e_controller_index, char, k_no_controller, k_number_of_controllers> controller_index;
	c_enum<e_user_interface_storage_type, char, _user_interface_storage_type_none, k_user_interface_storage_type_count> type;
	unsigned long start_time_ms;
	union
	{
		s_player_profile profile;
		s_game_variant variant;
	} data;
};

class c_user_interface_storage_work_pool
{
public:
	c_user_interface_storage_work_pool();
	~c_user_interface_storage_work_pool();

	void add_storage_context(s_user_interface_storage_context *context);
	e_user_interface_storage_work_pool_state update();
	unsigned long get_elapsed_milliseconds() const;

private:
	bool check_if_done(s_user_interface_storage_context *context) const;
	void wait_until_done(s_user_interface_storage_context *context);
	void dispose_context(s_user_interface_storage_context **context);

	unsigned long m_start_time_ms;
	c_static_array<s_user_interface_storage_context *, k_maximum_tracked_storage_contexts> m_tracked_contexts;
};

/* ---------- prototypes */

s_user_interface_storage_context *user_interface_storage_allocate_internal(c_user_interface_storage_work_pool *work_pool, e_user_interface_storage_type type);
void user_interface_storage_free_internal(s_user_interface_storage_context *context);
void user_interface_storage_block_input_on_completion(e_controller_index controller_index, string_id title, s_saved_game_io_completion *completion);

/* ---------- globals */

long g_user_interface_storage_allocation_count;
bool g_ui_force_long_progress;

/* ---------- code */

void user_interface_storage_save_player_profile(e_controller_index controller_index, long profile_index, s_player_profile *profile, c_user_interface_storage_work_pool *work_pool)
{
	match_assert(THIS_FILE, 153, profile);

	s_user_interface_storage_context *context = user_interface_storage_allocate_internal(work_pool, _user_interface_storage_type_player_profile);

	if (context != NULL)
	{
		context->data.profile = *profile;

		if (player_profile_save_nonblocking(profile_index, &context->data.profile, context))
		{
			if (work_pool == NULL)
			{
				user_interface_storage_block_input_on_completion(controller_index, _string_id_saving_player_profile, context);
			}
		}
		else if (work_pool == NULL)
		{
			user_interface_storage_free_internal(context);
			context = NULL;
		}
	}

	if (context == NULL)
	{
		player_profile_save_blocking(profile_index, profile);
	}
}

s_saved_game_io_completion *user_interface_storage_allocate_io_completion(c_user_interface_storage_work_pool *work_pool)
{
	match_assert(THIS_FILE, 189, work_pool!=NULL);

	return user_interface_storage_allocate_internal(work_pool, _user_interface_storage_type_none);
}

void user_interface_storage_free_internal(s_user_interface_storage_context *context)
{
	if (context != NULL)
	{
		match_assert(THIS_FILE, 235, g_user_interface_storage_allocation_count>0);
		ui_track_delete(context);
		g_user_interface_storage_allocation_count--;
	}
}

c_user_interface_storage_work_pool::c_user_interface_storage_work_pool()
{
	m_start_time_ms = user_interface_milliseconds();
	m_tracked_contexts.set_all(NULL);
}

c_user_interface_storage_work_pool::~c_user_interface_storage_work_pool()
{
	for (long context_index = 0; context_index < m_tracked_contexts.get_count(); context_index++)
	{
		if (m_tracked_contexts[context_index] != NULL)
		{
			wait_until_done(m_tracked_contexts[context_index]);
			dispose_context(&m_tracked_contexts[context_index]);
			match_assert(THIS_FILE, 282, m_tracked_contexts[context_index]==NULL);
		}
	}
}

e_user_interface_storage_work_pool_state c_user_interface_storage_work_pool::update()
{
	e_user_interface_storage_work_pool_state state = _user_interface_storage_work_pool_state_done;

	for (long context_index = 0; context_index < m_tracked_contexts.get_count(); context_index++)
	{
		if (m_tracked_contexts[context_index] != NULL)
		{
			if (check_if_done(m_tracked_contexts[context_index]))
			{
				dispose_context(&m_tracked_contexts[context_index]);
				match_assert(THIS_FILE, 320, m_tracked_contexts[context_index]==NULL);
			}
			else
			{
				state = _user_interface_storage_work_pool_state_working;
			}
		}
	}

	return state;
}

unsigned long c_user_interface_storage_work_pool::get_elapsed_milliseconds() const
{
	return user_interface_milliseconds() - m_start_time_ms;
}

bool c_user_interface_storage_work_pool::check_if_done(s_user_interface_storage_context *context) const
{
	match_assert(THIS_FILE, 341, context);

	return context->done;
}

void c_user_interface_storage_work_pool::wait_until_done(s_user_interface_storage_context *context)
{
	match_assert(THIS_FILE, 348, context);

	async_yield_until_done(&context->done, true);
}

void c_user_interface_storage_work_pool::dispose_context(s_user_interface_storage_context **context)
{
	match_assert(THIS_FILE, 357, context);
	match_assert(THIS_FILE, 358, *context);

	user_interface_storage_free_internal(*context);
	*context = NULL;
}

bool user_interface_storage_io_in_progress(void)
{
	return g_user_interface_storage_allocation_count > 0;
}
