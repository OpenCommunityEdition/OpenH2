/* ---------- headers */

#include "stdafx.h"
#include "guerilla/bitmap_view.h"
#include "guerilla/bitmap_view_doc.h"
#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_plate_spacing = 10,
	k_missing_bitmap_size = 100
};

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

c_bitmap_view_plate::c_bitmap_view_plate() :
	m_default_bitmap(NULL)
{
	m_dc.CreateCompatibleDC(NULL);
	m_default_bitmap = m_dc.GetCurrentBitmap();
	m_valid = false;
}

void c_bitmap_view_plate::set_bitmap(bitmap_view_doc *document, int plate_index, int mipmap_index, int bitmap_index)
{
	c_bitmap_doc_plate &plate = document->plates[plate_index];

	if (bitmap_index < plate.bitmaps[mipmap_index].GetSize())
	{
		CBitmap &bitmap = plate.bitmaps[mipmap_index][bitmap_index];

		if (bitmap.GetSafeHandle())
		{
			::SelectObject(m_dc.m_hDC, bitmap.GetSafeHandle());
		}
		bitmap.GetBitmap(&m_bitmap);
		m_valid = true;
	}
	else
	{
		m_dc.SelectObject(m_default_bitmap);
		csmemset(&m_bitmap, 0, sizeof(m_bitmap));
		m_bitmap.bmWidth = k_missing_bitmap_size;
		m_bitmap.bmHeight = k_missing_bitmap_size;
		m_valid = false;
	}
}

void c_bitmap_view_plate::draw(CDC *destination, int x, int y, LPCRECT clip_rect, int zoom)
{
	CRect plate_rect(CPoint(x, y), CSize(zoom * m_bitmap.bmWidth, zoom * m_bitmap.bmHeight));
	CRect visible_rect;

	if (visible_rect.IntersectRect(&plate_rect, clip_rect))
	{
		if (m_valid)
		{
			int left = (visible_rect.left - x - zoom + 1) / zoom;
			int top = (visible_rect.top - y - zoom + 1) / zoom;
			int width = (visible_rect.right + zoom - 1) / zoom - left;
			int height = (visible_rect.bottom + zoom - 1) / zoom - top;

			destination->StretchBlt(x + zoom * left, y + zoom * top, zoom * width, zoom * height, &m_dc, left, top, width, height, SRCCOPY);
		}
		else
		{
			destination->BitBlt(visible_rect.left, visible_rect.top, visible_rect.Width(), visible_rect.Height(), NULL, 0, 0, BLACKNESS);
		}
	}
}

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
	CRect clip_rect;

	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);
	bitmap_rect.OffsetRect(GetScrollPosition());

	int zoom = m_zoom_box.GetItemData(m_zoom_index);

	dc->GetClipBox(&clip_rect);

	int x = 0;

	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		CPoint position = bitmap_rect.TopLeft() + CSize(x, 0);

		m_plates[plate_index].draw(dc, position.x, position.y, &clip_rect, zoom);
		x += zoom * m_plates[plate_index].m_bitmap.bmWidth + k_plate_spacing;
	}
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
	CRect client_rect;

	for (int bitmap_index = document->maximum_bitmap_count; bitmap_index < m_bitmap_box.GetCount(); bitmap_index++)
	{
		m_bitmap_box.DeleteString(bitmap_index);
	}

	for (int bitmap_index = m_bitmap_box.GetCount(); bitmap_index < document->maximum_bitmap_count; bitmap_index++)
	{
		CString name;

		name.Format("bitmap: %d", bitmap_index);
		m_bitmap_box.AddString(name);
	}

	m_plates.SetSize(document->plates.GetSize());
	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		m_plates[plate_index].set_bitmap(document, plate_index, m_alpha_index, m_bitmap_index);
	}

	UpdateData(FALSE);
	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);

	int width = 0;
	int height = 0;
	int zoom = m_zoom_box.GetItemData(m_zoom_index);

	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		width += zoom * m_plates[plate_index].m_bitmap.bmWidth + k_plate_spacing;
		height = max(height, m_plates[plate_index].m_bitmap.bmHeight);
	}

	SetScrollSizes(MM_TEXT, CSize(bitmap_rect.left + width, bitmap_rect.top + height * zoom));
	GetClientRect(&client_rect);
	client_rect.top = bitmap_rect.top;
	InvalidateRect(&client_rect);
}

void bitmap_view::OnUpdate(CView* sender, LPARAM hint, CObject* hint_object)
{
	CFormView::OnUpdate(sender, hint, hint_object);
	ResetBitmapBoxes();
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
	UpdateData(FALSE);
	m_bitmap_index = 0;
	m_alpha_index = 0;
	m_zoom_index = 0;

	for (int alpha_index = 0; alpha_index < sizeof(alpha_names) / sizeof(alpha_names[0]); alpha_index++)
	{
		m_mipmap_box.AddString(alpha_names[alpha_index]);
	}

	for (int zoom_index = 0; zoom_index < 6; zoom_index++)
	{
		CString name;

		name.Format("x%d", 1 << zoom_index);
		m_zoom_box.AddString(name);
		m_zoom_box.SetItemData(zoom_index, 1 << zoom_index);
	}

	m_tool_tip.Create(this);
	m_tool_tip.SetMaxTipWidth(100);
	m_tool_tip.AddTool(this, "Hello!");
	m_tool_tip.AddTool(&m_bitmap_window, "Hello!");
	m_tool_tip.SetDelayTime(TTDT_INITIAL, 0);
	CFormView::OnInitialUpdate();
}

void bitmap_view::OnMouseMove(UINT flags, CPoint point)
{
	CRect bitmap_rect;

	CFormView::OnMouseMove(flags, point);
	m_bitmap_window.GetWindowRect(&bitmap_rect);
	ScreenToClient(&bitmap_rect);
	CPoint window_point = point - bitmap_rect.TopLeft();

	int zoom = m_zoom_box.GetItemData(m_zoom_index);

	if (zoom != CB_ERR)
	{
		int x = 0;

		for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
		{
			BITMAP &bitmap = m_plates[plate_index].m_bitmap;
			CRect zoom_rect(CPoint(x, 0), CSize(zoom * bitmap.bmWidth, zoom * bitmap.bmHeight));

			if (zoom_rect.PtInRect(window_point))
			{
				window_point.x /= zoom;
				window_point.y /= zoom;
				unsigned long* bits = (unsigned long*)GetDocument()->plates[plate_index].bitmap_bits[m_alpha_index][m_bitmap_index];
				unsigned long color = bits[window_point.y * bitmap.bmWidth + window_point.x];
				CString text;
				CToolInfo tool_info;

				text.Format("R=%d\r\nG=%d\r\nB=%d\r\nA=%d", (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF, color >> 24);
				m_tool_tip.GetToolInfo(tool_info, this);
				tool_info.lpszText = text.GetBuffer(255);
				m_tool_tip.SetToolInfo(&tool_info);
				text.ReleaseBuffer();
				m_tool_tip.Activate(TRUE);
				m_tool_tip.Update();
				return;
			}

			x += zoom * m_plates[plate_index].m_bitmap.bmWidth + k_plate_spacing;
		}
	}

	m_tool_tip.Activate(FALSE);
}
