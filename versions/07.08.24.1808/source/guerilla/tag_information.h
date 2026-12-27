#ifndef __TAG_INFORMATION_H__
#define __TAG_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* the names are not known: 5 comes from reset_address, 2 is what c_tag_template_parameter_information::fixup_address asks for */
enum field_address_type
{
	_field_address_type_0 = 0,
	_field_address_type_1,
	_field_address_type_2,
	_field_address_type_3,
	_field_address_type_4,
	_field_address_type_5
};

/* ---------- forward declarations */

struct s_file_reference;
struct tag_field_scan_state;

class block_information;
class field_dialog;
class c_formatted_output;
class file_parser;
class tag_information;

/* ---------- classes */

/* What shows a tag, a document for example, hears from the fields that the user changed them. */
class tag_doc_interface
{
public:
	virtual void set_modified() = 0;
};

/* A field of a tag, or of the current element of a block. */
class field_information
{
	friend class tag_information;

public:
	virtual field_information *get_next_field() const
	{
		return next_field;
	}

	virtual field_information *get_next_field_filtered(bool (*filter)(field_information *)) const;
	virtual field_information *get_next_printable_field() const;

	virtual block_information *get_parent_field() const
	{
		return parent_field;
	}

	virtual tag_block *get_parent_block() const;
	virtual unsigned long get_field_render_flags(void *, void *) const;
	virtual long get_indent() const;
	virtual short save_block_states(long *indices, short maximum_count);
	virtual short restore_block_states(long const *indices, short count);
	virtual void *fixup_address(void *element_address, field_address_type type) const;
	virtual void copy_from_address(void const *source);
	virtual void copy_to_address(void *destination) const;
	virtual void reset_field(void *field_address);
	virtual void reset_address(void *element_address);
	virtual wchar_t *get_visible_name(wchar_t *string, short maximum_length);
	virtual wchar_t *get_units(wchar_t *string, short maximum_length);
	virtual wchar_t *get_help(wchar_t *string, short maximum_length);
	virtual wchar_t *get_color(wchar_t *string, short maximum_length);
	virtual bool is_read_only() const;
	virtual bool is_read_only(wchar_t const *name) const;
	virtual bool is_really_read_only() const;
	virtual bool is_block_name() const;
	virtual bool is_invisible() const;
	static wchar_t *unpack_name_field(wchar_t *string, char const *name, short maximum_length, char separator);
	virtual void print(c_formatted_output *output, char const *indent, void const *field_address);
	virtual void parse(file_parser *parser, void *field_address);
	virtual bool is_printable();
	virtual bool verify_parser(file_parser *parser);
	virtual wchar_t *to_string(wchar_t *string, short maximum_length, wchar_t separator, void const *field_address, bool verbose);
	virtual long field_size() const;

	virtual long parent_element_offset() const
	{
		return offset;
	}

protected:
	field_information(block_information *parent_field, tag_field const *field, long offset, long size, void *address, tag_information *tag_info);
	virtual ~field_information();

	static void copy_field_a_to_b(tag_field const *field, long size, void const *a, void *b);

public:
	field_dialog *dialog;
	tag_field const *field;
	void *address;
	tag_information *tag_info;
	field_information *next_field;
	block_information *parent_field;
	long offset;
	long size;
};

/* A block with the fields of its current element. */
class block_information : public field_information
{
	friend class tag_information;

public:
	virtual long get_indent() const;
	virtual short save_block_states(long *indices, short maximum_count);
	virtual short restore_block_states(long const *indices, short count);
	virtual void reset_address(void *element_address);
	virtual void print(c_formatted_output *output, char const *indent, void const *field_address);
	virtual void parse(file_parser *parser, void *field_address);

	static bool verify_text_header(file_parser *parser, long element_index);
	static bool verify_text_footer(file_parser *parser, long element_index);
	static void print_text_header(s_file_reference *file, char const *indent, long element_index);
	static void print_text_footer(s_file_reference *file, char const *indent, long element_index);

	field_information *get_first_child_field();
	field_information *get_first_child_field_filtered(bool (*filter)(field_information *));
	field_information *get_first_printable_child_field();

	void set_element(long new_index);
	void set_element_index(long new_index);

	long get_element();

	bool new_element();
	bool insert_element();
	bool duplicate_element();
	void delete_element();
	void delete_all_elements();

	tag_block *get_block();

	long get_element_count()
	{
		tag_block *block = get_block();

		return block ? block->count : 0;
	}

	tag_block_definition *get_block_definition()
	{
		return (tag_block_definition *)field->definition;
	}

	/* the field with a ^ in its name, or NULL */
	field_information *get_block_name_field() const
	{
		return block_name_field;
	}

	/* what the list of elements shows for one of them; the names of these three are guesses */
	wchar_t *format_element_name(long tag_index, long index, wchar_t *string, short maximum_length, tag_block *block);
	bool has_format_procedure() const;
	bool is_block_name_field(field_information const *child_field) const;

	bool block_name_uses_block_index() const;

protected:
	block_information(block_information *parent_field, tag_field const *field, long offset, long size, void *address, tag_information *tag_info);
	virtual ~block_information();
	virtual void print_element(long index, c_formatted_output *output, char const *child_indent, char const *indent);
	virtual void parse_element(long index, file_parser *parser);

	void *get_element_field(long index, field_information *child_field, tag_block *block);

	static char const *begin_element_string;
	static char const *end_element_string;

public:
	long element_index;
	field_information *first_child_field;
	field_information *block_name_field;
	bool m_block_name_uses_block_index;
};

/* An open tag with all its fields. */
class tag_information
{
public:
	tag_information();
	virtual ~tag_information();
	virtual bool tag_new(unsigned long group_tag, wchar_t const *name);
	virtual bool tag_open(unsigned long group_tag, wchar_t const *name, wchar_t const *new_root_directory);
	virtual bool tag_save(wchar_t const *name, wchar_t const *path);
	virtual bool tag_reset();
	virtual void tag_resync();
	virtual void tag_close();

	/* shows the tag of a reference; the fields stay when it is of the same group. The name is a guess */
	bool set_tag_reference(tag_reference *reference);

	bool tag_import(char const *path);
	bool tag_export(char const *path);
	void print(c_formatted_output *output, char const *indent);

	char const *get_name() const;
	tag_group const *get_group() const;
	bool is_read_only() const;

	unsigned long get_group_tag() const;

	long get_tag_index() const
	{
		return tag_index;
	}

	void set_tag_index(long new_tag_index)
	{
		tag_index = new_tag_index;
	}

	tag_doc_interface *get_document() const
	{
		return document;
	}

	void set_document(tag_doc_interface *new_document)
	{
		document = new_document;
	}

	field_information *get_first_field();

	field_information *get_first_field_filtered(bool (*filter)(field_information *));
	field_information *get_first_printable_field();
	int filtered_field_count(bool (*filter)(field_information *));

	/* makes the fields for an element of a block; the name is a guess */
	field_information *create_element_fields(block_information *parent_field, tag_field_set const *field_set, void *address);

	/* the tag as a block of one element */
	block_information *get_root_block()
	{
		return root_block;
	}

	block_information *tag_block_index_resolve(field_information const *block_index_field_info);

	bool set_field_info(tag_field const *new_fields, void *address, bool include_blocks);
	bool reset_address(void *address);

	long insert_element(tag_block *block, long index);
	void delete_element(tag_block *block, long index);
	void delete_all_elements(tag_block *block);

	static void destroy_tag_field_information(field_information *first_field);

protected:
	virtual bool create_tag_fields_recursive(block_information *parent_field, field_information **first_created_field, tag_field *fields, void *address);

	/* a derived class makes its own fields here; NULL for the usual ones */
	virtual field_information *custom_field_info_create(tag_field_scan_state const *state, block_information *parent_field, field_information ***last_next_field_info)
	{
		return NULL;
	}

private:
	bool create_tag_fields();
	bool resync_tag_fields(tag_field *group_fields, void *address);
	bool resync_tag_fields_recursive(field_information *first_field, tag_field *fields, void *address);
	void parse(file_parser *parser);
	void delete_element_recursive(tag_block *block, long index);
	block_information *find_block_information(field_information *first_field, tag_block_definition const *definition);

	void delete_tag_fields();

public:
	tag_doc_interface *document;
	long tag_index;

	/* the folder with the tags folder of this tag, MAX_PATH characters; the name is a guess */
	wchar_t *root_directory;

protected:
	unsigned long group_tag;

	/* the field of the root block, which is in no tag definition */
	tag_field *root_field;
	field_information *fields;
	block_information *root_block;
};

#endif // __TAG_INFORMATION_H__
