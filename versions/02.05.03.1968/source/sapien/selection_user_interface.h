#ifndef __SELECTION_USER_INTERFACE_H__
#define __SELECTION_USER_INTERFACE_H__
#pragma once

/* ---------- types */

class bit_vector;
union point2d;
struct new_item_transaction;
struct delete_item_transaction;
struct select_item_transaction;

/* What a tool does in the game view: the view hands it the changes of the selection, the mouse and the keyboard. */
class __declspec(novtable) selection_user_interface
{
public:
	virtual void activate() = 0;
	virtual void deactivate() = 0;
	virtual void render() = 0;
	virtual void update(bit_vector const &items) = 0;
	virtual void reset() = 0;
	virtual void on_new_item(new_item_transaction const &transaction) = 0;
	virtual void on_delete_selected_items(delete_item_transaction const &transaction) = 0;
	virtual void on_set_selection(select_item_transaction const &transaction) = 0;
	virtual void on_activate_selection(select_item_transaction const &transaction) = 0;
	virtual void on_kill_focus() = 0;
	virtual void on_left_button_down(point2d const &point) = 0;
	virtual void on_left_button_up(point2d const &point) = 0;
	virtual void on_right_button_down(point2d const &point) = 0;
	virtual void on_right_button_up(point2d const &point) = 0;
	virtual void on_mouse_move(point2d const &point) = 0;
	virtual void on_key_down(int key) = 0;
	virtual bool on_wnd_msg(unsigned int message, unsigned int wparam, long lparam);

	virtual bool pretranslate_message(tagMSG *message, HWND window)
	{
		return false;
	}
};

#endif // __SELECTION_USER_INTERFACE_H__
