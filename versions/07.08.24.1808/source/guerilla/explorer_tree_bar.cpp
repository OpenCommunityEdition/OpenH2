/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_frame.h"
#include "guerilla/explorer_tree_bar.h"
#include "cseries/cseries_windows.h"
#include "guerilla/counting_iterator.h"
#include "guerilla/explorer_bar_node.h"
#include "guerilla/guerilla_application.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/modify_filter_dialog.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"
#include "toolbox/full_iterator.h"

#include <algorithm>
#include <functional>
#include <iterator>

#include <atlcom.h>
#include <shlwapi.h>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\explorer_tree_bar.cpp";

#define SOURCE_FILE ".\\explorer_tree_bar.cpp"

/* ---------- types */

/* compares a member of an element with a value */
template<typename t_type, typename t_member, typename t_compare>
class member_compare_val_t
{
public:
	member_compare_val_t(t_member t_type::* member, t_member const& value) :
		m_value(value),
		m_member(member)
	{
	}

	bool operator()(t_type const& element) const
	{
		return t_compare()(m_value, element.*m_member);
	}

private:
	t_member m_value;
	t_member t_type::* m_member;
};

template<typename t_type, typename t_member>
inline member_compare_val_t<t_type, t_member, std::equal_to<t_member> > member_compare_val(t_member t_type::* member, t_member const& value)
{
	return member_compare_val_t<t_type, t_member, std::equal_to<t_member> >(member, value);
}

/* the order of the directories of a node, which are known by their index, and of names of directories */
struct directory_name_compare
{
	directory_name_compare(boost::shared_ptr<node_directory> directory) :
		directory(directory)
	{
	}

	bool operator()(unsigned long index, CAtlString const& name) const
	{
		return name > directory->directories[index]->get_name();
	}

	bool operator()(CAtlString const& name, unsigned long index) const
	{
		return name < directory->directories[index]->get_name();
	}

	/* the other two are asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(CAtlString const& a, CAtlString const& b) const
	{
		return a < b;
	}

	bool operator()(unsigned long a, unsigned long b) const
	{
		return CAtlString(directory->directories[a]->get_name()) < CAtlString(directory->directories[b]->get_name());
	}

	boost::shared_ptr<node_directory> directory;
};

/* the same for files */
struct file_name_compare
{
	file_name_compare(boost::shared_ptr<node_directory> directory) :
		directory(directory)
	{
	}

	bool operator()(unsigned long index, CAtlString const& name) const
	{
		return directory->files[index].name < name;
	}

	bool operator()(CAtlString const& name, unsigned long index) const
	{
		return name < directory->files[index].name;
	}

	/* the other two are asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(CAtlString const& a, CAtlString const& b) const
	{
		return a < b;
	}

	bool operator()(unsigned long a, unsigned long b) const
	{
		return CAtlString(directory->files[a].name) < CAtlString(directory->files[b].name);
	}

	boost::shared_ptr<node_directory> directory;
};

/* finds the item of a path in the tree; also the order of the names of files and directories */
struct directory_path_matcher
{
public:
	directory_path_matcher(explorer_tree_bar* bar, bool exact) :
		bar(bar),
		exact(exact)
	{
	}

	HTREEITEM find_item(wchar_t const* path);

	bool operator()(boost::shared_ptr<node_directory> const& directory, wchar_t const* name) const
	{
		return _wcsicmp(static_cast<wchar_t const*>(bar->m_node_names[directory->name_index]) + 1, name) < 0;
	}

	bool operator()(node_file const& file, wchar_t const* name) const
	{
		return _wcsicmp(bar->m_node_names[file.name_index], name) < 0;
	}

	/* asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(boost::shared_ptr<node_directory> const& a, boost::shared_ptr<node_directory> const& b) const
	{
		return _wcsicmp(bar->m_node_names[a->name_index], bar->m_node_names[b->name_index]) < 0;
	}

	bool operator()(node_file const& a, node_file const& b) const
	{
		return _wcsicmp(bar->m_node_names[a.name_index], bar->m_node_names[b.name_index]) < 0;
	}

	/* asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(wchar_t const* name, boost::shared_ptr<node_directory> const& directory) const
	{
		return -(_wcsicmp(static_cast<wchar_t const*>(bar->m_node_names[directory->name_index]) + 1, name)) < 0;
	}

	/* asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(wchar_t const* name, node_file const& file) const
	{
		return -(_wcsicmp(bar->m_node_names[file.name_index], name)) < 0;
	}

private:
	HTREEITEM find_item_recursive(node_directory const& directory, CAtlString const& path);

	explorer_tree_bar* bar;
	bool exact;
};

/* saves and loads which directories are expanded and what is visible */
struct directory_expanded_state
{
	directory_expanded_state(explorer_tree_bar* bar) :
		bar(bar),
		tree(&this->bar->m_tree)
	{
	}

	void save(structured_resource_node& node);
	void save_recursive(boost::shared_ptr<node_directory> const& directory, structured_resource_node& node);
	bool load(structured_resource_node const& node);
	bool load_recursive(node_directory& directory, structured_resource_node const& node);

	explorer_tree_bar* bar;
	CTreeCtrl* tree;
};

class tag_reference_data_source :
	public CComObjectRootEx<CComMultiThreadModel>,
	public IDropSource
{
public:
	STDMETHOD(QueryContinueDrag)(BOOL escape_pressed, DWORD key_state);
	STDMETHOD(GiveFeedback)(DWORD effect);
};

_COM_SMARTPTR_TYPEDEF(IDragSourceHelper, IID_IDragSourceHelper);

/* ---------- prototypes */

/* guerilla 0x567f50: true for scenarios, bitmaps, shaders and some more. The name is a guess. */
bool editor_can_open_tag_group(unsigned long group_tag);

int CALLBACK compare_tree_items(LPARAM a, LPARAM b, LPARAM bar);

/* ---------- globals */

static bool oops = false;

/* ---------- message map */

#define new match_debug_new(71)
IMPLEMENT_DYNCREATE(explorer_tree_bar, CDialog)
#undef new

BEGIN_MESSAGE_MAP(explorer_tree_bar, CDialog)
	ON_WM_WINDOWPOSCHANGED()
	ON_NOTIFY(NM_DBLCLK, IDC_EXPLORER_TREE, OnLButtonDblClk)
	ON_NOTIFY(NM_CUSTOMDRAW, IDC_EXPLORER_TREE, OnTreeCustomDraw)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_CREATE()
	ON_NOTIFY(TVN_ITEMEXPANDING, IDC_EXPLORER_TREE, OnItemExpandingTree)
	ON_NOTIFY(TVN_SELCHANGED, IDC_EXPLORER_TREE, OnSelChangedTree)
	ON_NOTIFY(NM_CLICK, IDC_EXPLORER_TREE, OnClickTree)
	ON_NOTIFY(TVN_SELCHANGING, IDC_EXPLORER_TREE, OnSelChangingTree)
	ON_NOTIFY(TVN_ITEMEXPANDED, IDC_EXPLORER_TREE, OnItemExpandedTree)
	ON_WM_DESTROY()
	ON_NOTIFY(NM_SETFOCUS, IDC_EXPLORER_TREE, OnSetFocusTree)
	ON_NOTIFY(TVN_GETDISPINFO, IDC_EXPLORER_TREE, OnGetDispInfoTree)
	ON_CBN_SELENDOK(IDC_FILTER_LIST, OnApplyFilter)
	ON_BN_CLICKED(IDC_MODIFY_FILTER, OnModifyFilterButton)
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	ON_COMMAND(ID_EDIT_COPY, OnEditCopy)
	ON_NOTIFY(NM_RETURN, IDC_EXPLORER_TREE, OnReturn)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
END_MESSAGE_MAP()

/* ---------- code */

explorer_tree_bar::explorer_tree_bar() :
	m_filters_changed(true)
{
	m_completion_port = NULL;
	m_read_directory_changes = (read_directory_changes_function)get_library_procedure("kernel32.dll", "ReadDirectoryChangesW");
	m_active_filter_index = NONE;
	m_last_selected_item = NULL;
	unknown_234 = false;
}

explorer_tree_bar::~explorer_tree_bar()
{
}

CSize explorer_tree_bar::CalcDynamicLayout(int length, DWORD mode)
{
	if ((mode & LM_VERTDOCK) || (mode & LM_HORZDOCK))
	{
		CRect parent_rect;

		GetParent()->GetWindowRect(parent_rect);
		m_docked_size.cy = parent_rect.Height();

		return m_docked_size;
	}

	if (mode & LM_MRUWIDTH)
	{
		return m_floating_size;
	}

	if (mode & LM_LENGTHY)
	{
		m_floating_size.cy = length;

		return CSize(m_floating_size.cx, length);
	}
	else
	{
		m_docked_size.cx = length;
		m_floating_size.cx = length;

		return CSize(length, m_floating_size.cy);
	}
}

void explorer_tree_bar::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_FILTER_LIST, m_filter_list);
	DDX_Control(data_exchange, IDC_EXPLORER_TREE, m_tree);
}

void explorer_tree_bar::OnCancel()
{
	AfxGetMainWnd()->SetFocus();
}

void explorer_tree_bar::OnOK()
{
	OnReturn(NULL, NULL);
}

void explorer_tree_bar::OnWindowPosChanged(WINDOWPOS* window_position)
{
	CDialog::OnWindowPosChanged(window_position);

	if (IsWindow(m_tree.m_hWnd))
	{
		CRect tree_rect;

		m_tree.GetWindowRect(tree_rect);
		ScreenToClient(tree_rect);
		m_tree.SetWindowPos(NULL, 0, 0, window_position->cx - 2 * tree_rect.left, window_position->cy - 2 * tree_rect.top, SWP_NOMOVE | SWP_NOZORDER);
	}
}

void explorer_tree_bar::OnActivateItems(LRESULT* result)
{
	if (result)
	{
		*result = 0;
	}

	for (full_const_iterator<std::set<HTREEITEM> > iter(m_selected_items.begin(), m_selected_items.end()); iter; ++iter)
	{
		HTREEITEM item = *iter.operator->(); // 2007 always goes through operator->, never through operator* of full_iterator
		CRect rc;

		m_tree.GetItemRect(item, &rc, FALSE);
		m_tree.InvalidateRect(&rc, FALSE);

		if (item)
		{
			if (item_is_tag(item))
			{
				open_tag(item);

				if (result)
				{
					*result = 1;
				}
			}
			else if (item_is_directory(item))
			{
				m_tree.Expand(item, TVE_TOGGLE);
			}
		}
	}
}

void explorer_tree_bar::OnLButtonDblClk(NMHDR* notification, LRESULT* result)
{
	CPoint pt;
	UINT flags;

	GetCursorPos(&pt);
	m_tree.ScreenToClient(&pt);

	HTREEITEM item = m_tree.HitTest(pt, &flags);

	if (flags & TVHT_ONITEMBUTTON)
	{
		m_tree.Expand(item, TVE_TOGGLE);
	}
	else
	{
		OnActivateItems(result);
	}
}

void explorer_tree_bar::OnReturn(NMHDR* notification, LRESULT* result)
{
	if (m_tree.GetSafeHwnd() == ::GetFocus())
	{
		OnActivateItems(NULL);
	}
}

void explorer_tree_bar::OnTreeCustomDraw(NMHDR* notification, LRESULT* result)
{
	NMTVCUSTOMDRAW* custom_draw = (NMTVCUSTOMDRAW*)notification;

	*result = CDRF_DODEFAULT;

	if (custom_draw->nmcd.dwDrawStage & CDDS_ITEM)
	{
		HTREEITEM item = (HTREEITEM)custom_draw->nmcd.dwItemSpec;

		if (item)
		{
			if (m_selected_items.find(item) != m_selected_items.end())
			{
				if (GetFocus()->GetSafeHwnd() == m_tree.GetSafeHwnd())
				{
					custom_draw->clrTextBk = GetSysColor(COLOR_HIGHLIGHT);

					if (m_tree.GetItemState(item, TVIS_STATEIMAGEMASK) & TVIS_STATEIMAGEMASK)
					{
						custom_draw->clrText = RGB(0, 255, 255);
					}
					else
					{
						custom_draw->clrText = GetSysColor(COLOR_HIGHLIGHTTEXT);
					}
				}
				else if (custom_draw->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT)
				{
					CRect rc;
					CDC* dc = CDC::FromHandle(custom_draw->nmcd.hdc);

					m_tree.GetItemRect(item, &rc, TRUE);

					int saved_dc = dc->SaveDC();
					CBrush br;
					CPen pen;

					pen.CreatePen(PS_SOLID, 1, GetSysColor(COLOR_HIGHLIGHT));
					br.CreateStockObject(NULL_BRUSH);
					dc->SelectObject(&br);
					dc->SelectObject(&pen);
					dc->Rectangle(&rc);
					dc->RestoreDC(saved_dc);
				}
			}
			else
			{
				custom_draw->clrTextBk = GetSysColor(COLOR_WINDOW);

				if (m_tree.GetItemState(item, TVIS_STATEIMAGEMASK) & TVIS_STATEIMAGEMASK)
				{
					custom_draw->clrText = RGB(153, 153, 153);
				}
				else
				{
					custom_draw->clrText = GetSysColor(COLOR_WINDOWTEXT);
				}
			}
		}

		*result = CDRF_NOTIFYPOSTPAINT;
	}
	else
	{
		*result = CDRF_NOTIFYITEMDRAW;
	}
}

BOOL explorer_tree_bar::item_is_tag(HTREEITEM item)
{
	long name_index = m_tree.GetItemData(item);

	return m_node_names[name_index][0] != '\\';
}

BOOL explorer_tree_bar::item_is_directory(HTREEITEM item)
{
	long name_index = m_tree.GetItemData(item);

	return m_node_names[name_index][0] == '\\';
}

void explorer_tree_bar::open_tag(HTREEITEM item)
{
	CDocument* document = AfxGetApp()->OpenDocumentFile(c_string_converter(get_item_path(item)).get_wide());

	if (document)
	{
		POSITION pos = document->GetFirstViewPosition();

		while (pos)
		{
			CView* view = document->GetNextView(pos);

			view->SetFocus();
		}
	}
}

node_file* explorer_tree_bar::tag_from_item(HTREEITEM item)
{
	node_file* result = NULL;

	if (item_is_tag(item))
	{
		boost::shared_ptr<node_directory> item_parent = item_directory_map[m_tree.GetParentItem(item)];

		match_assert(SOURCE_FILE, 434, item_parent);

		std::deque<node_file>::iterator begin = item_parent->files.begin();
		std::deque<node_file>::iterator end = item_parent->files.end();
		std::deque<node_file>::iterator iter = std::find_if(begin, end, member_compare_val(&node_base::tree_item, item));

		if (iter != end)
		{
			result = &*iter;
		}
	}

	return result;
}

/* shows the folder of tags in which the path lies, when it is none of the usual ones */
void explorer_tree_bar::add_custom_root(wchar_t const* path)
{
	if (path)
	{
		if (wcsstr(c_string_converter(path).get_wide(), c_string_converter(architect_personal_directory()).get_wide()) ||
			wcsstr(c_string_converter(path).get_wide(), c_string_converter(architect_tools_directory()).get_wide()))
		{
			return;
		}

		CString path_root(path);
		int tags_offset = path_root.Find(_T("\\tags"));

		if (tags_offset != NONE)
		{
			path_root = path_root.Left(tags_offset);
		}

		if (std::find(m_custom_roots.begin(), m_custom_roots.end(), path_root) == m_custom_roots.end())
		{
			m_custom_roots.push_back(path_root);

			boost::shared_ptr<node_directory> custom_root_info;

			m_custom_directories.push_back(custom_root_info);
			refresh_entire_tree();
		}
	}
}

void explorer_tree_bar::initialize_tree_data()
{
	TCHAR folder_path[260];

	m_tree.DeleteAllItems();
	oops = true;
	m_selected_items.clear();
	m_node_names.clear();

	while (!m_free_node_names.empty())
	{
		m_free_node_names.pop();
	}

	m_tools_directory.reset();
	m_personal_directory.reset();
	item_directory_map.clear();
	oops = false;

	m_tools_root_item = NULL;
	m_tools_directory.reset(match_debug_new(502) node_directory(&m_tree));
	m_personal_root_item = NULL;
	m_personal_directory.reset(match_debug_new(505) node_directory(&m_tree));
	m_last_custom_root_item = NULL;

	for (long index = 0; index < m_custom_roots.size(); index++)
	{
		_stprintf_s(folder_path, NUMBEROF(folder_path), _T("%s\\%s"), m_custom_roots[index], _T("tags"));
		m_custom_directories[index].reset(match_debug_new(518) node_directory(&m_tree));
		m_last_custom_root_item = insert_folder(NULL, m_last_custom_root_item, folder_path, m_custom_directories[index]);
	}

	_stprintf_s(folder_path, NUMBEROF(folder_path), _T("%s\\%s"), c_string_converter(architect_personal_directory()).get_wide(), _T("tags"));
	m_personal_root_item = insert_folder(NULL, NULL, folder_path, m_personal_directory);
	_stprintf_s(folder_path, NUMBEROF(folder_path), _T("%s\\%s"), c_string_converter(architect_tools_directory()).get_wide(), _T("tags"));
	m_tools_root_item = insert_folder(NULL, m_personal_root_item, folder_path, m_tools_directory);
	m_tree.Expand(m_personal_root_item, TVE_EXPAND);
	m_tree.Expand(m_tools_root_item, TVE_EXPAND);
}

BOOL explorer_tree_bar::OnInitDialog()
{
	CDialog::OnInitDialog();
	UpdateData(FALSE);
	GetDlgItem(IDC_EXPLORER_FILTER_LABEL)->SetWindowText(c_string_resource(44).c_str());
	GetDlgItem(IDC_MODIFY_FILTER)->SetWindowText(c_string_resource(43).c_str());

	DWORD style = m_tree.GetStyle();

	if (m_tree_images.Create(IDB_TREEIMAGES, 16, 0, CLR_DEFAULT))
	{
		m_tree.SetImageList(&m_tree_images, TVSIL_NORMAL);

		if (m_read_directory_changes)
		{
			m_completion_port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
		}

		initialize_tree_data();
		reset_filter_list();

		if (SHGetDesktopFolder(&m_desktop_folder) != S_OK)
		{
			match_assert(SOURCE_FILE, 562, 0);
		}

		if (SHGetMalloc(&m_shell_allocator) != S_OK)
		{
			match_assert(SOURCE_FILE, 565, 0);
		}
	}
	else
	{
		AfxMessageBox(c_string_resource(45).c_str(), MB_ICONEXCLAMATION);
	}

	return TRUE;
}

void explorer_tree_bar::OnPaint()
{
	CPaintDC dc(this);
}

BOOL explorer_tree_bar::OnEraseBkgnd(CDC* dc)
{
	return CDialog::OnEraseBkgnd(dc);
}

int explorer_tree_bar::OnCreate(LPCREATESTRUCT create)
{
	if (CDialog::OnCreate(create) == -1)
	{
		return -1;
	}

	return 0;
}

void explorer_tree_bar::OnItemExpandedTree(NMHDR* notification, LRESULT* result)
{
	NMTREEVIEW* tree_view = (NMTREEVIEW*)notification;
	TVITEM item = tree_view->itemNew;

	item.mask = TVIF_HANDLE | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
	item.iImage ^= 1;
	item.iSelectedImage ^= 1;
	m_tree.SetItem(&item);
	*result = 0;
}

void explorer_tree_bar::OnItemExpandingTree(NMHDR* notification, LRESULT* result)
{
	NMTREEVIEW* tree_view = (NMTREEVIEW*)notification;

	if (!(tree_view->itemNew.state & TVIS_EXPANDEDONCE))
	{
		populate_tree_item(tree_view->itemNew.hItem);
	}

	if (tree_view->action == TVE_EXPAND)
	{
		filter_directory(item_directory_map[tree_view->itemNew.hItem], TVIS_EXPANDED);
	}

	*result = 0;
}

void explorer_tree_bar::filter_directory(boost::shared_ptr<node_directory>& directory, DWORD parent_state)
{
	if ((m_tree.GetItemState(directory->tree_item, TVIS_EXPANDED | TVIS_EXPANDEDONCE) | parent_state) & (TVIS_EXPANDED | TVIS_EXPANDEDONCE))
	{
		std::for_each(directory->directories.begin(), directory->directories.end(), boost::bind(&explorer_tree_bar::filter_directory, this, _1, 0));

		HTREEITEM parent = directory->tree_item;
		HTREEITEM insert_after = directory->directories.size() ? directory->directories.back()->tree_item : (directory->files.size() ? directory->files.front().tree_item : TVI_LAST);

		full_iterator<std::deque<node_file> > iter(directory->files.begin(), directory->files.end());

		while (iter)
		{
			node_file& file = *iter.operator->();

			if (file_is_visible(file))
			{
				if (!file.tree_item)
				{
					insert_file(parent, insert_after, NULL, &file);
				}

				match_assert(SOURCE_FILE, 654, file.tree_item);
				insert_after = file.tree_item;
			}
			else if (file.tree_item)
			{
				m_tree.DeleteItem(file.tree_item);
				file.tree_item = NULL;
			}

			++iter;
		}
	}
}

bool explorer_tree_bar::file_is_visible(node_file const& file) const
{
	tag_filter const* filter = m_active_filter_index != NONE ? &m_filters[m_active_filter_index] : NULL;

	return !filter || std::binary_search(filter->group_tags.begin(), filter->group_tags.end(), file.group_tag);
}

CAtlString explorer_tree_bar::get_item_path(HTREEITEM item)
{
	CAtlString path;

	while (item)
	{
		path = CAtlString(m_tree.GetItemText(item)) + _T("\\") + path;
		item = m_tree.GetNextItem(item, TVGN_PARENT);
	}

	path.TrimRight('\\');

	return path;
}

HTREEITEM explorer_tree_bar::get_item_from_path(wchar_t const* path)
{
	CAtlString true_path(path);

	if (!PathIsRelative(path))
	{
		CAtlString root_directory;

		GetCurrentDirectory(MAX_PATH, root_directory.GetBuffer(MAX_PATH + 1));
		root_directory.ReleaseBuffer(MAX_PATH);

		CAtlString temp_path;

		PathRelativePathTo(temp_path.GetBuffer(MAX_PATH + 1), root_directory, FILE_ATTRIBUTE_DIRECTORY, path, 0);
		temp_path.ReleaseBuffer();
		PathCanonicalize(true_path.GetBuffer(MAX_PATH + 1), temp_path);
		true_path.ReleaseBuffer();
	}

	return directory_path_matcher(this, true).find_item(true_path);
}

HTREEITEM directory_path_matcher::find_item(wchar_t const* path)
{
	HTREEITEM item = find_item_recursive(*bar->m_personal_directory, path);

	if (!item)
	{
		item = find_item_recursive(*bar->m_tools_directory, path);
	}

	return item;
}

HTREEITEM directory_path_matcher::find_item_recursive(node_directory const& directory, CAtlString const& path)
{
	HTREEITEM result = NULL;
	CAtlString dir_name(path);
	CAtlString sub_path;
	int separator = dir_name.Find('\\');

	if (separator != NONE)
	{
		dir_name = path.Left(separator);
		sub_path = path.Mid(separator + 1);
	}

	CAtlString const& directory_name = bar->m_node_names[directory.name_index];

	if (!exact || !_wcsicmp(dir_name, static_cast<wchar_t const*>(directory_name) + 1))
	{
		if (sub_path.IsEmpty())
		{
			result = directory.tree_item;
		}
		else
		{
			CAtlString sub_path_prefix;
			int next_separator = sub_path.Find('\\');

			if (next_separator != NONE)
			{
				sub_path_prefix = sub_path.Left(next_separator);
			}
			else
			{
				sub_path_prefix = sub_path;
			}

			std::deque<boost::shared_ptr<node_directory> >::const_iterator end = directory.directories.end();
			std::deque<boost::shared_ptr<node_directory> >::const_iterator iter = std::lower_bound(directory.directories.begin(), end, sub_path_prefix, *this);

			if (iter != end)
			{
				result = find_item_recursive(**iter, sub_path);
			}
		}

		if (!result)
		{
			std::deque<node_file>::const_iterator end = directory.files.end();
			std::deque<node_file>::const_iterator iter = std::lower_bound(directory.files.begin(), end, sub_path, *this);

			if (iter != end && (!exact || !_wcsicmp(bar->m_node_names[iter->name_index], sub_path)))
			{
				result = iter->tree_item;
			}
		}
	}

	return result;
}

/* finds the item of a path or, when there is none, the one that is closest to it */
HTREEITEM explorer_tree_bar::find_nearest_item(wchar_t const* path)
{
	HTREEITEM item = directory_path_matcher(this, true).find_item(path);

	if (!item)
	{
		item = directory_path_matcher(this, false).find_item(path);
	}

	return item;
}

/* directories stand before files. Nothing calls it: the name is a guess. */
int CALLBACK compare_tree_items(LPARAM a, LPARAM b, LPARAM bar)
{
	explorer_tree_bar* explorer = (explorer_tree_bar*)bar;
	CAtlString const& name_a = explorer->m_node_names[a];
	CAtlString const& name_b = explorer->m_node_names[b];
	int result = 0;
	bool a_is_directory = name_a[0] == '\\';
	bool b_is_directory = name_b[0] == '\\';

	if (a_is_directory == b_is_directory)
	{
		result = _wcsicmp(name_a, name_b);
	}
	else if (a_is_directory == b_is_directory)
	{
		result = 0;
	}
	else if (a_is_directory)
	{
		result = -1;
	}
	else if (b_is_directory)
	{
		result = 1;
	}

	return result;
}

/* fills an item that has no children yet. Nothing calls it: the name is a guess. */
void explorer_tree_bar::populate_new_tree_item(HTREEITEM item)
{
	boost::shared_ptr<node_directory> directory = item_directory_map[item];

	match_assert(SOURCE_FILE, 865, directory);

	CAtlString path = get_item_path(item);

	directory->open(c_string_converter(path).get_utf8(), m_completion_port, m_read_directory_changes);

	std::vector<CAtlString> directory_names;
	std::vector<CAtlString> file_names;
	long found_count = 0;

	{
		CFileFind file_find;
		BOOL found = file_find.FindFile(path + _T("\\*.*"));

		while (found)
		{
			found = file_find.FindNextFile();

			if (!file_find.IsDots())
			{
				++found_count;

				CAtlString file_name = file_find.GetFileName();

				file_name.MakeLower();

				if (file_find.IsDirectory())
				{
					directory_names.push_back(file_name);
				}
				else
				{
					file_names.push_back(file_name);
				}
			}
		}

		file_find.Close();
	}

	std::sort(directory_names.begin(), directory_names.end());
	std::sort(file_names.begin(), file_names.end());

	for (long index = 0, count = directory_names.size(); index < count; ++index)
	{
		CAtlString file_name = directory_names[index];

		directory->directories.push_back(boost::shared_ptr<node_directory>(match_debug_new(922) node_directory(&m_tree)));

		boost::shared_ptr<node_directory> new_directory = directory->directories.back();

		insert_folder(item, TVI_LAST, file_name, new_directory);
	}

	for (long index = 0, count = file_names.size(); index < count; ++index)
	{
		CAtlString file_name = file_names[index];
		wchar_t const* extension = wcsrchr(file_name, '.');

		if (extension)
		{
			++extension;

			tag_group const* group = tags_interface::find_tag_group(c_string_converter(extension).get_utf8());

			if (group)
			{
				directory->files.push_back(node_file(&m_tree, group->group_tag));

				node_file& file = directory->files.back();

				insert_file(item, TVI_LAST, file_name, &file);
			}
		}
	}

	TVITEM tvi;

	tvi.mask = TVIF_HANDLE | TVIF_CHILDREN;
	tvi.hItem = item;
	tvi.cChildren = found_count != 0;
	m_tree.SetItem(&tvi);
}

void explorer_tree_bar::populate_tree_item(HTREEITEM item)
{
	boost::shared_ptr<node_directory> directory = item_directory_map[item];

	match_assert(SOURCE_FILE, 1006, directory);

	CAtlString path = get_item_path(item);
	std::vector<CAtlString> directory_names;
	std::vector<CAtlString> file_names;
	long found_count = 0;

	{
		CFileFind file_find;
		BOOL found = file_find.FindFile(path + _T("\\*.*"));

		while (found)
		{
			found = file_find.FindNextFile();

			if (!file_find.IsDots())
			{
				++found_count;

				CAtlString file_name = file_find.GetFileName();

				file_name.MakeLower();

				if (file_find.IsDirectory())
				{
					directory_names.push_back(file_name);
				}
				else
				{
					wchar_t const* extension = wcsrchr(file_name, '.');

					if (extension)
					{
						++extension;

						tag_group const* group = tags_interface::find_tag_group(c_string_converter(extension).get_utf8());

						if (group && editor_can_open_tag_group(group->group_tag))
						{
							file_names.push_back(file_name);
						}
					}
				}
			}
		}

		file_find.Close();
	}

	std::sort(directory_names.begin(), directory_names.end());
	std::sort(file_names.begin(), file_names.end());

	if (directory->directories.size())
	{
		std::vector<long> deleted_directory_indices(directory->directories.size());
		std::vector<long>::iterator del_dir_end = std::set_difference(make_counting_iterator(0), make_counting_iterator(directory->directories.size()), directory_names.begin(), directory_names.end(), deleted_directory_indices.begin(), directory_name_compare(directory));
		long removed_count = 0;

		for (std::vector<long>::iterator old_dir_iter = deleted_directory_indices.begin(); old_dir_iter != del_dir_end; ++old_dir_iter, ++removed_count)
		{
			long index = *old_dir_iter - removed_count;

			remove_directory(directory->directories[index]);
			directory->directories.erase(directory->directories.begin() + index);
		}
	}

	if (directory->files.size())
	{
		std::vector<long> deleted_file_indices(directory->files.size());
		std::vector<long>::iterator del_file_end = std::set_difference(make_counting_iterator(0), make_counting_iterator(directory->files.size()), file_names.begin(), file_names.end(), deleted_file_indices.begin(), file_name_compare(directory));
		long removed_count = 0;

		for (std::vector<long>::iterator old_file_iter = deleted_file_indices.begin(); old_file_iter != del_file_end; ++old_file_iter, ++removed_count)
		{
			long index = *old_file_iter - removed_count;

			remove_file(&directory->files[index]);
			directory->files.erase(directory->files.begin() + index);
		}
	}

	{
		std::vector<CAtlString> new_directory_names(directory_names.size());
		std::vector<CAtlString>::iterator new_dir_end = std::set_difference(directory_names.begin(), directory_names.end(), make_counting_iterator(0), make_counting_iterator(directory->directories.size()), new_directory_names.begin(), directory_name_compare(directory));
		long index = 0;

		for (std::vector<CAtlString>::iterator new_dir_iter = new_directory_names.begin(); new_dir_iter != new_dir_end; ++new_dir_iter)
		{
			CAtlString file_name = *new_dir_iter;
			long insert_index = index;

			if (index < directory->directories.size())
			{
				counting_iterator insert_iter = std::upper_bound(make_counting_iterator(index), make_counting_iterator(directory->directories.size()), file_name, directory_name_compare(directory));

				insert_index = *insert_iter;
			}

			HTREEITEM insert_after = TVI_FIRST;

			if (insert_index > 0 && insert_index <= directory->directories.size())
			{
				insert_after = directory->directories[insert_index - 1]->tree_item;
			}

			boost::shared_ptr<node_directory> new_directory(match_debug_new(1169) node_directory(&m_tree));

			directory->directories.insert(directory->directories.begin() + insert_index, new_directory);
			insert_folder(item, insert_after, file_name, new_directory);
			index = insert_index + 1;
		}
	}

	{
		std::vector<CAtlString> new_file_names(file_names.size());
		std::vector<CAtlString>::iterator new_file_end = std::set_difference(file_names.begin(), file_names.end(), make_counting_iterator(0), make_counting_iterator(directory->files.size()), new_file_names.begin(), file_name_compare(directory));
		long index = 0;
		HTREEITEM last_directory = directory->directories.size() ? directory->directories.back()->tree_item : TVI_FIRST;

		for (std::vector<CAtlString>::iterator new_file_iter = new_file_names.begin(); new_file_iter != new_file_end; ++new_file_iter)
		{
			CAtlString file_name = *new_file_iter;
			wchar_t const* extension = wcsrchr(file_name, '.');

			if (extension)
			{
				++extension;

				tag_group const* group = tags_interface::find_tag_group(c_string_converter(extension).get_utf8());

				if (group)
				{
					long insert_index = index;

					if (index < directory->files.size())
					{
						counting_iterator insert_iter = std::upper_bound(make_counting_iterator(index), make_counting_iterator(directory->files.size()), file_name, file_name_compare(directory));

						insert_index = *insert_iter;
					}

					HTREEITEM insert_after = last_directory;

					if (insert_index > 0 && insert_index <= directory->files.size())
					{
						insert_after = directory->files[insert_index - 1].tree_item;
					}

					directory->files.insert(directory->files.begin() + insert_index, node_file(&m_tree, group->group_tag));

					node_file& file = directory->files[insert_index];

					insert_file(item, insert_after, file_name, &file);
					index = insert_index + 1;
				}
			}
		}
	}

	TVITEM tvi;

	tvi.mask = TVIF_HANDLE | TVIF_CHILDREN;
	tvi.hItem = item;
	tvi.cChildren = found_count != 0;
	m_tree.SetItem(&tvi);
	directory->watch_changes(m_read_directory_changes);
}

long explorer_tree_bar::add_node_name(CAtlString name)
{
	long index = NONE;

	if (!m_free_node_names.empty())
	{
		index = m_free_node_names.top();
		m_free_node_names.pop();
		m_node_names[index] = name;
	}
	else
	{
		index = m_node_names.size();
		m_node_names.push_back(CAtlString(name));
	}

	return index;
}

HTREEITEM explorer_tree_bar::insert_folder(HTREEITEM parent, HTREEITEM insert_after, wchar_t const* name, boost::shared_ptr<node_directory> directory)
{
	TVINSERTSTRUCT tv_insert;

	match_assert(SOURCE_FILE, 1284, directory);

	directory->name = CAtlString('\\') + name;
	directory->name_index = add_node_name(directory->name);

	tv_insert.hParent = parent;
	tv_insert.hInsertAfter = insert_after;
	tv_insert.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_PARAM | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
	tv_insert.item.pszText = LPSTR_TEXTCALLBACK;
	tv_insert.item.lParam = directory->name_index;
	tv_insert.item.cChildren = 1;
	tv_insert.item.iImage = FLAG(_folder_image_source_control_bit);
	tv_insert.item.iSelectedImage = FLAG(_folder_image_source_control_bit);

	directory->tree_item = m_tree.InsertItem(&tv_insert);
	item_directory_map[directory->tree_item] = directory;

	return directory->tree_item;
}

void explorer_tree_bar::remove_directory(boost::shared_ptr<node_directory> directory)
{
	if (item_directory_map.find(directory->tree_item) != item_directory_map.end())
	{
		match_assert(SOURCE_FILE, 1312, item_directory_map[directory->tree_item]==directory);

		m_free_node_names.push(directory->name_index);
		m_tree.DeleteItem(directory->tree_item);
		item_directory_map.erase(directory->tree_item);
	}

	for (long index = 0, count = directory->directories.size(); index < count; ++index)
	{
		remove_directory(directory->directories[index]);
	}

	for (long index = 0, count = directory->files.size(); index < count; ++index)
	{
		remove_file(&directory->files[index]);
	}

	return;
}

HTREEITEM explorer_tree_bar::insert_file(HTREEITEM parent, HTREEITEM insert_after, wchar_t const* name, node_file* file)
{
	TVINSERTSTRUCT tv_insert;

	match_assert(SOURCE_FILE, 1338, file != NULL);
	match_assert(SOURCE_FILE, 1339, file->group_tag!=NONE);

	if (name)
	{
		file->name = name;
		file->name_index = add_node_name(file->name);
	}
	else
	{
		match_assert(SOURCE_FILE, 1348, file->name_index!=NONE);
	}

	tv_insert.hParent = parent;
	tv_insert.hInsertAfter = insert_after;
	tv_insert.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_PARAM | TVIF_STATE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
	tv_insert.item.pszText = LPSTR_TEXTCALLBACK;
	tv_insert.item.lParam = file->name_index;
	tv_insert.item.cChildren = 0;
	tv_insert.item.state = 0;
	tv_insert.item.stateMask = TVIS_STATEIMAGEMASK | TVIS_OVERLAYMASK;
	tv_insert.item.iImage = _tag_image;
	tv_insert.item.iSelectedImage = _tag_image;

	file->tree_item = m_tree.InsertItem(&tv_insert);

	CFileFind path;

	if (path.FindFile(get_item_path(file->tree_item)))
	{
		path.FindNextFile();

		if (path.IsReadOnly() == TRUE)
		{
			m_tree.SetItemState(file->tree_item, INDEXTOSTATEIMAGEMASK(1), TVIS_STATEIMAGEMASK);
		}
	}

	return file->tree_item;
}

void explorer_tree_bar::remove_file(node_file* file)
{
	if (file->tree_item)
	{
		m_tree.DeleteItem(file->tree_item);
	}

	if (file->name_index != NONE)
	{
		m_free_node_names.push(file->name_index);
	}
}

BOOL explorer_tree_bar::PreTranslateMessage(MSG* message)
{
	if (message->message == WM_LBUTTONDBLCLK)
	{
		CPoint pt(message->pt);

		MapWindowPoints(&m_tree, &pt, 1);

		CRect rc;

		m_tree.GetClientRect(&rc);

		if (rc.PtInRect(pt))
		{
			OnLButtonDblClk(NULL, NULL);

			return TRUE;
		}
	}

	HACCEL accelerator = LoadAccelerators(AfxGetApp()->m_hInstance, MAKEINTRESOURCE(IDR_EXPLORER_ACCELERATOR));

	if (accelerator)
	{
		if (TranslateAccelerator(m_hWnd, accelerator, message))
		{
			return TRUE;
		}
	}
	else if (AfxGetMainWnd()->PreTranslateMessage(message))
	{
		return TRUE;
	}

	return CDialog::PreTranslateMessage(message);
}

void explorer_tree_bar::OnSelChangingTree(NMHDR* notification, LRESULT* result)
{
	NMTREEVIEW* tree_view = (NMTREEVIEW*)notification;

	m_old_item_selected = (tree_view->itemOld.state & TVIS_SELECTED) != 0;
	m_new_item_selected = (tree_view->itemNew.state & TVIS_SELECTED) != 0;
	*result = 0;
}

void explorer_tree_bar::OnSelChangedTree(NMHDR* notification, LRESULT* result)
{
	NMTREEVIEW* tree_view = (NMTREEVIEW*)notification;

	if (GetKeyState(VK_SHIFT) & 0x8000)
	{
		select_item_range(m_last_selected_item, tree_view->itemNew.hItem);
	}
	else if (GetKeyState(VK_CONTROL) & 0x8000)
	{
		select_item(tree_view->itemOld.hItem, m_old_item_selected);
		select_item(tree_view->itemNew.hItem, !m_new_item_selected);
	}
	else
	{
		m_last_selected_item = tree_view->itemNew.hItem;
		clear_selection();
		select_item(m_last_selected_item, TRUE);
	}

	*result = 0;
}

void explorer_tree_bar::select_item(HTREEITEM item, BYTE selected)
{
	if (selected)
	{
		m_selected_items.insert(item);
	}
	else
	{
		m_selected_items.erase(item);
	}

	m_tree.SetItemState(item, selected ? TVIS_SELECTED : 0, TVIS_SELECTED);
}

void explorer_tree_bar::select_item_range(HTREEITEM first_item, HTREEITEM last_item)
{
	clear_selection();

	if (!first_item || !last_item)
	{
		return;
	}

	if (first_item == last_item)
	{
		select_item(first_item, TRUE);
	}
	else
	{
		CRect rc1;
		CRect rc2;

		m_tree.GetItemRect(first_item, &rc1, FALSE);
		m_tree.GetItemRect(last_item, &rc2, FALSE);

		if (rc2.top < rc1.top)
		{
			std::swap(first_item, last_item);
		}

		while (first_item != last_item)
		{
			select_item(first_item, TRUE);
			first_item = m_tree.GetNextVisibleItem(first_item);
		}

		select_item(first_item, TRUE);
	}
}

void explorer_tree_bar::clear_selection()
{
	for (full_const_iterator<std::set<HTREEITEM> > iter(m_selected_items.begin(), m_selected_items.end()); iter; ++iter)
	{
		HTREEITEM item = *iter.operator->();

		if (item)
		{
			m_tree.SetItemState(item, 0, TVIS_SELECTED);
		}
	}

	m_selected_items.clear();
}

void explorer_tree_bar::OnClickTree(NMHDR* notification, LRESULT* result)
{
	HTREEITEM item = m_tree.GetSelectedItem();
	CPoint pt;

	GetCursorPos(&pt);
	m_tree.ScreenToClient(&pt);

	if (m_tree.HitTest(pt) == item)
	{
		BYTE control_released = !(GetKeyState(VK_CONTROL) & 0x8000);

		select_item(item, control_released || !(m_tree.GetItemState(item, TVIS_SELECTED) & TVIS_SELECTED));
	}

	*result = 0;
}

void explorer_tree_bar::OnDestroy()
{
	CDialog::OnDestroy();
}

void explorer_tree_bar::OnSetFocusTree(NMHDR* notification, LRESULT* result)
{
	*result = 0;
}

void explorer_tree_bar::refresh_entire_tree()
{
	structured_resource_document temp_explorer_state(NULL);

	initialize_tree_data();

	if (m_filters_changed)
	{
		m_filters.clear();
	}
}

BOOL explorer_tree_bar::update_idle()
{
	BOOL result = FALSE;
	DWORD bytes_read;
	ULONG_PTR completion_key;
	OVERLAPPED* overlapped;

	while (GetQueuedCompletionStatus(m_completion_port, &bytes_read, &completion_key, &overlapped, 0))
	{
		HTREEITEM item = (HTREEITEM)completion_key;
		boost::shared_ptr<node_directory> directory = item_directory_map[item];
		CAtlString path = get_item_path(item);

		if (directory)
		{
			populate_tree_item(item);
		}
	}

	return !result;
}

void explorer_tree_bar::OnGetDispInfoTree(NMHDR* notification, LRESULT* result)
{
	match_assert(SOURCE_FILE, 1672, !oops);

	NMTVDISPINFO* display_information = (NMTVDISPINFO*)notification;

	if (display_information->item.mask & TVIF_TEXT)
	{
		long name_index = display_information->item.lParam;
		CAtlString const& node_name = m_node_names[name_index];
		wchar_t const* name = node_name;

		if (*name == '\\')
		{
			++name;
		}

		display_information->item.pszText = const_cast<wchar_t*>(name);
	}

	*result = 0;
}

void explorer_tree_bar::save_preferences(structured_resource_node& node)
{
	directory_expanded_state(this).save(node);
	node[L"ACTIVE_FILTER"] << (m_active_filter_index != NONE ? m_filters[m_active_filter_index].name : CAtlString(""));

	if (m_filters_changed)
	{
		structured_resource_document filter_docs(_T("prefs\\tag_filters.xml"));
		structured_resource_node& root = filter_docs.edit_data();

		full_const_iterator<std::deque<tag_filter> > iter(m_filters.begin(), m_filters.end());

		while (iter)
		{
			structured_resource_node::iterator filter_node = root.add_child(L"FILTER");

			(*filter_node)[L"NAME"] << iter->name;

			full_const_iterator<std::vector<unsigned long> > tag_iter(iter->group_tags.begin(), iter->group_tags.end());

			while (tag_iter)
			{
				*filter_node->add_child(L"TAG") << *tag_iter.operator->();
				++tag_iter;
			}

			++iter;
		}

		filter_docs.save_data();
	}
}

void directory_expanded_state::save(structured_resource_node& node)
{
	save_recursive(bar->m_personal_directory, node);

	HTREEITEM item = tree->GetFirstVisibleItem();
	CAtlString path = bar->get_item_path(item ? item : tree->GetRootItem());

	node[L"FIRST_VISIBLE_ITEM"] << path;
}

void directory_expanded_state::save_recursive(boost::shared_ptr<node_directory> const& directory, structured_resource_node& node)
{
	if (tree->GetItemState(directory->tree_item, TVIS_EXPANDED) & TVIS_EXPANDED)
	{
		structured_resource_node::iterator path_node = node.add_child(L"EXPANDED_PATH");

		(*path_node)[L"NODE_NAME"] << bar->m_node_names[directory->name_index];
		std::for_each(directory->directories.begin(), directory->directories.end(), boost::bind(&directory_expanded_state::save_recursive, this, _1, boost::ref(*path_node)));
	}
}

void explorer_tree_bar::load_preferences(structured_resource_node const& node)
{
	if (m_filters_changed)
	{
		try
		{
			structured_resource_document filter_docs(_T("prefs\\tag_filters.xml"));
			structured_resource_node const* root = filter_docs.load_data();

			if (root)
			{
				structured_resource_node::const_iterator filter_node = root->get_first_child(L"FILTER");

				for (; filter_node; ++filter_node)
				{
					m_filters.push_back(tag_filter());

					tag_filter& filter = m_filters.back();

					(*filter_node)[L"NAME"] >> filter.name;

					for (structured_resource_node::const_iterator tag_node = filter_node->get_first_child(L"TAG"); tag_node; ++tag_node)
					{
						unsigned long new_tag;

						*tag_node >> new_tag;
						filter.group_tags.push_back(new_tag);
					}
				}

				m_filters_changed = false;
			}
		}
		catch (...)
		{
		}
	}

	reset_filter_list();
	directory_expanded_state(this).load(node);

	CAtlString active_filter_name;

	node[L"ACTIVE_FILTER"] >> active_filter_name;

	if (active_filter_name.GetLength())
	{
		m_filter_list.SelectString(-1, active_filter_name);
		OnApplyFilter();
	}
}

bool directory_expanded_state::load(structured_resource_node const& node)
{
	bool result = load_recursive(*bar->m_personal_directory, node[L"EXPANDED_PATH"]);

	{
		CAtlString path;

		node[L"FIRST_VISIBLE_ITEM"] >> path;

		HTREEITEM item = bar->find_nearest_item(path);

		tree->EnsureVisible(item);
	}

	return result;
}

bool directory_expanded_state::load_recursive(node_directory& directory, structured_resource_node const& node)
{
	bool matches;

	{
		CAtlString const& directory_name = bar->m_node_names[directory.name_index];
		CAtlString stored_name;

		node[L"NODE_NAME"] >> stored_name;
		matches = stored_name == directory_name;
	}

	if (matches)
	{
		bar->m_tree.Expand(directory.tree_item, TVE_EXPAND);

		std::deque<boost::shared_ptr<node_directory> >::iterator iter = directory.directories.begin();
		std::deque<boost::shared_ptr<node_directory> >::iterator end = directory.directories.end();
		structured_resource_node::const_iterator child_path_iter = node.get_first_child(L"EXPANDED_PATH");
		structured_resource_node::const_iterator node_end;
		CAtlString stored_child_name;

		while (child_path_iter != node_end && iter != end)
		{
			CAtlString const& directory_name = bar->m_node_names[(*iter)->name_index];

			if (stored_child_name.IsEmpty())
			{
				(*child_path_iter)[L"NODE_NAME"] >> stored_child_name;
			}

			if (load_recursive(**iter, *child_path_iter) || directory_name >= stored_child_name)
			{
				stored_child_name.Empty();
				++child_path_iter;
			}

			++iter;
		}
	}

	return matches;
}

void explorer_tree_bar::OnApplyFilter()
{
	m_active_filter_index = PIN(m_filter_list.GetCurSel(), 0, m_filters.size() + 1) - 1;
	apply_filter();
}

void explorer_tree_bar::OnModifyFilterButton()
{
	modify_filter_dialog dlg;

	dlg.filters.resize(m_filters.size());
	std::copy(m_filters.begin(), m_filters.end(), dlg.filters.begin());

	if (dlg.DoModal() == IDOK)
	{
		m_filters.resize(dlg.filters.size());
		std::copy(dlg.filters.begin(), dlg.filters.end(), m_filters.begin());
		reset_filter_list();
		m_filters_changed = true;
	}
}

void explorer_tree_bar::apply_filter()
{
	filter_directory(m_personal_directory, 0);
	filter_directory(m_tools_directory, 0);
}

void explorer_tree_bar::reset_filter_list()
{
	CString last_filter_name;

	if (m_filter_list.GetCurSel() != CB_ERR)
	{
		m_filter_list.GetLBText(m_filter_list.GetCurSel(), last_filter_name);
	}

	m_filter_list.ResetContent();
	m_filter_list.AddString(c_string_resource(46).c_str());

	full_const_iterator<std::deque<tag_filter> > iter(m_filters.begin(), m_filters.end());

	while (iter)
	{
		m_filter_list.AddString(iter->name);
		++iter;
	}

	if (m_filter_list.SelectString(-1, last_filter_name) == CB_ERR)
	{
		m_filter_list.SetCurSel(0);
	}

	apply_filter();
}

void explorer_tree_bar::OnBeginDragTree(NMHDR* notification, LRESULT* result)
{
	NMTREEVIEW* tree_view = (NMTREEVIEW*)notification;
	HTREEITEM item = tree_view->itemNew.hItem;

	if (m_selected_items.size() == 1 && item && item_is_tag(item))
	{
		CComPtr<IDataObject> srpDataObject;

		if (get_item_data_object(item, &srpDataObject))
		{
			DWORD final_effect = DROPEFFECT_NONE;
			CComObjectStack<tag_reference_data_source> tag_reference;
			IDragSourceHelperPtr drag_helper;

			drag_helper.CreateInstance(CLSID_DragDropHelper);

			if (drag_helper.GetInterfacePtr())
			{
				CRect item_rect;
				UINT indent = m_tree.GetIndent();
				long depth = 0;
				HTREEITEM parent = item;

				while (parent)
				{
					++depth;
					parent = m_tree.GetNextItem(parent, TVGN_PARENT);
				}

				CRect text_rect;

				m_tree.GetItemRect(item, &item_rect, FALSE);
				m_tree.GetItemRect(item, &text_rect, TRUE);

				CFont* font = m_tree.GetFont();
				CDC* desktop_dc = GetDesktopWindow()->GetDC();
				CBitmap bmp;

				bmp.CreateCompatibleBitmap(desktop_dc, item_rect.Width(), item_rect.Height());

				{
					CDC dc;

					dc.CreateCompatibleDC(desktop_dc);

					CBitmap* old_bitmap = dc.SelectObject(&bmp);

					{
						CBrush br;

						br.CreateSolidBrush(GetSysColor(CLR_DEFAULT));
						dc.FillRect(CRect(0, 0, item_rect.Width(), item_rect.Height()), &br);
					}

					m_tree_images.Draw(&dc, 2, CPoint(indent * (depth + 1), 0), ILD_TRANSPARENT);
					text_rect.OffsetRect(-item_rect.TopLeft());
					dc.SelectObject(font);
					dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
					dc.SetBkColor(GetSysColor(COLOR_HIGHLIGHT));
					dc.SetBkMode(OPAQUE);
					dc.DrawText(m_tree.GetItemText(item), &text_rect, 0);
					dc.SelectObject(old_bitmap);
				}

				CPoint border_offset;

				{
					CRect win_rect;

					m_tree.GetWindowRect(&win_rect);
					m_tree.ScreenToClient(&win_rect);
					border_offset = win_rect.TopLeft();
				}

				SHDRAGIMAGE shdi;

				shdi.crColorKey = CLR_DEFAULT;
				shdi.hbmpDragImage = bmp;
				shdi.ptOffset = CPoint(CPoint(tree_view->ptDrag) - item_rect.TopLeft());
				shdi.sizeDragImage = item_rect.Size();
				drag_helper->InitializeFromBitmap(&shdi, srpDataObject);
				bmp.Detach();
			}

			DoDragDrop(srpDataObject, &tag_reference, DROPEFFECT_LINK, &final_effect);
		}
	}

	*result = 0;
}

bool explorer_tree_bar::get_item_data_object(HTREEITEM item, IDataObject** data_object)
{
	match_assert(SOURCE_FILE, 2088, data_object != NULL);

	if (item)
	{
		CAtlString path = get_item_path(item);
		TCHAR* file_part = NULL;

		GetFullPathName(path, MAX_PATH, path.GetBuffer(MAX_PATH), &file_part);

		_bstr_t wide_path(path);
		LPITEMIDLIST pidl;
		ULONG cchEaten = 0;
		STRRET strret;
		HRESULT result;

		result = m_desktop_folder->ParseDisplayName(NULL, NULL, wide_path, &cchEaten, &pidl, NULL);
		result = m_desktop_folder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &strret);
		result = m_desktop_folder->GetUIObjectOf(NULL, 1, (LPCITEMIDLIST*)&pidl, IID_IDataObject, NULL, (void**)data_object);
		m_shell_allocator->Free(pidl);
	}

	return *data_object != NULL;
}

LRESULT explorer_tree_bar::WindowProc(UINT message, WPARAM wparam, LPARAM lparam)
{
	return CDialog::WindowProc(message, wparam, lparam);
}

void explorer_tree_bar::OnMouseMove(UINT flags, CPoint point)
{
	CDialog::OnMouseMove(flags, point);
}

void explorer_tree_bar::OnLButtonUp(UINT flags, CPoint point)
{
	CDialog::OnLButtonUp(flags, point);
}

void explorer_tree_bar::OnEditCopy()
{
	HTREEITEM item = m_tree.GetSelectedItem();

	if (item && m_selected_items.size() == 1 && item_is_tag(item))
	{
		CAtlString path = get_item_path(item);
		CString tag_name;
		tag_group const* group;

		if (path_to_name_and_group(c_string_converter(path).get_wide(), tag_name, &group))
		{
			CAtlString export_string;
			tag_reference reference;

			reference.group_tag = group->group_tag;

			c_string_converter tag_name_resolved(tag_name);

			reference.name = const_cast<char*>(tag_name_resolved.get_utf8());

			tag_field reference_field;

			reference_field.name = "";
			reference_field.type = _field_tag_reference;
			format_field_name(NONE, &reference_field, &reference, NULL, export_string.GetBuffer(520), 520, true, L',');
			export_string.ReleaseBuffer();
			copy_text_to_clipboard(export_string);
		}
	}
}

void explorer_tree_bar::OnRclickTree(NMHDR* notification, LRESULT* result)
{
	POINT pt;

	*result = 0;
	GetCursorPos(&pt);

	{
		HTREEITEM hit_item;
		CPoint tree_pt(pt);

		m_tree.ScreenToClient(&tree_pt);
		hit_item = m_tree.HitTest(tree_pt);

		if (hit_item)
		{
			m_tree.SelectItem(hit_item);
		}
	}

	long tag_count = 0; // nobody counts them any more
	long directory_count = 0;

	for (full_const_iterator<std::set<HTREEITEM> > iter(m_selected_items.begin(), m_selected_items.end()); iter; ++iter)
	{
		HTREEITEM item = *iter.operator->();
		node_file* file = tag_from_item(item);

		if (file)
		{
		}
		else
		{
			++directory_count;
		}
	}

	CMenu explorer_menu;

	explorer_menu.LoadMenu(IDR_EXPLORER_MENU);

	CMenu* popup = explorer_menu.GetSubMenu(0);

	popup->EnableMenuItem(ID_FIND_REFERRING_TAGS, tag_count == 1 ? MF_ENABLED : MF_GRAYED | MF_DISABLED);
	popup->EnableMenuItem(ID_EDIT_PLACE_TAG, tag_count >= 1 ? MF_ENABLED : MF_GRAYED | MF_DISABLED);

	int command = popup->TrackPopupMenu(TPM_RETURNCMD, pt.x, pt.y, this);

	if (command)
	{
		switch (command)
		{
		case ID_FIND_REFERRING_TAGS:
			if (m_selected_items.size() == 1)
			{
				HTREEITEM item = *m_selected_items.begin();

				if (item_is_tag(item))
				{
					node_file* tag_file = tag_from_item(item);

					match_assert(SOURCE_FILE, 2298, tag_file);

					CString path = get_item_path(item);
					CString name;
					tag_group const* group = NULL;

					if (path_to_name_and_group(c_string_converter(path).get_wide(), name, &group))
					{
						find_and_open_referrent_tags(group->group_tag, c_string_converter(name).get_utf8());
					}
				}
			}
			break;
		case ID_EDIT_PLACE_TAG:
			break;
		default:
			match_warn(SOURCE_FILE, 2361, false);
			break;
		}

		guerilla.OnFileRefresh();
	}

	*result = 1;
}

void explorer_tree_bar::OnFileRefresh()
{
	refresh_entire_tree();
	guerilla.OnFileRefresh();
}

STDMETHODIMP tag_reference_data_source::QueryContinueDrag(BOOL escape_pressed, DWORD key_state)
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

STDMETHODIMP tag_reference_data_source::GiveFeedback(DWORD effect)
{
	return DRAGDROP_S_USEDEFAULTCURSORS;
}
