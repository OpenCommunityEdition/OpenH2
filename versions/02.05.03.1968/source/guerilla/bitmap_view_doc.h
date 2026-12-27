#ifndef __BITMAP_VIEW_DOC_H__
#define __BITMAP_VIEW_DOC_H__
#pragma once

/* ---------- headers */

#include <afxtempl.h>

/* ---------- constants */

enum
{
	NUMBER_OF_BITMAP_VIEW_PLATES = 2
};

/* ---------- types */

class bitmap_view_doc : public CDocument
{
protected:
	bitmap_view_doc();
	DECLARE_DYNCREATE(bitmap_view_doc)

public:
	virtual ~bitmap_view_doc();

	virtual void Serialize(CArchive& archive);
	virtual BOOL OnOpenDocument(LPCTSTR path_name);

	CArray<HBITMAP, HBITMAP> bitmaps[NUMBER_OF_BITMAP_VIEW_PLATES];
	CArray<void*, void*> bitmap_bits[NUMBER_OF_BITMAP_VIEW_PLATES];
	long unknown_A0;
	long unknown_A4;

protected:
	virtual BOOL OnNewDocument()
	{
		return TRUE;
	}

	DECLARE_MESSAGE_MAP()
};

#endif // __BITMAP_VIEW_DOC_H__
