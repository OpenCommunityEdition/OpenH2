#ifndef __EDITOR_FOLDER_MENU_H__
#define __EDITOR_FOLDER_MENU_H__
#pragma once

/* ---------- types */

/* Commands of the main window that work on the whole scenario, with their accelerators. */
class c_manual_accelerator_handler : public CMessageFilter
{
public:
	c_manual_accelerator_handler(HWND window);
	~c_manual_accelerator_handler();

	/* Whether the command was one of the menu. */
	BOOL on_command(int id);

private:
	virtual BOOL PreTranslateMessage(MSG *message);

	HACCEL m_accelerators;
	HWND m_window;
};

#endif // __EDITOR_FOLDER_MENU_H__
