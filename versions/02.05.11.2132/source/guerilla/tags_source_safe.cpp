/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tags_source_safe.h"

#include "boost/bind.hpp"
#include "boost/weak_ptr.hpp"
#include "source_safe/cVSS.h"
#include "source_safe/cVSSItem.h"
#include "tag_files/tag_groups.h"

#include <algorithm>
#include <map>

/* ---------- types */

class tag_ss_object_impl : public tag_source_safe_object
{
public:
	tag_ss_object_impl(CString item_name, unsigned long group_tag, CString tag_name);

	virtual bool exists() const;
	virtual bool is_checked_out() const;
	virtual bool is_checked_out_to_me() const;
	virtual bool is_different() const;
	virtual bool can_check_out() const;
	virtual bool add();
	virtual bool check_out();
	virtual bool check_in();
	virtual bool undo_check_out();
	virtual bool get_latest();
	virtual void sync();

private:
	bool transaction_succeeded(char* error) const;
	void reload_tag();

	CString m_item_name;
	CString m_tag_name;
	unsigned long m_group_tag;
	boost::shared_ptr<cVSSItem> m_item;
	unsigned long m_status;
};

struct CStringLess
{
	bool operator()(const CString& a, const CString& b) const
	{
		return a.CompareNoCase(b) < 0;
	}
};

typedef std::map<CString, boost::weak_ptr<tag_ss_object_impl>, CStringLess> tag_ss_object_map;

/* ---------- prototypes */

boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get_internal(CString file_name, unsigned long group_tag, CString tag_name);
void call_sync(const tag_ss_object_map::value_type& item);

/* ---------- globals */

tag_source_safe_error_handler g_ss_error_handler;
c_tag_source_safe_tags_interface* g_tags_interface;
tag_ss_object_map g_item_map;

/* ---------- code */

tag_source_safe_error_handler tag_source_safe_set_error_handler(tag_source_safe_error_handler error_handler)
{
	tag_source_safe_error_handler old_error_handler = g_ss_error_handler;

	g_ss_error_handler = error_handler;
	return old_error_handler;
}

c_tag_source_safe_tags_interface* tag_source_safe_set_tags_interface(c_tag_source_safe_tags_interface* tags_interface)
{
	c_tag_source_safe_tags_interface* old_tags_interface = g_tags_interface;

	g_tags_interface = tags_interface;
	return old_tags_interface;
}

void call_sync(const tag_ss_object_map::value_type& item)
{
	item.second.get()->sync();
}

void tag_ss_object_impl::sync()
{
	if (!m_item)
	{
		m_item.reset(cVSS::GetItem(m_item_name));
	}
	if (m_item.get())
	{
		m_status = m_item->GetItemStatus();
	}
	else
	{
		m_status = 0;
	}
}

tag_ss_object_impl::tag_ss_object_impl(CString item_name, unsigned long group_tag, CString tag_name) :
	m_item_name(item_name),
	m_tag_name(tag_name),
	m_group_tag(group_tag)
{
	tag_ss_object_impl::sync();
}

bool tag_ss_object_impl::exists() const
{
	return TEST_FLAG(m_status, _vss_item_exists_bit) && !TEST_FLAG(m_status, _vss_item_unused_bit);
}

bool tag_ss_object_impl::is_checked_out() const
{
	return exists() && (m_status & (FLAG(_vss_item_checked_out_by_me_bit) | FLAG(_vss_item_checked_out_by_other_bit)));
}

bool tag_ss_object_impl::is_checked_out_to_me() const
{
	return exists() && TEST_FLAG(m_status, _vss_item_checked_out_by_me_bit);
}

bool tag_ss_object_impl::is_different() const
{
	return exists() && TEST_FLAG(m_status, _vss_item_different_bit);
}

bool tag_ss_object_impl::can_check_out() const
{
	return exists() && !is_checked_out();
}

inline bool tag_ss_object_impl::transaction_succeeded(char* error) const
{
	bool success;

	if (exists() && !error)
	{
		success = true;
	}
	else
	{
		success = false;
		if (error)
		{
			if (g_ss_error_handler)
			{
				g_ss_error_handler(error);
			}
			delete error;
		}
	}
	return success;
}

inline void tag_ss_object_impl::reload_tag()
{
	sync();
	if (g_tags_interface)
	{
		g_tags_interface->tag_reload(m_group_tag, m_tag_name);
	}
}

bool tag_ss_object_impl::check_out()
{
	bool success = transaction_succeeded(exists() ? m_item->Checkout(true, "") : NULL);

	reload_tag();
	return success;
}

bool tag_ss_object_impl::check_in()
{
	if (g_tags_interface)
	{
		g_tags_interface->tag_save(m_group_tag, m_tag_name);
	}
	bool success = transaction_succeeded(exists() ? m_item->Checkin("") : NULL);

	reload_tag();
	return success;
}

bool tag_ss_object_impl::undo_check_out()
{
	bool success = transaction_succeeded(exists() ? m_item->UndoCheckout() : NULL);

	reload_tag();
	return success;
}

bool tag_ss_object_impl::get_latest()
{
	bool success = transaction_succeeded(exists() ? m_item->GetLatest() : NULL);

	reload_tag();
	return success;
}

bool tag_ss_object_impl::add()
{
	if (!exists())
	{
		m_item.reset(cVSS::AddItem(m_item_name));
	}
	sync();
	return exists() ? true : false;
}

void tag_source_safe_update()
{
	tag_ss_object_map::iterator item = g_item_map.begin();
	tag_ss_object_map::iterator end = g_item_map.end();

	while (item != end)
	{
		tag_ss_object_map::iterator next = item;

		++next;
		if (item->second.use_count() == 0)
		{
			g_item_map.erase(item);
		}
		item = next;
	}
	std::for_each(g_item_map.begin(), g_item_map.end(), boost::bind(call_sync, _1));
}

boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get_internal(CString file_name, unsigned long group_tag, CString tag_name)
{
	boost::shared_ptr<tag_ss_object_impl> result;
	boost::weak_ptr<tag_ss_object_impl>& item = g_item_map[file_name];

	if (item.get())
	{
		result = boost::make_shared(item);
	}
	else
	{
		CString item_name = CString("$/tags/") + file_name;

		result.reset(new tag_ss_object_impl(item_name, group_tag, tag_name));
		item = result;
	}
	return result;
}

boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get_from_name_and_group(const char* name, unsigned long group_tag)
{
	CString file_name(name);

	file_name += '.';
	file_name += tag_group_get(group_tag)->name;
	return tag_source_safe_object_get_internal(file_name, group_tag, CString(name));
}

boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get(long tag_index)
{
	boost::shared_ptr<tag_source_safe_object> result;

	if (tag_index != NONE)
	{
		unsigned long group_tag = tag_get_group_tag(tag_index);

		if (group_tag != NONE)
		{
			tag_group* group = tag_group_get(group_tag);
			CString tag_name(tag_get_name(tag_index));

			result = tag_source_safe_object_get_internal(tag_name + "." + group->name, group_tag, tag_name);
		}
	}
	return result;
}
