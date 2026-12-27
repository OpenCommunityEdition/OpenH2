/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/profile.h"
#include "camera/editor_flying_camera.h"
#include "editor/editor_render_stubs.h"
#include "editor/editor_stubs.h"
#include "input/input_windows.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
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
#include "sapien/generic_blackboard.inl"
#include "sapien/item_transactions.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/selection_user_interface.h"
#include "sapien/visual_node_info.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\d3dview.cpp"

/* ---------- macros */

/* fills in what every message has: the state of the editor and where the mouse is */
#define INITIALIZE_GAME_VIEW_MESSAGE_WITHOUT_RAY(message, mouse_state) \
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
			(message).view_bounds.x1 = (short)rect.Width(); \
			(message).view_bounds.y0 = 0; \
			(message).view_bounds.y1 = (short)rect.Height(); \
		} \
		mouse_state; \
		(message).selection = global_editor_facade->get_current_selection(); \
		(message).focus_index = global_editor_facade->get_current_focus_index(); \
	}

#define INITIALIZE_GAME_VIEW_MESSAGE(message, mouse_state) \
	{ \
		INITIALIZE_GAME_VIEW_MESSAGE_WITHOUT_RAY(message, mouse_state) \
		inverse_transform_screen_point((message).mouse_position, &(message).ray_origin, &(message).ray_vector); \
	}

/* Whether the mouse is above the window or belongs to it, and the cursor can be seen. */
#define FIND_MOUSE_IN_VIEW(message) \
	{ \
		CRect rc; \
		CURSORINFO ci = { sizeof(ci) }; \
		GetCursorInfo(&ci); \
		(message).mouse_in_view = (::WindowFromPoint(ci.ptScreenPos) == HWND(*this) || ::GetCapture() == HWND(*this)) && ci.flags; \
	}

/* ---------- prototypes */

static void editor_render_game_view(void);
static void game_view_update(void);

/* ---------- globals */

/* set while the thread runs that loads a map (sapien 0x117b5fc, main.cpp); the name is ours */
extern bool main_map_load_thread_is_running;

static profile_section editor_d3dview_mouse_handler = { "editor_d3dview_mouse_handler", NONE, true };

game_view_interface *global_game_view;
CMdid3dView *game_view;

/* ---------- code */

CMdid3dView::CMdid3dView() :
	m_user_interface(NULL)
{
}

CMdid3dView::~CMdid3dView()
{
	if (m_hWnd)
	{
		DestroyWindow();
	}

	m_hWnd = NULL;

	if (game_view == this)
	{
		game_view = NULL;
	}
}

BOOL CMdid3dView::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	match_line_base(86);
	BOOL bHandled = TRUE;

	switch (dwMsgMapID)
	{
	case 0:
		MESSAGE_HANDLER(WM_CREATE, OnCreate)

		BOOL message_posted;

		message_posted = FALSE;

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
					input_add_key(uMsg, wParam, lParam, 0);
					return TRUE;
				}
			}

			{
				game_view_message msg;

				msg.type = NONE;

				switch (uMsg)
				{
				case WM_LBUTTONDOWN:
					if (::WindowFromPoint(CPoint(GetMessagePos())) == HWND(*this))
					{
						SetCapture();
						msg.type = _game_view_message_left_button_down;
					}
					break;

				case WM_LBUTTONUP:
					if (ReleaseCapture())
					{
						msg.type = _game_view_message_left_button_up;
					}
					break;

				case WM_RBUTTONDOWN:
					if (::WindowFromPoint(CPoint(GetMessagePos())) == HWND(*this))
					{
						SetCapture();
						msg.type = _game_view_message_right_button_down;
					}
					break;

				case WM_RBUTTONUP:
					if (ReleaseCapture())
					{
						msg.type = _game_view_message_right_button_up;
					}
					break;

				case WM_MOUSEMOVE:
					msg.type = _game_view_message_mouse_move;
					break;

				case WM_MOUSEWHEEL:
					msg.type = _game_view_message_mouse_wheel;
					msg.wheel_delta = (short)HIWORD(wParam) / WHEEL_DELTA;
					break;

				case WM_KEYDOWN:
				case WM_SYSKEYDOWN:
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

					INITIALIZE_GAME_VIEW_MESSAGE(msg, FIND_MOUSE_IN_VIEW(msg));
					m_message_board.post_message(msg);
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

			bHandled = TRUE;

			if (m_user_interface)
			{
				m_user_interface->on_wnd_msg(uMsg, wParam, lParam);
			}
		}

		return message_posted || uMsg == WM_CREATE;

	match_end_msg_map(THIS_FILE, __LINE__Var + 135)

void editor_render_debug(void)
{
	editor_render_game_view();
}

void editor_render_scene(long render_mode)
{
}

/* the name is ours */
static void editor_render_game_view(void)
{
	editor_render_camera = ::render.camera;
	editor_render_projection = ::render.projection;
	editor_render_camera.z_far = rasterizer_clip_defaults.z_far;

	if (game_view)
	{
		game_view->render();
	}

	editor_names_render();
}

void editor_render_ui(e_window_index window, rectangle2d const *bounds)
{
}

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

	return !marker_config.dont_draw_objects ?
		(marker_config.only_draw_selected_objects ? selected : true) :
		(marker_config.only_draw_selected_objects ? selected : false);
}

LRESULT CMdid3dView::OnEraseBkgnd(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	LRESULT lResult = 0;

	bHandled = FALSE;

	return lResult;
}

inline LRESULT CMdid3dView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	editor_update_register_function(game_view_update);
	editor_update_register_function(cinema_tool_update);
	m_visual_info = NULL;
	m_user_interface = NULL;
	global_game_view = this;
	game_view = this;

	return 0;
}

static void game_view_update(void)
{
	if (game_view)
	{
		game_view->post_update_message();
	}
}

LRESULT CMdid3dView::OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	return 0;
}

LRESULT CMdid3dView::OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	return 0;
}

LRESULT CMdid3dView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bHandled = FALSE;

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

LRESULT CMdid3dView::OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (main_map_load_thread_is_running)
	{
		return 0;
	}

	profile_enter(editor_d3dview_mouse_handler);

	real_point3d pos;

	editor_get_cursor_world_point_from_lparam(lParam, &pos);

	CStatusBarCtrl status_bar(editor_get_main_status_bar());

	if (status_bar)
	{
		wchar_t buf[256];

		csnzprintf(buf, NUMBEROF(buf), c_string_resource(2140).c_str(), pos.x, pos.y, pos.z);
		status_bar.SetText(0, buf);
	}

	if (m_user_interface)
	{
		point2d pt;

		pt.x = LOWORD(lParam);
		pt.y = HIWORD(lParam);
		m_user_interface->on_mouse_move(pt);
	}

	profile_exit(editor_d3dview_mouse_handler);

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
	m_message_board.clear_descriptor();
}

void CMdid3dView::update(bit_vector const &selected_items)
{
	if (m_user_interface)
	{
		m_user_interface->update(selected_items);
	}
}

void CMdid3dView::reset(editor_view_persist_collection const *undo_collection)
{
	if (m_user_interface)
	{
		m_user_interface->reset();
	}
}

void CMdid3dView::add_undo_state(editor_view_persist_collection *undo_collection, bool redo)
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
	INITIALIZE_GAME_VIEW_MESSAGE(msg, msg.mouse_in_view = true);
	m_message_board.post_message(msg);
}

void CMdid3dView::on_active_type_changed()
{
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

	game_view_message_descriptor desc(global_editor_facade->get_field_extractor());

	m_message_board.set_descriptor(desc);
}

void CMdid3dView::on_activate_selection(select_item_transaction const &transaction)
{
	if (m_user_interface)
	{
		m_user_interface->on_activate_selection(transaction);
	}

	game_view_message msg;

	msg.type = _game_view_message_activate_selection;
	INITIALIZE_GAME_VIEW_MESSAGE_WITHOUT_RAY(msg, (void)0);
	msg.mouse_in_view = msg.focus_index != NONE;
	inverse_transform_screen_point(msg.mouse_position, &msg.ray_origin, &msg.ray_vector);
	m_message_board.post_message(msg);
}

void CMdid3dView::inverse_transform_screen_point(point2d const &screen_point, real_point3d *world_pos, real_vector3d *world_ray)
{
	match_line_base(617);

	match_assert(THIS_FILE, __LINE__Var + 1, world_pos);
	match_assert(THIS_FILE, __LINE__Var + 2, world_ray);

	real_point2d new_pt = { (real)screen_point.x, (real)screen_point.y };

	match_assert(THIS_FILE, __LINE__Var + 5, world_pos);
	match_assert(THIS_FILE, __LINE__Var + 6, world_ray);
	editor_get_inverse_transform_point(&new_pt, world_pos, world_ray);
}

void CMdid3dView::select_item(long item_index, bool ignore_modifier_keys)
{
	global_game_view_facade->set_selection(item_index, ignore_modifier_keys);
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

bool CMdid3dView::world_position_to_screen_point(real_point3d const &position, real_point2d *screen_point)
{
	match_line_base(676);

	match_assert(THIS_FILE, __LINE__Var + 1, screen_point);

	real_point2d screen_size;
	RECT rect;

	GetClientRect(&rect);
	screen_size.x = (real)rect.right;
	screen_size.y = (real)rect.bottom;

	return render_transform_point(&screen_size, &position, screen_point);
}

void CMdid3dView::get_camera_position(real_point3d *pos)
{
	match_line_base(693);

	match_assert(THIS_FILE, __LINE__Var + 1, pos);

	*pos = editor_render_camera.position;
}

bool CMdid3dView::collide_vector(real_point3d const &point, real_vector3d const &vector, unsigned long flags, long ignored_object_index, s_editor_collision_result *collision)
{
	return editor_collision_test_vector(&point, &vector, flags, ignored_object_index, collision);
}

bool CMdid3dView::ray_hits_structure(real_point3d const &point, real_vector3d const &vector, real_point3d *hit_point)
{
	s_editor_collision_result result;
	bool hit = editor_collision_test_vector(&point, &vector, 0, NONE, &result);

	if (hit && hit_point)
	{
		*hit_point = result.point;
	}

	return hit;
}

bool CMdid3dView::sphere_visible(real_point3d const &center, real radius)
{
	bool visible = false;
	real_rectangle2d sphere_screen_rect;

	render_camera_world_sphere_to_screen_extents(&editor_render_camera, &editor_render_projection, &center, radius, &sphere_screen_rect);

	real_rectangle2d rect =
	{
		(real)editor_render_camera.viewport_bounds.x0,
		(real)editor_render_camera.viewport_bounds.x1,
		(real)editor_render_camera.viewport_bounds.y0,
		(real)editor_render_camera.viewport_bounds.y1
	};

	visible = rectangle_intersects_rectangle2d(&sphere_screen_rect, &rect);

	return visible;
}

long CMdid3dView::cluster_index_from_point(real_point3d const &point)
{
	return global_structure_bsp_index_get() != NONE ? scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&point)) : NONE;
}

bool CMdid3dView::cluster_visible(long cluster_index)
{
	match_line_base(759);
	unsigned long *pvs = global_structure_bsp_index_get() != NONE ? (cluster_index == NONE ? NULL : structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)cluster_index)) : NULL;

	return pvs ? BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 7, pvs), cluster_index) : true;
}

bool CMdid3dView::point_visible(real_point3d const &point)
{
	real_point3d camera_pos;
	real_vector3d eye_vector;
	s_editor_collision_result result;

	get_camera_position(&camera_pos);
	vector_from_points3d(&camera_pos, &point, &eye_vector);

	return !global_game_view->collide_vector(camera_pos, eye_vector, FLAG(_editor_collision_ignore_objects_bit) | FLAG(_editor_collision_ignore_collision_planes_bit), NONE, &result);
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
	INITIALIZE_GAME_VIEW_MESSAGE(msg, FIND_MOUSE_IN_VIEW(msg));
	m_message_board.post_message(msg);
}

void CMdid3dView::post_update_message()
{
	game_view_message msg;

	msg.type = _game_view_message_update;
	INITIALIZE_GAME_VIEW_MESSAGE(msg, FIND_MOUSE_IN_VIEW(msg));
	m_message_board.post_message(msg);
}
