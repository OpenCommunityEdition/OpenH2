#ifndef __MULTI_TAG_DOCUMENT_H__
#define __MULTI_TAG_DOCUMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class multi_tag_frame;

class multi_tag_document : public CDocument
{
protected:
	multi_tag_document();

	DECLARE_DYNCREATE(multi_tag_document)

public:
	virtual ~multi_tag_document();

	virtual void Serialize(CArchive &archive);
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext &dump_context) const;
	virtual BOOL OnOpenDocument(LPCTSTR lpszPathName);
	virtual void SetPathName(LPCTSTR path_name, BOOL add_to_mru);

	void open_tag(wchar_t const *path_name);

	void set_parent_frame(multi_tag_frame *frame)
	{
		match_assert("e:\\h2v\\main\\source\\h2guerilla\\multi_tag_document.h", 27, !parent_frame);
		parent_frame = frame;
	}

	multi_tag_frame *parent_frame;
	unsigned long group_tag;

protected:
	virtual BOOL OnNewDocument();
	virtual BOOL SaveModified();

	afx_msg void OnFileSave();
	afx_msg void OnFileSaveAs()
	{
	}

	DECLARE_MESSAGE_MAP()
};

#endif // __MULTI_TAG_DOCUMENT_H__
