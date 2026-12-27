/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/input_xbox.h"
#include "interface/mouse_cursor_definition.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_widget_window.cpp"

enum
{
	k_maximum_shape_groups = 32,
	k_quick_option_count = 5
};

enum
{
	TEXT_VALUE_PAIR_DEFINITION_TAG = 'sily'
};

/* ---------- types */

struct s_shape_group_reference
{
	tag_block shapes;
	tag_block model_scenes;
	tag_block bitmaps;
};

/* ---------- globals */

/* the characters that show a button of the controller */
static wchar_t button_key_characters[] = L"\xE100\xE101\xE103\xE102";

/* ---------- public code */

c_screen_widget::c_screen_widget(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_user_interface_widget(_widget_type_screen, controller_mask),
	m_id(screen_id),
	m_channel(channel),
	m_window_index(window_index),
	m_next_serialization_id(NONE),
	m_header_text(0),
	m_button_key_text(0),
	m_pane_index(NONE),
	m_initialized(false),
	m_flavor_pane_offset(0),
	m_disable_overlays(false),
	m_button_key_widgets_built(false),
	m_list_item_changed_slot(this, &c_screen_widget::update_flavor_items_for_list_item_index)
{
	user_interface_set_newest_screen(screen_id);
	m_type = _widget_type_screen;
	m_enabled = true;
	m_serialization_id = get_next_serialization_id();
	set_bounds(&rasterizer_globals.frame_bounds);
	csmemset(m_special_widgets, 0, sizeof(m_special_widgets));
	csmemset(m_button_key_widgets_disabled, 0, sizeof(m_button_key_widgets_disabled));
}

c_screen_widget::~c_screen_widget()
{
	clear_special_widgets();
}

void c_screen_widget::pre_initialize()
{
}

void c_screen_widget::post_initialize()
{
	m_initialized = true;

	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL)
	{
		for (long i = 0; i < definition->local_bitmaps.count; i++)
		{
			tag_reference *bitmap = TAG_BLOCK_GET_ELEMENT(&definition->local_bitmaps, i, tag_reference);
			if (bitmap != NULL && bitmap->index != NONE)
			{
				user_interface_precache_bitmaps_from_tag(bitmap->index);
			}
		}

		input_set_cursor_definition(mouse_cursor_definition_get(definition->mouse_cursor_definition.index));
	}

	for (long i = 0; i < k_maximum_button_key_widgets; i++)
	{
		m_button_key_widgets_disabled[i] = false;
	}
}

bool c_screen_widget::should_render()
{
	bool result = c_user_interface_widget::should_render();
	if (result && get_parent() != NULL && get_parent()->get_type() == _widget_type_tab_view)
	{
		c_tab_view_widget *tab_view = (c_tab_view_widget *)get_parent();
		result = tab_view->screen_is_active_tab(this);
	}
	return result;
}

void c_screen_widget::setup_from_window_pane_reference(s_screen_layout_map *expected_layout, bool is_tabbed)
{
	if (is_tabbed || (m_pane_index >= 0 && m_pane_index < expected_layout->pane_count))
	{
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();
		s_window_pane_reference const *pane = get_pane_definition();
		if (definition != NULL && pane != NULL)
		{
			m_animation_index = pane->animation_index - 1;
			long i;

			if (is_tabbed)
			{
				for (i = 0; i < pane->buttons.count; i++)
				{
					if (expected_layout->panes[m_pane_index].expected_buttons[i] != NULL)
					{
						add_child_widget(expected_layout->panes[m_pane_index].expected_buttons[i]);
						expected_layout->panes[m_pane_index].expected_buttons[i]->setup_from_tag_block();
					}
					else
					{
						error(_error_silent, "screen tag for screen id #%d specifies more buttons than the code expects (found %d, expected %d)", get_id(), pane->buttons.count, i);
						break;
					}
				}

				if (pane->lists.count > 0)
				{
					add_child_widget(expected_layout->panes[m_pane_index].expected_list);
					expected_layout->panes[m_pane_index].expected_list->setup_from_tag_block(is_tabbed);
					if (TEST_BIT(definition->flags, _screen_widget_definition_multiple_panes_are_for_list_flavor_items_bit))
					{
						expected_layout->panes[m_pane_index].expected_list->set_list_flavor_descriptions_come_from_panes(true);
						connect(&expected_layout->panes[m_pane_index].expected_list->m_item_highlighted_signal, &m_list_item_changed_slot);
					}
				}
			}
			else if (expected_layout->panes[m_pane_index].expected_button_count > 0)
			{
				long button_count = MIN(pane->buttons.count, expected_layout->panes[m_pane_index].expected_button_count);
				if (pane->buttons.count != expected_layout->panes[m_pane_index].expected_button_count)
				{
					error(_error_silent, "screen tag for screen id #%d specifies a different buttons than the code expects (found %d, expected %d)", get_id(), pane->buttons.count, expected_layout->panes[m_pane_index].expected_button_count);
				}

				for (i = 0; i < button_count; i++)
				{
					match_assert(THIS_FILE, 249, expected_layout->panes[m_pane_index].expected_buttons[i]!=NULL);
					add_child_widget(expected_layout->panes[m_pane_index].expected_buttons[i]);
					expected_layout->panes[m_pane_index].expected_buttons[i]->setup_from_tag_block();
				}
			}
			else if (expected_layout->panes[m_pane_index].expected_list != NULL)
			{
				match_vassert(THIS_FILE, 259, pane->lists.count==1, csnzprintf(temporary, sizeof(temporary), "expected a list for pane #%d, but didn't find one in the tag", m_pane_index));
				add_child_widget(expected_layout->panes[m_pane_index].expected_list);
				expected_layout->panes[m_pane_index].expected_list->setup_from_tag_block(is_tabbed);
				if (TEST_BIT(definition->flags, _screen_widget_definition_multiple_panes_are_for_list_flavor_items_bit))
				{
					expected_layout->panes[m_pane_index].expected_list->set_list_flavor_descriptions_come_from_panes(true);
					connect(&expected_layout->panes[m_pane_index].expected_list->m_item_highlighted_signal, &m_list_item_changed_slot);
				}
			}

			add_flavor_items_for_pane();
		}
		else
		{
			error(_error_silent, "failed to find screen id #%d tag and/or pane definition, unable to complete screen setup", get_id());
		}
	}
	else
	{
		error(_error_silent, "screen tag for screen id #%d specifies wrong number of panes (expected %d)", get_id(), expected_layout->pane_count);
	}
}

s_user_interface_screen_widget_definition const *c_screen_widget::get_screen_definition()
{
	s_user_interface_screen_widget_definition const *definition = NULL;
	long tag_index = user_interface_locate_tag(get_id());
	if (tag_index != NONE)
	{
		definition = user_interface_widget_definition_get(tag_index);
	}
	return definition;
}

s_window_pane_reference const *c_screen_widget::get_pane_definition()
{
	s_window_pane_reference const *result = NULL;
	if (m_pane_index != NONE)
	{
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();
		if (definition != NULL)
		{
			s_window_pane_reference *panes = TAG_BLOCK_GET_ELEMENT(&definition->panes, 0, s_window_pane_reference);
			if (m_pane_index < definition->panes.count)
			{
				result = &panes[m_pane_index];
			}
		}
	}
	return result;
}

s_window_pane_reference const *c_screen_widget::get_primary_pane_definition()
{
	s_window_pane_reference const *result = NULL;
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL)
	{
		s_window_pane_reference *panes = TAG_BLOCK_GET_ELEMENT(&definition->panes, 0, s_window_pane_reference);
		if (definition->panes.count > 0)
		{
			result = panes;
		}
	}
	return result;
}

void c_screen_widget::setup_from_tag(long tag_index, s_screen_layout_map *expected_layout)
{
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	match_assert(THIS_FILE, 418, expected_layout!=NULL);

	setup_screen_header_text();
	setup_button_key_text(true);

	if (definition != NULL)
	{
		bool is_tabbed = expected_layout->pane_count == NONE;
		m_disable_overlays = TEST_BIT(definition->flags, _screen_widget_definition_disable_overlay_effect_bit);

		if (definition->panes.count > 0)
		{
			s_window_pane_reference *panes = TAG_BLOCK_GET_ELEMENT(&definition->panes, 0, s_window_pane_reference);
			if (definition->panes.count > 1 && expected_layout->tab_view != NULL)
			{
				if (!is_tabbed)
				{
					match_vassert(THIS_FILE, 447, expected_layout->pane_count==definition->panes.count, csnzprintf(temporary, sizeof(temporary), "expected %d panes to be defined in the screen tag but found %d instead", expected_layout->pane_count, definition->panes.count));
				}

				match_assert(THIS_FILE, 449, expected_layout->tab_view!=NULL);

				c_user_interface_widget *pane = expected_layout->tab_view->get_children();
				set_pane_index(0);
				m_animation_index = panes[0].animation_index - 1;
				add_child_widget(expected_layout->tab_view);

				for (short i = 0; i < definition->panes.count; i++)
				{
					match_vassert(THIS_FILE, 474, pane!=NULL, "not enough tabbed view panes in code for what the screen tag specified");
					match_assert(THIS_FILE, 475, pane->get_type()==_widget_type_screen);

					((c_screen_widget *)pane)->set_pane_index(i);
					((c_screen_widget *)pane)->setup_from_window_pane_reference(expected_layout, is_tabbed);
					pane = pane->get_next();
				}
			}
			else if (definition->panes.count == 1 || TEST_BIT(definition->flags, _screen_widget_definition_multiple_panes_are_for_list_flavor_items_bit))
			{
				set_pane_index(0);
				setup_from_window_pane_reference(expected_layout, is_tabbed);
			}
			else
			{
				match_vassert(THIS_FILE, 490, false, "invalid screen widget setup");
			}

			add_shapes_from_shape_group(definition->shape_group_index - 1);
		}
		else
		{
			error(_error_silent, "screen tag for screen id #%d had no pane blocks defined", get_id());
		}
	}
	else
	{
		error(_error_silent, "no screen tag found for screen id #%d", get_id());
	}
}

c_text_widget *c_screen_widget::add_text_block_from_tag_block_reference(short tag_block_index, s_text_block_reference *reference)
{
	match_assert(THIS_FILE, 513, reference!=NULL);

	c_text_widget *text_widget;
	if (TEST_BIT(reference->flags, _text_block_small_text_bit))
	{
		text_widget = UI_NEW(THIS_FILE, 518) c_small_text_widget(get_controller_mask());
	}
	else
	{
		text_widget = UI_NEW(THIS_FILE, 522) c_normal_text_widget(get_controller_mask());
	}

	if (text_widget != NULL)
	{
		text_widget->set_allocated(true);
		add_child_widget(text_widget);
		text_widget->setup_from_tag_block(tag_block_index, reference);
	}
	else
	{
		error(_error_silent, "add_text_block_from_tag_block_reference failed a memory allocation!");
	}

	return text_widget;
}

c_bitmap_widget *c_screen_widget::add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference)
{
	match_assert(THIS_FILE, 543, reference!=NULL);

	c_bitmap_widget *bitmap_widget = UI_NEW(THIS_FILE, 544) c_bitmap_widget(reference);
	if (bitmap_widget != NULL)
	{
		bitmap_widget->set_allocated(true);
		add_child_widget(bitmap_widget);
	}
	else
	{
		error(_error_silent, "add_bitmap_block_from_tag_block_reference failed a memory allocation!");
	}

	return bitmap_widget;
}

c_model_widget *c_screen_widget::add_model_block_from_tag_block_reference(s_ui_model_scene_reference *reference)
{
	c_model_widget *model_widget = UI_NEW(THIS_FILE, 562) c_model_widget(reference);
	if (model_widget != NULL)
	{
		model_widget->set_allocated(true);
		add_child_widget(model_widget);
	}
	else
	{
		error(_error_silent, "add_model_block_from_tag_block_reference failed a memory allocation!");
	}

	return model_widget;
}

c_hud_widget *c_screen_widget::add_hud_block_from_tag_block_reference(s_hud_block_reference *reference)
{
	match_assert(THIS_FILE, 580, reference!=NULL);

	c_hud_widget *hud_widget = UI_NEW(THIS_FILE, 581) c_hud_widget(reference);
	if (hud_widget != NULL)
	{
		hud_widget->set_allocated(true);
		add_child_widget(hud_widget);
	}
	else
	{
		error(_error_silent, "add_hud_block_from_tag_block_reference failed a memory allocation!");
	}

	return hud_widget;
}

c_player_widget *c_screen_widget::add_player_block_from_tag_block_reference(long player_index, s_player_block_reference *reference)
{
	match_assert(THIS_FILE, 600, reference!=NULL);

	c_player_widget *player_widget = UI_NEW(THIS_FILE, 601) c_player_widget(player_index, reference);
	if (player_widget != NULL)
	{
		player_widget->set_allocated(true);
		add_child_widget(player_widget);
		point2d offset = {};
		player_widget->setup(&offset);
	}
	else
	{
		error(_error_silent, "add_player_block_from_tag_block_reference failed a memory allocation!");
	}

	return player_widget;
}

void c_screen_widget::add_shapes_from_shape_group(short shape_group_index)
{
	bool transitioning = get_current_animation_transitioning();
	if (shape_group_index >= 0 && shape_group_index < k_maximum_shape_groups)
	{
		s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();
		if (globals != NULL && shape_group_index < globals->shape_groups.count)
		{
			s_shape_group_reference *shape_group = TAG_BLOCK_GET_ELEMENT(&globals->shape_groups, shape_group_index, s_shape_group_reference);
			long i;
			for (i = 0; i < shape_group->model_scenes.count; i++)
			{
				s_ui_model_scene_reference *model_scene = TAG_BLOCK_GET_ELEMENT(&shape_group->model_scenes, i, s_ui_model_scene_reference);
				c_model_widget *model_widget = add_model_block_from_tag_block_reference(model_scene);
				if (model_widget != NULL && transitioning)
				{
					model_widget->set_current_animation_from_tag_recursive(m_current_animation.state);
				}
			}

			for (i = 0; i < shape_group->bitmaps.count; i++)
			{
				c_bitmap_widget *bitmap_widget = add_bitmap_block_from_tag_block_reference(TAG_BLOCK_GET_ELEMENT(&shape_group->bitmaps, i, s_bitmap_block_reference));
				if (bitmap_widget != NULL)
				{
					if (transitioning)
					{
						bitmap_widget->set_current_animation_from_tag_recursive(m_current_animation.state);
					}
					bitmap_widget->set_tag_block_index((short)-i);
				}
			}
		}
	}
}

void c_screen_widget::remove_all_flavor_items()
{
	c_user_interface_widget *child = get_children();
	clear_special_widgets();
	while (child != NULL)
	{
		bool remove = true;
		c_user_interface_widget *next = child->get_next();
		switch (child->get_type())
		{
		case _widget_type_screen:
		case _widget_type_list:
			remove = false;
			break;
		case _widget_type_list_item:
			match_unreachable(THIS_FILE, 724);
			break;
		case _widget_type_button:
		case _widget_type_group:
		case _widget_type_tab_view:
			remove = false;
			break;
		case _widget_type_text:
			remove = child != &m_header_text && child != &m_button_key_text;
			break;
		case _widget_type_model:
			remove = true;
			break;
		case _widget_type_bitmap:
		case _widget_type_hud:
		case _widget_type_player:
			remove = true;
			break;
		default:
			match_unreachable(THIS_FILE, 747);
			break;
		}

		if (remove)
		{
			remove_one_child(child);
			child->dispose();
			if (child->allocated())
			{
				ui_track_delete(child);
			}
		}

		child = next;
	}
}

void c_screen_widget::add_flavor_items_for_pane()
{
	s_window_pane_reference const *pane = get_pane_definition();
	if (pane != NULL)
	{
		bool transitioning = get_current_animation_transitioning();
		long i;
		for (i = 0; i < pane->bitmap_blocks.count; i++)
		{
			c_bitmap_widget *bitmap = add_bitmap_block_from_tag_block_reference(TAG_BLOCK_GET_ELEMENT(&pane->bitmap_blocks, i, s_bitmap_block_reference));
			if (bitmap != NULL)
			{
				if (transitioning)
				{
					bitmap->set_current_animation_from_tag_recursive(m_current_animation.state);
				}
				bitmap->set_tag_block_index((short)i);
			}
		}

		for (i = 0; i < pane->hud_blocks.count; i++)
		{
			c_hud_widget *hud = add_hud_block_from_tag_block_reference(TAG_BLOCK_GET_ELEMENT(&pane->hud_blocks, i, s_hud_block_reference));
			if (hud != NULL)
			{
				if (transitioning)
				{
					hud->set_current_animation_from_tag_recursive(m_current_animation.state);
				}
				hud->set_tag_block_index((short)i);
			}
		}

		for (i = 0; i < pane->player_blocks.count; i++)
		{
			s_player_block_reference *reference = TAG_BLOCK_GET_ELEMENT(&pane->player_blocks, i, s_player_block_reference);
			for (long player_index = 0; player_index < reference->maximum_player_count; player_index++)
			{
				c_player_widget *player = add_player_block_from_tag_block_reference(player_index, reference);
				if (player != NULL)
				{
					if (transitioning)
					{
						player->set_current_animation_from_tag_recursive(m_current_animation.state);
					}
					player->set_tag_block_index((short)i);
				}
			}
		}

		for (i = 0; i < pane->text_blocks.count; i++)
		{
			c_text_widget *text = add_text_block_from_tag_block_reference((short)i, TAG_BLOCK_GET_ELEMENT(&pane->text_blocks, i, s_text_block_reference));
			if (text != NULL && transitioning)
			{
				text->set_current_animation_from_tag_recursive(m_current_animation.state);
			}
		}

		for (i = 0; i < pane->model_scene_blocks.count; i++)
		{
			s_ui_model_scene_reference *reference = TAG_BLOCK_GET_ELEMENT(&pane->model_scene_blocks, i, s_ui_model_scene_reference);
			c_model_widget *model = add_model_block_from_tag_block_reference(reference);
			if (model != NULL)
			{
				if (transitioning)
				{
					model->set_current_animation_from_tag_recursive(m_current_animation.state);
				}
				model->set_tag_block_index((short)i);
			}
		}
	}

	build_button_key_widgets();
}

void c_screen_widget::setup_screen_header_text()
{
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();
	s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
	c_static_wchar_string<512> text;
	short flags = FLAG(_text_block_left_justify_text_bit);
	short animation_index = get_screen_level_animation_index();
	real_argb_color text_color = {1.0f, 0.7f, 0.7f, 0.7f};
	e_font_id font = _body_text_font;
	bool has_header = screen_definition != NULL ? !TEST_BIT(screen_definition->flags, _screen_widget_definition_no_header_text_bit) : true;
	rectangle2d bounds;

	if (has_header)
	{
		bounds.x0 = -100;
		bounds.x1 = 100;
		bounds.y0 = 100;
		bounds.y1 = 80;
		add_child_widget(&m_header_text);

		if (shared_globals != NULL)
		{
			text_color = shared_globals->default_text_color;
			if (screen_definition != NULL)
			{
				if (TEST_BIT(screen_definition->flags, _screen_widget_definition_quarter_screen_dialog_bit))
				{
					font = (e_font_id)shared_globals->quarter_dialog_header_text_font;
					bounds = shared_globals->quarter_dialog_header_text_bounds;
				}
				else if (TEST_BIT(screen_definition->flags, _screen_widget_definition_half_screen_dialog_bit))
				{
					font = (e_font_id)shared_globals->half_dialog_header_text_font;
					bounds = shared_globals->half_dialog_header_text_bounds;
				}
				else if (TEST_BIT(screen_definition->flags, _screen_widget_definition_large_dialog_bit))
				{
					font = (e_font_id)shared_globals->large_dialog_header_text_font;
					bounds = shared_globals->large_dialog_header_text_bounds;
				}
				else
				{
					font = (e_font_id)shared_globals->full_screen_header_text_font;
					bounds = shared_globals->full_screen_header_text_bounds;
				}

				m_header_text.set_string_from_string_id(screen_definition->header_string_id);
				text.set(m_header_text.get_text()->get_string());
			}
		}

		m_header_text.setup_without_tag_block(flags, animation_index, &text_color, font, &bounds);
		m_header_text.get_text()->set_render_uppercase(true);
		m_header_text.set_string(text);
		m_header_text.set_render_depth_bias(SHORT_MAX);
	}
}

void c_screen_widget::setup_button_key_text(bool add_widget)
{
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();
	s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
	short default_flags = FLAG(_text_block_right_justify_text_bit);
	short animation_index = get_screen_level_animation_index();
	real_argb_color text_color = {1.0f, 0.7f, 0.7f, 0.7f};
	e_font_id font = _body_text_font;
	c_static_wchar_string<512> text;
#ifdef DEBUG
	text.set(L"NO SCREEN TAG FOUND");
#else
	text.set(L"");
#endif

	rectangle2d bounds;
	bounds.x0 = -100;
	bounds.x1 = 100;
	bounds.y0 = -100;
	bounds.y1 = -120;
	if (add_widget)
	{
		add_child_widget(&m_button_key_text);
	}

	if (shared_globals != NULL)
	{
		text_color = shared_globals->default_text_color;
		if (screen_definition != NULL)
		{
			e_button_key button_key = (e_button_key)screen_definition->button_key_type;
			text_color = screen_definition->text_color;
			if (TEST_BIT(screen_definition->flags, _screen_widget_definition_quarter_screen_dialog_bit))
			{
				bounds = shared_globals->quarter_dialog_button_key_text_bounds;
			}
			else if (TEST_BIT(screen_definition->flags, _screen_widget_definition_half_screen_dialog_bit))
			{
				bounds = shared_globals->half_dialog_button_key_text_bounds;
			}
			else if (TEST_BIT(screen_definition->flags, _screen_widget_definition_large_dialog_bit))
			{
				bounds = shared_globals->large_dialog_button_key_text_bounds;
			}
			else
			{
				bounds = shared_globals->full_screen_button_key_text_bounds;
			}

			m_button_key_text.set_string_to_button_key(button_key);
			text.set(m_button_key_text.get_text()->get_string());
		}
	}

	m_button_key_text.setup_without_tag_block(default_flags, animation_index, &text_color, font, &bounds);
	m_button_key_text.set_string(text.get_string());
	m_button_key_text.set_render_depth_bias(SHORT_MAX);
}

void c_screen_widget::build_button_key_widgets()
{
	real_argb_color text_color = {1.0f, 0.7f, 0.7f, 0.7f};
	long last_widget = _special_widget_first_button_key - 1;
	bool visible = !get_current_animation_transitioning();
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	c_text_widget *text_widget;

	if (definition == NULL)
	{
		m_button_key_widgets_built = true;
		return;
	}

	if (TEST_BIT(definition->flags, _screen_widget_definition_no_header_text_bit))
	{
		long text_index = get_button_key_text_index(m_id);

		if (text_index == NONE)
		{
			m_button_key_widgets_built = true;
			return;
		}

		text_widget = try_and_get_nth_text_widget(text_index);
	}
	else
	{
		text_widget = &m_button_key_text;
	}

	if (text_widget == NULL)
	{
		m_button_key_widgets_built = true;
		return;
	}

	real_point3d offset = {0.0f};
	s_widget_animation animation;
	short animation_index = get_screen_level_animation_index() - 1;

	if (animation_index != NONE && get_animation(animation_index, _widget_animation_state_idle, &animation))
	{
		if (animation.loop_mode != _widget_animation_loop_mode_none && animation.loop_mode != _widget_animation_loop_mode_loop)
		{
			delete_special_widgets(_special_widget_first_button_key, _special_widget_last_button_key);
			return;
		}

		if (animation.number_of_keyframes > 0)
		{
			offset = animation.keyframes[animation.number_of_keyframes - 1].position;
		}
	}

	/* the text is measured as if the screen were not wide */
	real aspect_scale = rasterizer_globals.aspect_scale;
	rectangle2d window_bounds;
	window_bounds.y0 = 0;
	window_bounds.x0 = 0;
	window_bounds.y1 = (short)rasterizer_globals.height;
	window_bounds.x1 = (short)rasterizer_globals.width;
	rasterizer_globals.aspect_scale = 1.0f;

	delete_special_widgets(_special_widget_first_button_key, _special_widget_last_button_key);

	wchar_t const *string = text_widget->get_text()->get_string();
	rectangle2d bounds;
	text_widget->get_unprojected_bounds(&bounds);
	long right = bounds.x1;
	bounds.x1 *= 2;
	text_widget->set_bounds(&bounds);
	long top = bounds.y0;
	long bottom = bounds.y1;
	wchar_t button_key_string[512] = {0};
	long string_offset = 0;

	while (string != NULL && *string != 0 && last_widget < _special_widget_last_button_key)
	{
		long length = (long)wcscspn(string + 1, button_key_characters) + 1;
		wcsncpy_s(button_key_string, NUMBEROF(button_key_string), string, length);

		if (button_key_string[0] == 0)
		{
			break;
		}

		text_widget->get_text()->set_justification(_text_justification_left);
		text_widget->compute_caret_bounds(&window_bounds, (short)string_offset, &bounds, false);
		long left = bounds.x0;
		text_widget->compute_caret_bounds(&window_bounds, (short)(string_offset + length), &bounds, false);
		long width = bounds.x1 - left;
		width = (long)(width + rasterizer_globals.aspect_scale * 3.0);
		bounds.x1 = (short)right;
		bounds.x0 = (short)(right - width);
		text_widget->get_text()->set_justification(_text_justification_right);

		c_text_widget *widget = UI_NEW(THIS_FILE, 1139) c_normal_text_widget(get_controller_mask());
		widget->set_allocated(true);
		add_child_widget(widget);
		widget->setup_without_tag_block(FLAG(_text_block_left_justify_text_bit), get_screen_level_animation_index(), &text_color, _body_text_font, &bounds);
		widget->set_string(button_key_string);
		widget->set_visible(true);
		string_offset += length;
		string += length;
		csmemset(button_key_string, 0, sizeof(button_key_string));

		match_assert(THIS_FILE, 1156, (m_special_widgets[last_widget + 1] == NULL) && "If this triggers, we will leak memory");
		last_widget++;
		m_special_widgets[last_widget] = widget;
	}

	text_widget->set_visible(!visible);

	c_user_interface_widget *previous = NULL;

	if (last_widget >= _special_widget_first_button_key)
	{
		for (long i = last_widget; i >= _special_widget_first_button_key; i--)
		{
			c_user_interface_widget *current = m_special_widgets[i];
			match_assert(THIS_FILE, 1169, current);
			current->get_unprojected_bounds(&bounds);

			if (previous != NULL)
			{
				rectangle2d previous_bounds;
				previous->get_unprojected_bounds(&previous_bounds);
				current->get_unprojected_bounds(&bounds);
				long width = bounds.x1 - bounds.x0;
				bounds.x1 = previous_bounds.x0;
				bounds.x0 = (short)(previous_bounds.x0 - width);
			}
			else
			{
				bounds.x1 = (short)(bounds.x1 - offset.x);
				bounds.x0 = (short)(bounds.x0 - offset.x);
			}

			bounds.y1 = (short)bottom;
			bounds.y0 = (short)(top - offset.y);
			current->set_bounds(&bounds);
			current->set_visible(visible);
			previous = current;
		}
	}

	text_widget->get_unprojected_bounds(&bounds);
	bounds.x1 = (short)right;
	text_widget->set_bounds(&bounds);
	rasterizer_globals.aspect_scale = aspect_scale;
	m_button_key_widgets_built = visible;
}

short c_screen_widget::get_screen_level_animation_index()
{
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	short animation_index = 0;
	if (definition != NULL && definition->panes.count > 0)
	{
		s_window_pane_reference *panes = TAG_BLOCK_GET_ELEMENT(&definition->panes, 0, s_window_pane_reference);
		animation_index = panes[0].animation_index;
	}
	return animation_index;
}

bool c_screen_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			user_interface_go_back(get_channel(), get_render_window());
			handled = true;
			break;
		}
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	if (!handled && event->type == _event_type_mouse_click)
	{
		handled = handle_mouse_event(event);
	}

	return handled;
}

e_user_interface_channel c_screen_widget::get_channel() const
{
	return m_channel;
}

e_window_index c_screen_widget::get_render_window() const
{
	return m_window_index;
}

void c_screen_widget::pre_render(rectangle2d const *window_bounds)
{
	update_button_key_widgets();

	if (!m_button_key_widgets_built && !get_current_animation_transitioning())
	{
		build_button_key_widgets();
	}
}

void c_screen_widget::post_render(rectangle2d const *window_bounds)
{
}

void c_screen_widget::get_string_by_string_id(string_id id, c_static_wchar_string<512> *out_string)
{
	out_string->clear();
	if (id != _string_id_invalid)
	{
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();
		if (definition != NULL)
		{
			string_list_get_normal_string(definition->string_list.index, id, out_string);
		}
	}
}

bool c_screen_widget::set_id(e_screen_id screen_id)
{
	bool result = false;
	match_assert(THIS_FILE, 1308, !initialized());
	if (!initialized() && user_interface_tag_exists(screen_id))
	{
		m_id = screen_id;
		result = true;
	}
	return result;
}

string_id c_screen_widget::get_local_string_id(long string_list_index, long string_index)
{
	string_id result = _string_id_empty_string;
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL)
	{
		result = get_local_string_id_from_screen_definition(definition, string_list_index, string_index);
	}
	return result;
}

string_id c_screen_widget::get_local_string_id_from_screen_definition(s_user_interface_screen_widget_definition const *definition, long string_list_index, long string_index)
{
	string_id result = _string_id_empty_string;
	if (string_list_index >= 0 && string_list_index < definition->local_strings.count)
	{
		s_screen_local_string_list *group = TAG_BLOCK_GET_ELEMENT(&definition->local_strings, string_list_index, s_screen_local_string_list);
		if (group != NULL && string_index >= 0 && string_index < group->strings.count)
		{
			s_screen_local_string_reference *element = TAG_BLOCK_GET_ELEMENT(&group->strings, string_index, s_screen_local_string_reference);
			if (element != NULL)
			{
				result = element->id;
			}
		}
	}
	return result;
}

real_rgb_color c_screen_widget::get_text_color()
{
	real_rgb_color color;
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL)
	{
		color = definition->text_color.rgb;
	}
	else
	{
		color.red = color.green = color.blue = 1.0f;
	}
	return color;
}

void c_screen_widget::serialize(s_screen_widget_state *state)
{
	match_assert(THIS_FILE, 1378, state != NULL);

	c_user_interface_widget *focused_child = get_deepest_focused_child();
	long focused_list_item = NONE;
	c_user_interface_widget *child = get_children();
	c_user_interface_widget *next = child != NULL ? child->get_next() : NULL;
	while (child != NULL && focused_list_item == NONE)
	{
		switch (child->get_type())
		{
		case _widget_type_list:
			{
				c_list_widget *list = (c_list_widget *)child;
				focused_list_item = list->get_focused_item_index();
			}
			break;
		}

		child = next;
		next = next != NULL ? next->get_next() : NULL;
	}

	state->unknown0 = 0;
	state->focused_widget_serialization_id = focused_child != NULL ? focused_child->get_serialization_id() : NONE;
	state->focused_list_item_index = focused_list_item;
}

void c_screen_widget::deserialize(s_screen_widget_state *state)
{
	match_assert(THIS_FILE, 1413, state != NULL);

	if (state->focused_list_item_index != NONE)
	{
		c_user_interface_widget *child;
		for (child = get_children(); child != NULL && child->get_type() != _widget_type_list; child = child->get_next())
		{
		}

		c_list_widget *list = (c_list_widget *)child;
		match_assert(THIS_FILE, 1425, list);
		list->restore_focused_list_item_by_datum_index(state->focused_list_item_index);
	}
	else if (state->focused_widget_serialization_id != NONE)
	{
		transfer_focus_to_child(get_widget_from_serialization_id(state->focused_widget_serialization_id));
	}
}

bool c_screen_widget::screen_has_overlays() const
{
	e_window_index window = get_render_window();
	e_user_interface_channel channel = get_channel();
	bool result = false;
	for (long test_channel = channel - 1; test_channel >= 0; test_channel--)
	{
		if (user_interface_active_on_channel_in_window((e_user_interface_channel)test_channel, window))
		{
			result = true;
			break;
		}
	}
	return result;
}

bool c_screen_widget::screen_overlays_other_interface() const
{
	e_window_index window = get_render_window();
	e_user_interface_channel channel = get_channel();
	bool result = false;
	if (!should_disable_overlays())
	{
		switch (channel)
		{
		case _user_interface_channel_hardware_error:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_game_error, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_game_error:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_online_menu:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_gameshell_dialog:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_virtual_keyboard:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		default:
			result = false;
			break;
		}
	}
	return result;
}

real c_screen_widget::get_transitional_overlay_alpha_from_current_animation()
{
	real alpha;
	if (get_current_animation_transitioning_in())
	{
		unsigned long start_time = m_current_animation.start_time;
		unsigned long current_time = user_interface_milliseconds();
		unsigned long time_elapsed = current_time - start_time;
		unsigned long period = m_current_animation.period_milliseconds;
		if (time_elapsed != 0)
		{
			alpha = (real)time_elapsed / (real)period;
		}
		else
		{
			alpha = 0.0f;
		}
	}
	else if (get_current_animation_transitioning_out())
	{
		unsigned long start_time = m_current_animation.start_time;
		unsigned long current_time = user_interface_milliseconds();
		unsigned long time_elapsed = current_time - start_time;
		unsigned long period = m_current_animation.period_milliseconds;
		if (time_elapsed != 0 && period > 0)
		{
			alpha = 1.0f - (real)time_elapsed / (real)period;
		}
		else
		{
			alpha = 1.0f;
		}
	}
	else
	{
		alpha = 1.0f;
	}

	alpha = PIN(alpha, 0.0f, 1.0f);
	return alpha;
}

void c_screen_widget::update_flavor_items_for_list_item_index(long const &list_item_index)
{
	short pane_index = (short)(DATUM_INDEX_TO_ABSOLUTE_INDEX(list_item_index) + m_flavor_pane_offset);
	remove_all_flavor_items();
	set_pane_index(pane_index);
	add_flavor_items_for_pane();
}

c_screen_with_menu::c_screen_with_menu(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask, c_list_widget *menu) :
	c_screen_widget(screen_id, channel, window_index, controller_mask),
	m_menu(menu)
{
}

void c_screen_with_menu::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout =
	{
		NULL,
		1,
		{
			{0, NULL, m_menu, 0}
		}
	};
	setup_from_tag(tag_index, &layout);

	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL && !TEST_BIT(definition->flags, _screen_widget_definition_multiple_panes_are_for_list_flavor_items_bit) && m_menu != NULL)
	{
		m_menu->set_select_items_on_focus(true);
	}

	c_user_interface_widget::initialize();
}

bool c_screen_with_menu::handle_event(s_event_record *event)
{
	bool handled = c_screen_widget::handle_event(event);

	if (!handled && m_menu != NULL && event->type == _event_type_mouse_click)
	{
		handled = m_menu->handle_mouse_button_press();
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	if (!handled && event->type == _event_type_mouse_click)
	{
		handled = handle_mouse_event(event);
	}

	return handled;
}

c_user_interface_widget *c_screen_with_menu::get_widget_at_point(point2d const *point)
{
	c_user_interface_widget *widget = m_menu->get_widget_at_point(point);

	if (widget == NULL)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL && child->get_widget_at_point(point) == NULL; child = child->get_next())
		{
		}
		widget = this;
	}

	return widget;
}

void c_screen_widget::set_tab_widgets(c_user_interface_widget *left_widget, c_user_interface_widget *right_widget)
{
	m_special_widgets[_special_widget_tab_left] = left_widget;
	m_special_widgets[_special_widget_tab_right] = right_widget;
}

void c_screen_widget::clear_special_widgets()
{
	for (long i = 0; i < k_maximum_special_widgets; i++)
	{
		if (m_special_widgets[i] != NULL)
		{
			match_assert(THIS_FILE, 1812, m_special_widgets[i]->get_parent() == this);
		}

		m_special_widgets[i] = NULL;
	}
}

void c_screen_widget::delete_special_widgets(long first_index, long last_index)
{
	for (long i = first_index; i <= last_index; i++)
	{
		match_assert(THIS_FILE, 1822, i >= 0 && i < _countof(m_special_widgets));
		c_user_interface_widget *widget = m_special_widgets[i];

		if (widget != NULL)
		{
			if (widget->get_parent() == this)
			{
				remove_one_child(widget);
			}
			else
			{
				error(_error_silent, "Tried to remove, but wasn't parent");
			}

			if (widget->allocated())
			{
				widget->dispose();
				widget->set_allocated(false);
				ui_track_delete(widget);
			}
			else
			{
				error(_error_silent, "Tried to deallocate, but wasn't allocated");
			}

			m_special_widgets[i] = NULL;
		}
	}
}

void c_screen_widget::set_special_widgets_visible(bool visible, long first_index, long last_index)
{
	for (long i = first_index; i <= last_index; i++)
	{
		if (m_special_widgets[i] != NULL)
		{
			m_special_widgets[i]->set_visible(visible);
		}
	}
}

c_user_interface_widget *c_screen_widget::get_special_widget_at_cursor()
{
	point2d cursor;
	user_interface_get_cursor_position(&cursor);
	c_user_interface_widget *widget = NULL;

	if (!is_topmost_channel())
	{
		return NULL;
	}

	for (long i = 0; i < k_maximum_special_widgets; i++)
	{
		if (m_special_widgets[i] != NULL && m_special_widgets[i]->point_in_unprojected_bounds(&cursor))
		{
			widget = m_special_widgets[i];
			break;
		}
	}

	return widget;
}

bool c_screen_widget::handle_mouse_event_for_tabs(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_mouse_click)
	{
		point2d cursor;
		user_interface_get_cursor_position(&cursor);
		s_event_record tab_event = *event;

		if (m_special_widgets[_special_widget_tab_left] != NULL && m_special_widgets[_special_widget_tab_left]->point_in_unprojected_bounds(&cursor))
		{
			tab_event.type = _event_type_tab_left;
			handled = true;
		}
		else if (m_special_widgets[_special_widget_tab_right] != NULL && m_special_widgets[_special_widget_tab_right]->point_in_unprojected_bounds(&cursor))
		{
			tab_event.type = _event_type_tab_right;
			handled = true;
		}

		if (handled)
		{
			if (get_parent() != NULL && get_parent()->get_type() == _widget_type_tab_view)
			{
				get_parent()->handle_event(&tab_event);
			}
			else
			{
				handle_event(&tab_event);
			}
		}
	}

	return handled;
}

bool c_screen_widget::handle_mouse_event_for_button_keys(s_event_record *event)
{
	bool handled = false;
	c_user_interface_widget *widget = get_special_widget_at_cursor();

	if (widget != NULL)
	{
		long i;
		for (i = _special_widget_first_button_key; widget != m_special_widgets[i] && i < _special_widget_first_button_key + k_maximum_button_key_widgets; i++)
		{
		}

		if (i <= _special_widget_last_button_key)
		{
			s_event_record button_event = *event;
			button_event.type = _event_type_button_press;
			button_event.component = get_button_key_widget_component(i);
			c_user_interface_widget *focused_child = get_focused_child();

			if (focused_child != NULL)
			{
				handled = focused_child->handle_event(&button_event);
			}
			else
			{
				handled = handle_event(&button_event);
			}
		}
	}

	return handled;
}

e_controller_component c_screen_widget::get_button_key_widget_component(long special_widget_index)
{
	e_controller_component component = _controller_component_button_a;
	c_user_interface_widget *widget = m_special_widgets[special_widget_index];

	if (widget != NULL)
	{
		switch (widget->get_text()->get_string()[0])
		{
		case 0xE100:
			component = _controller_component_button_a;
			break;
		case 0xE101:
			component = _controller_component_button_b;
			break;
		case 0xE102:
			component = _controller_component_button_x;
			break;
		case 0xE103:
			component = _controller_component_button_y;
			break;
		}
	}

	return component;
}

void c_screen_widget::set_button_key_widget_highlighted(c_user_interface_widget *widget, bool highlighted)
{
	static real_rgb_color const highlighted_color = {1.0f, 1.0f, 1.0f};
	static real_rgb_color const normal_color = {0.76f, 0.76f, 0.76f};
	c_static_wchar_string<512> text;

	text.set(widget->get_text()->get_string());
	widget->set_tint_color(highlighted ? highlighted_color : normal_color);
}

void c_screen_widget::update_button_key_widgets()
{
	point2d cursor;
	user_interface_get_cursor_position(&cursor);
	bool topmost = is_topmost_channel();

	for (long i = _special_widget_first_button_key; i <= _special_widget_last_button_key; i++)
	{
		c_user_interface_widget *widget = m_special_widgets[i];

		if (widget != NULL)
		{
			if (m_button_key_widgets_disabled[i - _special_widget_first_button_key])
			{
				set_button_key_widget_highlighted(widget, false);
			}
			else
			{
				set_button_key_widget_highlighted(widget, topmost && widget->point_in_unprojected_bounds(&cursor));
			}
		}
	}
}

bool c_screen_widget::is_topmost_channel() const
{
	for (long channel = get_channel() - 1; channel + 1 != 0; channel--)
	{
		if (user_interface_active_on_channel_in_any_window((e_user_interface_channel)channel))
		{
			return false;
		}
	}

	return true;
}

bool c_screen_widget::handle_mouse_event(s_event_record *event)
{
	bool handled = handle_mouse_event_for_tabs(event);

	if (!handled)
	{
		handled = handle_mouse_event_for_button_keys(event);
	}

	return handled;
}

void c_screen_widget::update_quick_options_values(
	s_game_variant const *variant,
	c_text_widget *widget,
	long option_index,
	c_static_wchar_string<512> *separator,
	c_static_wchar_string<512> *option_text)
{
	c_static_wchar_string<512> name_string;
	c_static_wchar_string<512> value_string;

	match_assert(THIS_FILE, 2129, variant!=NULL);
	match_assert(THIS_FILE, 2130, option_text!=NULL);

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

	s_variant_setting_edit_reference const *edit_reference = get_variant_setting_edit_reference(setting);
	if (edit_reference != NULL && option_index >= 0 && option_index < edit_reference->editing_options.count)
	{
		tag_reference const *option = TAG_BLOCK_GET_ELEMENT(&edit_reference->editing_options, option_index, tag_reference);
		if (option->index != NONE)
		{
			s_text_value_pair_definition const *pair_definition = static_cast<s_text_value_pair_definition const *>(tag_get(TEXT_VALUE_PAIR_DEFINITION_TAG, option->index));
			long value = get_text_value_pair_value_from_variant_parameter_value(variant, pair_definition->parameter);
			s_text_value_pair_reference_new const *pair_reference = get_text_value_pair_by_value(pair_definition, value);

			string_list_get_normal_string(pair_definition->string_list.index, pair_definition->title_text, &name_string);
			if (pair_reference != NULL)
			{
				string_list_get_normal_string(pair_definition->string_list.index, pair_reference->text, &value_string);
			}
		}
	}

	if (widget != NULL && name_string.length() > 0)
	{
		option_text->print(L"%s%s%s", name_string.get_string(), separator->get_string(), value_string.get_string());
		widget->set_string(option_text->get_string());
		widget->set_visible(true);
	}
}

void c_screen_widget::set_gametype_bitmap_sprite_index(
	s_game_variant const *variant,
	c_bitmap_widget *widget)
{
	match_assert(THIS_FILE, 2193, variant!=NULL);

	short sprite_frame;
	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		sprite_frame = _gametype_sprite_ctf;
		break;
	case _game_engine_type_slayer:
		sprite_frame = _gametype_sprite_slayer;
		break;
	case _game_engine_type_oddball:
		sprite_frame = _gametype_sprite_oddball;
		break;
	case _game_engine_type_king:
		sprite_frame = _gametype_sprite_king;
		break;
	case _game_engine_type_juggernaut:
		sprite_frame = _gametype_sprite_juggernaut;
		break;
	case _game_engine_type_territories:
		sprite_frame = _gametype_sprite_territories;
		break;
	case _game_engine_type_assault:
		sprite_frame = _gametype_sprite_assault;
		break;
	default:
		sprite_frame = _gametype_sprite_unknown;
		break;
	}

	if (widget != NULL)
	{
		widget->set_current_sprite_frame(sprite_frame);
		widget->set_visible(true);
	}
}

void c_screen_widget::update_game_variant_data_fields(
	s_game_variant const *variant,
	long first_quick_option_text_index,
	long gametype_name_text_index,
	long quick_options_header_text_index,
	long gametype_bitmap_index,
	long postgame_statistics_text_index,
	long separator_string_list_index,
	long separator_string_index)
{
	c_text_widget *value_widgets[k_quick_option_count];
	c_bitmap_widget *gametype_bitmap_widget = NULL;

	for (long i = 0; i < k_quick_option_count; i++)
	{
		value_widgets[i] = try_and_get_nth_text_widget(first_quick_option_text_index + i);
	}

	c_text_widget *gametype_name_widget = try_and_get_nth_text_widget(gametype_name_text_index);
	c_text_widget *title_text = try_and_get_nth_text_widget(quick_options_header_text_index);

	if (gametype_bitmap_index != NONE)
	{
		gametype_bitmap_widget = try_and_get_nth_bitmap_widget(gametype_bitmap_index);
	}

	c_text_widget *pcr_text_widget = try_and_get_nth_text_widget(postgame_statistics_text_index);

	if (variant != NULL)
	{
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();

		if (gametype_name_widget != NULL)
		{
			gametype_name_widget->set_visible(true);
		}

		if (title_text != NULL)
		{
			title_text->set_string_from_string_id(_string_id_gametype_format);
		}

		if (gametype_bitmap_widget != NULL)
		{
			set_gametype_bitmap_sprite_index(variant, gametype_bitmap_widget);
		}

		if (definition != NULL)
		{
			c_static_wchar_string<512> separator;

			if (definition->string_list.index != NONE)
			{
				string_id separator_id = get_local_string_id_from_screen_definition(definition, separator_string_list_index, separator_string_index);
				string_list_get_normal_string(definition->string_list.index, separator_id, &separator);
			}

			for (long i = 0; i < k_quick_option_count; i++)
			{
				c_static_wchar_string<512> option_text;
				update_quick_options_values(variant, value_widgets[i], i, &separator, &option_text);
			}
		}
	}

	if (pcr_text_widget != NULL)
	{
		pcr_text_widget->set_visible(user_interface_get_multiplayer_postgame_statistics_valid());
	}
}

void c_screen_widget::update_dedicated_server_bitmap(bool sprite_index)
{
	c_user_interface_widget *widget = m_special_widgets[_special_widget_dedicated_server];

	if (widget != NULL && widget->get_type() == _widget_type_bitmap)
	{
		if (user_interface_squad_is_dedicated())
		{
			((c_bitmap_widget *)widget)->set_current_sprite_frame(sprite_index ? 1 : 0);
		}
		else
		{
			widget->set_visible(false);
		}
	}
}

/* the text of the screens without a header whose tag has the button keys as one of its own texts */
long c_screen_widget::get_button_key_text_index(e_screen_id screen_id)
{
	long text_index = NONE;

	switch (screen_id)
	{
	case _screen_single_player_profile_select:
		text_index = 3;
		break;
	case _screen_choose_emblem_foreground:
	case _screen_choose_color:
	case 51:
	case _screen_choose_model:
	case _screen_choose_emblem_background:
		text_index = 2;
		break;
	case _screen_thumbstick_settings_menu_in_game:
		text_index = 0;
		break;
	}

	return text_index;
}
