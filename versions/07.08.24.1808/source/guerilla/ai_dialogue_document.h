#ifndef __AI_DIALOGUE_DOCUMENT_H__
#define __AI_DIALOGUE_DOCUMENT_H__
#pragma once

/* ---------- headers */

#include <deque>
#include <map>
#include <set>

/* ---------- types */

/* A dialogue tag with all its sound tags: the document of the dialogue editor. The names of its members are not known. */
class c_ai_dialogue_document : public CDocument
{
	DECLARE_DYNCREATE(c_ai_dialogue_document)

protected:
	c_ai_dialogue_document();

public:
	virtual ~c_ai_dialogue_document();

	virtual BOOL OnNewDocument();
	virtual BOOL OnOpenDocument(LPCTSTR path);
	virtual BOOL OnSaveDocument(LPCTSTR path);
	virtual BOOL DoSave(LPCTSTR path, BOOL replace = TRUE);

	void open_sounds(bool update_views);
	void close_sounds();
	void set_sound_modified(long tag_index);

	long m_tag_index;
	std::deque<long> m_sounds;

	/* the sounds that are marked as new, and the element of the dialogue tag of each of them */
	std::map<long, long> m_new_sound_elements;
	std::set<long> m_new_sounds;

	std::set<long> m_modified_sounds;

protected:
	DECLARE_MESSAGE_MAP()
};

#endif // __AI_DIALOGUE_DOCUMENT_H__
