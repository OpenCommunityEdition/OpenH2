/* ---------- headers */

#include "stdafx.h"
#include "guerilla/about_dialog.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(about_dialog, CDialog)
END_MESSAGE_MAP()

/* ---------- code */

about_dialog::about_dialog(CWnd* parent) :
	CDialog(about_dialog::IDD)
{
}

void about_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
}
