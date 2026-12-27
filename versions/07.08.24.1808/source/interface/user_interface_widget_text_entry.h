#ifndef __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
#define __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
#pragma once

/* The names of the two classes and their bases come from the type information, all others are ours. */

/* ---------- headers */

#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_button.h"

/* ---------- forward declarations */

struct s_hud_text_widget_definition;
struct s_new_hud_temporary_user_state;

/* ---------- classes */

/* A line that the player types: chat, commands that begin with a slash, names of players that the tab key completes. */
class c_text_entry_widget : public c_button_widget
{
public:
	c_text_entry_widget(short button_index, short controller_mask);
	virtual ~c_text_entry_widget();
	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);

	virtual c_user_interface_text *get_text()
	{
		return &m_entry_text;
	}

	virtual void setup_from_tag_block();
	virtual void unknown23(); /* the escape key; the text entry of the lobby gives the focus back */
	void clear();
	void set_text(wchar_t const *new_string);
	long get_team_player_mask(char team_index);
	wchar_t *get_command();
	bool find_named_players(wchar_t const *string, long *player_mask);
	long find_player_at_beginning(wchar_t const *string);
	long find_command_end(long start_index);
	wchar_t *parse_command(wchar_t const *command);
	bool complete_player_name(long tab_count);
	void send();

protected:
	c_normal_user_interface_text m_entry_text;
	long m_caret_index;
};

/* the line of the text chat, which the hud draws */
class c_text_entry_widget_in_game : public c_text_entry_widget
{
public:
	c_text_entry_widget_in_game(short button_index, short controller_mask) :
		c_text_entry_widget(button_index, controller_mask),
		m_input_definition(NULL),
		m_display_definition(NULL),
		m_user_state(NULL),
		m_user_index(0),
		m_prompt(controller_mask),
		m_ime_enabled(false),
		m_ime_enabled_valid(false)
	{
		m_entry_text.set_font((e_font_id)11);
		m_prompt.set_font((e_font_id)11);
		m_prompt.get_text()->set_justification(_text_justification_left);
		set_without_unit(false);
		set_input_hidden(false);
	}

	virtual ~c_text_entry_widget_in_game()
	{
	}

	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);

	virtual bool unknown24()
	{
		return true;
	}

	virtual bool unknown25()
	{
		return true;
	}

	virtual void *unknown26()
	{
		return NULL;
	}

	virtual void draw_text(s_hud_text_widget_definition const *definition, wchar_t const *text, rectangle2d const *bounds, bool is_input);

	void set_definitions(s_hud_text_widget_definition *input_definition, s_hud_text_widget_definition *display_definition);
	void set_user_state(s_new_hud_temporary_user_state *user_state, long user_index);
	void set_prompt_size(long width, long height);
	void set_ime_enabled(bool ime_enabled);

	static void set_input_hidden(bool input_hidden)
	{
		m_input_hidden = input_hidden;
	}

	/* the player is dead: the dead talk only to the dead */
	static bool get_without_unit()
	{
		return m_without_unit;
	}

	static void set_without_unit(bool without_unit)
	{
		m_without_unit = without_unit;
	}

private:
	static bool m_input_hidden;
	static bool m_without_unit;

	s_hud_text_widget_definition *m_input_definition;
	s_hud_text_widget_definition *m_display_definition;
	s_new_hud_temporary_user_state *m_user_state;
	long m_user_index;
	c_normal_text_widget m_prompt;
	bool m_ime_enabled;
	bool m_ime_enabled_valid;
};

/* ---------- prototypes */

bool text_entry_scenario_is_multiplayer(void);
bool text_entry_player_is_dead_in_multiplayer(void); /* in user_interface_text_chat_receiver.cpp */

/* ---------- globals */

extern long g_text_entry_widget_count;

#endif // __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
