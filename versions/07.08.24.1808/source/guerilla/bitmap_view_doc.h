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

/* The bitmaps of one tag: without and with their alpha channel shown as color. */
class c_bitmap_doc_plate
{
public:
	bool load(wchar_t const *name);

	CArray<CBitmap, CBitmap const&> bitmaps[NUMBER_OF_BITMAP_VIEW_PLATES];
	CArray<void*, void*> bitmap_bits[NUMBER_OF_BITMAP_VIEW_PLATES];
};

class bitmap_view_doc : public CDocument
{
protected:
	bitmap_view_doc();
	DECLARE_DYNCREATE(bitmap_view_doc)

public:
	virtual ~bitmap_view_doc();

	virtual BOOL OnOpenDocument(LPCTSTR path_name);
	virtual void Serialize(CArchive& archive);
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dump_context) const;

	bool add_tag(unsigned long group_tag, wchar_t const *name);
	void reload_tag(long tag_index);

	static void tag_changed(void *user_data, long tag_index, long message);

	CArray<long> tag_indices;
	CArray<c_bitmap_doc_plate, c_bitmap_doc_plate const&> plates;
	long maximum_bitmap_count;

protected:
	virtual BOOL OnNewDocument()
	{
		return TRUE;
	}

	DECLARE_MESSAGE_MAP()
};

#endif // __BITMAP_VIEW_DOC_H__
