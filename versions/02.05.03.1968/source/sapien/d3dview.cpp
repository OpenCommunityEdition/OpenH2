/* ---------- headers */

#include "sapien/stdafx.h"
#include "cseries/profile.h"
#include "camera/editor_flying_camera.h"
#include "editor/editor_stubs.h"
#include "input/input_windows.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_visibility.h"
#include "sapien/animation_recorder_tool.h"
#include "sapien/blam_cpp_to_c_thunks.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/d3dview.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_names.h"
#include "sapien/editor_update.h"
#include "sapien/editor_windows.h"
#include "sapien/fire_point_picker.h"
#include "sapien/generic_blackboard.inl"
#include "sapien/item_transactions.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/selection_user_interface.h"
#include "sapien/visual_node_info.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- macros */

/* fills in what every message has: the state of the editor and where the mouse is */
#define INITIALIZE_GAME_VIEW_MESSAGE(message) \
	{ \
		(message).field_extractor = global_editor_facade->get_field_extractor(); \
		(message).view = this; \
		(message).window = m_hWnd; \
		{ \
			CPoint mouse_pos(GetMessagePos()); \
			ScreenToClient(&mouse_pos); \
			set_point2d(&(message).mouse_position, (short)mouse_pos.x, (short)mouse_pos.y); \
		} \
		{ \
			CRect rect; \
			GetClientRect(&rect); \
			(message).view_bounds.x0 = 0; \
			(message).view_bounds.y0 = 0; \
			(message).view_bounds.x1 = (short)rect.Width(); \
			(message).view_bounds.y1 = (short)rect.Height(); \
		} \
		(message).selection = global_editor_facade->get_current_selection(); \
		(message).focus_index = global_editor_facade->get_current_focus_index(); \
		inverse_transform_screen_point((message).mouse_position, &(message).ray_origin, &(message).ray_vector); \
	}

/* ---------- globals */

game_view_interface *global_game_view;
CMdid3dView *game_view;

/* ---------- code */

bool editor_should_render_object(long object_index)
{
	scenario_block_field_extractor *extractor = dynamic_cast<scenario_block_field_extractor *>(global_editor_facade->get_field_extractor());
	bool selected = false;
	long item_index = extractor ? extractor->index_from_object_index(object_index) : NONE;
	bit_vector const &selection = global_editor_facade->get_current_selection();

	if (item_index != NONE && PIN(item_index, 0, selection.size() - 1) == item_index && selection.get_flag(item_index))
	{
		selected = true;
	}

	if (!marker_config.dont_draw_objects)
	{
		if (marker_config.only_draw_selected_objects)
		{
			return selected;
		}

		return true;
	}

	return marker_config.only_draw_selected_objects ? selected : false;
}

CMdid3dView::CMdid3dView() :
	m_user_interface(NULL),
	m_message_board(new game_view_message_board)
{
}

CMdid3dView::~CMdid3dView()
{
	delete m_message_board;
}

inline LRESULT CMdid3dView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	editor_update_register_function(cinema_tool_update);
	m_visual_info = NULL;
	m_user_interface = NULL;
	global_game_view = this;
	game_view = this;

	return 0;
}

LRESULT CMdid3dView::OnLButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_left_button_down(pt);
	}

	return 0;
}

LRESULT CMdid3dView::OnLButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_left_button_up(pt);
	}

	return 0;
}

LRESULT CMdid3dView::OnRButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_right_button_down(pt);
	}

	return 0;
}

LRESULT CMdid3dView::OnRButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_right_button_up(pt);
	}

	return 0;
}

LRESULT CMdid3dView::OnLButtonDblClk(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (!editor_get_command_active_state(4))
	{
		real_point3d pos;

		if (editor_get_cursor_world_point_from_lparam(lParam, &pos))
		{
			editor_camera_move_to_point(&pos);
		}
	}

	bHandled = FALSE;

	return 0;
}

LRESULT CMdid3dView::OnKeyDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	switch (wParam)
	{
	case 'C':
		editor_camera_set_scripted(!editor_camera_get_scripted());
		break;

	case 'M':
		/* the low bits are the repeat count */
		if ((lParam & 0xF) == 1)
		{
			render_marker_info = !render_marker_info;
		}
		break;
	}

	if (m_user_interface)
	{
		m_user_interface->on_key_down(wParam);
		bHandled = TRUE;
	}

	return 0;
}

void CMdid3dView::initialize_for_new_map()
{
}

void CMdid3dView::dispose_from_old_map()
{
}

void CMdid3dView::update(bit_vector const &selected_items)
{
	if (m_user_interface)
	{
		m_user_interface->update(selected_items);
	}
}

void CMdid3dView::reset(editor_view_undo_collection const *undo_collection)
{
	if (m_user_interface)
	{
		m_user_interface->reset();
	}
}

void CMdid3dView::add_undo_state(editor_view_undo_collection *undo_collection, bool redo)
{
}

void CMdid3dView::on_new_item(new_item_transaction const &transaction)
{
	if (m_user_interface)
	{
		m_user_interface->on_new_item(transaction);
	}
}

void CMdid3dView::on_delete_selected_items(delete_item_transaction const &transaction)
{
	if (m_user_interface)
	{
		m_user_interface->on_delete_selected_items(transaction);
	}
}

void CMdid3dView::inverse_transform_screen_point(point2d const &screen_point, real_point3d *world_pos, real_vector3d *world_ray)
{
	real_point2d new_pt;

	set_real_point2d(&new_pt, screen_point.x, screen_point.y);
	editor_get_inverse_transform_point(&new_pt, world_pos, world_ray);
}

void CMdid3dView::select_item(long item_index, bool ignore_modifier_keys)
{
	global_game_view_facade->set_selection(item_index, ignore_modifier_keys);
}

long CMdid3dView::add_item()
{
	return global_editor_facade->add_item(false);
}

void CMdid3dView::update(bool update_views)
{
	if (update_views)
	{
		global_editor_facade->update_views(NULL, NULL, NULL);
	}
	else
	{
		global_editor_facade->update_data_only(NULL, NULL, NULL);
	}
}

void CMdid3dView::get_camera_position(real_point3d *position)
{
	*position = editor_render_camera.position;
}

bool CMdid3dView::collide_vector(real_point3d const &point, real_vector3d const &vector, collision_result *collision)
{
	return editor_collision_test_vector(&point, &vector, 0, collision);
}

bool CMdid3dView::ray_hits_structure(real_point3d const &point, real_vector3d const &vector, real_point3d *hit_point)
{
	collision_result result;
	bool hit = collision_test_vector(
		FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit),
		&point,
		&vector,
		NONE,
		&result) == true;

	if (hit && hit_point)
	{
		*hit_point = result.point;
	}

	return hit;
}

bool CMdid3dView::sphere_visible(real_point3d const &center, real radius)
{
	return render_sphere_visible(&center, radius) != 0;
}

long CMdid3dView::cluster_index_from_point(real_point3d const &point)
{
	if (global_structure_bsp_index_get() != NONE)
	{
		return scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&point));
	}

	return NONE;
}

bool CMdid3dView::cluster_visible(long cluster_index)
{
	unsigned long const *cluster_pvs = NULL;

	if (global_structure_bsp_index_get() != NONE && cluster_index != NONE)
	{
		cluster_pvs = structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)cluster_index);
	}

	return cluster_pvs ? BIT_VECTOR_TEST_FLAG(cluster_pvs, cluster_index) : true;
}

LRESULT CMdid3dView::OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	profile_function_enter(editor_d3dview_mouse_handler);

	real_point3d pos;
	HWND status_bar;

	editor_get_cursor_world_point_from_lparam(lParam, &pos);
	status_bar = editor_get_main_status_bar();

	if (status_bar)
	{
		sprintf(temporary, "Pointer - X : %.2f  Y : %.2f  Z : %.2f", pos.x, pos.y, pos.z);
		SendMessage(status_bar, SB_SETTEXT, 0, (LPARAM)temporary);
	}

	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_mouse_move(pt);
	}

	profile_function_exit(editor_d3dview_mouse_handler);

	return 0;
}

void CMdid3dView::on_active_type_changed()
{
	game_view_message_descriptor desc;

	m_user_interface = global_game_view_facade->get_user_interface();

	if (m_user_interface)
	{
		m_user_interface->reset();
	}

	m_visual_info = global_game_view_facade->get_visual_info();

	if (m_visual_info)
	{
		m_visual_info->reset();
	}

	desc.field_extractor = global_editor_facade->get_field_extractor();
	m_message_board->set_descriptor(desc);
}

bool CMdid3dView::world_position_to_screen_point(real_point3d const &position, real_point2d *screen_point)
{
	RECT rect;
	real_point2d screen_size;

	GetClientRect(&rect);
	set_real_point2d(&screen_size, (real)rect.right, (real)rect.bottom);

	return render_transform_point(&screen_size, &position, screen_point);
}

BOOL CMdid3dView::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	BOOL bHandled = TRUE;

	if (dwMsgMapID != 0)
	{
		return FALSE;
	}

	MESSAGE_HANDLER(WM_CREATE, OnCreate)

	BOOL message_posted = FALSE;
	BOOL result;

	if (global_structure_bsp_index_get() != NONE)
	{
		if (!editor_has_focus())
		{
			switch (uMsg)
			{
			case WM_KEYDOWN:
			case WM_CHAR:
			case WM_SYSKEYDOWN:
			case WM_SYSCHAR:
				input_add_key(uMsg, wParam, lParam);
				return TRUE;
			}
		}

		{
			game_view_message msg;

			msg.type = NONE;

			switch (uMsg)
			{
			case WM_LBUTTONDOWN:
				SetCapture();
				msg.type = _game_view_message_left_button_down;
				break;

			case WM_LBUTTONUP:
				ReleaseCapture();
				msg.type = _game_view_message_left_button_up;
				break;

			case WM_RBUTTONDOWN:
				SetCapture();
				msg.type = _game_view_message_right_button_down;
				break;

			case WM_RBUTTONUP:
				ReleaseCapture();
				msg.type = _game_view_message_right_button_up;
				break;

			case WM_MOUSEMOVE:
				msg.type = _game_view_message_mouse_move;
				break;

			case WM_MOUSEWHEEL:
				msg.type = _game_view_message_mouse_wheel;
				msg.wheel_delta = (short)HIWORD(wParam) / WHEEL_DELTA;
				break;

			case WM_KEYDOWN:
				msg.type = _game_view_message_key_down;
				msg.key = wParam;
				break;
			}

			if (msg.type != NONE)
			{
				if (msg.type != _game_view_message_mouse_move)
				{
					SetFocus();
				}

				INITIALIZE_GAME_VIEW_MESSAGE(msg);
				m_message_board->post_message(msg);
				message_posted = TRUE;
			}
		}

		MESSAGE_HANDLER(WM_COMMAND, OnCommand)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnRButtonDown)
		MESSAGE_HANDLER(WM_RBUTTONUP, OnRButtonUp)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDblClk)
		MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)

		if (m_user_interface)
		{
			m_user_interface->on_wnd_msg(uMsg, wParam, lParam);
		}
	}

	if (!message_posted)
	{
		result = FALSE;
	}
	else
	{
		result = TRUE;
	}

	return result;
}

void CMdid3dView::on_set_selection(select_item_transaction const &transaction)
{
	if (m_user_interface)
	{
		static long selection_count = 0;

		selection_count++;
		m_user_interface->on_set_selection(transaction);
	}

	game_view_message msg;

	msg.type = _game_view_message_set_selection;
	INITIALIZE_GAME_VIEW_MESSAGE(msg);
	m_message_board->post_message(msg);
}

void CMdid3dView::on_activate_selection(select_item_transaction const &transaction)
{
	if (m_user_interface)
	{
		m_user_interface->on_activate_selection(transaction);
	}

	game_view_message msg;

	msg.type = _game_view_message_activate_selection;
	INITIALIZE_GAME_VIEW_MESSAGE(msg);
	m_message_board->post_message(msg);
}

void CMdid3dView::select_multiple_items(bit_vector const &items, bool finished, bool replace_selection)
{
	global_game_view_facade->set_multi_selection(items, finished, replace_selection);

	if (!finished)
	{
		select_item_transaction transaction;

		transaction.current_selected_items = items;
		transaction.focus_index = global_editor_facade->get_current_focus_index();
		on_set_selection(transaction);
	}
}

void CMdid3dView::render()
{
	if (m_visual_info)
	{
		m_visual_info->render();
	}

	if (m_user_interface)
	{
		m_user_interface->render();
	}

	game_view_message msg;

	msg.type = _game_view_message_render;
	INITIALIZE_GAME_VIEW_MESSAGE(msg);
	m_message_board->post_message(msg);
}

void editor_render(void)
{
	editor_render_camera = ::render.camera;
	editor_render_projection = ::render.projection;

	if (game_view)
	{
		game_view->render();
	}

	editor_names_render();
}
