/* ---------- headers */

#include "stdafx.h"
#include "guerilla/property_tree_dialog_base.h"

/* ---------- constants */

enum
{
	PROPERTY_TREE_COLUMN = 150,
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(property_tree_dialog_base, CDialog)
	ON_WM_SIZE()
	ON_WM_SIZING()
END_MESSAGE_MAP()

BEGIN_EASYSIZE_MAP(property_tree_dialog_base)
	EASYSIZE(IDC_PROPERTY_TREE, ES_BORDER, ES_BORDER, ES_BORDER, IDOK, 0)
	EASYSIZE(IDOK, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDCANCEL, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
	EASYSIZE(IDC_DUMP_TO_FILE, ES_KEEPSIZE, ES_KEEPSIZE, ES_BORDER, ES_BORDER, 0)
END_EASYSIZE_MAP

/* ---------- code */

property_tree_dialog_base::property_tree_dialog_base(long template_id, CWnd* parent) :
	CDialog(template_id != -1 ? template_id : property_tree_dialog_base::IDD, parent)
{
}

property_tree_dialog_base::~property_tree_dialog_base()
{
}

void property_tree_dialog_base::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
}

BOOL property_tree_dialog_base::OnInitDialog()
{
	CDialog::OnInitDialog();

	CWnd* ok_button = GetDlgItem(IDOK);
	DWORD style;
	CRect rc;
	CRect ok_rect;

	ok_button->GetWindowRect(ok_rect);
	ScreenToClient(ok_rect);

	style = WS_CHILD | WS_VISIBLE | PTS_NOTIFY;

	GetClientRect(rc);
	rc.bottom = ok_rect.top;
	m_property_tree.Create(style, rc, this, IDC_PROPERTY_TREE);
	m_property_tree.SetColumn(PROPERTY_TREE_COLUMN);
	initialize_property_tree(&m_property_tree);
	m_property_tree.MoveWindow(rc);

	INIT_EASYSIZE;

	return TRUE;
}

void property_tree_dialog_base::OnSize(UINT type, int width, int height)
{
	UPDATE_EASYSIZE;
	CDialog::OnSize(type, width, height);
}

void property_tree_dialog_base::OnSizing(UINT side, LPRECT rect)
{
	UPDATE_EASYSIZE;
	CDialog::OnSizing(side, rect);
}
