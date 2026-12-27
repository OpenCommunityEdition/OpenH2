#ifndef __FIELD_DIALOG_H__
#define __FIELD_DIALOG_H__
#pragma once

/* ---------- constants */

enum
{
	MAXIMUM_STATIC_TEXTS_PER_FIELD_DIALOG = 16
};

/* ---------- types */

class field_dialog;
class field_information;
class tag_view_interface;

struct field_dialog_static_text
{
	field_dialog_static_text();
	field_dialog_static_text(const field_dialog* dialog, const CWnd* window);

	CString text;
	CRect rect;
	UINT format;
};

class field_dialog : public CDialog
{
	DECLARE_DYNAMIC(field_dialog)

public:
	field_dialog();
	virtual ~field_dialog();

	virtual bool reset_field_info(field_information* field_info);
	virtual int create(CWnd* parent, field_information* field_info) = 0;
	virtual int update(int save_and_validate);
	virtual void postprocess();
	virtual bool child_modified(field_information* child_field_info);

	static bool expert_mode;

protected:
	friend class tag_view_interface;
	friend class tag_view;

	virtual bool can_be_modified();
	virtual bool can_field_name_be_modified(const wchar_t* name);
	virtual int post_create_initialize(tag_view_interface* view);
	virtual int size_recursive(tag_view_interface* view, CPoint* position);
	virtual void set_height(int height);
	virtual void enable_control(CWnd* window);
	virtual void SetModifiedFlag();

	int create(CWnd* parent, UINT template_id, field_information* field_info, short field_type);
	void set_field_parent(tag_view_interface* parent);
	void CheckEnablement(CDataExchange* data_exchange);
	bool is_visible();
	field_dialog* get_parent_field_dialog();

	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* message);
	virtual void PostNcDestroy();

	afx_msg void OnEnable(BOOL enable);
	afx_msg void OnPaint();
	afx_msg void OnWindowPosChanging(WINDOWPOS* window_position);

	DECLARE_MESSAGE_MAP()

	field_dialog* m_next_field_dialog;
	field_information* field_info;
	CToolTipCtrl* m_tool_tip;
	BOOL m_created;
	tag_view_interface* m_field_parent;
	field_dialog_static_text m_static_texts[MAXIMUM_STATIC_TEXTS_PER_FIELD_DIALOG];
	short m_static_text_count;
	COLORREF m_color;
	bool m_position_locked;
	CPoint m_position;
};

#endif // __FIELD_DIALOG_H__
