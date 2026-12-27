#ifndef __TAG_DOCUMENT_H__
#define __TAG_DOCUMENT_H__
#pragma once

/* ---------- headers */

#include <deque>
#include <boost/shared_ptr.hpp>

#include "guerilla/tag_information.h"
#include "guerilla/tags_source_safe.h"

/* ---------- types */

class tag_document;

class tag_document_undo_state
{
public:
	virtual tag_document_undo_state* revert(tag_document* document) = 0;
	virtual ~tag_document_undo_state() {}

	virtual bool is_complete()
	{
		return true;
	}
};

typedef boost::shared_ptr<tag_document_undo_state> tag_document_undo_state_ptr;
typedef std::deque<tag_document_undo_state_ptr> tag_document_undo_stack;

class tag_document : public CDocument, public tag_doc_interface
{
	DECLARE_DYNCREATE(tag_document)

public:
	tag_document();
	virtual ~tag_document();

	virtual BOOL OnNewDocument();
	virtual BOOL OnOpenDocument(LPCTSTR lpszPathName);
	virtual BOOL OnSaveDocument(LPCTSTR lpszPathName);
	virtual void DeleteContents();
	virtual void SetPathName(LPCTSTR path, BOOL add_to_mru = TRUE);
	virtual void SetModifiedFlag(BOOL modified = TRUE);
	virtual BOOL SaveModified();
	virtual void set_modified();

	void add_undo_state(tag_document_undo_state* undo_state);

	/* what can be undone later: call them before the change; the names are guesses */
	void add_edit_undo(field_dialog* dialog, field_information* field);
	void add_block_delete_all_undo(block_information* block);
	void add_block_insert_undo(block_information* block, long previous_index, bool with_data);
	void add_block_delete_undo(block_information* block);

	BOOL tag_import(char const* path);
	int synchronize_block_states(int save);
	void reset_title();
	bool can_undo();
	bool can_redo();
	void undo();
	void redo();

	afx_msg void OnFileFindReferrentTags();

	static int import_hack;
	static int multi_import_hack;

	tag_information m_tag_information;
	boost::shared_ptr<tag_source_safe_object> m_source_safe_object;

protected:
	void revert_state(tag_document_undo_stack* source_stack, tag_document_undo_stack* dest_stack);

	afx_msg void OnFileSave();
	afx_msg void OnFileSaveAs();
	afx_msg void OnFileExport();
	afx_msg void OnFileRefresh();
	afx_msg void OnFileDropObject();
	afx_msg void OnUpdateFileSave(CCmdUI* command_ui);

	DECLARE_MESSAGE_MAP()

	friend void update_tag_document(void* document, long tag_index, long unused);

	bool m_updating;
	tag_document_undo_stack m_undo_stack;
	tag_document_undo_stack m_redo_stack;
	BOOL m_imported;
};

#endif // __TAG_DOCUMENT_H__
