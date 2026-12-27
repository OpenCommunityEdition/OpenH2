#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_variant_settings_new.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_variant_settings_new.cpp"

enum
{
	k_variant_options_list_item_count = 12,
	k_variant_parameter_setting_list_item_count = 6
};

/* ---------- types */

struct s_variant_options_list_item_datum : s_datum_header
{
	short pad;
	s_text_value_pair_definition *definition;
};

struct s_variant_parameter_list_item_datum : s_datum_header
{
	short pad;
	s_text_value_pair_reference_new *pair;
};

class c_variant_options_list : public c_list_widget
{
public:
	c_variant_options_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void pre_initialize();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

	bool get_quick_options()
	{
		return m_quick_options;
	}

	void set_quick_options(bool quick_options)
	{
		m_quick_options = quick_options;
	}

	void set_setting(e_game_engine_setting setting)
	{
		m_setting = setting;
	}

private:
	c_list_item_widget m_list_items[k_variant_options_list_item_count];
	e_game_engine_setting m_setting;
	s_variant_setting_edit_reference const *m_edit_reference;
	c_slot2<c_variant_options_list, s_event_record *, long> m_item_selected_slot;
	bool m_quick_options;
};

class c_screen_variant_options : public c_screen_with_menu
{
public:
	static c_screen_widget *load_for_editing(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_quick_options(c_screen_widget_setup_parameters *parameters);

	c_screen_variant_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	void set_quick_options(bool quick_options)
	{
		m_list.set_quick_options(quick_options);
	}

	void set_setting(e_game_engine_setting setting)
	{
		m_list.set_setting(setting);
	}

private:
	c_variant_options_list m_list;
};

class c_variant_parameter_setting_list_new : public c_list_widget
{
public:
	c_variant_parameter_setting_list_new(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void pre_initialize();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void highlight_initial_value();
	void setting_selected(s_event_record *const &event, long const &datum_index);

	bool get_quick_options()
	{
		return m_quick_options;
	}

	e_game_variant_parameter get_parameter()
	{
		return m_parameter;
	}

	void set_quick_options(bool quick_options)
	{
		m_quick_options = quick_options;
	}

	void set_parameter(e_game_variant_parameter parameter)
	{
		m_parameter = parameter;
	}

private:
	c_list_item_widget m_list_items[k_variant_parameter_setting_list_item_count];
	c_slot2<c_variant_parameter_setting_list_new, s_event_record *, long> m_item_selected_slot;
	e_game_variant_parameter m_parameter;
	s_text_value_pair_definition const *m_pair_definition;
	bool m_quick_options;
};

class c_screen_variant_parameter_setting : public c_screen_with_menu
{
public:
	static c_screen_widget *load_for_variant_editing(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_quick_options(c_screen_widget_setup_parameters *parameters);

	c_screen_variant_parameter_setting(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);
	virtual void post_initialize();

	void setup_post_load(c_screen_widget_setup_parameters *parameters, bool allocated, bool quick_options);

	void set_quick_options(bool quick_options)
	{
		m_list.set_quick_options(quick_options);
	}

	void set_parameter(e_game_variant_parameter parameter)
	{
		m_list.set_parameter(parameter);
	}

private:
	c_variant_parameter_setting_list_new m_list;
};

/* ---------- globals */

/* what was edited last, for a screen that comes back without having been told: the names are ours */
static e_game_engine_setting g_last_setting = _game_engine_setting_none;
static e_game_variant_parameter g_last_parameter = _game_variant_parameter_none;

/* ---------- public code */

c_variant_options_list::c_variant_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_setting(_game_engine_setting_none),
	m_edit_reference(NULL),
	m_item_selected_slot(this, &c_variant_options_list::setting_selected),
	m_quick_options(false)
{
}

void c_variant_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 118, item!=NULL);

	long data_index = item->get_data_index();

	if (data_index != NONE)
	{
		s_variant_options_list_item_datum *datum = (s_variant_options_list_item_datum *)datum_try_and_get(m_list_data, data_index);
		c_text_widget *label_widget = item->try_and_get_nth_text_widget(0);
		c_text_widget *value_widget = item->try_and_get_nth_text_widget(1);

		if (datum != NULL && datum->definition != NULL && datum->definition->string_list.index != NONE)
		{
			if (label_widget != NULL)
			{
				c_static_wchar_string<512> label_string;
				string_list_get_normal_string(datum->definition->string_list.index, datum->definition->title_text, &label_string);
				label_widget->set_string(label_string);
			}

			if (value_widget != NULL)
			{
				s_game_variant variant_storage;
				s_game_variant *variant = m_quick_options ? &variant_storage : user_interface_get_edit_variant();

				if (m_quick_options)
				{
					s_game_variant const *in_memory_variant = user_interface_game_settings_get_game_variant();

					if (in_memory_variant != NULL)
					{
						csmemcpy(variant, in_memory_variant, sizeof(s_game_variant));
					}
					else
					{
						error(_error_silent, "failed to find in-memory game variant!");
						variant = NULL;
					}
				}

				long value = get_text_value_pair_value_from_variant_parameter_value(variant, datum->definition->parameter);
				s_text_value_pair_reference_new const *value_pair = get_text_value_pair_by_value(datum->definition, value);
				c_static_wchar_string<512> value_string;

				if (value_pair != NULL)
				{
					string_list_get_normal_string(datum->definition->string_list.index, value_pair->text, &value_string);
				}

				value_widget->set_string(value_string);
			}
		}
	}
}

void c_variant_options_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_variant_options_list_item_datum *datum = (s_variant_options_list_item_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL && datum->definition != NULL)
	{
		invoke_variant_parameter_setting_screen(
			datum->definition->parameter,
			_user_interface_channel_online_menu,
			_console_window,
			get_controller_mask(),
			get_quick_options());
	}
	else
	{
		console_printf("nothing hooked up in the tags to edit here");
	}
}

c_screen_widget *c_screen_variant_options::load_for_editing(c_screen_widget_setup_parameters *parameters)
{
	c_screen_variant_options *screen = UI_NEW(THIS_FILE, 210)
		c_screen_variant_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 211, screen != NULL);

	screen->set_allocated(true);
	screen->m_id = _screen_variant_options_editing;
	screen->set_quick_options(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_variant_options::load_for_quick_options(c_screen_widget_setup_parameters *parameters)
{
	c_screen_variant_options *screen = UI_NEW(THIS_FILE, 223)
		c_screen_variant_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 224, screen != NULL);

	screen->set_allocated(true);
	screen->m_id = _screen_variant_options_quick;
	screen->set_quick_options(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_variant_options::c_screen_variant_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_none, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask)
{
}

inline c_screen_widget *(*c_screen_variant_options::get_load_function())(c_screen_widget_setup_parameters *)
{
	return m_list.get_quick_options() ? &load_for_quick_options : &load_for_editing;
}

void c_screen_variant_options::update()
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	c_bitmap_widget *gametype_bitmap = try_and_get_nth_bitmap_widget(1);

	if (gametype_bitmap != NULL && variant != NULL)
	{
		set_gametype_bitmap_sprite_index(variant, gametype_bitmap);
	}

	c_user_interface_widget::update();
}

c_variant_parameter_setting_list_new::c_variant_parameter_setting_list_new(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_variant_parameter_setting_list_new::setting_selected),
	m_parameter(_game_variant_parameter_none),
	m_pair_definition(NULL),
	m_quick_options(false)
{
}

void c_variant_parameter_setting_list_new::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 328, item!=NULL);

	long data_index = item->get_data_index();

	if (data_index != NONE)
	{
		s_variant_parameter_list_item_datum *datum = (s_variant_parameter_list_item_datum *)datum_try_and_get(m_list_data, data_index);
		c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);

		if (m_pair_definition != NULL &&
			m_pair_definition->string_list.index != NONE &&
			datum != NULL &&
			text_widget != NULL &&
			datum->pair != NULL)
		{
			c_static_wchar_string<512> string;
			string_list_get_normal_string(m_pair_definition->string_list.index, datum->pair->text, &string);
			text_widget->set_string(string);
		}
	}
}

void c_variant_parameter_setting_list_new::setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_variant_parameter_list_item_datum *datum = (s_variant_parameter_list_item_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL && datum->pair != NULL)
	{
		s_game_variant local_variant;
		s_game_variant *variant = m_quick_options ? &local_variant : user_interface_get_edit_variant();

		if (m_quick_options)
		{
			s_game_variant const *in_memory_variant = user_interface_game_settings_get_game_variant();

			if (in_memory_variant != NULL)
			{
				csmemcpy(variant, in_memory_variant, sizeof(s_game_variant));
			}
			else
			{
				error(_error_silent, "failed to find in-memory game variant!");
				variant = NULL;
			}
		}

		if (variant != NULL)
		{
			set_variant_parameter_value_from_text_value_pair_value(variant, m_parameter, datum->pair->value);

			if (m_quick_options)
			{
				if (!user_interface_game_settings_set_game_variant(variant))
				{
					error(_error_silent, "failed to set quick option!");
				}

				e_game_engine_setting setting;

				switch (variant->game_engine_index)
				{
				case _game_engine_type_ctf:
					setting = _game_engine_setting_quick_options_ctf;
					break;
				case _game_engine_type_slayer:
					setting = _game_engine_setting_quick_options_slayer;
					break;
				case _game_engine_type_oddball:
					setting = _game_engine_setting_quick_options_oddball;
					break;
				case _game_engine_type_king:
					setting = _game_engine_setting_quick_options_king;
					break;
				case _game_engine_type_juggernaut:
					setting = _game_engine_setting_quick_options_juggernaut;
					break;
				case _game_engine_type_territories:
					setting = _game_engine_setting_quick_options_territories;
					break;
				case _game_engine_type_assault:
					setting = _game_engine_setting_quick_options_assault;
					break;
				default:
					setting = _game_engine_setting_none;
					break;
				}

				if (setting != _game_engine_setting_none)
				{
					c_screen_widget *parent_screen = get_parent_screen();
					e_user_interface_channel channel = parent_screen->get_channel();
					e_window_index window_index = parent_screen->get_render_window();

					user_interface_go_back(channel, window_index);
				}
			}
		}
	}
	else
	{
		console_printf("unable to set variant parameter!");
	}

	get_parent_screen()->transition_out();
}

c_screen_variant_parameter_setting::c_screen_variant_parameter_setting(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_variant_parameter_setting, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask)
{
}

inline c_screen_widget *(*c_screen_variant_parameter_setting::get_load_function())(c_screen_widget_setup_parameters *)
{
	return m_list.get_quick_options() ? &load_for_quick_options : &load_for_variant_editing;
}

void c_screen_variant_parameter_setting::setup_post_load(c_screen_widget_setup_parameters *parameters, bool allocated, bool quick_options)
{
	set_allocated(allocated);
	set_quick_options(quick_options);
	user_interface_advance_to_screen(this, parameters);
}

c_screen_widget *c_screen_variant_parameter_setting::load_for_variant_editing(c_screen_widget_setup_parameters *parameters)
{
	c_screen_variant_parameter_setting *screen = UI_NEW(THIS_FILE, 539)
		c_screen_variant_parameter_setting(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 540, screen!=NULL);

	screen->setup_post_load(parameters, true, false);

	return screen;
}

c_screen_widget *c_screen_variant_parameter_setting::load_for_quick_options(c_screen_widget_setup_parameters *parameters)
{
	c_screen_variant_parameter_setting *screen = UI_NEW(THIS_FILE, 549)
		c_screen_variant_parameter_setting(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 550, screen!=NULL);

	screen->setup_post_load(parameters, true, true);

	return screen;
}

void invoke_variant_parameter_setting_screen(e_game_variant_parameter parameter, e_user_interface_channel channel, e_window_index window_index, short controller_mask, bool quick_options)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = quick_options
		? &c_screen_variant_parameter_setting::load_for_quick_options
		: &c_screen_variant_parameter_setting::load_for_variant_editing;
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(controller_mask, channel, window_index, load_function);

	c_screen_variant_parameter_setting *screen = (c_screen_variant_parameter_setting *)parameters.load();
	match_assert(THIS_FILE, 632, screen!=NULL);
	screen->set_parameter(parameter);
}
