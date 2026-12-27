/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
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
	char const *name = PathFindFileName(path);

	m_name = name;

	return hs_remote_command_name_valid(name);
}
