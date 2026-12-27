/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_saved_game_dialog.cpp"

/* ---------- types */

class c_screen_saved_game_dialog : public c_screen_widget
{
private:
	unsigned long m_context;
	real m_progress;
	bool m_done;
	t_saved_game_dialog_update_callback m_update_callback;
	t_saved_game_dialog_done_callback m_done_callback;
	string_id m_title;
	string_id m_status;

public:
	c_screen_saved_game_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_saved_game_dialog();

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	void setup_dialog(string_id title, t_saved_game_dialog_update_callback update_callback, t_saved_game_dialog_done_callback done_callback, unsigned long context_data);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

/* ---------- public code */

void display_save_game_dialog(
	e_window_index window_index,
	short controller_mask,
	string_id title,
	t_saved_game_dialog_update_callback update_callback,
	t_saved_game_dialog_done_callback done_callback,
	unsigned long context_data)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(controller_mask, _user_interface_channel_game_error, window_index, &c_screen_saved_game_dialog::load);
	c_screen_saved_game_dialog *screen = (c_screen_saved_game_dialog *)parameters.load();
	match_assert(THIS_FILE, 35, screen!=NULL);
	screen->setup_dialog(title, update_callback, done_callback, context_data);
}

c_screen_saved_game_dialog::c_screen_saved_game_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_saved_game_dialog, channel, window_index, controller_mask),
	m_progress(-1.0f),
	m_done(false),
	m_update_callback(NULL),
	m_done_callback(NULL),
	m_title(_string_id_empty_string),
	m_status(_string_id_empty_string)
{
}

inline c_screen_widget *(*c_screen_saved_game_dialog::get_load_function())(c_screen_widget_setup_parameters *)
{
	return &c_screen_saved_game_dialog::load;
}

c_screen_widget *c_screen_saved_game_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_saved_game_dialog *screen = UI_NEW(THIS_FILE, 60)
		c_screen_saved_game_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 61, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

void c_screen_saved_game_dialog::setup_dialog(
	string_id title,
	t_saved_game_dialog_update_callback update_callback,
	t_saved_game_dialog_done_callback done_callback,
	unsigned long context_data)
{
	m_title = title;
	m_update_callback = update_callback;
	m_done_callback = done_callback;
	m_context = context_data;
}

void c_screen_saved_game_dialog::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

void c_screen_saved_game_dialog::update()
{
	c_user_interface_widget::update();
	bool failed = false;
	e_saved_game_file_error dialog_error;
	e_saved_game_dialog_result dialog_result;
	match_assert(THIS_FILE, 112, m_update_callback);
	if (!m_done && m_update_callback != NULL)
	{
		dialog_result = m_update_callback(m_context, &m_status, &m_progress, &dialog_error);
		if (dialog_result == _saved_game_dialog_done)
		{
			if (m_done_callback != NULL)
			{
				m_done_callback(m_context);
			}
			if (!get_current_animation_transitioning_out())
			{
				transition_out();
			}
			m_done = true;
		}
	}

	long const bar_bitmap_index = 0;
	long const status_text_index = 2;
	c_bitmap_widget *bitmap_widget = try_and_get_nth_bitmap_widget(bar_bitmap_index);
	c_text_widget *status_widget = try_and_get_nth_text_widget(status_text_index);
	if (status_widget != NULL)
	{
		status_widget->set_string_from_string_id(m_status);
	}
	if (bitmap_widget != NULL)
	{
		bitmap_widget->set_visible(m_progress >= 0.0f && !failed);
		bitmap_widget->set_progress(m_progress);
	}
}

bool c_screen_saved_game_dialog::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		handled = true;
	}
	return handled;
}

c_screen_saved_game_dialog::~c_screen_saved_game_dialog()
{
	if (!m_done && m_done_callback != NULL)
	{
		m_done_callback(m_context);
	}
}
