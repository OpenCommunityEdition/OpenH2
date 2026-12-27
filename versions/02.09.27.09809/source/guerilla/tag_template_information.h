#ifndef __TAG_TEMPLATE_INFORMATION_H__
#define __TAG_TEMPLATE_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "guerilla/tag_information.h"
#include "tag_files/tag_group_template_definitions.h"

#include "boost/shared_ptr.hpp"

/* ---------- types */

class c_tag_with_template_information;

/* the reference to the template of a tag */
class c_tag_template_reference_information : public field_information
{
	friend class c_tag_with_template_information;

public:
	virtual void* fixup_address(void* address, field_address_type type) const;
	virtual void reset_field(void* address);

protected:
	c_tag_template_reference_information(block_information* parent, tag_reference_definition const* definition, c_tag_with_template_information* tag_info);

	c_tag_with_template_information* m_tag_with_template_info;
	tag_field m_field;
};

/* a title above the parameters of a category of the template */
class c_tag_template_category_information : public field_information
{
	friend class c_tag_with_template_information;

public:
	virtual void* fixup_address(void* address, field_address_type type) const;
	virtual void reset_address(void* address);

	void* get_default_parameter(long parameter_index);
	void* get_parameter(long parameter_index, unsigned long flags);
	inline void clear_parameter(long parameter_index);
	inline bool get_parameter_help(long parameter_index, e_tag_template_help_type type, s_tag_template_parameter_help* help);

protected:
	c_tag_template_category_information(block_information* parent, c_tag_with_template_information* tag_info, s_tag_template_category* category);

	char m_name[128];
	tag_field m_field;
	long m_category_index;
	c_tag_with_template_information* m_tag_with_template_info;
};

/* a parameter of the template, shown as a field of the tag */
class c_tag_template_parameter_information : public field_information
{
	friend class c_tag_with_template_information;

public:
	virtual long get_indent() const;
	virtual unsigned long get_field_render_flags(void* address, void* default_address) const;
	virtual void* fixup_address(void* address, field_address_type type) const;
	virtual void reset_field(void* address);
	virtual void reset_address(void* address);
	virtual void parse(file_parser* parser, void* address);
	virtual ~c_tag_template_parameter_information();

	virtual s_tag_template_parameter_help const* get_cell_help(e_tag_template_help_type type);

protected:
	c_tag_template_parameter_information(c_tag_template_category_information* category, c_tag_with_template_information* tag_info, s_tag_template_parameter* parameter);

	void reset_parameter_help(e_tag_template_help_type type);
	void refresh_parameter_help(e_tag_template_help_type type);

	c_tag_with_template_information* m_tag_with_template_info;
	c_tag_template_category_information* m_category;
	tag_field m_field;
	char m_name[128];
	long m_parameter_index;
	s_tag_template_parameter_help m_help[k_tag_template_help_type_count];
	unsigned long m_help_valid_flags;
	unsigned long m_help_refreshed_flags;
};

/* the parameters of a tag that its template does not have */
class c_tag_template_parameter_block_information : public block_information
{
	friend class c_tag_with_template_information;

public:
	c_tag_template_parameter_block_information(block_information* parent, tag_block* block, c_tag_with_template_information* tag_info);
	virtual void* fixup_address(void* address, field_address_type type) const;

protected:
	tag_field m_field;
};

class c_tag_with_template_information : public tag_information
{
public:
	c_tag_with_template_information(boost::shared_ptr<c_tag_template_interface> template_interface);
	virtual ~c_tag_with_template_information();

	virtual void tag_close();
	virtual void set_template_block_offset(__int64 block_offset);

	tag_reference* get_template_reference() const
	{
		return m_template_interface->get_template_reference(NULL);
	}

	bool get_parameter_help(long category_index, long parameter_index, e_tag_template_help_type type, s_tag_template_parameter_help* help) const
	{
		return m_template_interface->get_parameter_help(m_template_tag_index, category_index, parameter_index, type, help);
	}

	void* get_default_parameter(long category_index, long parameter_index) const
	{
		return m_template_interface->get_default_parameter(m_template_tag_index, category_index, parameter_index);
	}

	void* get_parameter(long category_index, long parameter_index, unsigned long flags) const
	{
		return m_template_interface->get_parameter(m_template_tag_index, category_index, parameter_index, flags);
	}

	void clear_parameter(long category_index, long parameter_index)
	{
		m_template_interface->clear_parameter(m_template_tag_index, category_index, parameter_index);
	}

private:
	virtual bool create_tag_fields_recursive(block_information* parent, field_information** link, tag_field* fields, void* address);

protected:
	long m_template_tag_index;
	__int64 m_template_block_offset;             /* of the block that has the template, NONE for the whole tag */
	boost::shared_ptr<c_tag_template_interface> m_template_interface;
	s_tag_template_layout m_layout;
};

/* ---------- inline code */

inline void c_tag_template_category_information::clear_parameter(long parameter_index)
{
	m_tag_with_template_info->clear_parameter(m_category_index, parameter_index);
}

inline bool c_tag_template_category_information::get_parameter_help(long parameter_index, e_tag_template_help_type type, s_tag_template_parameter_help* help)
{
	return m_tag_with_template_info->get_parameter_help(m_category_index, parameter_index, type, help);
}

#endif // __TAG_TEMPLATE_INFORMATION_H__
