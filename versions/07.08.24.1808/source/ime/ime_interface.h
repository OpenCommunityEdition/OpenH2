#ifndef __IME_INTERFACE_H__
#define __IME_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "ime/ime_font.h"
#include "ime/ime_ui.h"

/* ---------- forward declarations */

enum e_user_interface_channel;
enum e_window_index;
struct HINSTANCE__;

/* ---------- classes */

/* The input method editors for Japanese, Korean and Chinese. The names are ours, but for m_singleton and m_resource_dll. */
class c_ime_interface
{
public:
	c_ime_interface(void);
	~c_ime_interface(void);

	static bool exists(void);
	static c_ime_interface *get(void);

	void enable(void);
	void disable(void);
	bool is_composing(void);
	void update(void);
	ime_font *get_font(void);
	void activate(e_user_interface_channel channel, e_window_index window_index);
	void activate_for_text_chat(void);
	void deactivate(void);

private:
	long load_number(unsigned int string_id);

	static c_ime_interface *m_singleton;
	static HINSTANCE__ *m_resource_dll;

	IMEUI_APPEARANCE m_appearance;
	ime_font m_font;
	bool m_enabled;
	bool m_active;
	bool m_text_chat; /* for the text chat, which has no channel and window */
	long m_window_index;
	long m_channel;
};

#endif // __IME_INTERFACE_H__
