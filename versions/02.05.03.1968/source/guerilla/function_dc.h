#ifndef __FUNCTION_DC_H__
#define __FUNCTION_DC_H__
#pragma once

/* ---------- types */

class c_function_dc : public CDC
{
public:
	c_function_dc(CDC* dc, const CSize& size, const CSize& border);
	virtual ~c_function_dc();

	void clear();

private:
	CRect m_bounds;
	CBitmap m_bitmap;
	CBitmap* m_old_bitmap;
};

#endif // __FUNCTION_DC_H__
