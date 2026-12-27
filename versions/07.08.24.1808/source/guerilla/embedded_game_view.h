#ifndef __EMBEDDED_GAME_VIEW_H__
#define __EMBEDDED_GAME_VIEW_H__
#pragma once

/* ---------- forward declarations */

struct tag_field;
struct tag_field_set;
union point2d;
union rectangle2d;

/* ---------- types */

/* Only the name of c_embedded_game_view is in the program (its CRuntimeClass). Those of the interfaces and of all functions are guesses. */

/* what a game view can do with its window */
class c_game_view_window
{
public:
	virtual void set_cursor(long cursor) = 0;
	virtual void invalidate_rect(rectangle2d const* bounds) = 0;
	virtual void set_tag_modified() = 0;
};

/* shows a tag with the renderer of the game, and has fields of its own that change what it shows */
class c_game_view
{
public:
	virtual void unknown0() = 0; // not called here
	virtual void* get_fields_address() = 0;
	virtual tag_field_set* get_fields() = 0;
	virtual void on_field_modified(tag_field const* field, void* address) = 0;
	virtual void on_left_button_down(point2d const* point) = 0;
	virtual void on_left_button_double_click(point2d const* point) = 0;
	virtual void on_left_button_up(point2d const* point) = 0;
	virtual void on_right_button_down(point2d const* point) = 0;
	virtual void on_right_button_double_click(point2d const* point) = 0;
	virtual void on_right_button_up(point2d const* point) = 0;
	virtual void on_mouse_move(point2d const* point) = 0;
	virtual void draw(HDC dc) = 0;
	virtual void render() = 0;
};

/* the definition of a custom field with a game view points to one of these */
struct s_game_view_definition
{
	c_game_view* (*create)(c_game_view_window* window, long tag_index);
	void (*destroy)(c_game_view* view);
};

/* The game renders into this window. There is only one. */
class c_embedded_game_view :
	public CWnd,
	public c_game_view_window
{
	DECLARE_DYNAMIC(c_embedded_game_view)

public:
	c_embedded_game_view();
	virtual ~c_embedded_game_view();

	void set_view(long tag_index, c_game_view* view);
	void render();

	virtual void set_cursor(long cursor);
	virtual void invalidate_rect(rectangle2d const* bounds);
	virtual void set_tag_modified();

protected:
	afx_msg void OnPaint();
	afx_msg void OnActivate(UINT state, CWnd* other_window, BOOL minimized);
	afx_msg void OnLButtonDblClk(UINT flags, CPoint point);
	afx_msg void OnLButtonDown(UINT flags, CPoint point);
	afx_msg void OnLButtonUp(UINT flags, CPoint point);
	afx_msg void OnMouseMove(UINT flags, CPoint point);
	afx_msg void OnRButtonDblClk(UINT flags, CPoint point);
	afx_msg void OnRButtonDown(UINT flags, CPoint point);
	afx_msg void OnRButtonUp(UINT flags, CPoint point);

	DECLARE_MESSAGE_MAP()

private:
	c_game_view* m_view;
	long m_tag_index;
};

#endif // __EMBEDDED_GAME_VIEW_H__
