#ifndef __PROPERTY_FIELD_BLOCK_INDEX_HANDLER_H__
#define __PROPERTY_FIELD_BLOCK_INDEX_HANDLER_H__
#pragma once

/* ---------- types */

class field_info_dialog_base;
class field_information;

/* ---------- prototypes */

field_info_dialog_base *create_block_index_dialog(field_information *field);
field_info_dialog_base *create_block_index_custom_search_dialog(field_information *field);

#endif // __PROPERTY_FIELD_BLOCK_INDEX_HANDLER_H__
