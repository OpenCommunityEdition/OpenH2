/* ---------- headers */

#include "stdafx.h"
#include "guerilla/error_dialog.h"
#include "guerilla/resource.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(error_dialog, CDialog)
	ON_WM_SIZE()
	ON_WM_SIZING()
	ON_COMMAND_RANGE(0, 65535, OnButton)
END_MESSAGE_MAP()

/* ---------- code */

BEGIN_EASYSIZE_MAP(error_dialog)
	EASYSIZE(IDC_ERROR_TEXT, ES_BORDER, ES_BORDER, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDOK, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDYES, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDNO, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDC_ERROR_EXPORT, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDC_ERROR_IMPORT, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
END_EASYSIZE_MAP

error_dialog::error_dialog(int id, CRect const& window_rectangle, CWnd* parent) :
	CDialog(id, parent),
	m_window_rectangle(window_rectangle)
{
	message = L"";
}

CRect error_dialog::get_window_rectangle() const
{
	return m_window_rectangle;
}

BOOL error_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();
	INIT_EASYSIZE;

	if (!m_window_rectangle.IsRectEmpty())
	{
		SetWindowPos(NULL, m_window_rectangle.left, m_window_rectangle.top, m_window_rectangle.Width(), m_window_rectangle.Height(), SWP_NOZORDER | SWP_NOOWNERZORDER);
	}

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

void error_dialog::OnButton(UINT id)
{
	GetWindowRect(&m_window_rectangle);
	EndDialog(id);
}

void error_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);

	CString out_message(message);

	DDX_Text(data_exchange, IDC_ERROR_TEXT, out_message);
}
