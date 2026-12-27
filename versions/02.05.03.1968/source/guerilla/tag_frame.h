#ifndef __TAG_FRAME_H__
#define __TAG_FRAME_H__
#pragma once

/* ---------- headers */

#include "guerilla/base_guerilla_child_frame.h"

/* ---------- types */

class c_tag_frame_splitter : public CSplitterWnd
{
public:
	c_tag_frame_splitter()
	{
		m_cxSplitter = m_cySplitter = 4;
		m_cxSplitterGap = m_cySplitterGap = 4;
		m_cxBorderShare = m_cyBorderShare = 0;
		m_cxBorder = m_cyBorder = 2;
	}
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

protected:
	afx_msg void OnSetFocus(CWnd* old_window);

	DECLARE_MESSAGE_MAP()

private:
	c_tag_frame_splitter m_splitter;
	bool m_split;
};

#endif // __TAG_FRAME_H__
