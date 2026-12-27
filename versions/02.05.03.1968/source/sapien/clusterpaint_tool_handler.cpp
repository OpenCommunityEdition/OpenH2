/* ---------- headers */

/* WTL gives CComboBox::GetLBText for a CString only with this. */
#define _WTL_USE_CSTRING

#include "stdafx.h"
#include <new>
#include "sapien/clusterpaint_tool_handler.h"
#include "sapien/editor.h"
#include "sapien/tag_block_interface.h"

/* ---------- constants */

#define IDD_CLUSTERPAINT_OPTIONS 0x4e28

#define IDC_PORTAL_TRANSPARENCY 0x41c
#define IDC_RENDER_PLANES 0x41f
#define IDC_ACTIVE_PALETTE_ENTRY 0x421
#define IDC_RENDER_UNPAINTED_CLUSTERS 0x450

enum
{
	MAXIMUM_PORTAL_TRANSPARENCY = 10,
	PALETTE_COLOR_BOX_WIDTH = 20,
};

/* ---------- structures */

class CClusterpaintDlg :
	public CDialogImpl<CClusterpaintDlg>,
	public CUpdateUI<CClusterpaintDlg>,
	public CMessageFilter,
	public CIdleHandler,
	public CWinDataExchange<CClusterpaintDlg>
{
public:
	enum
	{
		IDD = IDD_CLUSTERPAINT_OPTIONS,
	};

	~CClusterpaintDlg()
	{
		Detach();
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return IsDialogMessage(pMsg);
	}

	virtual BOOL OnIdle()
	{
		return FALSE;
	}

	BEGIN_UPDATE_UI_MAP(CClusterpaintDlg)
	END_UPDATE_UI_MAP()

	BOOL DoDataExchange(BOOL bSaveAndValidate = FALSE, UINT nCtlID = (UINT)-1);

	BEGIN_MSG_MAP(CClusterpaintDlg)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_HSCROLL, OnHScroll)
		COMMAND_CODE_HANDLER(BN_CLICKED, OnClicked)
		REFLECT_NOTIFICATIONS()
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->AddMessageFilter(this);
		message_loop->AddIdleHandler(this);
		UIAddChildWindowContainer(m_hWnd);

		m_portal_transparency.Attach(GetDlgItem(IDC_PORTAL_TRANSPARENCY));
		m_portal_transparency.SetRange(0, MAXIMUM_PORTAL_TRANSPARENCY);
		DoDataExchange(DDX_LOAD);

		return TRUE;
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->RemoveMessageFilter(this);
		message_loop->RemoveIdleHandler(this);
		m_portal_transparency.Detach();

		return 0;
	}

	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == IDC_ACTIVE_PALETTE_ENTRY;

		if (wParam == IDC_ACTIVE_PALETTE_ENTRY)
		{
			((MEASUREITEMSTRUCT *)lParam)->itemHeight -= GetSystemMetrics(SM_CYFRAME);
		}

		return TRUE;
	}

	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnHScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		DoDataExchange(DDX_SAVE, ::GetDlgCtrlID((HWND)lParam));

		return 0;
	}

	LRESULT OnClicked(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		bHandled = FALSE;
		DoDataExchange(DDX_SAVE, wID);

		return 0;
	}

	CTrackBarCtrl m_portal_transparency;
};

/* ---------- prototypes/IDE_FRAME.CPP */

void editor_set_option_dialog(int dialog_id, CMessageMap *message_map);

/* ---------- globals */

clusterpaint_options_definition clusterpaint_options;
long hack_palette_index;

static CClusterpaintDlg clusterpaint_dialog;

/* ---------- code */

void clusterpaint_tool_initialize()
{
	editor_set_option_dialog(CClusterpaintDlg::IDD, &clusterpaint_dialog);
	editor_get_registry_data("clusterpaint_options", &clusterpaint_options);
	clusterpaint_dialog.m_portal_transparency.SetPos(clusterpaint_options.portal_transparency);
	reset_cluster_palette_box(NONE, NULL);
}

void clusterpaint_tool_dispose()
{
	editor_set_registry_data("clusterpaint_options", clusterpaint_options);
	editor_set_option_dialog(NONE, NULL);
	clusterpaint_dialog.Detach();
}

void update_clusterpaint_options(bool save)
{
	clusterpaint_dialog.DoDataExchange(save);
}

void reset_cluster_palette_box(long palette_index, tag_block_interface *palette)
{
	if (clusterpaint_dialog.m_hWnd)
	{
		CComboBox palette_box = clusterpaint_dialog.GetDlgItem(IDC_ACTIVE_PALETTE_ENTRY);

		palette_box.ResetContent();
		palette_box.AddString("NONE");

		if (palette)
		{
			long selection_index = MIN(palette_box.GetCurSel(), 0);
			long count = palette->count();

			for (long index = 0; index < count; index++)
			{
				char name[256];

				palette->get_element_name(index, name, sizeof(name));
				palette_box.AddString(name);
			}

			palette_box.SetCurSel(MAX(selection_index + 1, palette_box.GetCount() - 1));
		}
	}
}

BOOL CClusterpaintDlg::DoDataExchange(BOOL bSaveAndValidate, UINT nCtlID)
{
	if (nCtlID == (UINT)-1 || nCtlID == IDC_RENDER_PLANES)
	{
		int checked = clusterpaint_options.render_planes;

		DDX_Check(IDC_RENDER_PLANES, checked, bSaveAndValidate);

		if (bSaveAndValidate)
		{
			clusterpaint_options.render_planes = checked != 0;
		}
	}

	if (nCtlID == (UINT)-1 || nCtlID == IDC_RENDER_UNPAINTED_CLUSTERS)
	{
		int checked = clusterpaint_options.render_unpainted_clusters;

		DDX_Check(IDC_RENDER_UNPAINTED_CLUSTERS, checked, bSaveAndValidate);

		if (bSaveAndValidate)
		{
			clusterpaint_options.render_unpainted_clusters = checked != 0;
		}
	}

	if (nCtlID == (UINT)-1 || nCtlID == IDC_ACTIVE_PALETTE_ENTRY)
	{
		CComboBox palette_box = GetDlgItem(IDC_ACTIVE_PALETTE_ENTRY);

		if (bSaveAndValidate)
		{
			hack_palette_index = palette_box.GetCurSel();
		}
		else
		{
			palette_box.SetCurSel(hack_palette_index);
		}
	}

	if (bSaveAndValidate)
	{
		clusterpaint_options.portal_transparency = m_portal_transparency.GetPos();
	}
	else
	{
		m_portal_transparency.SetPos(clusterpaint_options.portal_transparency);
	}

	return TRUE;
}

LRESULT CClusterpaintDlg::OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bHandled = wParam == IDC_ACTIVE_PALETTE_ENTRY;

	if (bHandled)
	{
		CComboBox palette_box = GetDlgItem(IDC_ACTIVE_PALETTE_ENTRY);
		DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)lParam;

		if (item->itemID != -1)
		{
			CDC dc(item->hDC);
			COLORREF old_text_color = dc.GetTextColor();
			COLORREF old_background_color = dc.GetBkColor();
			real_rgb_color color;

			editor_get_palette_color(item->itemID, &color);

			if (item->itemState & ODS_SELECTED)
			{
				dc.SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
				dc.SetBkColor(::GetSysColor(COLOR_HIGHLIGHT));
			}

			{
				CBrush brush(::CreateSolidBrush(dc.GetBkColor()));
				CPen pen(::CreatePen(PS_SOLID, 1, dc.GetBkColor()));
				HBRUSH old_brush = dc.SelectBrush(brush);
				HPEN old_pen = dc.SelectPen(pen);

				dc.Rectangle(&item->rcItem);
				dc.SelectBrush(old_brush);
				dc.SelectPen(old_pen);
			}

			{
				CBrush brush(::CreateSolidBrush(RGB(color.red * 255.0f, color.green * 255.0f, color.blue * 255.0f)));
				CPen pen(::CreatePen(PS_SOLID, 1, RGB(0, 0, 0)));

				HBRUSH old_brush = dc.SelectBrush(brush);
				HPEN old_pen = dc.SelectPen(pen);
				CRect rect = item->rcItem;

				rect.top++;
				rect.bottom--;
				rect.left++;
				rect.right = rect.left + PALETTE_COLOR_BOX_WIDTH;
				dc.Rectangle(&rect);
				dc.SelectBrush(old_brush);
				dc.SelectPen(old_pen);

				rect = item->rcItem;
				rect.left += PALETTE_COLOR_BOX_WIDTH + 3;

				CString name;

				palette_box.GetLBText(item->itemID, name);
				dc.DrawText(name, -1, &rect, DT_SINGLELINE);
			}

			if (item->itemState & ODS_FOCUS)
			{
				dc.DrawFocusRect(&item->rcItem);
			}

			dc.SetTextColor(old_text_color);
			dc.SetBkColor(old_background_color);
			dc.Detach();
		}
	}

	return TRUE;
}
