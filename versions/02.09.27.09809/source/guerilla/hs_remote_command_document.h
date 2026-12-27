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

	char const* get_name() const
	{
		return m_name;
	}

private:
	CString m_name;
};

#endif // __HS_REMOTE_COMMAND_DOCUMENT_H__
