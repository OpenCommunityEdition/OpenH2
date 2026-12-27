#ifndef __SCREEN_VARIANT_GAME_ENGINE_TYPE_H__
#define __SCREEN_VARIANT_GAME_ENGINE_TYPE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum e_game_engine_category
{
	_game_engine_category_slayer = 0,
	_game_engine_category_koth,
	_game_engine_category_race,
	_game_engine_category_oddball,
	_game_engine_category_juggernaut,
	_game_engine_category_headhunter,
	_game_engine_category_ctf,
	_game_engine_category_assault,
	_game_engine_category_territories,
	NUMBER_OF_GAME_ENGINE_CATEGORIES
};

/* The items of the list are counted without race and headhunter since 2007, the bitmaps of the categories are not. */
enum e_game_engine_category_list_item
{
	_game_engine_category_list_item_slayer = 0,
	_game_engine_category_list_item_koth,
	_game_engine_category_list_item_oddball,
	_game_engine_category_list_item_juggernaut,
	_game_engine_category_list_item_ctf,
	_game_engine_category_list_item_assault,
	_game_engine_category_list_item_territories,
	k_number_of_game_engine_category_list_items
};

/* ---------- classes */

class c_game_engine_category_list : public c_list_widget
{
public:
	c_game_engine_category_list(short controller_mask);
	virtual void initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event, long const &datum_index);
	void try_setting_list_to_last_used_variant_type();

	void set_editing(bool editing)
	{
		m_editing = editing;
	}

	void set_creating(bool creating)
	{
		m_creating = creating;
	}

	void set_editing_playlist(bool editing_playlist)
	{
		m_editing_playlist = editing_playlist;
	}

	void set_search_option(bool search_option)
	{
		m_search_option = search_option;
	}

	void set_search_option_variant(bool search_option_variant)
	{
		m_search_option_variant = search_option_variant;
	}

private:
	c_list_item_widget m_list_items[k_number_of_game_engine_category_list_items];
	bool m_editing;
	bool m_creating;
	bool m_editing_playlist;
	bool m_search_option; /* the category is stored in the profile as what to search games for: the names of these two are guesses */
	bool m_search_option_variant; /* after the category a variant is chosen, too */
	c_slot2<c_game_engine_category_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_game_engine_category : public c_screen_with_menu
{
public:
	c_screen_game_engine_category(
		e_user_interface_channel channel,
		e_window_index window_index,
		short controller_mask,
		e_screen_id screen_id,
		bool editing,
		bool creating,
		bool editing_playlist) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_editing(editing),
		m_creating(creating),
		m_editing_playlist(editing_playlist),
		m_search_option(false),
		m_search_option_variant(false)
	{
	}

	virtual void pre_initialize()
	{
		m_list.set_editing(m_editing);
		m_list.set_creating(m_creating);
		m_list.set_editing_playlist(m_editing_playlist);
		c_screen_widget::pre_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		if (m_creating)
		{
			return c_screen_game_engine_category::load_for_creating;
		}
		else if (m_editing)
		{
			return c_screen_game_engine_category::load_for_editing;
		}
		else if (m_editing_playlist)
		{
			return c_screen_game_engine_category::load_for_playlist_editing;
		}
		else
		{
			return c_screen_game_engine_category::load_for_play;
		}
	}

	static c_screen_widget *load_for_editing(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_game_engine_category *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 106) c_screen_game_engine_category(
			parameters->m_channel,
			parameters->m_window_index,
			parameters->m_controller_mask,
			_screen_game_engine_category,
			true,
			false,
			false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 114, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_creating(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_game_engine_category *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 123) c_screen_game_engine_category(
			parameters->m_channel,
			parameters->m_window_index,
			parameters->m_controller_mask,
			_screen_game_engine_category,
			false,
			true,
			false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 131, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_play(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_game_engine_category *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 140) c_screen_game_engine_category(
			parameters->m_channel,
			parameters->m_window_index,
			parameters->m_controller_mask,
			_screen_game_engine_category_play,
			false,
			false,
			false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 148, screen != NULL);
		screen->set_allocated(true);
		screen->m_search_option = false;
		screen->m_search_option_variant = false;
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_search_option(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_game_engine_category *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 159) c_screen_game_engine_category(
			parameters->m_channel,
			parameters->m_window_index,
			parameters->m_controller_mask,
			_screen_game_engine_category_play,
			false,
			false,
			false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 167, screen != NULL);
		screen->set_allocated(true);
		screen->m_search_option = true;
		if (parameters->m_unknownC)
		{
			screen->m_search_option_variant = true;
		}
		screen->m_list.set_search_option(screen->m_search_option);
		screen->m_list.set_search_option_variant(screen->m_search_option_variant);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_playlist_editing(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_game_engine_category *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 183) c_screen_game_engine_category(
			parameters->m_channel,
			parameters->m_window_index,
			parameters->m_controller_mask,
			_screen_game_engine_category,
			false,
			false,
			true);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_game_engine_type.h", 191, screen != NULL);
		screen->set_allocated(true);
		screen->m_search_option = false;
		screen->m_search_option_variant = false;
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_game_engine_category_list m_list;
	bool m_editing;
	bool m_creating;
	bool m_editing_playlist;
	bool m_search_option;
	bool m_search_option_variant;
};

#endif // __SCREEN_VARIANT_GAME_ENGINE_TYPE_H__
