#ifndef __EDITOR_NAMES_DEFINITIONS_H__
#define __EDITOR_NAMES_DEFINITIONS_H__
#pragma once

/* ---------- types */

struct editor_name_checker;
struct tag_block;

typedef void (*print_name_error_proc)(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);

/* A block of the scenario whose elements must have different names. */
struct editor_name_checker
{
	long unknown_00;
	long block_offset;                            /* in the scenario, NONE at the end of the list */
	long name_offset;                             /* in an element of the block */
	print_name_error_proc print_name_error;
	long unknown_10;
	char const *shared_name_prefix;               /* names that start with it may appear more than once */
};

/* ---------- globals */

extern editor_name_checker name_checkers[];

#endif // __EDITOR_NAMES_DEFINITIONS_H__
