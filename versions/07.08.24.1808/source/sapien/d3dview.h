#ifndef __D3DVIEW_H__
#define __D3DVIEW_H__
#pragma once

/* ---------- headers */

#include "sapien/editor_view_interface.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"

/* ---------- types */

class selection_user_interface;
class visual_node_info;

/* The view that shows the game. It passes the mouse, the keyboard and the selection on to the active tool, and to the handlers of its message board. */
class CMdid3dView :
	public editor_view_interface,
	public game_view_interface,
	public CWindowImpl<CMdid3dView>
{
public:
	DECLARE_WND_CLASS(L"halo_game_view")

	CMdid3dView();
	~CMdid3dView();

	virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID = 0);

	/* Nothing calls these four; their names are guesses, the message map does not have them. */
	LRESULT OnEraseBkgnd(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnLButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnLButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnRButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnRButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnLButtonDblClk(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnKeyDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = FALSE;

		return 0;
	}

	BOOL PreTranslateMessage(MSG *pMsg)
	{
		return FALSE;
	}

	void render();
	void post_update_message();

	/* editor_view_interface */
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update(bit_vector const &selected_items);
	virtual void reset(editor_view_persist_collection const *undo_collection);
	virtual void add_undo_state(editor_view_persist_collection *undo_collection, bool redo);
	virtual void on_new_item(new_item_transaction const &transaction);
	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);

	virtual void on_invalidate_items(invalidate_item_transaction const &transaction)
	{
	}

	virtual void on_active_type_changed();
	virtual void on_activate_selection(select_item_transaction const &transaction);

	/* game_view_interface */
	virtual void inverse_transform_screen_point(point2d const &screen_point, real_point3d *world_pos, real_vector3d *world_ray);
	virtual void select_item(long item_index, bool ignore_modifier_keys);
	virtual void select_multiple_items(bit_vector const &items, bool finished, bool replace_selection);
	virtual long add_item();
	virtual void update(bool update_views);
	virtual bool world_position_to_screen_point(real_point3d const &position, real_point2d *screen_point);
	virtual void get_camera_position(real_point3d *position);
	virtual bool collide_vector(real_point3d const &point, real_vector3d const &vector, unsigned long flags, long ignored_object_index, s_editor_collision_result *collision);
	virtual bool ray_hits_structure(real_point3d const &point, real_vector3d const &vector, real_point3d *hit_point);

	virtual bool sphere_hits_structure(real_point3d const &center, real radius)
	{
		return false;
	}

	virtual bool sphere_visible(real_point3d const &center, real radius);
	virtual long cluster_index_from_point(real_point3d const &point);
	virtual bool cluster_visible(long cluster_index);
	virtual bool point_visible(real_point3d const &point);

private:
	visual_node_info *m_visual_info;
	selection_user_interface *m_user_interface;
	game_view_message_board m_message_board;
};

/* ---------- globals */

extern CMdid3dView *game_view;

#endif // __D3DVIEW_H__
