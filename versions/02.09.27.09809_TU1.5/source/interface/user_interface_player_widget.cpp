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

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_player_widget.cpp"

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

void c_player_widget::set_player_information_direct(c_player_widget_representation const *representation)
{
	match_assert(THIS_FILE, 100, representation);

	if (m_tag_block->skin.index != NONE)
	{
		s_list_item_skin_definition const *skin_definition = user_interface_list_skin_definition_get(m_tag_block->skin.index);
		short team_index = representation->get_team_index();
		wchar_t const *player_name = representation->get_player_name();
		s_player_appearance const *player_appearance = representation->get_player_appearance();
		string_id player_name_override = representation->get_player_name_override();
		wchar_t const *player_custom_name = representation->get_player_custom_name();
		bool is_fake_player = representation->get_is_fake_player();
		short rank_index = representation->get_rank_index();
		bool is_observing_player = representation->get_observer();
		e_bungienet_user bungienet_user = representation->get_bungienet_user();

		real_rgb_color player_colors[4];
		if (player_appearance != NULL)
		{
			network_get_player_colors(team_index, is_observing_player, player_appearance, player_colors);
		}
		else
		{
			for (long i = 0; i < 4; i++)
			{
				player_colors[i] = *global_real_rgb_white;
			}
			if (team_index != NONE)
			{
				player_colors[0] = network_get_team_color(team_index);
			}
		}

		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			switch (child->get_type())
			{
			case _widget_type_text:
				{
					short tag_block_index = (short)child->get_tag_block_index();
					if (tag_block_index != NONE)
					{
						s_text_block_reference *block = TAG_BLOCK_GET_ELEMENT(&skin_definition->text_blocks, tag_block_index, s_text_block_reference);
						c_text_widget *text = static_cast<c_text_widget *>(child);

						switch (block->text)
						{
						case _string_id_player_name:
							if (player_name_override != _string_id_invalid || player_custom_name != NULL || player_name != NULL)
							{
								if (player_name_override != _string_id_invalid)
								{
									text->set_string_from_string_id(player_name_override);
								}
								else if (player_custom_name != NULL)
								{
									text->set_string(player_custom_name);
								}
								else
								{
									match_assert(THIS_FILE, 168, player_name!=NULL);
									text->set_string(player_name);
								}

								real_rgb_color tint_color;
								if (representation->get_text_color_has_override())
								{
									tint_color = representation->get_text_override_color();
								}
								else
								{
									tint_color = player_colors[0];
									real_hsv_color hsv_color;
									real_rgb_color_to_real_hsv_color(&tint_color, &hsv_color);
									/* The original assigns the hue to itself: only the saturation and the value change. */
									hsv_color.hue = hsv_color.hue;
									hsv_color.saturation = 5.0f / 24.0f;
									hsv_color.value = 19.0f / 24.0f;
									real_hsv_color_to_real_rgb_color(&hsv_color, &tint_color);
								}

								text->set_tint_color(tint_color);
								text->set_visible(true);
							}
							else
							{
								text->set_visible(false);
							}
							break;

						case _string_id_fake_ui_player:
							if (is_fake_player)
							{
								text->set_visible(true);
							}
							else
							{
								text->set_visible(false);
							}
							break;
						}
					}
				}
				break;

			case _widget_type_bitmap:
				{
					short tag_block_index = (short)child->get_tag_block_index();
					if (tag_block_index != NONE)
					{
						s_bitmap_block_reference *bitmap_block = TAG_BLOCK_GET_ELEMENT(&skin_definition->bitmap_blocks, tag_block_index, s_bitmap_block_reference);
						c_bitmap_widget *bitmap = static_cast<c_bitmap_widget *>(child);

						switch (bitmap_block->name)
						{
						case _string_id_primary_change_color:
							if (player_appearance != NULL || team_index != NONE)
							{
								long sprite_index = 0;
								if (bungienet_user > _bungienet_user_none)
								{
									match_assert(THIS_FILE, 240, IN_RANGE(sprite_index, _bungienet_user_unknown, k_bungienet_user_count-1));
									sprite_index = bungienet_user - 1;
								}

								bitmap->set_tint_color(player_colors[0]);
								bitmap->set_visible(true);
								bitmap->set_current_sprite_frame((short)sprite_index);
							}
							else
							{
								bitmap->set_visible(false);
							}
							break;

						case _string_id_rank_icon:
							if (rank_index != NONE)
							{
								bitmap->set_current_sprite_frame(rank_index);
								bitmap->set_visible(true);
							}
							else
							{
								bitmap->set_visible(false);
							}
							break;

						case _string_id_fake_ui_player:
							if (is_fake_player)
							{
								bitmap->set_visible(true);
							}
							else
							{
								bitmap->set_visible(false);
							}
							break;
						}
					}
				}
				break;

			case _widget_type_hud:
				{
					c_hud_widget *hud = static_cast<c_hud_widget *>(child);
					if (player_appearance != NULL)
					{
						hud->set_player_appearance(team_index, rank_index, player_appearance);
					}
					else
					{
						hud->set_visible(false);
					}
				}
				break;
			}
		}
	}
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

wchar_t const *c_player_widget_representation::get_player_name(void) const
{
	return m_valid_bits.test(_valid_bit_player_name) ? m_player_name : NULL;
}

void c_player_widget_representation::set_player_appearance(s_player_appearance const *appearance)
{
	match_assert(THIS_FILE, 336, appearance);
	m_player_appearance = *appearance;
	m_valid_bits.set(_valid_bit_player_appearance, true);
}

s_player_appearance const *c_player_widget_representation::get_player_appearance(void) const
{
	return m_valid_bits.test(_valid_bit_player_appearance) ? &m_player_appearance : NULL;
}

void c_player_widget_representation::set_player_name_override(string_id player_name_override)
{
	m_player_name_override = player_name_override;
	m_valid_bits.set(_valid_bit_player_name_override, true);
}

string_id c_player_widget_representation::get_player_name_override(void) const
{
	return m_valid_bits.test(_valid_bit_player_name_override) ? m_player_name_override : _string_id_invalid;
}

void c_player_widget_representation::set_player_custom_name(wchar_t const *player_custom_name)
{
	match_assert(THIS_FILE, 371, player_custom_name);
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

void c_player_widget_representation::set_is_fake_player(bool is_fake_player)
{
	m_is_fake_player = is_fake_player;
	m_valid_bits.set(_valid_bit_is_fake_player, true);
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

void c_player_widget_representation::set_text_override_color(real_rgb_color text_override_color)
{
	m_text_override_color = text_override_color;
	m_valid_bits.set(_valid_bit_text_override_color, true);
}

bool c_player_widget_representation::get_text_color_has_override(void) const
{
	return m_valid_bits.test(_valid_bit_text_override_color);
}

real_rgb_color c_player_widget_representation::get_text_override_color(void) const
{
	return m_text_override_color;
}
