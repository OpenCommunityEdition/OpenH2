/* ---------- headers */

#include "stdafx.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "tool/tags_interface.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\multi_tag_document.cpp";

#define SOURCE_FILE ".\\multi_tag_document.cpp"

/* ---------- message map */

#define new match_debug_new(26)
IMPLEMENT_DYNCREATE(multi_tag_document, CDocument)
#undef new

multi_tag_document::multi_tag_document() :
	parent_frame(NULL),
	group_tag(NONE)
{
}

multi_tag_document::~multi_tag_document()
{
}

BEGIN_MESSAGE_MAP(multi_tag_document, CDocument)
	ON_COMMAND(ID_FILE_SAVE, OnFileSave)
	ON_COMMAND(ID_FILE_SAVE_AS, OnFileSaveAs)
END_MESSAGE_MAP()

/* ---------- code */

void multi_tag_document::AssertValid() const
{
	CDocument::AssertValid();
}

void multi_tag_document::Dump(CDumpContext &dump_context) const
{
	CDocument::Dump(dump_context);
}

void multi_tag_document::Serialize(CArchive &archive)
{
	if (archive.IsStoring())
	{
	}
	else
	{
	}
}

BOOL multi_tag_document::OnNewDocument()
{
	match_afx_assert(THIS_FILE, 82, FALSE);

	return FALSE;
}

BOOL multi_tag_document::OnOpenDocument(LPCTSTR lpszPathName)
{
	c_string_converter lpszPathName_resolved(lpszPathName);
	CStringA group_name(tag_name_strip_path(lpszPathName_resolved.get_utf8()));
	int length = strrchr(group_name, '.') - (char const *)group_name;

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

	architect_set_override_directory(lpszPathName_resolved.get_wide());
	architect_set_root_directory(lpszPathName_resolved.get_wide());
	SetPathName(lpszPathName, TRUE);

	return group != NULL;
}

void multi_tag_document::open_tag(wchar_t const *path_name)
{
	match_afx_assert(THIS_FILE, 122, parent_frame);
	parent_frame->open_tag(path_name);
}

void multi_tag_document::OnFileSave()
{
	match_assert(SOURCE_FILE, 128, parent_frame != NULL);
	parent_frame->save_modified_tags();
}

BOOL multi_tag_document::SaveModified()
{
	return parent_frame->try_to_close();
}

void multi_tag_document::SetPathName(LPCTSTR path_name, BOOL add_to_mru)
{
	CDocument::SetPathName(path_name, add_to_mru);

	tag_group const *group = tag_group_get(group_tag);

	SetTitle(CString(group ? group->name : " ") + _T(" ") + c_string_resource(77).c_str());
}
