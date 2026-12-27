/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget.cpp"

/* ---------- code */

c_user_interface_widget::c_user_interface_widget(e_widget_type type, short controller_mask) :
	m_type(type),
	m_render_window(_console_window),
	m_controller_mask(controller_mask),
	m_serialization_id(NONE),
	m_parent(NULL),
	m_children(NULL),
	m_next(NULL),
	m_previous(NULL),
	m_animation_index(NONE),
	m_allocated(false),
	m_enabled(true),
	m_visible(true)
{
	csmemset(&m_bounds, 0, sizeof(m_bounds));
	m_tint_color.blue = 1.0f;
	m_tint_color.green = 1.0f;
	m_tint_color.red = 1.0f;

	s_widget_animation default_animation;
	csmemset(&default_animation, 0, sizeof(default_animation));
	default_animation.direction = 1;
	default_animation.loop_mode = _widget_animation_loop_mode_none;
	set_current_animation(&default_animation);
}

c_user_interface_widget::~c_user_interface_widget(void)
{
	if (get_previous() != NULL)
	{
		get_previous()->m_next = get_next();
	}
	if (get_next() != NULL)
	{
		get_next()->m_previous = get_previous();
	}
	if (get_parent() != NULL && get_parent()->get_children() == this)
	{
		get_parent()->m_children = get_next();
	}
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

bool c_user_interface_widget::can_handle_events(void)
{
	bool result;
	switch (get_type())
	{
	case _widget_type_screen:
	case _widget_type_list:
	case _widget_type_table_view:
	case _widget_type_list_item:
	case _widget_type_table_view_list_row:
	case _widget_type_table_view_list_cell:
	case _widget_type_button:
	case _widget_type_group:
		result = true;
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

bool c_user_interface_widget::widget_animation_delay_in_effect(void)
{
	return (unsigned long)m_current_animation.delayed_start_time > user_interface_milliseconds();
}

void c_user_interface_widget::render(rectangle2d const *window_bounds)
{
}

void c_user_interface_widget::animate(unsigned long current_time)
{
	bool finished_closing = false;
	bool finished_opening = false;

	if (m_current_animation.number_of_keyframes > 0 &&
		m_current_animation.period_milliseconds > 0 &&
		!widget_animation_delay_in_effect())
	{
		match_assert(THIS_FILE, 163, m_current_animation.number_of_keyframes>1);

		unsigned long now = current_time;
		long period = m_current_animation.period_milliseconds / (m_current_animation.number_of_keyframes - 1);
		unsigned long end_time = m_current_animation.delayed_start_time + period;
		long dt = now - m_current_animation.delayed_start_time;

		while (now >= end_time)
		{
			short next_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
			if (next_keyframe_index < 0)
			{
				match_assert(THIS_FILE, 178, SGN(m_current_animation.direction)==-1);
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
						match_unreachable(THIS_FILE, 207);
						break;
					}
				}
			}
			else if (next_keyframe_index == m_current_animation.number_of_keyframes)
			{
				match_assert(THIS_FILE, 214, SGN(m_current_animation.direction)==+1);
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
						match_unreachable(THIS_FILE, 244);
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
				match_assert(THIS_FILE, 274, SGN(m_current_animation.direction)==-1);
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
					match_assert(THIS_FILE, 294, dest_keyframe_index>=0);
					break;
				default:
					match_unreachable(THIS_FILE, 296);
					break;
				}
			}
			else if (dest_keyframe_index == m_current_animation.number_of_keyframes)
			{
				match_assert(THIS_FILE, 301, SGN(m_current_animation.direction)==+1);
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
					match_assert(THIS_FILE, 317, dest_keyframe_index<m_current_animation.number_of_keyframes);
					break;
				case _widget_animation_loop_mode_bounce:
					m_current_animation.direction = -m_current_animation.direction;
					dest_keyframe_index = m_current_animation.current_keyframe_index + m_current_animation.direction;
					match_assert(THIS_FILE, 323, dest_keyframe_index<m_current_animation.number_of_keyframes);
					break;
				default:
					match_unreachable(THIS_FILE, 325);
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
			match_assert(THIS_FILE, 345, 0.f<=m_current_animation.current_alpha && m_current_animation.current_alpha<=1.f);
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
		match_assert(THIS_FILE, 360, get_type()==_widget_type_screen);
		user_interface_dispose_screen(static_cast<c_screen_widget *>(this));
	}
	else if (finished_opening)
	{
		match_assert(THIS_FILE, 365, get_type()==_widget_type_screen);
		set_current_animation_from_tag_recursive(_widget_animation_state_idle);
	}
}

void c_user_interface_widget::get_animation(short animation_index, e_widget_animation_state state, s_widget_animation *animation)
{
	s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
	c_screen_widget *parent_screen = (get_type() == _widget_type_screen) ? (c_screen_widget *)this : get_parent_screen();
	match_assert(THIS_FILE, 383, animation!=NULL);
	match_assert(THIS_FILE, 384, parent_screen!=NULL);
	bool gameshell_background = parent_screen->get_id() == _screen_gameshell_background_pane;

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
		match_unreachable(THIS_FILE, 412);
		break;
	}

	animation->loop_mode = _widget_animation_loop_mode_none;
	animation->delayed_start_time = 0;
	animation->period_milliseconds = 0;
	animation->current_position.z = 0.0f;
	animation->current_position.y = 0.0f;
	animation->current_position.x = 0.0f;
	animation->current_alpha = 1.0f;

	if (gameshell_background)
	{
		short number_of_keyframes;
		long period;
		short direction;
		s_animation_keyframe_reference *keyframes = user_interface_globals_get_gameshell_background_animation(
			animation_index,
			&period,
			&direction,
			&number_of_keyframes);
		animation->direction = SGN(direction) < 0 ? -1 : 1;
		animation->delayed_start_time = user_interface_milliseconds();
		animation->period_milliseconds = period;
		animation->number_of_keyframes = number_of_keyframes;
		animation->keyframes = keyframes;
		animation->current_keyframe_index = animation->direction >= 0 ? 0 : (animation->number_of_keyframes - 1);
	}
	else if (get_type() == _widget_type_list_item && state == _widget_animation_state_idle)
	{
		match_assert(THIS_FILE, 447, get_parent()!=NULL);
		match_assert(THIS_FILE, 448, get_parent()->get_type()==_widget_type_list);
		c_list_widget *list_widget = static_cast<c_list_widget *>(get_parent());
		s_single_animation_reference *reference = list_widget->get_list_item_animation(
			has_focus() ? _list_item_animation_received_focus : _list_item_animation_unfocused);
		match_assert(THIS_FILE, 454, reference!=NULL);
		animation->keyframes = static_cast<s_animation_keyframe_reference *>(reference->keyframes.address);
		animation->number_of_keyframes = static_cast<short>(reference->keyframes.count);
		animation->period_milliseconds = reference->period_milliseconds;
	}
	else if (animation_index >= 0 && animation_index < ui_globals->screen_animations.count)
	{
		s_widget_animation_definition *definition = static_cast<s_widget_animation_definition *>(ui_globals->screen_animations.address) + animation_index;
		switch (state)
		{
		case _widget_animation_state_intro_going_forward:
			animation->keyframes = static_cast<s_animation_keyframe_reference *>(definition->intro_keyframes.address);
			animation->number_of_keyframes = static_cast<short>(definition->intro_keyframes.count);
			animation->direction = 1;
			animation->period_milliseconds = definition->intro_period_milliseconds;
			break;
		case _widget_animation_state_intro_going_backward:
			animation->keyframes = static_cast<s_animation_keyframe_reference *>(definition->outro_keyframes.address);
			animation->number_of_keyframes = static_cast<short>(definition->outro_keyframes.count);
			animation->current_keyframe_index = animation->number_of_keyframes > 0 ? (animation->number_of_keyframes - 1) : 0;
			animation->direction = -1;
			animation->period_milliseconds = definition->outro_period_milliseconds;
			break;
		case _widget_animation_state_outro_going_backward:
			animation->keyframes = static_cast<s_animation_keyframe_reference *>(definition->intro_keyframes.address);
			animation->number_of_keyframes = static_cast<short>(definition->intro_keyframes.count);
			animation->current_keyframe_index = animation->number_of_keyframes > 0 ? (animation->number_of_keyframes - 1) : 0;
			animation->direction = -1;
			animation->period_milliseconds = definition->intro_period_milliseconds;
			break;
		case _widget_animation_state_outro_going_forward:
			animation->keyframes = static_cast<s_animation_keyframe_reference *>(definition->outro_keyframes.address);
			animation->number_of_keyframes = static_cast<short>(definition->outro_keyframes.count);
			animation->direction = 1;
			animation->period_milliseconds = definition->outro_period_milliseconds;
			break;
		case _widget_animation_state_idle:
			animation->keyframes = static_cast<s_animation_keyframe_reference *>(definition->idle_keyframes.address);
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
			break;
		}
	}
}

void c_user_interface_widget::set_current_animation(s_widget_animation const *animation)
{
	match_assert(THIS_FILE, 560, animation!=NULL);
	m_current_animation.keyframes = animation->keyframes;
	m_current_animation.number_of_keyframes = animation->number_of_keyframes;
	m_current_animation.current_keyframe_index = animation->current_keyframe_index;
	m_current_animation.direction = SGN(animation->direction) < 0 ? -1 : 1;
	m_current_animation.flags = animation->flags;
	m_current_animation.delay_milliseconds = animation->delay_milliseconds;
	m_current_animation.loop_mode = animation->loop_mode;
	m_current_animation.delayed_start_time = user_interface_milliseconds() + animation->delay_milliseconds;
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
	if (get_type() == _widget_type_list_item && state == _widget_animation_state_idle)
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

void c_user_interface_widget::set_bounds(rectangle2d *new_bounds)
{
	match_assert(THIS_FILE, 626, new_bounds!=NULL);
	m_bounds = *new_bounds;
}

void c_user_interface_widget::set_string(wchar_t *string)
{
	get_text()->set_string(string);
}

real c_user_interface_widget::get_rendered_depth(void)
{
	real_point3d position;
	get_current_animated_position(&position);
	return position.z;
}

rectangle2d *c_user_interface_widget::get_unprojected_bounds(rectangle2d *unprojected_bounds)
{
	match_assert(THIS_FILE, 654, unprojected_bounds!=NULL);
	*unprojected_bounds = m_bounds;
	real_point3d offset;
	get_current_animated_position(&offset);
	offset_rectangle2d(unprojected_bounds, static_cast<short>(offset.x), static_cast<short>(offset.y));
	return unprojected_bounds;
}

rectangle2d *c_user_interface_widget::get_projected_bounds(rectangle2d const *window_bounds, rectangle2d *projected_bounds)
{
	match_assert(THIS_FILE, 670, window_bounds!=NULL);
	match_assert(THIS_FILE, 671, projected_bounds!=NULL);
	projected_bounds->x0 = m_bounds.x0;
	projected_bounds->y0 = m_bounds.y0;
	projected_bounds->x1 = m_bounds.x1;
	projected_bounds->y1 = m_bounds.y1;
	real_point3d offset;
	get_current_animated_position(&offset);
	offset_rectangle2d(projected_bounds, static_cast<short>(offset.x), static_cast<short>(offset.y));
	user_interface_transform_rectangle2d(projected_bounds, offset.z, window_bounds);
	return projected_bounds;
}

real_rectangle2d *c_user_interface_widget::get_real_projected_bounds(rectangle2d const *window_bounds, real_rectangle2d *projected_bounds)
{
	match_assert(THIS_FILE, 691, window_bounds!=NULL);
	match_assert(THIS_FILE, 692, projected_bounds!=NULL);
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
	match_assert(THIS_FILE, 711, child != NULL);
	match_assert(THIS_FILE, 712, child->get_previous() == NULL);
	match_assert(THIS_FILE, 713, child->get_next() == NULL);

#ifdef DEBUG
	e_widget_type parent_type = get_type();
	e_widget_type child_type = child->get_type();
	switch (child_type)
	{
	case _widget_type_screen:
		match_assert(THIS_FILE, 725, parent_type==_widget_type_tab_view);
		break;
	case _widget_type_list:
		match_assert(THIS_FILE, 731, parent_type==_widget_type_screen);
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			match_assert(THIS_FILE, 735, child->get_type() != _widget_type_list);
		}
		break;
	case _widget_type_table_view:
		match_assert(THIS_FILE, 740, parent_type==_widget_type_screen);
		break;
	case _widget_type_table_view_list_cell:
		match_assert(THIS_FILE, 744, parent_type==_widget_type_table_view_list_row);
		break;
	case _widget_type_table_view_list_row:
		match_assert(THIS_FILE, 748, parent_type==_widget_type_table_view);
		break;
	case _widget_type_list_item:
		match_assert(THIS_FILE, 752, parent_type==_widget_type_list);
		break;
	case _widget_type_button:
	case _widget_type_tab_view:
		match_assert(THIS_FILE, 757, parent_type==_widget_type_screen);
		break;
	case _widget_type_text:
	case _widget_type_bitmap:
		match_assert(THIS_FILE, 764, parent_type==_widget_type_screen || parent_type==_widget_type_list_item);
		break;
	case _widget_type_model:
	case _widget_type_callout:
	case _widget_type_shape:
		match_assert(THIS_FILE, 770, parent_type==_widget_type_screen);
		break;
	default:
		match_unreachable(THIS_FILE, 772);
		break;
	}
#endif

	if (child->get_parent() != NULL)
	{
		match_warn(THIS_FILE, 778, "child widget already had a parent");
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
	match_assert(THIS_FILE, 822, child->get_parent() == this);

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

	match_assert(THIS_FILE, 836, test);
}

void c_user_interface_widget::transfer_focus_to_child(c_user_interface_widget *child)
{
	if (child != NULL)
	{
		match_assert(THIS_FILE, 846, child->can_handle_events());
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
	match_assert(THIS_FILE, 867, can_handle_events());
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
	match_assert(THIS_FILE, 889, can_handle_events());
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
	match_assert(THIS_FILE, 912, event);
	match_assert(THIS_FILE, 913, has_focus());
	match_assert(THIS_FILE, 914, can_handle_events());

	if (get_parent() != NULL)
	{
		handled = get_parent()->handle_event(event);
	}

	return handled;
}

bool c_user_interface_widget::can_determine_channel(void)
{
	c_screen_widget *parent_screen = (get_type() == _widget_type_screen) ? (c_screen_widget *)this : get_parent_screen();
	return parent_screen != NULL;
}

e_user_interface_channel c_user_interface_widget::get_channel(void)
{
	match_assert(THIS_FILE, 938, can_determine_channel());
	c_screen_widget *parent_screen = (get_type() == _widget_type_screen) ? (c_screen_widget *)this : get_parent_screen();
	return parent_screen->get_channel();
}

void c_user_interface_widget::set_focus(bool focus)
{
	c_user_interface_widget *old_focused = NULL;

	if (focus)
	{
		match_assert(THIS_FILE, 955, can_handle_events());
		old_focused = user_interface_globals_get_focused_widget(get_channel(), get_render_window());
		user_interface_globals_set_focused_widget(get_channel(), get_render_window(), this);
		received_focus();
	}
	else if (has_focus())
	{
		old_focused = user_interface_globals_get_focused_widget(get_channel(), get_render_window());
		c_user_interface_widget *parent = get_parent();
		if (parent != NULL)
		{
			match_assert(THIS_FILE, 971, parent->can_handle_events());
			user_interface_globals_set_focused_widget(get_channel(), get_render_window(), parent);
		}
		else
		{
			user_interface_globals_set_focused_widget(get_channel(), get_render_window(), NULL);
		}
	}

	while (old_focused != NULL)
	{
		if (!old_focused->has_focus())
		{
			old_focused->lost_focus();
			old_focused = old_focused->get_parent();
		}
		else
		{
			break;
		}
	}
}

bool c_user_interface_widget::has_focus(void)
{
	bool result = false;
	if (can_determine_channel())
	{
		for (c_user_interface_widget *widget = user_interface_globals_get_focused_widget(get_channel(), get_render_window());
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

void c_user_interface_widget::received_focus(void)
{
}

void c_user_interface_widget::lost_focus(void)
{
}

c_user_interface_widget *c_user_interface_widget::try_and_get_nth_widget_of_type(e_widget_type type, short n, bool recursive)
{
	c_user_interface_widget *result = NULL;
	short count = n;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		if (child->get_type() == type)
		{
			if (count-- == 0)
			{
				result = child;
				break;
			}
		}
	}

	if (result == NULL && recursive)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			result = child->try_and_get_nth_widget_of_type(type, n, recursive);
			if (result != NULL)
			{
				break;
			}
		}
	}

	return result;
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
		c_user_interface_widget *focused = user_interface_globals_get_focused_widget(get_channel(), static_cast<e_window_index>(window));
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

long c_user_interface_widget::get_new_serialization_id(void)
{
	c_screen_widget *parent_screen = (get_type() == _widget_type_screen) ? (c_screen_widget *)this : get_parent_screen();
	match_assert(THIS_FILE, 1146, parent_screen != NULL);
	return parent_screen->get_next_serialization_id();
}

real c_user_interface_widget::get_render_alpha(void)
{
	c_screen_widget *parent_screen = (get_type() == _widget_type_screen) ? (c_screen_widget *)this : get_parent_screen();
	real alpha = get_current_animated_alpha();

	match_assert(THIS_FILE, 1159, 0.f<=alpha && alpha<=1.f);
	match_assert(THIS_FILE, 1161, parent_screen!=NULL);

	if (parent_screen->get_channel() == _gameshell_screen_channel || parent_screen->get_channel() == _gameshell_background_channel)
	{
		if (user_interface_overlayed_elements_present(parent_screen->get_render_window()))
		{
			s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_try_and_get();
			alpha *= ui_globals != NULL ? ui_globals->overlayed_interface_alpha_modifier : 0.25f;
		}
	}

	return alpha;
}
