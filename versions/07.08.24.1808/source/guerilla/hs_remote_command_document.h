#ifndef __HS_REMOTE_COMMAND_DOCUMENT_H__
#define __HS_REMOTE_COMMAND_DOCUMENT_H__
#pragma once

/* ---------- types */

/* the scripting functions that can be sent to the game */
class c_hs_remote_command_document : public CDocument
{
	DECLARE_DYNCREATE(c_hs_remote_command_document)

public:
	virtual ~c_hs_remote_command_document();

	virtual BOOL OnOpenDocument(LPCTSTR path);

	CString m_name;
};

class c_hs_remote_command_frame : public CMDIChildWnd
{
	DECLARE_DYNCREATE(c_hs_remote_command_frame)

public:
	virtual ~c_hs_remote_command_frame();

protected:
	DECLARE_MESSAGE_MAP()
};

#endif // __HS_REMOTE_COMMAND_DOCUMENT_H__
