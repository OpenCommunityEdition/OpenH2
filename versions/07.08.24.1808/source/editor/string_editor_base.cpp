/* ---------- headers */

#define ARRAY_TEMPLATE_HAS_EMPTY

#include "cseries/cseries.h"
#include "editor/string_editor_base.h"

#ifdef TAG_BUILD

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\editor\\string_editor_base.cpp"

/* an item is the index of an entry and this bit, if it is a menu */
enum
{
	_string_editor_item_menu_bit = 31
};

/* ---------- classes */

class c_string_entry_compare
{
public:
	c_string_entry_compare(array_template<s_string_entry> const *_entries) :
		entries(_entries)
	{
	}

	bool operator()(long a, long b) const
	{
		return csstricmp(entries->get_element(a)->name, entries->get_element(b)->name) < 0;
	}

	bool operator()(long a, wchar_t const *b) const
	{
		return csstricmp(entries->get_element(a)->name, b) < 0;
	}

	bool operator()(wchar_t const *a, long b) const
	{
		return csstricmp(a, entries->get_element(b)->name) < 0;
	}

private:
	array_template<s_string_entry> const *entries;
};

/* ---------- macros */

#define STRING_EDITOR_ITEM_GET_INDEX(item) ((item) == NONE ? k_root_menu_index : (item) & ~FLAG(_string_editor_item_menu_bit))
#define STRING_EDITOR_ITEM_NEW(index, menu) (((index) & ~FLAG(_string_editor_item_menu_bit)) | ((menu) ? FLAG(_string_editor_item_menu_bit) : 0))

/* ---------- code */

long c_string_editor_base::get_item_type(long item) const
{
	return TEST_FLAG(item, _string_editor_item_menu_bit) ? _tag_string_item_group : _tag_string_item_string;
}

long c_string_editor_base::get_child_count(long item) const
{
	long index = STRING_EDITOR_ITEM_GET_INDEX(item);
	s_string_entry const *entry = entries.get_element(index);
	long selectable_count = entry->selectable ? 1 : 0;

	return entry->child_count + selectable_count;
}

long c_string_editor_base::get_child(long item, long child_index) const
{
	long index = STRING_EDITOR_ITEM_GET_INDEX(item);
	s_string_entry const *entry = entries.get_element(index);
	long selectable_count = entry->selectable ? 1 : 0;
	long result = child_index == 0 && entry->selectable ? index : entry->first_child_index + child_index - selectable_count;
	bool is_menu = result != index && entries.get_element(result)->child_count > 0;

	return STRING_EDITOR_ITEM_NEW(result, is_menu);
}

bool c_string_editor_base::get_string(long item, wchar_t *string, unsigned long size) const
{
	bool success = false;
	long index = STRING_EDITOR_ITEM_GET_INDEX(item);

	if (_tmpl_IN_RANGE<long>(index, 0, entries.size() - 1))
	{
		s_string_entry const *entry = entries.get_element(index);

		csstrnzcpy(string, entry->name, _tmpl_MIN<long>(size, k_maximum_string_entry_name_length));
		success = true;
	}

	return success;
}

bool c_string_editor_base::empty(void) const
{
	return entries.empty();
}

long c_string_editor_base::add_root(long child_count)
{
	long root_index = entries.new_element_index();
	s_string_entry *root_entry;

	match_assert(THIS_FILE, 111, root_index==k_root_menu_index);

	root_entry = entries.get_element(root_index);
	root_entry->child_count = child_count;
	root_entry->first_child_index = entries.size();
	csstrnzcpy(root_entry->name, L"<root>", NUMBEROF(root_entry->name));
	root_entry->selectable = false;
	entries.resize_fill(entries.size() + child_count, 0);

	return root_index;
}

long c_string_editor_base::add_child(long parent_index, long child_index, long child_count, wchar_t const *string_entry_name, bool selectable)
{
	match_assert(THIS_FILE, 133, string_entry_name);

	long index = NONE;
	s_string_entry *parent_string_entry = entries.get_element(parent_index);

	match_assert(THIS_FILE, 139, IN_RANGE(child_index, 0, parent_string_entry->child_count-1));

	index = parent_string_entry->first_child_index + child_index;

	s_string_entry *child_entry = entries.get_element(index);

	match_assert(THIS_FILE, 144, child_entry->name[0]=='\0');

	child_entry->child_count = child_count;
	child_entry->first_child_index = entries.size();
	csstrnzcpy(child_entry->name, string_entry_name, NUMBEROF(child_entry->name));
	child_entry->selectable = selectable;

	if (child_count > 0)
	{
		entries.resize_fill(entries.size() + child_count, 0);
	}

	return index;
}

void c_string_editor_base::add_string(long parent_index, long child_index, wchar_t const *name)
{
	add_child(parent_index, child_index, 0, name, false);
}

void c_string_editor_base::clear(void)
{
	entries.clear();
	sorted_indices.clear();
}

void c_string_editor_base::sort(void)
{
	sorted_indices.clear();

	for (long i = 0, entry_count = entries.size(); i < entry_count; i++)
	{
		s_string_entry const *entry = entries.get_element(i);

		if (entry->selectable || entry->child_count == 0)
		{
			sorted_indices.new_element() = i;
		}
	}

	if (sorted_indices.size() > 0)
	{
		std::sort(sorted_indices.begin(), sorted_indices.end(), c_string_entry_compare(&entries));
	}
}

bool c_string_editor_base::string_exists(wchar_t const *string) const
{
	return std::binary_search(sorted_indices.begin(), sorted_indices.end(), string, c_string_entry_compare(&entries));
}

#endif // TAG_BUILD
