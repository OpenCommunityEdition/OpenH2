/* ---------- headers */

#include "stdafx.h"

#include "sapien/dynamic_context_menu.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\wtl_dynamic_context_menu.cpp"

/* ---------- code */

/* The message map of the menu; all other functions of the class are in dynamic_context_menu.cpp. */
BOOL c_dynamic_context_menu::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	match_line_base(6);

	BOOL bHandled = TRUE;

	switch (dwMsgMapID)
	{
		case 0:
			MESSAGE_HANDLER(WM_INITMENUPOPUP, OnInitMenuPopup)
			match_end_msg_map(THIS_FILE, __LINE__Var + 4)
