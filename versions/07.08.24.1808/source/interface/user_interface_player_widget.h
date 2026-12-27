#ifndef __USER_INTERFACE_PLAYER_WIDGET_H__
#define __USER_INTERFACE_PLAYER_WIDGET_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_group_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "networking/online/online_bungienet_user.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_custom_player_name_length = 32
};

enum e_player_table_order
{
	_player_table_order_row_major = 0,
	_player_table_order_column_major,
	k_player_table_order_count
};

/* ---------- types */

struct s_player_block_reference
{
	byte pad0[0x4];
	tag_reference skin;
	point2d bottom_left;
	c_enum<e_player_table_order, char, _player_table_order_row_major, k_player_table_order_count> table_order;
	char maximum_player_count;
	char rows;
	char columns;
	short row_height;
	short column_width;
};

/* What a player widget shows of a player. */
class c_player_widget_representation
{
public:
	enum e_player_widget_valid_bit
	{
		_valid_bit_player_name = 0,
		_valid_bit_player_appearance,
		_valid_bit_team_index,
		_valid_bit_player_name_override,
		_valid_bit_player_custom_name,
		_valid_bit_is_fake_player,
		_valid_bit_rank_index,
		_valid_bit_observer,
		_valid_bit_bungienet_user,
		_valid_bit_text_override_color,
		k_number_of_valid_bits
	};

	c_player_widget_representation();
	void clear();
	void set_player_name(wchar_t const *player_name);
	wchar_t const *get_player_name() const;
	void set_player_appearance(s_player_appearance const *appearance);
	s_player_appearance const *get_player_appearance() const;
	void set_player_name_override(string_id player_name_override);
	string_id get_player_name_override() const;
	void set_player_custom_name(wchar_t const *player_custom_name);
	wchar_t const *get_player_custom_name() const;
	void set_team_index(short team_index);
	short get_team_index() const;
	void set_observer(bool observer);
	bool get_observer() const;
	void set_is_fake_player(bool is_fake_player);
	bool get_is_fake_player() const;
	void set_skill_level(long skill_level);
	void set_rank_index(short rank_index);
	short get_rank_index() const;
	void set_bungienet_user(e_bungienet_user bungienet_user);
	e_bungienet_user get_bungienet_user() const;
	void set_text_override_color(real_rgb_color const &text_override_color);
	bool get_text_color_has_override() const;
	real_rgb_color get_text_override_color() const;

private:
	c_flags<e_player_widget_valid_bit, unsigned long, k_number_of_valid_bits> m_valid_bits;
	wchar_t const *m_player_name;
	wchar_t m_player_custom_name[k_maximum_custom_player_name_length];
	s_player_appearance m_player_appearance;
	string_id m_player_name_override;
	short m_team_index;
	bool m_is_fake_player;
	bool m_observer;
	short m_rank_index;
	e_bungienet_user m_bungienet_user;
	real_rgb_color m_text_override_color;
};

class c_player_widget : public c_group_widget
{
public:
	c_player_widget(long screen_player_index, s_player_block_reference *tag_block);
	virtual void initialize();

	void setup(point2d const *bottom_left);
	void set_player_information_direct(c_player_widget_representation const *representation);

private:
	long m_screen_player_index;
	s_player_block_reference *m_tag_block;
};

#endif // __USER_INTERFACE_PLAYER_WIDGET_H__
