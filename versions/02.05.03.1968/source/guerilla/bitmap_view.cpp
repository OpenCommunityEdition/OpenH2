/* ---------- headers */

#include "stdafx.h"
#include "guerilla/bitmap_view.h"
#include "guerilla/bitmap_view_doc.h"

/* ---------- globals */

static char const* alpha_names[] =
{
	"don't show alpha",
	"show alpha",
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(bitmap_view, CFormView)

BEGIN_MESSAGE_MAP(bitmap_view, CFormView)
	ON_CBN_SELCHANGE(IDC_BITMAP_BOX, OnSelchangeBitmapBox)
	ON_CBN_SELCHANGE(IDC_MIPMAP_BOX, OnSelchangeMipmapBox)
	ON_CBN_SELCHANGE(IDC_ZOOM_BOX, OnSelchangeZoomBox)
	ON_WM_MOUSEMOVE()
END_MESSAGE_MAP()

/* ---------- code */

bitmap_view::bitmap_view() :
	CFormView(bitmap_view::IDD)
{
	m_bitmap_index = -1;
	m_alpha_index = -1;
	m_zoom_index = -1;
}

bitmap_view::~bitmap_view()
{
}

void bitmap_view::DoDataExchange(CDataExchange* data_exchange)
{
	CFormView::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_ZOOM_BOX, m_zoom_box);
	DDX_Control(data_exchange, IDC_MIPMAP_BOX, m_mipmap_box);
	DDX_Control(data_exchange, IDC_BITMAP_BOX, m_bitmap_box);
	DDX_Control(data_exchange, IDC_BITMAP_WINDOW, m_bitmap_window);
	DDX_CBIndex(data_exchange, IDC_BITMAP_BOX, m_bitmap_index);
	DDX_CBIndex(data_exchange, IDC_MIPMAP_BOX, m_alpha_index);
	DDX_CBIndex(data_exchange, IDC_ZOOM_BOX, m_zoom_index);
}

void bitmap_view::OnDraw(CDC* dc)
{
	CRect bitmap_rect;

	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);
	bitmap_rect.OffsetRect(GetScrollPosition());
	bitmap_rect.right = bitmap_rect.left + m_zoom_box.GetItemData(m_zoom_index) * m_bitmap.bmWidth;
	bitmap_rect.bottom = bitmap_rect.top + m_zoom_box.GetItemData(m_zoom_index) * m_bitmap.bmHeight;
	dc->StretchBlt(bitmap_rect.left, bitmap_rect.top, bitmap_rect.Width(), bitmap_rect.Height(), &m_bitmap_dc, 0, 0, m_bitmap.bmWidth, m_bitmap.bmHeight, SRCCOPY);
}

BOOL bitmap_view::PreTranslateMessage(MSG* message)
{
	m_tool_tip.RelayEvent(message);
	return CFormView::PreTranslateMessage(message);
}

void bitmap_view::ResetBitmapBoxes()
{
	bitmap_view_doc* document = GetDocument();
	CRect bitmap_rect;
	CRect box_rect;
	CRect client_rect;

	m_bitmap_dc.SelectObject(document->bitmaps[m_alpha_index][m_bitmap_index]);
	CBitmap::FromHandle(document->bitmaps[m_alpha_index][m_bitmap_index])->GetBitmap(&m_bitmap);
	UpdateData(FALSE);

	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);
	m_bitmap_box.GetWindowRect(&box_rect);
	ScreenToClient(&box_rect);

	int width = max(m_bitmap.bmWidth, box_rect.right);
	int height = bitmap_rect.top + m_bitmap.bmHeight;

	width *= m_zoom_box.GetItemData(m_zoom_index);
	height *= m_zoom_box.GetItemData(m_zoom_index);
	SetScrollSizes(MM_TEXT, CSize(width, height));
	GetClientRect(&client_rect);
	client_rect.top = bitmap_rect.top;
	InvalidateRect(&client_rect);
}

void bitmap_view::OnSelchangeBitmapBox()
{
	UpdateData(TRUE);
	ResetBitmapBoxes();
}

void bitmap_view::OnSelchangeMipmapBox()
{
	UpdateData(TRUE);
	ResetBitmapBoxes();
}

void bitmap_view::OnSelchangeZoomBox()
{
	UpdateData(TRUE);
	ResetBitmapBoxes();
}

void bitmap_view::OnInitialUpdate()
{
	CFormView::OnInitialUpdate();

	bitmap_view_doc* document = GetDocument();

	UpdateData(FALSE);
	if (document->bitmaps[0].GetSize())
	{
		::GdiFlush();
		m_bitmap_window.ShowWindow(SW_HIDE);
		m_bitmap_dc.CreateCompatibleDC(GetDC());
		m_bitmap_dc.SelectObject(CBitmap::FromHandle(document->bitmaps[0][0]));

		for (int bitmap_index = 0; bitmap_index < document->bitmaps[0].GetSize(); bitmap_index++)
		{
			CString name;

			name.Format("bitmap: %d", bitmap_index);
			m_bitmap_box.AddString(name);
		}

		for (int alpha_index = 0; alpha_index < sizeof(alpha_names) / sizeof(alpha_names[0]); alpha_index++)
		{
			m_mipmap_box.AddString(alpha_names[alpha_index]);
		}

		for (int zoom_index = 0; zoom_index < 6; zoom_index++)
		{
			CString name;
			int zoom = 1 << zoom_index;

			name.Format("x%d", zoom);
			m_zoom_box.AddString(name);
			m_zoom_box.SetItemData(zoom_index, zoom);
		}

		m_bitmap_index = 0;
		m_alpha_index = 0;
		m_zoom_index = 0;
		ResetBitmapBoxes();
	}

	m_tool_tip.Create(this);
	m_tool_tip.AddTool(this, "Hello!");
	m_tool_tip.AddTool(&m_bitmap_window, "Hello!");
	m_tool_tip.SetDelayTime(TTDT_INITIAL, 0);
}

void bitmap_view::OnMouseMove(UINT flags, CPoint point)
{
	CRect bitmap_rect;

	CFormView::OnMouseMove(flags, point);
	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);
	point = point - bitmap_rect.TopLeft();

	int zoom = m_zoom_box.GetItemData(m_zoom_index);
	CRect zoom_rect(CPoint(0, 0), CSize(zoom * m_bitmap.bmWidth, zoom * m_bitmap.bmHeight));

	if (m_zoom_index != -1 && zoom_rect.PtInRect(point))
	{
		point.x /= zoom;
		point.y /= zoom;
		unsigned long* bits = (unsigned long*)GetDocument()->bitmap_bits[m_alpha_index][m_bitmap_index];
		unsigned long color = bits[point.y * m_bitmap.bmWidth + point.x];
		CString text;
		CToolInfo tool_info;

		text.Format("R=%d G=%d B=%d A=%d", (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF, color >> 24);
		m_tool_tip.GetToolInfo(tool_info, this);
		tool_info.lpszText = text.GetBuffer(255);
		m_tool_tip.SetToolInfo(&tool_info);
		text.ReleaseBuffer();
		m_tool_tip.Activate(TRUE);
		m_tool_tip.Update();
	}
	else
	{
		m_tool_tip.Activate(FALSE);
	}
}
