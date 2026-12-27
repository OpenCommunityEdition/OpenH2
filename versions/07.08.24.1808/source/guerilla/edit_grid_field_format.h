#ifndef __EDIT_GRID_FIELD_FORMAT_H__
#define __EDIT_GRID_FIELD_FORMAT_H__
#pragma once

/* ---------- types */

struct tag_block;
struct tag_field;

/* ---------- prototypes */

wchar_t* format_field_with_handler(long tag_index, tag_field const* field, void const* data, void const* parent_element, tag_block const* parent_block, wchar_t* buffer, long buffer_size, bool verbose, wchar_t separator);

#endif // __EDIT_GRID_FIELD_FORMAT_H__
