/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "tool/tags_interface.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(multi_tag_document, CDocument)

BEGIN_MESSAGE_MAP(multi_tag_document, CDocument)
	ON_COMMAND(ID_FILE_SAVE, OnFileSave)
	ON_COMMAND(ID_FILE_SAVE_AS, OnFileSaveAs)
END_MESSAGE_MAP()

/* ---------- code */

multi_tag_document::multi_tag_document() :
	parent_frame(NULL),
	group_tag(NONE)
{
}

multi_tag_document::~multi_tag_document()
{
}

BOOL multi_tag_document::OnNewDocument()
{
	return FALSE;
}

BOOL multi_tag_document::OnOpenDocument(LPCTSTR lpszPathName)
{
	char const *name = tag_name_strip_path(lpszPathName);
	CString group_name(name);
	int length = strrchr(name, '.') - name;

	if (length >= 0)
	{
		group_name = group_name.Left(length);
		if (strrchr(group_name, '.'))
		{
			group_name = strrchr(group_name, '.') + 1;
		}
	}

	tag_group const *group = tags_interface::find_tag_group(group_name);
	if (group)
	{
		group_tag = group->group_tag;
	}
	SetPathName(lpszPathName, TRUE);

	return group != NULL;
}

void multi_tag_document::SetPathName(LPCTSTR path_name, BOOL add_to_mru)
{
	CDocument::SetPathName(path_name, add_to_mru);
	SetTitle(CString(tag_group_get(group_tag)->name) + " tags");
}

void multi_tag_document::Serialize(CArchive &archive)
{
}

BOOL multi_tag_document::SaveModified()
{
	return parent_frame->try_to_close();
}

void multi_tag_document::OnFileSave()
{
	match_assert(".\\multi_tag_document.cpp", 119, parent_frame);
	parent_frame->save_modified_tags();
}

void multi_tag_document::open_tag(char const *path_name)
{
	parent_frame->open_tag(path_name);
}
