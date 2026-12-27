#ifndef __TAG_FRAME_H__
#define __TAG_FRAME_H__
#pragma once

/* ---------- headers */

#include "guerilla/base_guerilla_child_frame.h"

/* ---------- types */

/* Shows the remote commands of a tag above its fields. Their view is only hidden when the frame is not split, so that it keeps its state. */
class c_tag_frame_splitter : public CSplitterWnd
{
public:
	c_tag_frame_splitter() :
		m_remote_view(NULL)
	{
		m_cxSplitter = m_cySplitter = 4;
		m_cxSplitterGap = m_cySplitterGap = 4;
		m_cxBorderShare = m_cyBorderShare = 0;
		m_cxBorder = m_cyBorder = 2;
	}

	void set_dynamic_view_class(CRuntimeClass* view_class)
	{
		m_pDynamicViewClass = view_class;
	}

	virtual BOOL CreateView(int row, int column, CRuntimeClass* view_class, SIZE size, CCreateContext* context);
	virtual void DeleteView(int row, int column);
	virtual BOOL SplitRow(int position);
	virtual void DeleteRow(int row);

private:
	CWnd* m_remote_view;
};

class tag_frame : public base_guerilla_child_frame
{
	DECLARE_DYNCREATE(tag_frame)

public:
	tag_frame();
	virtual ~tag_frame();

	virtual BOOL OnCreateClient(LPCREATESTRUCT create_struct, CCreateContext* context);
	virtual void save_preferences(structured_resource_node& node);
	virtual void load_preferences(const structured_resource_node& node);

	void toggle_split();

protected:
	afx_msg void OnUpdateViewRemoteCommandView(CCmdUI* command_ui);
	afx_msg void OnViewRemoteCommandView();

	DECLARE_MESSAGE_MAP()

private:
	c_tag_frame_splitter m_splitter;
	bool m_split;
};

#endif // __TAG_FRAME_H__
