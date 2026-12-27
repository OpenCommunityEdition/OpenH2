/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/hs_remote_command_document.h"
#include "hs/hs_remote.h"

#include <shlwapi.h>

/* ---------- code */

IMPLEMENT_DYNCREATE(c_hs_remote_command_document, CDocument)

c_hs_remote_command_document::~c_hs_remote_command_document()
{
}

BOOL c_hs_remote_command_document::OnOpenDocument(LPCTSTR path)
{
	LPCTSTR name = PathFindFileName(path);

	m_name = name;

	return hs_remote_command_name_valid(c_string_converter(name).get_utf8());
}

IMPLEMENT_DYNCREATE(c_hs_remote_command_frame, CMDIChildWnd)

c_hs_remote_command_frame::~c_hs_remote_command_frame()
{
}

BEGIN_MESSAGE_MAP(c_hs_remote_command_frame, CMDIChildWnd)
END_MESSAGE_MAP()
