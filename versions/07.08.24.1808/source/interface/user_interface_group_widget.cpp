/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_group_widget.cpp"

/* ---------- public code */

c_group_widget::c_group_widget(e_widget_type widget_type, short controller_mask) :
	c_user_interface_widget(widget_type, controller_mask)
{
}

void c_group_widget::setup_from_skin(point2d const *bottom_left, s_list_item_skin_definition const *skin)
{
	match_assert(THIS_FILE, 28, bottom_left!=NULL);
	match_assert(THIS_FILE, 29, skin!=NULL);

	long i;

	for (i = 0; i < skin->bitmap_blocks.count; i++)
	{
		c_bitmap_widget *bitmap = add_bitmap_block_from_tag_block_reference(TAG_BLOCK_GET_ELEMENT(&skin->bitmap_blocks, i, s_bitmap_block_reference));
		if (bitmap != NULL)
		{
			rectangle2d bounds;
			bitmap->get_unprojected_bounds(&bounds);
			offset_rectangle2d(&bounds, 0, ABS(bounds.y1 - bounds.y0));
			bitmap->set_bounds(offset_rectangle2d(&bounds, bottom_left->x, bottom_left->y));
			bitmap->set_tag_block_index(i);
		}
	}

	for (i = 0; i < skin->hud_blocks.count; i++)
	{
		c_hud_widget *hud = add_hud_block_from_tag_block_reference(TAG_BLOCK_GET_ELEMENT(&skin->hud_blocks, i, s_hud_block_reference));
		if (hud != NULL)
		{
			rectangle2d bounds;
			hud->get_unprojected_bounds(&bounds);
			offset_rectangle2d(&bounds, 0, ABS(bounds.y1 - bounds.y0));
			hud->set_bounds(offset_rectangle2d(&bounds, bottom_left->x, bottom_left->y));
			hud->set_tag_block_index(i);
		}
	}

	for (i = 0; i < skin->player_blocks.count; i++)
	{
		s_player_block_reference *player_block = TAG_BLOCK_GET_ELEMENT(&skin->player_blocks, i, s_player_block_reference);
		for (long j = 0; j < player_block->maximum_player_count; j++)
		{
			c_player_widget *player = add_player_block_from_tag_block_reference(bottom_left, j, player_block);
			if (player != NULL)
			{
				rectangle2d bounds;
				player->get_unprojected_bounds(&bounds);
				offset_rectangle2d(&bounds, 0, ABS(bounds.y1 - bounds.y0));
				player->set_tag_block_index(i);
			}
		}
	}

	for (i = 0; i < skin->text_blocks.count; i++)
	{
		c_text_widget *text = add_text_block_from_tag_block_reference(i, TAG_BLOCK_GET_ELEMENT(&skin->text_blocks, i, s_text_block_reference));
		if (text != NULL)
		{
			rectangle2d bounds;
			text->get_unprojected_bounds(&bounds);
			text->set_bounds(offset_rectangle2d(&bounds, bottom_left->x, bottom_left->y));
		}
	}
}

c_bitmap_widget *c_group_widget::add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference)
{
	match_assert(THIS_FILE, 111, reference!=NULL);
	c_bitmap_widget *widget = UI_NEW(THIS_FILE, 112) c_bitmap_widget(reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
	}
	else
	{
		error(_error_silent, "add_bitmap_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_text_widget *c_group_widget::add_text_block_from_tag_block_reference(short tag_block_index, s_text_block_reference *reference)
{
	match_assert(THIS_FILE, 131, reference!=NULL);
	c_text_widget *widget;
	if (TEST_FLAG(reference->flags, _text_block_small_text_bit))
	{
		widget = UI_NEW(THIS_FILE, 136) c_small_text_widget(get_first_responding_controller());
	}
	else
	{
		widget = UI_NEW(THIS_FILE, 140) c_normal_text_widget(get_first_responding_controller());
	}

	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
		widget->setup_from_tag_block(tag_block_index, reference);
		widget->set_string(L"");
	}
	else
	{
		error(_error_silent, "add_text_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_hud_widget *c_group_widget::add_hud_block_from_tag_block_reference(s_hud_block_reference *reference)
{
	match_assert(THIS_FILE, 163, reference!=NULL);
	c_hud_widget *widget = UI_NEW(THIS_FILE, 164) c_hud_widget(reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
	}
	else
	{
		error(_error_silent, "add_hud_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_player_widget *c_group_widget::add_player_block_from_tag_block_reference(point2d const *bottom_left, long player_index, s_player_block_reference *reference)
{
	match_assert(THIS_FILE, 184, reference!=NULL);
	c_player_widget *widget = UI_NEW(THIS_FILE, 185) c_player_widget(player_index, reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
		widget->setup(bottom_left);
	}
	else
	{
		error(_error_silent, "add_player_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

void c_group_widget::compute_bounds(rectangle2d *item_bounds)
{
	match_assert(THIS_FILE, 204, item_bounds!=NULL);

	item_bounds->x0 = SHORT_MAX;
	item_bounds->x1 = SHORT_MIN;
	item_bounds->y0 = SHORT_MIN;
	item_bounds->y1 = SHORT_MAX;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		match_assert(THIS_FILE, 222, child->get_type()==_widget_type_text || child->get_type()==_widget_type_hud || child->get_type()==_widget_type_player || child->get_type()==_widget_type_bitmap);

		bool skip;
		rectangle2d child_bounds;
		if (child->get_type() == _widget_type_bitmap)
		{
			c_bitmap_widget *bitmap = static_cast<c_bitmap_widget *>(child);
			skip = bitmap->ignore_for_list_skin_size_calculations();
		}
		else if (child->get_type() == _widget_type_hud)
		{
			c_hud_widget *hud = static_cast<c_hud_widget *>(child);
			skip = hud->ignore_for_list_skin_size_calculations();
		}
		else
		{
			skip = false;
		}

		if (!skip)
		{
			child->get_unprojected_bounds(&child_bounds);

			if (child_bounds.x0 < item_bounds->x0)
			{
				item_bounds->x0 = child_bounds.x0;
			}
			if (child_bounds.x1 > item_bounds->x1)
			{
				item_bounds->x1 = child_bounds.x1;
			}
			if (child_bounds.y0 > item_bounds->y0)
			{
				item_bounds->y0 = child_bounds.y0;
			}
			if (child_bounds.y1 < item_bounds->y1)
			{
				item_bounds->y1 = child_bounds.y1;
			}
		}
	}

	short width = item_bounds->x1 - item_bounds->x0;
	short height = item_bounds->y0 - item_bounds->y1;
	if (width < 0 || height < 0)
	{
		/* only clears the size of the pointer */
		csmemset(item_bounds, 0, sizeof(item_bounds));
	}
}
