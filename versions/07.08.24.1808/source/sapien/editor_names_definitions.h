#ifndef __EDITOR_NAMES_DEFINITIONS_H__
#define __EDITOR_NAMES_DEFINITIONS_H__
#pragma once

/* ---------- types */

struct editor_name_checker;
struct tag_block;

typedef bool (*names_conflict_proc)(editor_name_checker *checker, tag_block *block, long first_index, long second_index);
typedef void (*print_name_error_proc)(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);

/* A block of the scenario whose elements must have different names. */
struct editor_name_checker
{
	long unknown_00;
	long block_offset;                            /* in the scenario, NONE at the end of the list */
	long name_offset;                             /* in an element of the block */
	names_conflict_proc names_conflict;           /* instead of a comparison of the names; may be NULL */
	print_name_error_proc print_name_error;
	long unknown_14;
	char const *shared_name_prefix;               /* names that start with it may appear more than once */
};

/* Names that must be different, but do not stand in one block of the scenario. */
class c_editor_name_checker
{
public:
	virtual ~c_editor_name_checker()
	{
	}

	virtual long get_count() const = 0;
	virtual void get_name(long index, char *name, long maximum_length) const = 0;
	virtual bool names_conflict(long first_index, long second_index) const = 0;
	virtual CString get_error(long first_index, long second_index) const = 0;
};

typedef c_editor_name_checker *(*editor_name_collection_new_proc)(long scenario_index);

/* ---------- globals */

extern editor_name_checker name_checkers[];
extern editor_name_collection_new_proc name_collections[]; /* ends with NULL */

#endif // __EDITOR_NAMES_DEFINITIONS_H__
