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
	virtual BOOL OnOpenDocument(LPCTSTR lpszPathName);
	virtual void SetPathName(LPCTSTR path_name, BOOL add_to_mru);

	void open_tag(char const *path_name);

	void set_parent_frame(multi_tag_frame *frame)
	{
		match_assert("..\\..\\source\\guerilla\\multi_tag_document.h", 27, !parent_frame);
		parent_frame = frame;
	}

	multi_tag_frame *get_parent_frame() const
	{
		return parent_frame;
	}

	unsigned long get_group_tag() const
	{
		return group_tag;
	}

protected:
	virtual BOOL OnNewDocument();
	virtual BOOL SaveModified();

	afx_msg void OnFileSave();
	afx_msg void OnFileSaveAs()
	{
	}

	DECLARE_MESSAGE_MAP()

private:
	multi_tag_frame *parent_frame;
	CString unknown_54;
	unsigned long group_tag;
};

#endif // __MULTI_TAG_DOCUMENT_H__
