/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_drag_drop.h"

#include "memory/static_arrays.h"

#include <atlcom.h>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_drag_drop.cpp"

/* ---------- globals */

extern c_static_string<256> g_temporary_string;

/* ---------- types */

/* The programs have the names of the two classes, but not those of their members. */
class c_editor_drop_target_wrapper :
	public CComObjectRootEx<CComMultiThreadModel>,
	public IDropTarget
{
public:
	BEGIN_COM_MAP(c_editor_drop_target_wrapper)
		COM_INTERFACE_ENTRY(IDropTarget)
	END_COM_MAP()

	void set_drop_target(editor_drop_target_interface *editor_drop_target)
	{
		match_assert(THIS_FILE, 21, editor_drop_target);

		m_drop_target = editor_drop_target;
	}

	STDMETHOD(DragEnter)(IDataObject *data_object, DWORD key_state, POINTL point, DWORD *effect)
	{
		*effect = DROPEFFECT_MOVE;

		return S_OK;
	}

	STDMETHOD(DragOver)(DWORD key_state, POINTL point, DWORD *effect)
	{
		*effect = DROPEFFECT_MOVE;

		return S_OK;
	}

	STDMETHOD(DragLeave)()
	{
		return S_OK;
	}

	STDMETHOD(Drop)(IDataObject *data_object, DWORD key_state, POINTL point, DWORD *effect)
	{
		return S_OK;
	}

private:
	editor_drop_target_interface *m_drop_target;
	long m_unused; /* the object has four more bytes that no function touches */
};

class c_editor_drop_data_source :
	public CComObjectRootEx<CComMultiThreadModel>,
	public IDropSource,
	public IDataObject
{
public:
	void set_drop_data(editor_drop_data_interface *editor_data)
	{
		match_assert(THIS_FILE, 75, editor_data);

		m_drop_data = editor_data;
	}

	/* IDropSource */
	STDMETHOD(QueryContinueDrag)(BOOL escape_pressed, DWORD key_state)
	{
		if (escape_pressed)
		{
			return DRAGDROP_S_CANCEL;
		}

		if (!(key_state & MK_LBUTTON))
		{
			return DRAGDROP_S_DROP;
		}

		return S_OK;
	}

	STDMETHOD(GiveFeedback)(DWORD effect)
	{
		return DRAGDROP_S_USEDEFAULTCURSORS;
	}

	/* IDataObject */
	STDMETHOD(GetData)(FORMATETC *format, STGMEDIUM *medium)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(GetDataHere)(FORMATETC *format, STGMEDIUM *medium)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(QueryGetData)(FORMATETC *format)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(GetCanonicalFormatEtc)(FORMATETC *format_in, FORMATETC *format_out)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(SetData)(FORMATETC *format, STGMEDIUM *medium, BOOL release)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(EnumFormatEtc)(DWORD direction, IEnumFORMATETC **enumerator)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(DAdvise)(FORMATETC *format, DWORD flags, IAdviseSink *sink, DWORD *connection)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(DUnadvise)(DWORD connection)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(EnumDAdvise)(IEnumSTATDATA **enumerator)
	{
		return E_NOTIMPL;
	}

private:
	editor_drop_data_interface *m_drop_data;
};

/* ---------- code */

void editor_register_drop_target(HWND window, editor_drop_target_interface *drop_target)
{
	match_line_base(153);

	match_assert(THIS_FILE, __LINE__Var + 1, drop_target);

	CComObject<c_editor_drop_target_wrapper> *drop_target_wrapper;
	HRESULT hr = CComObject<c_editor_drop_target_wrapper>::CreateInstance(&drop_target_wrapper);

	match_vassert(THIS_FILE, __LINE__Var + 5, SUCCEEDED(hr) && drop_target_wrapper, g_temporary_string.print("editor_register_drop_target failed: hr(0x%08x), wrapper(%p)", hr, drop_target_wrapper));

	drop_target_wrapper->set_drop_target(drop_target);
	hr = ::RegisterDragDrop(window, drop_target_wrapper);
}

void editor_revoke_drop_target(HWND window)
{
	::RevokeDragDrop(window);
}

void editor_do_drag_drop(editor_drop_data_interface *drop_data)
{
	match_line_base(174);

	match_assert(THIS_FILE, __LINE__Var + 1, drop_data);

	DWORD final_effect = DROPEFFECT_NONE;
	CComObjectStack<c_editor_drop_data_source> drop_data_source;

	drop_data_source.set_drop_data(drop_data);
	::DoDragDrop(&drop_data_source, &drop_data_source, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &final_effect);
}
