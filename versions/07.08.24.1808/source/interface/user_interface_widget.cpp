/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_widget.cpp"

/* ---------- types */

struct s_widget_animation_definition
{
	long flags;
	long intro_period_milliseconds;
	tag_block intro_keyframes;
	long outro_period_milliseconds;
	tag_block outro_keyframes;
	long idle_period_milliseconds;
	short idle_loop_mode;
	short pad22;
	tag_block idle_keyframes;
};

/* ---------- public code */

c_user_interface_widget::c_user_interface_widget(e_widget_type type, short controller_mask) :
	m_type(type),
	m_controller_mask(controller_mask),
	m_tag_block_index(NONE),
	m_serialization_id(NONE),
	m_parent(NULL),
	m_children(NULL),
	m_next(NULL),
	m_previous(NULL),
	m_bounds(),
	m_tint_color(),
	m_animation_index(NONE),
	m_render_depth_bias(0),
	m_allocated(false),
	m_enabled(true),
	m_visible(true),
	m_accepts_events(true)
{
	csmemset(&m_bounds, 0, sizeof(m_bounds));
	m_tint_color.blue = 1.0f;
	m_tint_color.green = 1.0f;
	m_tint_color.red = 1.0f;

	s_widget_animation default_animation;
	csmemset(&default_animation, 0, sizeof(default_animation));
	default_animation.state = _widget_animation_state_none;
	default_animation.direction = 1;
	default_animation.loop_mode = _widget_animation_loop_mode_none;
	set_current_animation(&default_animation);
}

c_user_interface_widget::~c_user_interface_widget(void)
{
	delete_all_children();
}

void c_user_interface_widget::initialize(void)
{
	m_serialization_id = get_new_serialization_id();
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->initialize();
	}
}

void c_user_interface_widget::dispose(void)
{
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->dispose();
	}
}

void c_user_interface_widget::delete_all_children(void)
{
	c_user_interface_widget *child = m_children;
	m_children = NULL;
	while (child != NULL)
	{
		c_user_interface_widget *next = child->get_next();
		child->delete_all_children();
		if (child->allocated())
		{
			ui_track_delete(child);
		}
		child = next;
	}
}

void c_user_interface_widget::compute_caret_bounds(rectangle2d const *window_bounds, short caret_index, rectangle2d *caret_bounds, bool scroll_to_caret)
{
	real depth = get_rendered_depth();
	rectangle2d bounds;

	get_unprojected_bounds(&bounds);
	c_user_interface_text *text = match_assert_return(THIS_FILE, 136, get_text());
	text->compute_caret_bounds(&bounds, depth, window_bounds, caret_index, caret_bounds, scroll_to_caret);
}

/* The caret is a bitmap of the shared globals; its brightness goes up and down with the time. */
void c_user_interface_widget::render_caret(rectangle2d const *window_bounds, long caret_index, long horizontal_offset, bool scroll_to_caret)
{
	bitmap_data *bitmap = user_interface_global_bitmap_get_from_sequence(0, 0);

	if (bitmap != NULL)
	{
		real alpha = 0.5 * (1.0 + cosf(static_cast<real>(user_interface_milliseconds()) * 0.001f * 3.0));
		real_rectangle2d source_bounds;
		real_rectangle2d dest_bounds;
		rectangle2d caret_bounds;

		alpha *= get_current_animated_alpha();

		unsigned long color = (real_to_long_round(alpha * 255.0) << 24) | (255 << 16) | (255 << 8) | 255;

		source_bounds.x0 = source_bounds.y0 = 0.0f;
		source_bounds.x1 = bitmap->width;
		source_bounds.y1 = bitmap->height;

		compute_caret_bounds(window_bounds, static_cast<short>(caret_index), &caret_bounds, scroll_to_caret);
		dest_bounds.x0 = caret_bounds.x0 + horizontal_offset;
		dest_bounds.x1 = caret_bounds.x1 + horizontal_offset;
		dest_bounds.y1 = caret_bounds.y1;
		dest_bounds.y0 = dest_bounds.y1 - (caret_bounds.y1 - caret_bounds.y0) * rasterizer_globals.aspect_scale;
		draw_bitmap(bitmap, &source_bounds, &dest_bounds, color, false, 0);
	}
}

bool c_user_interface_widget::mouse_can_focus_at_point(point2d const *point)
{
	return can_receive_mouse_focus() && can_handle_events() && point_in_mouse_region(point);
}

c_user_interface_widget *c_user_interface_widget::get_widget_at_point(point2d const *point)
{
	c_user_interface_widget *result = NULL;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		result = child->get_widget_at_point(point);
		if (result != NULL)
		{
			break;
		}
	}

	if (result == NULL && mouse_can_focus_at_point(point))
	{
		result = this;
	}

	return result;
}

void c_user_interface_widget::set_accepts_events(bool accepts_events)
{
	m_accepts_events = accepts_events;
}

bool c_user_interface_widget::can_handle_events(void)
{
	bool result;
	switch (get_type())
	{
	case _widget_type_screen:
	case _widget_type_list:
	case _widget_type_list_item:
	case _widget_type_button:
	case _widget_type_group:
	case _widget_type_tab_view:
		result = m_accepts_events;
		break;
	default:
		result = false;
		break;
	}
	return result;
}

void c_user_interface_widget::update(void)
{
	animate(user_interface_milliseconds());
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->update();
	}
}

bool c_user_interface_widget::should_render(void)
{
	return m_enabled && m_visible && !widget_animation_delay_in_effect();
}

void c_user_interface_widget::render(rectangle2d const *window_bounds)
{
}

void c_user_interface_widget::get_mouse_region(rectangle2d *mouse_region_out)
{
	match_assert(THIS_FILE, 271, mouse_region_out);
	*mouse_region_out = m_bounds;
}

bool c_user_interface_widget::point_in_mouse_region(point2d const *point)
{
	match_assert(THIS_FILE, 279, point!=NULL);
	rectangle2d region = { 0 };
	get_mouse_region(&region);
	if (region.x0 > region.x1)
	{
		short temp = region.x0;
		region.x0 = region.x1;
		region.x1 = temp;
	}
	if (region.y0 > region.y1)
	{
		short temp = region.y0;
		region.y0 = region.y1;
		region.y1 = temp;
	}
	return point2d_in_rectangle2d(&region, point);
}

bool c_user_interface_widget::point_in_unprojected_bounds(point2d const *point)
{
	match_assert(THIS_FILE, 305, point!=NULL);
	rectangle2d bounds = { 0 };
	get_unprojected_bounds(&bounds);
	if (bounds.x0 > bounds.x1)
	{
		short temp = bounds.x0;
		bounds.x0 = bounds.x1;
		bounds.x1 = temp;
	}
	if (bounds.y0 > bounds.y1)
	{
		short temp = bounds.y0;
		bounds.y0 = bounds.y1;
		bounds.y1 = temp;
	}
	return point2d_in_rectangle2d(&bounds, point);
}

void c_user_interface_widget::animate(unsigned long current_time)
{
	bool finished_closing = false;
	bool finished_opening = false;

	if (m_current_animation.number_of_keyframes > 0 &&
		m_current_animation.period_milliseconds > 0 &&
		!widget_animation_delay_in_effect())
	{
		match_assert(THIS_FILE, 339, m_current_animation.number_of_keyframes>1);

		unsigned long now = current_time;
		long period = m_current_animation.period_milliseconds / (m_current_animation.number_of_keyframes - 1);
		unsigned long end_time = m_current_animation.delayed_start_time + period;
		long dt = now - m_current_animation.delayed_start_time;

		while (now >= end_time)
		{
			short next_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
			if (next_keyframe_index < 0)
			{
				match_assert(THIS_FILE, 354, SGN(m_current_animation.direction)==-1);
				finished_closing = TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit) && get_type() == _widget_type_screen;
				if (!finished_closing)
				{
					finished_opening = get_type() == _widget_type_screen &&
						(TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_in_bit) ||
						TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit));
					switch (m_current_animation.loop_mode)
					{
					case _widget_animation_loop_mode_none:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						break;
					case _widget_animation_loop_mode_loop:
						next_keyframe_index = m_current_animation.number_of_keyframes - 1;
						break;
					case _widget_animation_loop_mode_bounce_once:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						break;
					case _widget_animation_loop_mode_bounce:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						m_current_animation.direction = -m_current_animation.direction;
						break;
					default:
						match_unreachable(THIS_FILE, 383);
						break;
					}
				}
			}
			else if (next_keyframe_index == m_current_animation.number_of_keyframes)
			{
				match_assert(THIS_FILE, 390, SGN(m_current_animation.direction)==+1);
				finished_closing = TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit) && get_type() == _widget_type_screen;
				if (!finished_closing)
				{
					finished_opening = get_type() == _widget_type_screen &&
						(TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_in_bit) ||
						TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit));
					switch (m_current_animation.loop_mode)
					{
					case _widget_animation_loop_mode_none:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						break;
					case _widget_animation_loop_mode_loop:
						next_keyframe_index = 0;
						break;
					case _widget_animation_loop_mode_bounce_once:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						m_current_animation.direction = -m_current_animation.direction;
						break;
					case _widget_animation_loop_mode_bounce:
						next_keyframe_index = m_current_animation.current_keyframe_index;
						m_current_animation.direction = -m_current_animation.direction;
						break;
					default:
						match_unreachable(THIS_FILE, 420);
						break;
					}
				}
			}

			if (finished_closing || finished_opening)
			{
				break;
			}
			if (TEST_BIT(m_current_animation.flags, _widget_animation_dont_auto_advance_keyframes_bit))
			{
			}
			else
			{
				m_current_animation.current_keyframe_index = next_keyframe_index;
			}
			m_current_animation.delayed_start_time = now;
			dt -= period;
			end_time += period;
		}

		if (!finished_closing)
		{
			short dest_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
			if (dest_keyframe_index < 0)
			{
				match_assert(THIS_FILE, 450, SGN(m_current_animation.direction)==-1);
				switch (m_current_animation.loop_mode)
				{
				case _widget_animation_loop_mode_none:
					dest_keyframe_index = m_current_animation.current_keyframe_index;
					break;
				case _widget_animation_loop_mode_loop:
					m_current_animation.current_keyframe_index = m_current_animation.number_of_keyframes - 1;
					dest_keyframe_index = m_current_animation.current_keyframe_index - 1;
					break;
				case _widget_animation_loop_mode_bounce_once:
					dest_keyframe_index = m_current_animation.current_keyframe_index;
					break;
				case _widget_animation_loop_mode_bounce:
					m_current_animation.direction = -m_current_animation.direction;
					dest_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
					match_assert(THIS_FILE, 470, dest_keyframe_index>=0);
					break;
				default:
					match_unreachable(THIS_FILE, 472);
					break;
				}
			}
			else if (dest_keyframe_index == m_current_animation.number_of_keyframes)
			{
				match_assert(THIS_FILE, 477, SGN(m_current_animation.direction)==+1);
				switch (m_current_animation.loop_mode)
				{
				case _widget_animation_loop_mode_none:
					dest_keyframe_index = m_current_animation.current_keyframe_index;
					break;
				case _widget_animation_loop_mode_loop:
					m_current_animation.current_keyframe_index = 0;
					dest_keyframe_index = m_current_animation.current_keyframe_index + 1;
					break;
				case _widget_animation_loop_mode_bounce_once:
					m_current_animation.direction = -m_current_animation.direction;
					dest_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
					match_assert(THIS_FILE, 493, dest_keyframe_index<m_current_animation.number_of_keyframes);
					break;
				case _widget_animation_loop_mode_bounce:
					m_current_animation.direction = -m_current_animation.direction;
					dest_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
					match_assert(THIS_FILE, 499, dest_keyframe_index<m_current_animation.number_of_keyframes);
					break;
				default:
					match_unreachable(THIS_FILE, 501);
					break;
				}
			}

			dt = MAX(1, dt);
			real ratio = (real)dt / (real)period;
			real_vector3d vector;
			point_from_line3d(
				&m_current_animation.keyframes[m_current_animation.current_keyframe_index].position,
				vector_from_points3d(
					&m_current_animation.keyframes[m_current_animation.current_keyframe_index].position,
					&m_current_animation.keyframes[dest_keyframe_index].position,
					&vector),
				ratio,
				&m_current_animation.current_position);
			m_current_animation.current_alpha =
				m_current_animation.keyframes[m_current_animation.current_keyframe_index].alpha +
				(m_current_animation.keyframes[dest_keyframe_index].alpha - m_current_animation.keyframes[m_current_animation.current_keyframe_index].alpha) * ratio;
			match_assert(THIS_FILE, 521, 0.f<=m_current_animation.current_alpha && m_current_animation.current_alpha<=1.f);
		}
	}
	else
	{
		finished_closing = TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit) && get_type() == _widget_type_screen;
		finished_opening = get_type() == _widget_type_screen &&
			(TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_in_bit) ||
			TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit));
	}

	if (finished_closing)
	{
		c_screen_widget *parent_screen = get_parent_screen();
		match_assert(THIS_FILE, 539, get_type()==_widget_type_screen);
		match_assert(THIS_FILE, 540, parent_screen->get_type()==_widget_type_screen);
		if (parent_screen != this)
		{
			finished_closing = false;
		}
	}

	if (finished_closing)
	{
		match_assert(THIS_FILE, 549, get_type()==_widget_type_screen);
		user_interface_dispose_screen(static_cast<c_screen_widget *>(this));
	}
	else if (finished_opening)
	{
		match_assert(THIS_FILE, 554, get_type()==_widget_type_screen);
		set_current_animation_from_tag_recursive(_widget_animation_state_idle);
	}
}

bool c_user_interface_widget::get_animation(short animation_index, e_widget_animation_state state, s_widget_animation *animation)
{
	s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();
	if (globals != NULL)
	{
		c_screen_widget *parent_screen = get_parent_screen();
		if (animation != NULL && parent_screen != NULL)
		{
			bool is_gameshell_background = parent_screen->get_id() == _screen_gameshell_background_pane;

			animation->state = state;
			animation->keyframes = NULL;
			animation->number_of_keyframes = 0;
			animation->current_keyframe_index = 0;
			animation->direction = 1;
			animation->flags = 0;
			animation->delay_milliseconds = 0;

			switch (state)
			{
			case _widget_animation_state_intro_going_forward:
			case _widget_animation_state_intro_going_backward:
				SET_FLAG(animation->flags, _widget_animation_transitioning_in_bit, true);
				animation->delay_milliseconds = get_intro_animation_delay_milliseconds();
				break;
			case _widget_animation_state_outro_going_backward:
			case _widget_animation_state_outro_going_forward:
				SET_FLAG(animation->flags, _widget_animation_transitioning_out_bit, true);
				break;
			case _widget_animation_state_idle:
				SET_FLAG(animation->flags, _widget_animation_idle_bit, true);
				break;
			default:
				match_unreachable(THIS_FILE, 611);
			}

			animation->loop_mode = _widget_animation_loop_mode_none;
			animation->start_time = 0;
			animation->delayed_start_time = 0;
			animation->period_milliseconds = 0;
			animation->current_position.z = 0.0f;
			animation->current_position.y = 0.0f;
			animation->current_position.x = 0.0f;
			animation->current_alpha = 1.0f;

			if (is_gameshell_background)
			{
				short number_of_keyframes;
				long period;
				short direction;
				s_animation_keyframe_reference *keyframes = user_interface_globals_get_gameshell_background_animation(
					animation_index,
					&period,
					&direction,
					&number_of_keyframes);
				if (keyframes == NULL)
				{
					return false;
				}
				animation->direction = SGN(direction) < 0 ? -1 : 1;
				animation->delayed_start_time = user_interface_milliseconds();
				animation->period_milliseconds = period;
				animation->number_of_keyframes = number_of_keyframes;
				animation->keyframes = keyframes;
				animation->current_keyframe_index = animation->direction >= 0 ? 0 : (animation->number_of_keyframes - 1);
			}
			else if (get_type() == _widget_type_list_item && state == _widget_animation_state_idle)
			{
				match_assert(THIS_FILE, 651, get_parent()!=NULL);
				match_assert(THIS_FILE, 652, get_parent()->get_type()==_widget_type_list);
				c_list_widget *list_widget = static_cast<c_list_widget *>(get_parent());
				s_single_animation_reference *reference = list_widget->get_list_item_animation(
					has_focus(_user_interface_focus_controller) ? _list_item_animation_received_focus :
					has_focus(_user_interface_focus_mouse) ? _list_item_animation_mouse_focus : _list_item_animation_unfocused);
				if (reference == NULL || list_widget == NULL)
				{
					return false;
				}
				animation->keyframes = TAG_BLOCK_GET_ELEMENT(&reference->keyframes, 0, s_animation_keyframe_reference);
				animation->number_of_keyframes = static_cast<short>(reference->keyframes.count);
				animation->period_milliseconds = reference->period_milliseconds;
			}
			else if (animation_index >= 0 && animation_index < globals->screen_animations.count)
			{
				s_widget_animation_definition *definition = TAG_BLOCK_GET_ELEMENT(&globals->screen_animations, animation_index, s_widget_animation_definition);
				if (definition == NULL)
				{
					return false;
				}
				switch (state)
				{
				case _widget_animation_state_intro_going_forward:
					animation->keyframes = TAG_BLOCK_GET_ELEMENT(&definition->intro_keyframes, 0, s_animation_keyframe_reference);
					animation->number_of_keyframes = static_cast<short>(definition->intro_keyframes.count);
					animation->direction = 1;
					animation->period_milliseconds = definition->intro_period_milliseconds;
					return true;
				case _widget_animation_state_intro_going_backward:
					animation->keyframes = TAG_BLOCK_GET_ELEMENT(&definition->outro_keyframes, 0, s_animation_keyframe_reference);
					animation->number_of_keyframes = static_cast<short>(definition->outro_keyframes.count);
					animation->current_keyframe_index = animation->number_of_keyframes > 0 ? (animation->number_of_keyframes - 1) : 0;
					animation->direction = -1;
					animation->period_milliseconds = definition->outro_period_milliseconds;
					return true;
				case _widget_animation_state_outro_going_backward:
					animation->keyframes = TAG_BLOCK_GET_ELEMENT(&definition->intro_keyframes, 0, s_animation_keyframe_reference);
					animation->number_of_keyframes = static_cast<short>(definition->intro_keyframes.count);
					animation->current_keyframe_index = animation->number_of_keyframes > 0 ? (animation->number_of_keyframes - 1) : 0;
					animation->direction = -1;
					animation->period_milliseconds = definition->intro_period_milliseconds;
					return true;
				case _widget_animation_state_outro_going_forward:
					animation->keyframes = TAG_BLOCK_GET_ELEMENT(&definition->outro_keyframes, 0, s_animation_keyframe_reference);
					animation->number_of_keyframes = static_cast<short>(definition->outro_keyframes.count);
					animation->direction = 1;
					animation->period_milliseconds = definition->outro_period_milliseconds;
					return true;
				case _widget_animation_state_idle:
					animation->keyframes = static_cast<s_animation_keyframe_reference *>(tag_block_get_address(&definition->idle_keyframes));
					animation->number_of_keyframes = static_cast<short>(definition->idle_keyframes.count);
					animation->direction = 1;
					switch (definition->idle_loop_mode)
					{
					case 0:
						animation->loop_mode = _widget_animation_loop_mode_none;
						break;
					case 1:
						animation->loop_mode = _widget_animation_loop_mode_bounce;
						break;
					case 2:
						animation->loop_mode = _widget_animation_loop_mode_loop;
						break;
					case 3:
						animation->loop_mode = _widget_animation_loop_mode_none;
						break;
					}
					animation->period_milliseconds = definition->idle_period_milliseconds;
					return true;
				}
			}

			return true;
		}
	}

	return false;
}

void c_user_interface_widget::set_current_animation(s_widget_animation const *animation)
{
	unsigned long now = user_interface_milliseconds();
	match_assert(THIS_FILE, 791, animation!=NULL);
	m_current_animation.state = animation->state;
	m_current_animation.keyframes = animation->keyframes;
	m_current_animation.number_of_keyframes = animation->number_of_keyframes;
	m_current_animation.current_keyframe_index = animation->current_keyframe_index;
	m_current_animation.direction = SGN(animation->direction) < 0 ? -1 : 1;
	m_current_animation.flags = animation->flags;
	m_current_animation.delay_milliseconds = animation->delay_milliseconds;
	m_current_animation.loop_mode = animation->loop_mode;
	m_current_animation.start_time = now;
	m_current_animation.delayed_start_time = now + animation->delay_milliseconds;
	m_current_animation.period_milliseconds = animation->period_milliseconds;
	m_current_animation.current_position.z = 0.0f;
	m_current_animation.current_position.y = 0.0f;
	m_current_animation.current_position.x = 0.0f;
	m_current_animation.current_alpha = 1.0f;
}

void c_user_interface_widget::set_current_animation_recursive(s_widget_animation const *animation)
{
	set_current_animation(animation);
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->set_current_animation_recursive(animation);
	}
}

void c_user_interface_widget::set_current_animation_from_tag_recursive(e_widget_animation_state state)
{
	s_widget_animation animation;
	get_animation(m_animation_index, state, &animation);
	if (get_type() == _widget_type_list_item)
	{
		set_current_animation_recursive(&animation);
	}
	else
	{
		set_current_animation(&animation);
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			child->set_current_animation_from_tag_recursive(state);
		}
	}
}

long c_user_interface_widget::get_intro_animation_delay_milliseconds(void)
{
	return 0;
}

void c_user_interface_widget::get_bounds(rectangle2d *bounds)
{
	match_assert(THIS_FILE, 857, bounds != NULL);
	*bounds = m_bounds;
}

void c_user_interface_widget::set_bounds(rectangle2d const *new_bounds)
{
	match_assert(THIS_FILE, 867, new_bounds!=NULL);
	m_bounds = *new_bounds;
}

real c_user_interface_widget::get_rendered_depth(void)
{
	real_point3d position;
	get_current_animated_position(&position);
	return position.z;
}

rectangle2d *c_user_interface_widget::get_unprojected_bounds(rectangle2d *unprojected_bounds)
{
	match_assert(THIS_FILE, 889, unprojected_bounds!=NULL);
	*unprojected_bounds = m_bounds;
	real_point3d offset;
	get_current_animated_position(&offset);
	offset_rectangle2d(unprojected_bounds, static_cast<short>(offset.x), static_cast<short>(offset.y));
	return unprojected_bounds;
}

real_rectangle2d *c_user_interface_widget::get_real_unprojected_bounds(real_rectangle2d *unprojected_bounds)
{
	match_assert(THIS_FILE, 904, unprojected_bounds!=NULL);
	unprojected_bounds->x0 = static_cast<real>(m_bounds.x0);
	unprojected_bounds->x1 = static_cast<real>(m_bounds.x1);
	unprojected_bounds->y0 = static_cast<real>(m_bounds.y0);
	unprojected_bounds->y1 = static_cast<real>(m_bounds.y1);
	real_point3d offset;
	get_current_animated_position(&offset);
	offset_real_rectangle2d(unprojected_bounds, offset.x, offset.y);
	return unprojected_bounds;
}

real_rectangle2d *c_user_interface_widget::get_real_projected_bounds(rectangle2d const *window_bounds, real_rectangle2d *projected_bounds)
{
	match_assert(THIS_FILE, 920, window_bounds!=NULL);
	match_assert(THIS_FILE, 921, projected_bounds!=NULL);
	projected_bounds->x0 = static_cast<real>(m_bounds.x0);
	projected_bounds->y0 = static_cast<real>(m_bounds.y0);
	projected_bounds->x1 = static_cast<real>(m_bounds.x1);
	projected_bounds->y1 = static_cast<real>(m_bounds.y1);
	real_point3d offset;
	get_current_animated_position(&offset);
	offset_real_rectangle2d(projected_bounds, offset.x, offset.y);
	user_interface_transform_real_rectangle2d(projected_bounds, offset.z, window_bounds);
	return projected_bounds;
}

void c_user_interface_widget::add_child_widget(c_user_interface_widget *child)
{
	match_assert(THIS_FILE, 940, child != NULL);
	match_assert(THIS_FILE, 941, child->get_previous() == NULL);
	match_assert(THIS_FILE, 942, child->get_next() == NULL);

#ifdef DEBUG
	e_widget_type parent_type = get_type();
	e_widget_type child_type = child->get_type();

	switch (child_type)
	{
	case _widget_type_screen:
		match_assert(THIS_FILE, 954, parent_type==_widget_type_tab_view);
		break;
	case _widget_type_list:
		match_assert(THIS_FILE, 960, parent_type==_widget_type_screen);
		for (c_user_interface_widget *local_child = get_children(); local_child != NULL; local_child = local_child->get_next())
		{
			match_assert(THIS_FILE, 964, local_child->get_type() != _widget_type_list);
		}
		break;
	case _widget_type_list_item:
		match_assert(THIS_FILE, 983, parent_type==_widget_type_list);
		break;
	case _widget_type_button:
	case _widget_type_tab_view:
		match_assert(THIS_FILE, 988, parent_type==_widget_type_screen);
		break;
	case _widget_type_text:
	case _widget_type_bitmap:
	case _widget_type_hud:
	case _widget_type_player:
		match_assert(THIS_FILE, 999, parent_type==_widget_type_screen || parent_type==_widget_type_list_item || parent_type==_widget_type_player);
		break;
	case _widget_type_model:
		match_assert(THIS_FILE, 1005, parent_type==_widget_type_screen);
		break;
	default:
		match_unreachable(THIS_FILE, 1007);
		break;
	}
#endif

	if (child->get_parent() != NULL)
	{
		child->get_parent()->remove_one_child(child);
	}

	if (get_children() != NULL)
	{
		c_user_interface_widget *tail = get_children();
		while (tail->get_next() != NULL)
		{
			tail = tail->get_next();
		}
		tail->m_next = child;
		child->m_previous = tail;
	}
	else
	{
		m_children = child;
	}

	child->set_parent(this);
}

void c_user_interface_widget::remove_one_child(c_user_interface_widget *child)
{
	match_assert(THIS_FILE, 1058, child->get_parent()==this);

	c_user_interface_widget *test;
	for (test = m_children; test != NULL; test = test->m_next)
	{
		if (test == child)
		{
			if (child->m_previous != NULL)
			{
				child->m_previous->m_next = child->m_next;
			}
			if (child->m_next != NULL)
			{
				child->m_next->m_previous = child->m_previous;
			}
			if (child == m_children)
			{
				m_children = child->m_next;
			}
			child->m_parent = NULL;
			child->m_next = NULL;
			child->m_previous = NULL;
			child->m_serialization_id = NONE;
			break;
		}
	}

	match_assert(THIS_FILE, 1073, test!=NULL);
}

void c_user_interface_widget::transfer_focus_to_child(c_user_interface_widget *child)
{
	if (child != NULL)
	{
		match_assert(THIS_FILE, 1083, child->can_handle_events());
		child->set_focus(true);
		for (c_user_interface_widget *grandchild = child->get_children(); grandchild != NULL; grandchild = grandchild->get_next())
		{
			if (grandchild->can_handle_events())
			{
				child->transfer_focus_to_child(grandchild);
				break;
			}
		}
	}
}

void c_user_interface_widget::transfer_focus_to_next_sibling(void)
{
	match_assert(THIS_FILE, 1104, can_handle_events());
	for (c_user_interface_widget *sibling = get_next() != NULL ? get_next() : get_head_linked_widget();
		sibling != NULL;
		sibling = sibling->get_next() != NULL ? sibling->get_next() : sibling->get_head_linked_widget())
	{
		if (sibling->can_handle_events())
		{
			set_focus(false);
			sibling->set_focus(true);
			break;
		}
	}
}

void c_user_interface_widget::transfer_focus_to_previous_sibling(void)
{
	match_assert(THIS_FILE, 1126, can_handle_events());
	for (c_user_interface_widget *sibling = get_previous() != NULL ? get_previous() : get_tail_linked_widget();
		sibling != NULL;
		sibling = sibling->get_previous() != NULL ? sibling->get_previous() : sibling->get_tail_linked_widget())
	{
		if (sibling->can_handle_events())
		{
			set_focus(false);
			sibling->set_focus(true);
			break;
		}
	}
}

bool c_user_interface_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 1149, event);
	match_assert(THIS_FILE, 1150, has_focus());
	match_assert(THIS_FILE, 1151, can_handle_events());

	if (get_parent() != NULL)
	{
		handled = get_parent()->handle_event(event);
	}

	return handled;
}

bool c_user_interface_widget::can_determine_channel(void)
{
	c_screen_widget *parent_screen = get_parent_screen();
	return parent_screen != NULL;
}

e_user_interface_channel c_user_interface_widget::get_channel(void)
{
	match_assert(THIS_FILE, 1173, can_determine_channel());
	c_screen_widget *parent_screen = get_parent_screen();
	return parent_screen->get_channel();
}

e_window_index c_user_interface_widget::get_render_window(void)
{
	e_window_index window;
	c_screen_widget *parent_screen = get_parent_screen();
	if (parent_screen != NULL)
	{
		window = parent_screen->get_render_window();
	}
	else
	{
		match_vwarn(THIS_FILE, 1192, false, "unable to determine this widget's render window!");
		window = _console_window;
	}
	return window;
}

void c_user_interface_widget::set_focus(e_user_interface_focus focus, bool focused)
{
	c_user_interface_widget *old_focused = NULL;

	if (focused)
	{
		match_assert(THIS_FILE, 1208, can_handle_events());
		old_focused = user_interface_globals_get_focused_widget(focus, get_channel(), get_render_window());
		user_interface_globals_set_focused_widget(focus, get_channel(), get_render_window(), this);
		received_focus(focus);
	}
	else if (has_focus(focus))
	{
		old_focused = user_interface_globals_get_focused_widget(focus, get_channel(), get_render_window());
		c_user_interface_widget *parent = get_parent();
		if (parent != NULL)
		{
			match_assert(THIS_FILE, 1224, parent->can_handle_events());
			user_interface_globals_set_focused_widget(focus, get_channel(), get_render_window(), parent);
		}
		else
		{
			user_interface_globals_set_focused_widget(focus, get_channel(), get_render_window(), NULL);
		}
	}

	while (old_focused != NULL)
	{
		if (!old_focused->has_focus(focus))
		{
			old_focused->lost_focus(focus);
			old_focused = old_focused->get_parent();
		}
		else
		{
			break;
		}
	}
}

void c_user_interface_widget::set_focus(bool focus)
{
	set_focus(_user_interface_focus_controller, focus);
}

bool c_user_interface_widget::has_focus(e_user_interface_focus focus)
{
	bool result = false;
	if (can_determine_channel())
	{
		for (c_user_interface_widget *widget = user_interface_globals_get_focused_widget(focus, get_channel(), get_render_window());
			widget != NULL;
			widget = widget->get_parent())
		{
			if (this == widget)
			{
				result = true;
				break;
			}
		}
	}
	return result;
}

void c_user_interface_widget::set_nth_text_widget_string(long n, wchar_t const *string)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(n);
	if (text_widget != NULL)
	{
		text_widget->set_string(string);
	}
}

void c_user_interface_widget::set_nth_text_widget_string_from_string_id(long n, string_id id)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(n);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(id);
	}
}

void c_user_interface_widget::received_focus(e_user_interface_focus focus)
{
}

void c_user_interface_widget::lost_focus(e_user_interface_focus focus)
{
}

c_user_interface_widget *c_user_interface_widget::try_and_get_nth_widget_of_type(e_widget_type type, short n, bool recursive)
{
	c_user_interface_widget *result = NULL;
	short original_n = n;

	if (n >= 0)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			if (child->get_type() == type)
			{
				if (n-- == 0)
				{
					result = child;
					break;
				}
			}
		}
	}

	if (result == NULL && recursive)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			result = child->try_and_get_nth_widget_of_type(type, original_n, recursive);
			if (result != NULL)
			{
				break;
			}
		}
	}

	return result;
}

c_text_widget *c_user_interface_widget::try_and_get_nth_text_widget(long n)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(_widget_type_text, static_cast<short>(n), false);
	return static_cast<c_text_widget *>(widget);
}

c_model_widget *c_user_interface_widget::try_and_get_nth_model_widget(long n)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(_widget_type_model, static_cast<short>(n), false);
	return static_cast<c_model_widget *>(widget);
}

c_bitmap_widget *c_user_interface_widget::try_and_get_nth_bitmap_widget(long n)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(_widget_type_bitmap, static_cast<short>(n), false);
	return static_cast<c_bitmap_widget *>(widget);
}

c_hud_widget *c_user_interface_widget::try_and_get_nth_hud_widget(long n)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(_widget_type_hud, static_cast<short>(n), false);
	return static_cast<c_hud_widget *>(widget);
}

c_player_widget *c_user_interface_widget::try_and_get_nth_player_widget(long n)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(_widget_type_player, static_cast<short>(n), false);
	return static_cast<c_player_widget *>(widget);
}

void c_user_interface_widget::set_nth_widget_of_type_visible(e_widget_type type, short n, bool visible)
{
	c_user_interface_widget *widget = try_and_get_nth_widget_of_type(type, n, false);
	if (widget != NULL)
	{
		widget->set_visible(visible);
	}
}

c_user_interface_widget *c_user_interface_widget::get_widget_from_serialization_id(long serialization_id)
{
	c_user_interface_widget *result;
	c_user_interface_widget *child;
	if (m_serialization_id == serialization_id)
	{
		result = this;
	}
	else
	{
		result = NULL;
		for (child = get_children(); child != NULL; child = child->get_next())
		{
			result = child->get_widget_from_serialization_id(serialization_id);
			if (result != NULL)
			{
				break;
			}
		}
	}
	return result;
}

void c_user_interface_widget::set_driving_controllers_recursive(short controller_mask)
{
	m_controller_mask = controller_mask;
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->set_driving_controllers_recursive(controller_mask);
	}
}

c_user_interface_widget *c_user_interface_widget::get_deepest_focused_child(void)
{
	c_user_interface_widget *result = NULL;
	for (long window = 0; window < k_number_of_render_windows; window++)
	{
		c_user_interface_widget *focused = user_interface_globals_get_focused_widget(_user_interface_focus_controller, get_channel(), static_cast<e_window_index>(window));
		if (focused != NULL)
		{
			for (c_user_interface_widget *parent = focused->get_parent(); parent != NULL; parent = parent->get_parent())
			{
				if (this == parent)
				{
					result = focused;
					break;
				}
			}
		}
		if (result != NULL)
		{
			break;
		}
	}
	return result;
}

c_screen_widget *c_user_interface_widget::get_parent_screen(void)
{
	c_user_interface_widget *parent;
	for (parent = get_parent(); parent != NULL && parent->get_parent() != NULL; parent = parent->get_parent())
	{
	}

	if (parent != NULL)
	{
		match_vassert(THIS_FILE, 1482, parent->get_type()==_widget_type_screen, "top-most parent widget must always be a screen widget");
	}
	else if (get_type() == _widget_type_screen)
	{
		parent = this;
	}

	return static_cast<c_screen_widget *>(parent);
}

long c_user_interface_widget::get_new_serialization_id(void)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 1501, parent_screen != NULL);
	return parent_screen->get_next_serialization_id();
}

bool c_user_interface_widget::widget_has_other_interface_overlayed(void)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 1513, parent_screen!=NULL);
	e_window_index window = parent_screen->get_render_window();
	bool result;

	switch (parent_screen->get_channel())
	{
	case _user_interface_channel_hardware_error:
		result = false;
		break;
	case _user_interface_channel_game_error:
		result = user_interface_active_on_channel_in_window(_user_interface_channel_hardware_error, window);
		break;
	case _user_interface_channel_gameshell_dialog:
		result =
			user_interface_active_on_channel_in_window(_user_interface_channel_game_error, window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_hardware_error, _console_window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, _console_window);
		break;
	case _user_interface_channel_gameshell_screen:
	case _user_interface_channel_gameshell_background:
		result =
			user_interface_active_on_channel_in_window(_user_interface_channel_game_error, window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_hardware_error, _console_window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, _console_window);
		break;
	case _user_interface_channel_virtual_keyboard:
		result =
			user_interface_active_on_channel_in_window(_user_interface_channel_game_error, window) ||
			user_interface_active_on_channel_in_window(_user_interface_channel_hardware_error, _console_window);
		break;
	default:
		result = false;
		break;
	}

	return result;
}

real c_user_interface_widget::get_render_alpha(void)
{
	real alpha = get_current_animated_alpha();
	return alpha;
}

void c_user_interface_widget::update_player_widgets(c_player_widget_representation const *representations, long player_count)
{
	match_assert(THIS_FILE, 1584, representations || player_count==0);

	for (long i = 0; i < player_count; i++)
	{
		c_player_widget *player_widget = try_and_get_nth_player_widget(i);
		if (player_widget != NULL)
		{
			player_widget->set_player_information_direct(&representations[i]);
			player_widget->set_visible(true);
		}
	}

	for (long i = player_count; i < k_maximum_player_widgets_per_screen; i++)
	{
		set_nth_widget_of_type_visible(_widget_type_player, static_cast<short>(i), false);
	}
}
