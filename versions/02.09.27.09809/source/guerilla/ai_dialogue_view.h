#ifndef __AI_DIALOGUE_VIEW_H__
#define __AI_DIALOGUE_VIEW_H__
#pragma once

/* ---------- headers */

#include <set>

#include "guerilla/GridCtrl.h"
#include "guerilla/wave_out_player.h"

/* ---------- types */

class c_ai_dialogue_document;
class c_sound_permutation_field_cell;

/* The table of the dialogue editor: a row for each permutation of the sounds of the document. The names of its members are not known. */
class c_ai_dialogue_view : public CView
{
	DECLARE_DYNCREATE(c_ai_dialogue_view)

protected:
	c_ai_dialogue_view();

public:
	virtual ~c_ai_dialogue_view();

	c_ai_dialogue_document* GetDocument() { return (c_ai_dialogue_document*)m_pDocument; }

	void play(c_sound_permutation_field_cell* cell);

	virtual BOOL PreCreateWindow(CREATESTRUCT& create_struct);
	virtual void OnInitialUpdate();

protected:
	virtual void OnDraw(CDC* dc);
	virtual void OnUpdate(CView* sender, LPARAM hint, CObject* hint_object);
	virtual BOOL OnPreparePrinting(CPrintInfo* print_info);
	virtual void OnBeginPrinting(CDC* dc, CPrintInfo* print_info);
	virtual void OnEndPrinting(CDC* dc, CPrintInfo* print_info);

	afx_msg void OnEditPaste();
	afx_msg void OnEditCopy();
	afx_msg BOOL OnFileSave(UINT id);
	afx_msg void OnSizing(UINT side, LPRECT rectangle);
	afx_msg void OnSize(UINT type, int width, int height);
	afx_msg void OnSetFocus(CWnd* old_window);
	afx_msg void OnDestroy();
	afx_msg void OnEndLabelEdit(NMHDR* notification, LRESULT* result);

	DECLARE_MESSAGE_MAP()

private:
	static void sound_notify_callback(void* user_data, long tag_index, long message);
	static int CALLBACK compare_cells(LPARAM first, LPARAM second, LPARAM user_data);

	void sound_notify(long tag_index, long message);
	void add_sound(bool is_new, long tag_index);
	void remove_sound(long tag_index);
	void remove_all_sounds();
	void rebuild();

	/* the sounds with rows, and those that were opened because they were changed here */
	std::set<long> m_sounds;
	std::set<long> m_opened_sounds;
	std::set<long> m_unused_sounds;

	CGridCtrl m_grid;
	c_wave_out_player m_player;
	bool m_ignore_notifications;
};

#endif // __AI_DIALOGUE_VIEW_H__
