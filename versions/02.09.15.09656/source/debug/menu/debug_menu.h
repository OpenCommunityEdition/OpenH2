#ifndef __DEBUG_MENU_H__
#define __DEBUG_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_debug_menu_item;
union point2d;

/* ---------- classes */

class c_debug_menu
{
public:
	c_debug_menu(c_debug_menu *parent_ref, char const *name_ptr);
	virtual ~c_debug_menu();

	virtual void update();
	virtual void render(point2d const &position);
	virtual void game_render() {}
	virtual void notify_selected(short selection);
	virtual void open();
	virtual void notify_closed() {}

	c_debug_menu *get_parent() { return m_parent_ref; }
	bool get_enabled() { return m_enabled; }
	void set_name(char const *name_ptr);
	char const *get_name();
	void set_caption(char const *caption_ptr);
	char const *get_caption();
	short get_num_items();
	void add_item(c_debug_menu_item *item_ref);
	c_debug_menu_item *get_item(short item_index);
	short get_selection();
	short get_title_height();
	short get_item_indent();
	short get_item_height();
	void clear();

protected:
	enum
	{
		k_max_items = 1024,
		k_max_name_length = 128,
		k_max_caption_length = 128
	};

	virtual short get_num_items_to_render();
	virtual void close(bool selected);
	virtual short get_value_width() { return 0; }
	virtual void notify_selection_closed() {}
	virtual void notify_selection_exited() {}
	virtual void notify_up();
	virtual void notify_down();
	virtual void notify_left() {}
	virtual void notify_right() {}

	void set_enabled(bool enabled) { m_enabled = enabled; }
	void set_selection(short selection);
	short get_menu_rate();
	short get_max_active_captions();
	bool is_active_menu();
	void render_background(point2d const &position);
	void render_title(point2d const &position);
	void render_caption(point2d const &position);
	void render_global_caption(point2d const &position);
	void render_items(point2d const &position, short start_index, short end_index);

private:
	void try_left();
	void try_right();
	void set_num_items(short num_items);

	short m_num_items;
	short m_selection;
	long m_last_up;
	long m_last_down;
	long m_last_left;
	long m_last_right;
	c_debug_menu_item *m_items[k_max_items];
	char m_name[k_max_name_length];
	char m_caption[k_max_caption_length];
	c_debug_menu *m_parent_ref;
	bool m_enabled;
};

#endif // __DEBUG_MENU_H__
