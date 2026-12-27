/* ---------- headers */

#include "stdafx.h"
#include "guerilla/function_dc.h"

/* ---------- code */

c_function_dc::c_function_dc(CDC* dc, const CSize& size, const CSize& border) :
	m_bounds(CPoint(border.cx / -2, border.cy / -2), CSize(size.cx + border.cx, size.cy + border.cy))
{
	CreateCompatibleDC(dc);
	m_bitmap.CreateCompatibleBitmap(dc, size.cx + border.cx, size.cy + border.cy);
	m_old_bitmap = SelectObject(&m_bitmap);
	SetWindowOrg(border.cx / -2, border.cy / -2);
	FillSolidRect(&m_bounds, RGB(0, 0, 0));
}

c_function_dc::~c_function_dc()
{
	SelectObject(m_old_bitmap);
}

void c_function_dc::clear()
{
	FillSolidRect(&m_bounds, RGB(0, 0, 0));
}
