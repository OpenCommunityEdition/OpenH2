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

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_storage.cpp"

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
static void user_interface_storage_block_input_on_completion(e_controller_index controller_index, string_id title, s_saved_game_io_completion *completion);
static e_saved_game_dialog_result user_interface_storage_update_callback(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error);
static void user_interface_storage_finished_callback(unsigned long context_data);
static e_saved_game_dialog_result user_interface_storage_work_pool_update_callback(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error);
static void user_interface_storage_work_pool_finished_callback(unsigned long context_data);
static bool user_interface_storage_timeout_complete(unsigned long elapsed_ms);

/* ---------- globals */

long g_user_interface_storage_allocation_count;
bool g_ui_force_long_progress;

/* ---------- code */

void user_interface_storage_save_game_variant(e_controller_index controller_index, long variant_index, s_game_variant *variant, c_user_interface_storage_work_pool *work_pool)
{
	match_assert(THIS_FILE, 105, variant);

	s_user_interface_storage_context *context = user_interface_storage_allocate_internal(work_pool, _user_interface_storage_type_game_variant);

	if (context != NULL)
	{
		context->data.variant = *variant;

		if (game_variant_save_nonblocking(variant_index, &context->data.variant, context))
		{
			if (work_pool == NULL)
			{
				user_interface_storage_block_input_on_completion(controller_index, _string_id_saving_game_variant, context);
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
		game_variant_save_blocking(variant_index, variant);
	}
}

void user_interface_storage_save_player_profile(e_controller_index controller_index, long profile_index, s_player_profile *profile, c_user_interface_storage_work_pool *work_pool)
{
	match_assert(THIS_FILE, 142, profile);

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
	match_assert(THIS_FILE, 178, work_pool!=NULL);

	return user_interface_storage_allocate_internal(work_pool, _user_interface_storage_type_none);
}

bool user_interface_storage_io_in_progress(void)
{
	return g_user_interface_storage_allocation_count > 0;
}

s_user_interface_storage_context *user_interface_storage_allocate_internal(c_user_interface_storage_work_pool *work_pool, e_user_interface_storage_type type)
{
	s_user_interface_storage_context *context = NULL;

	if (game_in_progress())
	{
		context = UI_NEW(THIS_FILE, 197) s_user_interface_storage_context;

		if (context != NULL)
		{
			context->done = true;
			context->success = false;
			context->error = _saved_game_file_error_unknown;
			context->type = type;
			context->start_time_ms = user_interface_milliseconds();
			g_user_interface_storage_allocation_count++;
		}

		if (work_pool != NULL && context != NULL)
		{
			work_pool->add_storage_context(context);
		}
	}

	return context;
}

void user_interface_storage_free_internal(s_user_interface_storage_context *context)
{
	if (context != NULL)
	{
		match_assert(THIS_FILE, 224, g_user_interface_storage_allocation_count>0);
		ui_track_delete(context);
		g_user_interface_storage_allocation_count--;
	}
}

static void user_interface_storage_block_input_on_completion(e_controller_index controller_index, string_id title, s_saved_game_io_completion *completion)
{
	s_user_interface_storage_context *context = (s_user_interface_storage_context *)completion;

	context->controller_index = controller_index;
	display_save_game_dialog(
		(game_in_progress() && game_is_ui_shell()) ?
			_console_window :
			user_interface_controller_get_player_specific_render_window(controller_index),
		(short)FLAG(controller_index),
		title,
		user_interface_storage_update_callback,
		user_interface_storage_finished_callback,
		(unsigned long)completion);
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
			match_assert(THIS_FILE, 271, m_tracked_contexts[context_index]==NULL);
		}
	}
}

void c_user_interface_storage_work_pool::add_storage_context(s_user_interface_storage_context *context)
{
	bool added = false;

	for (long context_index = 0; context_index < m_tracked_contexts.get_count(); context_index++)
	{
		if (m_tracked_contexts[context_index] == NULL)
		{
			m_tracked_contexts[context_index] = context;
			added = true;
			break;
		}
	}

	match_vassert(THIS_FILE, 293, added, "ui storage work queue cannot track another storage context");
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
				match_assert(THIS_FILE, 309, m_tracked_contexts[context_index]==NULL);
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
	match_assert(THIS_FILE, 330, context);

	return context->done;
}

void c_user_interface_storage_work_pool::wait_until_done(s_user_interface_storage_context *context)
{
	match_assert(THIS_FILE, 337, context);

	async_yield_until_done(&context->done, true);
}

void c_user_interface_storage_work_pool::dispose_context(s_user_interface_storage_context **context)
{
	match_assert(THIS_FILE, 346, context);
	match_assert(THIS_FILE, 347, *context);

	user_interface_storage_free_internal(*context);
	*context = NULL;
}

static e_saved_game_dialog_result user_interface_storage_update_callback(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error)
{
	e_saved_game_dialog_result result = _saved_game_dialog_notdone;
	s_user_interface_storage_context *io_context = (s_user_interface_storage_context *)context_data;
	unsigned long elapsed_time = user_interface_milliseconds() - io_context->start_time_ms;

	if (io_context->done && user_interface_storage_timeout_complete(elapsed_time))
	{
		if (io_context->success)
		{
			*out_error = _saved_game_file_error_none;
		}
		else
		{
			*out_error = io_context->error;
		}

		result = _saved_game_dialog_done;
	}
	else
	{
		result = _saved_game_dialog_notdone;
		*out_title = _string_id_message_saving_file;
	}

	return result;
}

static void user_interface_storage_finished_callback(unsigned long context_data)
{
	s_user_interface_storage_context *context = (s_user_interface_storage_context *)context_data;

	async_yield_until_done(&context->done, true);
	user_interface_storage_free_internal(context);
}

c_user_interface_storage_work_pool *user_interface_storage_work_pool_create(void)
{
	return UI_NEW(THIS_FILE, 403) c_user_interface_storage_work_pool();
}

void user_interface_storage_block_input_on_work_pool_completion(c_user_interface_storage_work_pool *work_pool, bool pause_game)
{
	match_assert(THIS_FILE, 410, work_pool);

	if (pause_game && !game_time_get_paused())
	{
		game_time_set_paused(true);
	}

	display_save_game_dialog(
		_console_window,
		user_interface_controller_get_signed_in_controllers_mask(),
		_string_id_empty_string,
		user_interface_storage_work_pool_update_callback,
		user_interface_storage_work_pool_finished_callback,
		(unsigned long)work_pool);
}

static e_saved_game_dialog_result user_interface_storage_work_pool_update_callback(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error)
{
	c_user_interface_storage_work_pool *work_pool = (c_user_interface_storage_work_pool *)context_data;
	e_saved_game_dialog_result result = _saved_game_dialog_notdone;
	bool done = (work_pool->update() == _user_interface_storage_work_pool_state_done);
	unsigned long elapsed_time = work_pool->get_elapsed_milliseconds();

	if (done && user_interface_storage_timeout_complete(elapsed_time))
	{
		result = _saved_game_dialog_done;
	}

	if (elapsed_time <= k_ui_storage_work_pool_long_message_ms)
	{
		*out_title = _string_id_saving_progress_short;
	}
	else
	{
		*out_title = _string_id_saving_progress_long;
	}

	return result;
}

static void user_interface_storage_work_pool_finished_callback(unsigned long context_data)
{
	c_user_interface_storage_work_pool *work_pool = (c_user_interface_storage_work_pool *)context_data;

	ui_track_delete(work_pool);
}

static bool user_interface_storage_timeout_complete(unsigned long elapsed_ms)
{
	return (!g_ui_force_long_progress && elapsed_ms <= k_ui_storage_short_timeout_ms) || elapsed_ms >= k_ui_storage_long_timeout_ms;
}
