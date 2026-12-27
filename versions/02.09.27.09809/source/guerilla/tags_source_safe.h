#ifndef __TAGS_SOURCE_SAFE_H__
#define __TAGS_SOURCE_SAFE_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"

/* ---------- types */

/* a tag file in the source control; the name of the class is from the days of SourceSafe */
class tag_source_safe_object
{
public:
	virtual ~tag_source_safe_object()
	{
	}

	virtual bool exists() const = 0;
	virtual bool is_checked_out() const = 0;
	virtual bool is_checked_out_to_me() const = 0;
	virtual bool is_different() const = 0;
	virtual bool can_check_out() const = 0;
	virtual bool can_write() const = 0;
	virtual void save() = 0;
	virtual bool check_out() = 0;
	virtual bool check_in() = 0;
	virtual bool undo_check_out() = 0;
	virtual bool get_latest() = 0;
	virtual void show_history() const = 0;
	virtual void sync() = 0;
};

/* what the program does with a tag whose file changes */
class c_tag_source_safe_tags_interface
{
public:
	virtual void tag_reload(unsigned long group_tag, const char* name) = 0;
	virtual void tag_save(unsigned long group_tag, const char* name) = 0;
};

typedef void (*tag_source_safe_error_handler)(char* message);

/* ---------- prototypes/TAGS_SOURCE_SAFE.CPP */

tag_source_safe_error_handler tag_source_safe_set_error_handler(tag_source_safe_error_handler error_handler);
c_tag_source_safe_tags_interface* tag_source_safe_set_tags_interface(c_tag_source_safe_tags_interface* tags_interface);
void tag_source_safe_update();
boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get_from_name_and_group(const char* name, unsigned long group_tag);
boost::shared_ptr<tag_source_safe_object> tag_source_safe_object_get(long tag_index);

#endif // __TAGS_SOURCE_SAFE_H__
