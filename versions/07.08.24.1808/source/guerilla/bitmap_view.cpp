/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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

static const long alpha_name_ids[] =
{
	24, // without the alpha channel
	23, // with it
};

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
	c_bitmap_doc_plate &plate = document->plates.GetAt(plate_index);

	if (bitmap_index < plate.bitmaps[mipmap_index].GetSize())
	{
		CBitmap &bitmap = plate.bitmaps[mipmap_index][bitmap_index];

		m_dc.SelectObject((HGDIOBJ)bitmap);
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

void c_bitmap_view_plate::draw(CDC *destination, CPoint position, CRect const &clip_rect, int zoom)
{
	CRect dirty_rect;

	if (dirty_rect.IntersectRect(CRect(position, CSize(m_bitmap.bmWidth * zoom, m_bitmap.bmHeight * zoom)), clip_rect))
	{
		if (m_valid)
		{
			int left = (dirty_rect.left - position.x - (zoom - 1)) / zoom;
			int top = (dirty_rect.top - position.y - (zoom - 1)) / zoom;
			int width = (dirty_rect.right + zoom - 1) / zoom - left;
			int height = (dirty_rect.bottom + zoom - 1) / zoom - top;

			destination->StretchBlt(left * zoom + position.x, top * zoom + position.y, width * zoom, height * zoom, &m_dc, left, top, width, height, SRCCOPY);
		}
		else
		{
			destination->BitBlt(dirty_rect.left, dirty_rect.top, dirty_rect.Width(), dirty_rect.Height(), NULL, 0, 0, BLACKNESS);
		}
	}
}

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\bitmap_view.cpp";

#define new match_debug_new(98)
IMPLEMENT_DYNCREATE(bitmap_view, CFormView)
#undef new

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

BEGIN_MESSAGE_MAP(bitmap_view, CFormView)
	ON_CBN_SELCHANGE(IDC_BITMAP_BOX, OnSelchangeBitmapBox)
	ON_CBN_SELCHANGE(IDC_MIPMAP_BOX, OnSelchangeMipmapBox)
	ON_CBN_SELCHANGE(IDC_ZOOM_BOX, OnSelchangeZoomBox)
	ON_WM_MOUSEMOVE()
END_MESSAGE_MAP()

void bitmap_view::AssertValid() const
{
	CFormView::AssertValid();
}

void bitmap_view::Dump(CDumpContext& dump_context) const
{
	CFormView::Dump(dump_context);
}

void bitmap_view::OnInitialUpdate()
{
	UpdateData(FALSE);
	bitmap_view_doc* document = GetDocument();
	m_bitmap_index = 0;
	m_alpha_index = 0;
	m_zoom_index = 0;

	for (int alpha_index = 0; alpha_index < NUMBEROF(alpha_name_ids); alpha_index++)
	{
		m_mipmap_box.AddString(c_string_resource(alpha_name_ids[alpha_index]).c_str());
	}

	for (int zoom_index = 0; zoom_index < 6; zoom_index++)
	{
		CString text;

		text.Format(_T("x%d"), 1 << zoom_index);
		m_zoom_box.AddString(text);
		m_zoom_box.SetItemData(zoom_index, 1 << zoom_index);
	}

	m_tool_tip.Create(this);
	m_tool_tip.SetMaxTipWidth(100);
	m_tool_tip.AddTool(this, _T("PLACEHOLDER"));
	m_tool_tip.AddTool(&m_bitmap_window, _T("PLACEHOLDER"));
	m_tool_tip.SetDelayTime(TTDT_INITIAL, 0);
	CFormView::OnInitialUpdate();
}

bitmap_view_doc* bitmap_view::GetDocument() const
{
	return (bitmap_view_doc*)CFormView::GetDocument();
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

void bitmap_view::ResetBitmapBoxes()
{
	bitmap_view_doc* document = GetDocument();

	for (int bitmap_index = document->maximum_bitmap_count; bitmap_index < m_bitmap_box.GetCount(); bitmap_index++)
	{
		m_bitmap_box.DeleteString(bitmap_index);
	}

	for (int bitmap_index = m_bitmap_box.GetCount(); bitmap_index < document->maximum_bitmap_count; bitmap_index++)
	{
		CString str;

		str.Format(_T("%s: %d"), c_string_resource(25).c_str(), bitmap_index);
		m_bitmap_box.AddString(str);
	}

	m_plates.SetSize(document->plates.GetSize());
	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		m_plates[plate_index].set_bitmap(document, plate_index, m_alpha_index, m_bitmap_index);
	}

	UpdateData(FALSE);

	CRect btn_rc;

	m_bitmap_window.GetWindowRect(&btn_rc);
	ScreenToClient(&btn_rc);

	int width = 0;
	int height = 0;
	int zoom = m_zoom_box.GetItemData(m_zoom_index);

	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		width += m_plates[plate_index].m_bitmap.bmWidth * zoom + k_plate_spacing;
		height = max(height, m_plates[plate_index].m_bitmap.bmHeight);
	}

	height *= zoom;
	width += btn_rc.left;
	height += btn_rc.top;
	SetScrollSizes(MM_TEXT, CSize(width, height));

	CRect rc;

	GetClientRect(&rc);
	rc.top = btn_rc.top;
	InvalidateRect(&rc);
}

void bitmap_view::OnDraw(CDC* dc)
{
	CRect rc;

	m_bitmap_window.GetWindowRect(&rc);
	ScreenToClient(&rc);
	rc.OffsetRect(GetScrollPosition());

	int zoom = m_zoom_box.GetItemData(m_zoom_index);
	CRect clip_rect;

	dc->GetClipBox(&clip_rect);

	int x = 0;

	for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
	{
		m_plates[plate_index].draw(dc, rc.TopLeft() + CPoint(x, 0), clip_rect, zoom);
		x += m_plates[plate_index].m_bitmap.bmWidth * zoom + k_plate_spacing;
	}
}

void bitmap_view::OnMouseMove(UINT flags, CPoint point)
{
	CFormView::OnMouseMove(flags, point);

	CRect bitmap_control_rect;

	m_bitmap_window.GetWindowRect(&bitmap_control_rect);
	ScreenToClient(bitmap_control_rect);

	CPoint bitmap_relative_point(point - bitmap_control_rect.TopLeft());
	int zoom = m_zoom_box.GetItemData(m_zoom_index);
	bool tool_tip_shown = false;

	if (zoom != CB_ERR)
	{
		int x = 0;

		for (int plate_index = 0; plate_index < m_plates.GetSize(); plate_index++)
		{
			c_bitmap_view_plate &plate = m_plates[plate_index];
			CRect bitmap_rect(CPoint(x, 0), CSize(plate.m_bitmap.bmWidth * zoom, plate.m_bitmap.bmHeight * zoom));

			if (bitmap_rect.PtInRect(bitmap_relative_point))
			{
				bitmap_relative_point.x /= zoom;
				bitmap_relative_point.y /= zoom;

				bitmap_view_doc* document = GetDocument();
				unsigned long* bits = (unsigned long*)document->plates[plate_index].bitmap_bits[m_alpha_index][m_bitmap_index];
				unsigned long color = bits[bitmap_relative_point.y * plate.m_bitmap.bmWidth + bitmap_relative_point.x];
				CString value;

				value.Format(_T("%s=%d\r\n%s=%d\r\n%s=%d\r\n%s=%d"),
					c_string_resource(11).c_str(), (color >> 16) & 0xFF,
					c_string_resource(12).c_str(), (color >> 8) & 0xFF,
					c_string_resource(13).c_str(), color & 0xFF,
					c_string_resource(10).c_str(), color >> 24);

				CToolInfo info;

				m_tool_tip.GetToolInfo(info, this);
				info.lpszText = value.GetBuffer(255);
				m_tool_tip.SetToolInfo(&info);
				value.ReleaseBuffer();
				m_tool_tip.Activate(TRUE);
				m_tool_tip.Update();
				tool_tip_shown = true;
				break;
			}

			x += m_plates[plate_index].m_bitmap.bmWidth * zoom + k_plate_spacing;
		}
	}

	if (!tool_tip_shown)
	{
		m_tool_tip.Activate(FALSE);
	}
}

BOOL bitmap_view::PreTranslateMessage(MSG* message)
{
	m_tool_tip.RelayEvent(message);
	return CFormView::PreTranslateMessage(message);
}
