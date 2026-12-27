/* ---------- headers */

#include "stdafx.h"
#include "guerilla/xbox_connect_dialog.h"
#include <xboxdbg.h>

/* ---------- message map */

IMPLEMENT_DYNAMIC(c_xbox_connect_dialog, CDialog)

BEGIN_MESSAGE_MAP(c_xbox_connect_dialog, CDialog)
END_MESSAGE_MAP()

/* ---------- code */

c_xbox_connect_dialog::c_xbox_connect_dialog(CWnd* parent) :
	CDialog(c_xbox_connect_dialog::IDD, parent),
	m_xbox_name(_T(""))
{
	DWORD length = MAX_PATH;

	DmGetXboxName(m_xbox_name.GetBuffer(MAX_PATH + 1), &length);
	m_xbox_name.ReleaseBuffer();
}

c_xbox_connect_dialog::~c_xbox_connect_dialog()
{
}

void c_xbox_connect_dialog::OnOK()
{
	UpdateData(TRUE);
	CDialog::OnOK();
}

void c_xbox_connect_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Text(data_exchange, IDC_XBOX_NAME, m_xbox_name);
}
