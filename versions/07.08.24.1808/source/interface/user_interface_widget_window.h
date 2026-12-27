#ifndef __USER_INTERFACE_WIDGET_WINDOW_H__
#define __USER_INTERFACE_WIDGET_WINDOW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_panes_in_layout = 6
};

/* the widgets of a screen that the mouse can click; the names are guesses */
enum
{
	_special_widget_tab_left = 0,
	_special_widget_tab_right,
	_special_widget_first_button_key,
	_special_widget_last_button_key = 5,
	_special_widget_dedicated_server,
	k_maximum_special_widgets = 16,

	k_maximum_button_key_widgets = _special_widget_last_button_key - _special_widget_first_button_key + 1
};

/* ---------- forward declarations */

struct s_game_variant;
class c_bitmap_widget;
class c_button_widget;
class c_hud_widget;
class c_list_widget;
class c_model_widget;
class c_player_widget;
class c_tab_view_widget;
struct s_bitmap_block_reference;
struct s_hud_block_reference;
struct s_player_block_reference;
struct s_text_block_reference;
struct s_ui_model_scene_reference;
struct s_user_interface_screen_widget_definition;

/* ---------- classes */

struct s_pane_layout_map
{
	long expected_button_count;
	c_button_widget **expected_buttons;
	c_list_widget *expected_list;
	long unknownC;
};

/* What a screen expects its tag to have. A pane_count of NONE takes the buttons and lists of every pane from the tag. */
struct s_screen_layout_map
{
	c_tab_view_widget *tab_view;
	long pane_count;
	s_pane_layout_map panes[k_maximum_panes_in_layout];
};

struct s_window_pane_reference
{
	short pad0;
	short animation_index;
	tag_block buttons;             /* s_button_widget_reference */
	tag_block lists;               /* s_list_reference */
	tag_block table_views;
	tag_block text_blocks;         /* s_text_block_reference */
	tag_block bitmap_blocks;       /* s_bitmap_block_reference */
	tag_block model_scene_blocks;  /* s_ui_model_scene_reference */
	tag_block text_value_blocks;
	tag_block hud_blocks;          /* s_hud_block_reference */
	tag_block player_blocks;       /* s_player_block_reference */
};

class c_screen_widget : public c_user_interface_widget
{
public:
	c_screen_widget(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_widget();
	virtual bool handle_event(s_event_record *event);

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	virtual bool should_render();
	virtual void pre_initialize();
	virtual void initialize(c_screen_widget_setup_parameters *parameters) = 0;
	virtual void post_initialize();
	virtual void build_button_key_widgets();
	virtual c_user_interface_widget *get_special_widget_at_cursor();
	virtual void update_button_key_widgets();
	virtual bool handle_mouse_event(s_event_record *event);
	virtual bool handle_mouse_event_for_tabs(s_event_record *event);
	virtual bool handle_mouse_event_for_button_keys(s_event_record *event);
	virtual e_controller_component get_button_key_widget_component(long special_widget_index);

	virtual bool handle_list_item_event(s_event_record *event)
	{
		return false;
	}

	virtual e_user_interface_channel get_channel() const;
	virtual e_window_index get_render_window() const;
	virtual void pre_render(rectangle2d const *window_bounds);
	virtual void post_render(rectangle2d const *window_bounds);
	virtual void serialize(s_screen_widget_state *state);
	virtual void deserialize(s_screen_widget_state *state);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *) = 0;

	virtual bool should_disable_overlays() const
	{
		return m_disable_overlays;
	}

	virtual void update_dedicated_server_bitmap(bool sprite_index);

	c_bitmap_widget *add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference);
	void add_flavor_items_for_pane();
	c_hud_widget *add_hud_block_from_tag_block_reference(s_hud_block_reference *reference);
	c_model_widget *add_model_block_from_tag_block_reference(s_ui_model_scene_reference *reference);
	c_player_widget *add_player_block_from_tag_block_reference(long player_index, s_player_block_reference *reference);
	void add_shapes_from_shape_group(short shape_group_index);
	void clear_special_widgets();
	void delete_special_widgets(long first_index, long last_index);
	c_text_widget *add_text_block_from_tag_block_reference(short tag_block_index, s_text_block_reference *reference);
	static long get_button_key_text_index(e_screen_id screen_id);
	string_id get_local_string_id(long string_list_index, long string_index);
	static string_id get_local_string_id_from_screen_definition(
		s_user_interface_screen_widget_definition const *definition,
		long string_list_index,
		long string_index);
	s_window_pane_reference const *get_pane_definition();
	s_window_pane_reference const *get_primary_pane_definition();
	s_user_interface_screen_widget_definition const *get_screen_definition();
	short get_screen_level_animation_index();
	void get_string_by_string_id(string_id id, c_static_wchar_string<512> *out_string);
	real_rgb_color get_text_color();
	real get_transitional_overlay_alpha_from_current_animation();
	void remove_all_flavor_items();
	bool is_topmost_channel() const;
	bool screen_has_overlays() const;
	bool screen_overlays_other_interface() const;
	static void set_gametype_bitmap_sprite_index(s_game_variant const *variant, c_bitmap_widget *widget);
	bool set_id(e_screen_id screen_id);
	void set_button_key_widget_highlighted(c_user_interface_widget *widget, bool highlighted);
	void set_special_widgets_visible(bool visible, long first_index, long last_index);
	void set_tab_widgets(c_user_interface_widget *left_widget, c_user_interface_widget *right_widget);
	void setup_button_key_text(bool add_widget);
	void setup_from_tag(long tag_index, s_screen_layout_map *expected_layout);
	void setup_from_window_pane_reference(s_screen_layout_map *expected_layout, bool is_tabbed);
	void setup_screen_header_text();
	void update_flavor_items_for_list_item_index(long const &list_item_index);
	void update_game_variant_data_fields(
		s_game_variant const *variant,
		long first_quick_option_text_index,
		long gametype_name_text_index,
		long quick_options_header_text_index,
		long gametype_bitmap_index,
		long postgame_statistics_text_index,
		long separator_string_list_index,
		long separator_string_index);
	static void update_quick_options_values(
		s_game_variant const *variant,
		c_text_widget *widget,
		long option_index,
		c_static_wchar_string<512> *separator,
		c_static_wchar_string<512> *option_text);

	bool can_handle_events_during_transitions()
	{
		return false;
	}

	e_screen_id get_id()
	{
		return m_id;
	}

	long get_next_serialization_id()
	{
		m_next_serialization_id++;
		return m_next_serialization_id;
	}

	c_user_interface_widget **get_special_widgets()
	{
		return m_special_widgets;
	}

	bool initialized()
	{
		return m_initialized;
	}

	void set_button_key_widget_disabled(long button_key_index, bool disabled)
	{
		m_button_key_widgets_disabled[button_key_index] = disabled;
	}

	void set_flavor_pane_offset(char flavor_pane_offset)
	{
		m_flavor_pane_offset = flavor_pane_offset;
	}

	void set_pane_index(short pane_index)
	{
		m_pane_index = pane_index;
	}

	void transition_out()
	{
		set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_forward);
	}

protected:
	e_screen_id m_id;
	e_user_interface_channel m_channel;
	e_window_index m_window_index;
	long m_next_serialization_id;
	c_normal_text_widget m_header_text;
	c_normal_text_widget m_button_key_text;
	short m_pane_index;
	bool m_initialized;
	char m_flavor_pane_offset;
	bool m_disable_overlays;
	bool m_button_key_widgets_built;
	bool m_button_key_widgets_disabled[k_maximum_button_key_widgets];
	c_user_interface_widget *m_special_widgets[k_maximum_special_widgets];
	c_slot1<c_screen_widget, long> m_list_item_changed_slot;
};

/* A screen of one pane that has nothing but a list. */
class c_screen_with_menu : public c_screen_widget
{
public:
	c_screen_with_menu(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask, c_list_widget *menu);
	virtual bool handle_event(s_event_record *event);
	virtual c_user_interface_widget *get_widget_at_point(point2d const *point);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

protected:
	c_list_widget *m_menu;
};

#endif // __USER_INTERFACE_WIDGET_WINDOW_H__
