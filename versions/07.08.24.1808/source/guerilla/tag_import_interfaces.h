#ifndef __TAG_IMPORT_INTERFACES_H__
#define __TAG_IMPORT_INTERFACES_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"

/* ---------- constants */

enum import_option_type
{
	_import_option_group,
	_import_option_label,
	_import_option_list
};

/* ---------- types */

class structured_resource_node;

class import_options
{
public:
	virtual void set_option_list(const char** options, long option_count, long* selection) = 0;
	virtual void set_option_label(const wchar_t* label) = 0;
	virtual boost::shared_ptr<import_options> add_option_group(import_option_type type, const wchar_t* name, bool* checked, bool enabled) = 0;
};

class import_parameters
{
public:
	virtual void add_argument(CString argument) = 0;
};

class import_output_generator
{
public:
	virtual void add_error_message(const wchar_t* message) = 0;
	virtual void set_header(CString header) = 0;
};

class importer
{
public:
	virtual void save_preferences(structured_resource_node& node) = 0;
	virtual void load_preferences(const structured_resource_node& node) = 0;
	virtual void dump_parameters(const char* tag_name, unsigned long group_tag, import_parameters* parameters) = 0;
	virtual void get_options(const char* tag_name, unsigned long group_tag, boost::shared_ptr<import_options> options, bool enabled) = 0;
};

#endif // __TAG_IMPORT_INTERFACES_H__
