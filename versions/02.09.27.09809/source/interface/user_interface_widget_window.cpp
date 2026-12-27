/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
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
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_widget_window.cpp"

enum
{
	k_maximum_shape_groups = 32
};

/* ---------- types */

struct s_shape_group_reference
{
	tag_block shapes;
	tag_block model_scenes;
	tag_block bitmaps;
};

#ifdef DEBUG

/* A tab of the screen that ui_debug_screen_tag loads, whose code knows nothing of the panes of the tag. */
class c_screen_test_tab : public c_screen_widget
{
public:
	c_screen_test_tab() :
		c_screen_widget(_screen_test, _user_interface_channel_gameshell_screen, _console_window, NONE)
	{
	}

	virtual void initialize(c_screen_widget_setup_parameters *parameters)
	{
		c_user_interface_widget::initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return NULL;
	}
};

/* ---------- prototypes */

static void add_test_tab(c_screen_widget *screen, c_tab_view_widget *tab_view);

#endif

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
	m_list_item_changed_slot(this, &c_screen_widget::update_flavor_items_for_list_item_index)
{
	m_type = _widget_type_screen;
	m_enabled = true;
	m_serialization_id = get_next_serialization_id();
	set_bounds(&rasterizer_globals.frame_bounds);
}

void c_screen_widget::pre_initialize()
{
}

void c_screen_widget::post_initialize()
{
	m_initialized = true;

#ifdef DEBUG
	if (user_interface_debug_display_screen_tag_path())
	{
		long tag_index = user_interface_locate_tag(get_id());

		if (tag_index != NONE)
		{
			console_printf(tag_get_name(tag_index));
		}
	}
#endif

	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	if (definition != NULL)
	{
		for (long i = 0; i < definition->local_bitmaps.count; i++)
		{
			tag_reference *bitmap = (tag_reference *)definition->local_bitmaps.address + i;
			if (bitmap->index != NONE)
			{
				user_interface_precache_bitmaps_from_tag(bitmap->index);
			}
		}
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
					match_assert(THIS_FILE, 209, expected_layout->panes[m_pane_index].expected_buttons[i]!=NULL);
					add_child_widget(expected_layout->panes[m_pane_index].expected_buttons[i]);
					expected_layout->panes[m_pane_index].expected_buttons[i]->setup_from_tag_block();
				}
			}
			else if (expected_layout->panes[m_pane_index].expected_list != NULL)
			{
				match_vassert(THIS_FILE, 219, pane->lists.count==1, csnzprintf(temporary, sizeof(temporary), "expected a list for pane #%d, but didn't find one in the tag", m_pane_index));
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
			s_window_pane_reference *panes = (s_window_pane_reference *)definition->panes.address;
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
		s_window_pane_reference *panes = (s_window_pane_reference *)definition->panes.address;
		if (definition->panes.count > 0)
		{
			result = panes;
		}
	}
	return result;
}

#ifdef DEBUG
static void add_test_tab(c_screen_widget *screen, c_tab_view_widget *tab_view)
{
	c_screen_test_tab *tab = UI_NEW(THIS_FILE, 349) c_screen_test_tab();

	if (tab != NULL)
	{
		tab->set_id(screen->get_id());
		tab->set_allocated(true);
		tab_view->add_child_widget(tab);
	}
}
#endif

void c_screen_widget::setup_from_tag(long tag_index, s_screen_layout_map *expected_layout)
{
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	match_assert(THIS_FILE, 374, expected_layout!=NULL);

	setup_screen_header_text();
	setup_button_key_text();

	if (definition != NULL)
	{
		bool is_tabbed = expected_layout->pane_count == NONE;
		m_disable_overlays = TEST_BIT(definition->flags, _screen_widget_definition_disable_overlay_effect_bit);

		if (definition->panes.count > 0)
		{
			s_window_pane_reference *panes = (s_window_pane_reference *)definition->panes.address;
			if (definition->panes.count > 1 && expected_layout->tab_view != NULL)
			{
				if (!is_tabbed)
				{
					match_vassert(THIS_FILE, 401, expected_layout->pane_count==definition->panes.count, csnzprintf(temporary, sizeof(temporary), "expected %d panes to be defined in the screen tag but found %d instead", expected_layout->pane_count, definition->panes.count));
				}

				match_assert(THIS_FILE, 403, expected_layout->tab_view!=NULL);

				c_user_interface_widget *pane = expected_layout->tab_view->get_children();
				set_pane_index(0);
				m_animation_index = panes[0].animation_index - 1;
				add_child_widget(expected_layout->tab_view);

				for (short i = 0; i < definition->panes.count; i++)
				{
#ifdef DEBUG
					if (pane == NULL && is_tabbed)
					{
						for (long tab_index = 0; tab_index < definition->panes.count; tab_index++)
						{
							add_test_tab(this, expected_layout->tab_view);
						}
						pane = expected_layout->tab_view->get_children();
					}
#endif
					match_vassert(THIS_FILE, 428, pane!=NULL, "not enough tabbed view panes in code for what the screen tag specified");
					match_assert(THIS_FILE, 429, pane->get_type()==_widget_type_screen);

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
				match_vassert(THIS_FILE, 444, false, "invalid screen widget setup");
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
	match_assert(THIS_FILE, 467, reference!=NULL);

	c_text_widget *text_widget;
	if (TEST_BIT(reference->flags, _text_block_small_text_bit))
	{
		text_widget = UI_NEW(THIS_FILE, 472) c_small_text_widget(get_controller_mask());
	}
	else
	{
		text_widget = UI_NEW(THIS_FILE, 476) c_normal_text_widget(get_controller_mask());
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
	match_assert(THIS_FILE, 497, reference!=NULL);

	c_bitmap_widget *bitmap_widget = UI_NEW(THIS_FILE, 498) c_bitmap_widget(reference);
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
	c_model_widget *model_widget = UI_NEW(THIS_FILE, 516) c_model_widget(reference);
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
	match_assert(THIS_FILE, 534, reference!=NULL);

	c_hud_widget *hud_widget = UI_NEW(THIS_FILE, 535) c_hud_widget(reference);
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
	match_assert(THIS_FILE, 554, reference!=NULL);

	c_player_widget *player_widget = UI_NEW(THIS_FILE, 555) c_player_widget(player_index, reference);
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
			s_shape_group_reference *shape_group = (s_shape_group_reference *)globals->shape_groups.address + shape_group_index;
			long i;
			for (i = 0; i < shape_group->model_scenes.count; i++)
			{
				s_ui_model_scene_reference *model_scene = (s_ui_model_scene_reference *)shape_group->model_scenes.address + i;
				c_model_widget *model_widget = add_model_block_from_tag_block_reference(model_scene);
				if (model_widget != NULL && transitioning)
				{
					model_widget->set_current_animation_from_tag_recursive(m_current_animation.state);
				}
			}

			for (i = 0; i < shape_group->bitmaps.count; i++)
			{
				c_bitmap_widget *bitmap_widget = add_bitmap_block_from_tag_block_reference((s_bitmap_block_reference *)shape_group->bitmaps.address + i);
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
			match_unreachable(THIS_FILE, 670);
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
			match_unreachable(THIS_FILE, 693);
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
			c_bitmap_widget *bitmap = add_bitmap_block_from_tag_block_reference((s_bitmap_block_reference *)pane->bitmap_blocks.address + i);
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
			c_hud_widget *hud = add_hud_block_from_tag_block_reference((s_hud_block_reference *)pane->hud_blocks.address + i);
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
			s_player_block_reference *reference = (s_player_block_reference *)pane->player_blocks.address + i;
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
			c_text_widget *text = add_text_block_from_tag_block_reference((short)i, (s_text_block_reference *)pane->text_blocks.address + i);
			if (text != NULL && transitioning)
			{
				text->set_current_animation_from_tag_recursive(m_current_animation.state);
			}
		}

		for (i = 0; i < pane->model_scene_blocks.count; i++)
		{
			s_ui_model_scene_reference *reference = (s_ui_model_scene_reference *)pane->model_scene_blocks.address + i;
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
}

void c_screen_widget::setup_screen_header_text()
{
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();
	s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
	c_static_wchar_string<256> text;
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

void c_screen_widget::setup_button_key_text()
{
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();
	s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
	short default_flags = FLAG(_text_block_right_justify_text_bit);
	short animation_index = get_screen_level_animation_index();
	real_argb_color text_color = {1.0f, 0.7f, 0.7f, 0.7f};
	e_font_id font = _body_text_font;
	c_static_wchar_string<256> text;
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
	add_child_widget(&m_button_key_text);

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

short c_screen_widget::get_screen_level_animation_index()
{
	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	short animation_index = 0;
	if (definition != NULL && definition->panes.count > 0)
	{
		s_window_pane_reference *panes = (s_window_pane_reference *)definition->panes.address;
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
}

void c_screen_widget::post_render(rectangle2d const *window_bounds)
{
}

void c_screen_widget::get_string_by_string_id(string_id id, c_static_wchar_string<256> *out_string)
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
	match_assert(THIS_FILE, 1040, !initialized());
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
	match_assert(THIS_FILE, 1110, state != NULL);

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
	match_assert(THIS_FILE, 1145, state != NULL);

	if (state->focused_list_item_index != NONE)
	{
		c_user_interface_widget *child;
		for (child = get_children(); child != NULL && child->get_type() != _widget_type_list; child = child->get_next())
		{
		}

		c_list_widget *list = (c_list_widget *)child;
		match_assert(THIS_FILE, 1157, list);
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
				|| user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_game_error:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_gameshell_dialog:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_virtual_keyboard:
			result = user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, window)
				|| user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_screen, window);
			break;
		case _user_interface_channel_online_menu:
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
	c_user_interface_widget::initialize();
}
