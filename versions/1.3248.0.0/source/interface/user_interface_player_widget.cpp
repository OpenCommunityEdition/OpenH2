#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_group.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "networking/network_utilities.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_player_widget.cpp"

/* ---------- public code */

c_player_widget::c_player_widget(long screen_player_index, s_player_block_reference *tag_block) :
	c_group_widget(_widget_type_player, 0),
	m_screen_player_index(screen_player_index),
	m_tag_block(tag_block)
{
	match_assert(THIS_FILE, 35, m_tag_block!=NULL);
	match_assert(THIS_FILE, 36, IN_RANGE(m_screen_player_index, 0, m_tag_block->maximum_player_count-1));
}

void c_player_widget::setup(point2d const *bottom_left)
{
	if (m_tag_block->skin.index != NONE)
	{
		s_list_item_skin_definition const *skin_definition = user_interface_list_skin_definition_get(m_tag_block->skin.index);
		long column_index = NONE;
		long row_index = NONE;
		long num_rows = MAX(m_tag_block->rows, 1);
		long column_count = MAX(m_tag_block->columns, 1);

		switch (m_tag_block->table_order)
		{
		case _player_table_order_column_major:
			column_index = m_screen_player_index / num_rows;
			row_index = m_screen_player_index % num_rows;
			break;

		case _player_table_order_row_major:
			row_index = m_screen_player_index / column_count;
			column_index = m_screen_player_index % column_count;
			break;

		default:
			match_unreachable(THIS_FILE, 67);
			break;
		}

		if (IN_RANGE(column_index, 0, column_count - 1) && IN_RANGE(row_index, 0, num_rows - 1))
		{
			point2d position = m_tag_block->bottom_left;
			position.x += bottom_left->x + column_index * m_tag_block->column_width;
			position.y += bottom_left->y + row_index * m_tag_block->row_height;

			setup_from_skin(&position, skin_definition);

			rectangle2d bounds;
			compute_bounds(&bounds);
			set_bounds(&bounds);
		}
	}
}

void c_player_widget::initialize(void)
{
	c_user_interface_widget::initialize();
	set_visible(false);
}

c_player_widget_representation::c_player_widget_representation(void) :
	m_valid_bits()
{
	clear();
}

void c_player_widget_representation::clear(void)
{
	m_valid_bits.clear();
}

void c_player_widget_representation::set_player_name(wchar_t const *player_name)
{
	m_player_name = player_name;
	m_valid_bits.set(_valid_bit_player_name, true);
}

void c_player_widget_representation::set_player_appearance(s_player_appearance const *appearance)
{
	match_assert(THIS_FILE, 339, appearance);
	m_player_appearance = *appearance;
	m_valid_bits.set(_valid_bit_player_appearance, true);
}

s_player_appearance const *c_player_widget_representation::get_player_appearance(void) const
{
	return m_valid_bits.test(_valid_bit_player_appearance) ? &m_player_appearance : NULL;
}

string_id c_player_widget_representation::get_player_name_override(void) const
{
	return m_valid_bits.test(_valid_bit_player_name_override) ? m_player_name_override : _string_id_invalid;
}

void c_player_widget_representation::set_player_custom_name(wchar_t const *player_custom_name)
{
	match_assert(THIS_FILE, 374, player_custom_name);
	ustrnzcpy(m_player_custom_name, player_custom_name, k_maximum_custom_player_name_length);
	m_valid_bits.set(_valid_bit_player_custom_name, true);
}

wchar_t const *c_player_widget_representation::get_player_custom_name(void) const
{
	return m_valid_bits.test(_valid_bit_player_custom_name) ? m_player_custom_name : NULL;
}

void c_player_widget_representation::set_team_index(short team_index)
{
	m_team_index = team_index;
	m_valid_bits.set(_valid_bit_team_index, true);
}

short c_player_widget_representation::get_team_index(void) const
{
	return m_valid_bits.test(_valid_bit_team_index) ? m_team_index : NONE;
}

void c_player_widget_representation::set_observer(bool observer)
{
	m_observer = observer;
	m_valid_bits.set(_valid_bit_observer, true);
}

bool c_player_widget_representation::get_observer(void) const
{
	return m_valid_bits.test(_valid_bit_observer) ? m_observer : false;
}

bool c_player_widget_representation::get_is_fake_player(void) const
{
	return m_valid_bits.test(_valid_bit_is_fake_player) ? m_is_fake_player : false;
}

void c_player_widget_representation::set_skill_level(long skill_level)
{
	long rank_index = player_skill_level_to_rank_index(skill_level);
	set_rank_index((short)rank_index);
}

void c_player_widget_representation::set_rank_index(short rank_index)
{
	m_rank_index = rank_index;
	m_valid_bits.set(_valid_bit_rank_index, m_rank_index != NONE);
}

short c_player_widget_representation::get_rank_index(void) const
{
	return m_valid_bits.test(_valid_bit_rank_index) ? m_rank_index : NONE;
}

void c_player_widget_representation::set_bungienet_user(e_bungienet_user bungienet_user)
{
	m_bungienet_user = bungienet_user;
	m_valid_bits.set(_valid_bit_bungienet_user, true);
}

e_bungienet_user c_player_widget_representation::get_bungienet_user(void) const
{
	return m_valid_bits.test(_valid_bit_bungienet_user) ? m_bungienet_user : _bungienet_user_unknown;
}

void c_player_widget_representation::set_text_override_color(real_rgb_color const &text_override_color)
{
	m_text_override_color = text_override_color;
	m_valid_bits.set(_valid_bit_text_override_color, true);
}

real_rgb_color c_player_widget_representation::get_text_override_color(void) const
{
	return m_text_override_color;
}

void c_player_widget_representation::set_is_fake_player(bool is_fake_player)
{
	m_is_fake_player = is_fake_player;
	m_valid_bits.set(_valid_bit_is_fake_player, true);
}

wchar_t const *c_player_widget_representation::get_player_name(void) const
{
	return m_valid_bits.test(_valid_bit_player_name) ? m_player_name : NULL;
}

bool c_player_widget_representation::get_text_color_has_override(void) const
{
	return m_valid_bits.test(_valid_bit_text_override_color);
}
