/* ---------- headers */

#include "stdafx.h"
#include "guerilla/error_dialog.h"
#include "guerilla/resource.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(error_dialog, CDialog)
	ON_WM_SIZE()
	ON_WM_SIZING()
END_MESSAGE_MAP()

/* ---------- code */

BEGIN_EASYSIZE_MAP(error_dialog)
	EASYSIZE(IDC_ERROR_TEXT, ES_BORDER, ES_BORDER, ES_BORDER, IDOK, 0)
	EASYSIZE(IDOK, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
END_EASYSIZE_MAP

error_dialog::error_dialog(int id, CWnd* parent) :
	CDialog(id, parent),
	message("")
{
}

BOOL error_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();
	INIT_EASYSIZE;

	return TRUE;
}

void error_dialog::OnSize(UINT type, int width, int height)
{
	UPDATE_EASYSIZE;
	CDialog::OnSize(type, width, height);
}

void error_dialog::OnSizing(UINT side, RECT* rectangle)
{
	UPDATE_EASYSIZE;
	CDialog::OnSizing(side, rectangle);
}

void error_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CString text(message);

	DDX_Text(data_exchange, IDC_ERROR_TEXT, text);
}
