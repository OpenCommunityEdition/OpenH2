/* ---------- headers */

#include "stdafx.h"
#include "sapien/create_tool_implementation.h"

#include "architect/h2alang/h2alang.h"
#include "camera/editor_flying_camera.h"
#include "main/console.h"
#include "math/real_math.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_move.h"
#include "sapien/create_tool_tasks.h"
#include "sapien/editor_facade.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/item_transactions.h"
#include "sapien/resource.h"
#include "sapien/visible_object_collection.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\create_tool_implementation.cpp"

/* ---------- types */

/* Asks how far, and in which direction, to look for the ground below or above the selected objects. */
class c_object_reset_z_dialog : public CDialogImpl<c_object_reset_z_dialog>, public CWinDataExchange<c_object_reset_z_dialog>
{
public:
	enum { IDD = IDD_RESET_OBJECT_Z };

	BEGIN_MSG_MAP(c_object_reset_z_dialog)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	match_end_msg_map(THIS_FILE, 299)

	BEGIN_DDX_MAP(c_object_reset_z_dialog)
		DDX_FLOAT(IDC_RESET_OBJECT_Z_RANGE, x_z_range)
		if (bSaveAndValidate)
		{
			x_direction = m_direction.GetCurSel();
		}
		else
		{
			m_direction.SetCurSel(x_direction);
		}
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow();
		m_direction = GetDlgItem(IDC_RESET_OBJECT_Z_DIRECTION);
		m_direction.InsertString(_reset_object_z_both, c_string_resource(267).c_str());
		m_direction.InsertString(_reset_object_z_up, c_string_resource(2141).c_str());
		m_direction.InsertString(_reset_object_z_down, c_string_resource(2143).c_str());
		DoDataExchange(DDX_LOAD);

		return TRUE;
	}

	LRESULT OnOK(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (DoDataExchange(DDX_SAVE))
		{
			EndDialog(wID);
		}

		return 0;
	}

	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}

	static real x_z_range;
	static int x_direction;

private:
	CComboBox m_direction;
};

/* ---------- globals */

real c_object_reset_z_dialog::x_z_range = 4000.0f;
int c_object_reset_z_dialog::x_direction = _reset_object_z_both;

bool copied_transform_valid = false;
real_point3d copied_position;
game_object_orientation copied_orientation;

/* ---------- code */

bool selection_user_interface::on_wnd_msg(unsigned int message, unsigned int wparam, long lparam)
{
	return false;
}

create_tool_implementation::create_tool_implementation()
{
	object_collection = NULL;
	default_task = new no_selection_task;
}

create_tool_implementation::~create_tool_implementation()
{
	delete default_task;
	default_task = NULL;
}

void create_tool_implementation::activate()
{
	focus_index = NONE;
	selection_type = NONE;
	reset();
	create_tool_initialize();
}

void create_tool_implementation::deactivate()
{
	create_tool_dispose();
	object_collection = NULL;
}

void create_tool_implementation::render()
{
	if (object_collection)
	{
		if (current_task)
		{
			if (object_collection->suppress_modifier_keys_for_selection())
			{
				unsigned long new_modifier_keys = editor_get_modifier_keys();

				if (modifier_keys != new_modifier_keys)
				{
					current_task->on_mouse_move(this, mouse_position);
				}

				modifier_keys = new_modifier_keys;
			}

			current_task->render(this);
		}

		object_collection->render(selected_items, focus_index, hilight_index, selection_type);
		render_structure_markers();
	}
}

void create_tool_implementation::update(bit_vector const &items)
{
	selected_items = items;
	object_collection->get_invalid_items(selected_items, &invalid_items);
	global_editor_facade->invalidate_items(invalid_items);
}

void create_tool_implementation::reset()
{
	if (object_collection)
	{
		field_information_extractor *extractor;

		selected_items.resize(object_collection->size());
		selected_items.clear();
		object_collection->reset();

		extractor = global_editor_facade->get_field_extractor();

		if (extractor && object_collection->collection_matches_block(extractor->get_tag_block()))
		{
			bit_vector temp_selection;

			temp_selection.resize(selected_items.size());
			temp_selection.set();
			object_collection->get_invalid_items(temp_selection, &invalid_items);
			global_editor_facade->invalidate_items(invalid_items);
		}
	}
	else
	{
		selected_items.resize(0);
	}

	current_task = default_task;
}

void create_tool_implementation::on_new_item(new_item_transaction const &transaction)
{
	selected_items.resize(MAX(transaction.new_index + 1, selected_items.size()));
}

void create_tool_implementation::on_delete_selected_items(delete_item_transaction const &transaction)
{
	selected_items.clear();
	focus_index = NONE;
}

void create_tool_implementation::on_set_selection(select_item_transaction const &transaction)
{
	selected_items = transaction.current_selected_items;

	focus_index = transaction.focus_index != NONE && selected_items[transaction.focus_index] ? transaction.focus_index : NONE;
}

void create_tool_implementation::on_activate_selection(select_item_transaction const &transaction)
{
	if (transaction.focus_index != NONE && object_collection)
	{
		real_point3d position;

		if (object_collection->position_from_index(transaction.focus_index, &position))
		{
			editor_camera_move_to_point(&position);
		}
	}
}

void create_tool_implementation::on_kill_focus()
{
	global_game_view->update(true);
	current_task = default_task;
}

void create_tool_implementation::on_left_button_down(point2d const &point)
{
	if (object_collection)
	{
		interaction_task<create_tool_interface> *previous_task = current_task;

		current_task = current_task ? current_task->on_left_button_down(this, point) : NULL;

		if (!current_task)
		{
			if (previous_task != default_task)
			{
				global_game_view->update(true);
			}
			else if (object_collection)
			{
				bit_vector temp_selection;

				temp_selection.resize(selected_items.size());
				temp_selection.set();
				object_collection->get_invalid_items(temp_selection, &invalid_items);
				global_editor_facade->invalidate_items(invalid_items);
			}

			current_task = default_task;
		}
	}
}

void create_tool_implementation::on_left_button_up(point2d const &point)
{
	if (object_collection)
	{
		interaction_task<create_tool_interface> *previous_task = current_task;

		current_task = current_task ? current_task->on_left_button_up(this, point) : NULL;
		mouse_position = point;

		if (!current_task)
		{
			if (previous_task != default_task)
			{
				global_game_view->update(true);
			}

			current_task = default_task;
		}
	}
}

void create_tool_implementation::on_right_button_down(point2d const &point)
{
	if (object_collection)
	{
		interaction_task<create_tool_interface> *previous_task = current_task;

		current_task = current_task ? current_task->on_right_button_down(this, point) : NULL;
		mouse_position = point;

		if (!current_task)
		{
			if (previous_task != default_task)
			{
				global_game_view->update(true);
			}

			current_task = default_task;
		}
	}
}

void create_tool_implementation::on_right_button_up(point2d const &point)
{
	if (object_collection)
	{
		interaction_task<create_tool_interface> *previous_task = current_task;

		current_task = current_task ? current_task->on_right_button_up(this, point) : NULL;
		mouse_position = point;

		if (!current_task)
		{
			if (previous_task != default_task)
			{
				global_game_view->update(true);
			}

			current_task = default_task;
		}
	}
}

void create_tool_implementation::on_mouse_move(point2d const &point)
{
	if (object_collection)
	{
		interaction_task<create_tool_interface> *previous_task = current_task;

		current_task = current_task ? current_task->on_mouse_move(this, point) : NULL;
		mouse_position = point;

		if (!current_task)
		{
			if (previous_task != default_task)
			{
				global_game_view->update(true);
			}

			current_task = default_task;
		}
	}
}

void create_tool_implementation::on_key_down(int key)
{
	switch (key)
	{
		case VK_DELETE:
			global_game_view->update(true);
			current_task = default_task;
			global_editor_facade->delete_selected_items();
			break;
	}
}

bool create_tool_implementation::on_wnd_msg(unsigned int message, unsigned int wparam, long lparam)
{
	bool handled = false;

	if (object_collection && message == WM_COMMAND)
	{
		switch (LOWORD(wparam))
		{
			case IDC_SNAP_TO_NORMAL:
			{
				if (HIWORD(wparam) == BN_CLICKED)
				{
					object_collection->snap_selected_objects_to_surface_normals(global_editor_facade->get_current_selection());
					editor_set_modified(global_editor_facade->get_active_tag_index(), true);
					global_editor_facade->update_views(NULL, NULL, NULL);
					handled = true;
				}
				break;
			}

			case ID_RESET_OBJECT_Z:
			{
				c_object_reset_z_dialog dlg;

				if (dlg.DoModal() == IDOK)
				{
					bit_vector selection(global_editor_facade->get_current_selection());

					if (selection.first_set_flag() == NONE)
					{
						selection.set();
					}

					object_collection->reset_selected_objects_z(selection, c_object_reset_z_dialog::x_z_range, (e_reset_object_z_direction)c_object_reset_z_dialog::x_direction);
					editor_set_modified(global_editor_facade->get_active_tag_index(), true);
					global_editor_facade->update_views(NULL, NULL, NULL);
				}

				handled = true;
				break;
			}

			case ID_COPY_OBJECT_TRANSFORM:
			{
				bit_vector selection(global_editor_facade->get_current_selection());

				if (selection.set_flag_count() == 1)
				{
					long index = selection.first_set_flag();

					real_point3d temp_copied_position;

					if (object_collection->position_from_index(index, &temp_copied_position))
					{
						copied_position = temp_copied_position;
						copied_transform_valid = true;
						object_collection->orientation_from_index(index, &copied_orientation);
					}

					console_printf("copied object orientation");
				}
				break;
			}

			case ID_APPLY_OBJECT_TRANSFORM:
			{
				if (copied_transform_valid)
				{
					bit_vector selection(global_editor_facade->get_current_selection());
					long index;

					for (index = selection.first_set_flag(); index != NONE; index = selection.next_set_flag(index))
					{
						object_collection->set_item_position(index, copied_position);
						object_collection->set_item_orientation(index, copied_orientation);
						console_printf("applying object orientation to object %d", index);
					}

					if (selection.set_flag_count())
					{
						editor_set_modified(global_editor_facade->get_active_tag_index(), true);
						global_editor_facade->update_views(NULL, NULL, NULL);
					}
				}
				break;
			}
		}
	}

	return handled;
}

long create_tool_implementation::get_focus_index()
{
	return focus_index;
}

long create_tool_implementation::get_selection_type()
{
	return selection_type;
}

void create_tool_implementation::set_selection_type(long new_selection_type)
{
	selection_type = new_selection_type;
}

void create_tool_implementation::set_hilight_index(long index)
{
	hilight_index = index;
}

void create_tool_implementation::set_object_collection(visible_object_collection *collection)
{
	object_collection = collection;
}

bool create_tool_implementation::suppress_modifier_keys_for_selection() const
{
	return object_collection && object_collection->suppress_modifier_keys_for_selection();
}

bool create_tool_implementation::use_object_local_axes() const
{
	return object_collection && object_collection->use_object_local_axes();
}

create_tool_move_task *create_tool_implementation::get_move_task(long move_selection_type)
{
	return object_collection ? object_collection->get_move_task(move_selection_type) : NULL;
}

long create_tool_implementation::index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type)
{
	match_line_base(501);

	match_assert(THIS_FILE, __LINE__Var + 1, selection_type);

	return object_collection ? object_collection->index_from_ray(origin, direction, selection_type, &get_selected_items()) : NONE;
}

long create_tool_implementation::position_item(long index, real_point3d const &origin, real_vector3d const &direction)
{
	return object_collection ? object_collection->position_item(index, origin, direction) : NONE;
}

bool create_tool_implementation::get_item_screen_position(long index, real_point2d *position)
{
	return object_collection ? object_collection->get_item_screen_position(index, position) : FALSE;
}

void create_tool_implementation::move_selected_objects_along_axis(real distance, long axis, real_quaternion const &basis)
{
	if (object_collection)
	{
		object_collection->move_selected_objects_along_axis(distance, axis, basis, selected_items);
	}
}

void create_tool_implementation::move_selected_objects_to_position(real_point3d const &position, real_vector3d const &normal)
{
	if (object_collection && focus_index != NONE)
	{
		object_collection->move_selected_objects_to_position(position, normal, focus_index, selected_items);
	}
}

void create_tool_implementation::rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bool world_axes)
{
	match_line_base(555);

	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);
}
