#ifndef __TAG_DOCUMENT_UNDO_STATE_H__
#define __TAG_DOCUMENT_UNDO_STATE_H__
#pragma once

/* ---------- types */

class block_information;
class field_dialog;
class field_information;
class tag_document;
class tag_document_undo_state;
class tag_information;

/* ---------- prototypes */

/* The programs name the classes (block_state_undo_state, ...); the names of these functions are guesses. */
tag_document_undo_state* block_state_undo_state_new(tag_information* tag_info);
tag_document_undo_state* edit_undo_state_new(tag_document* document, field_dialog* dialog, field_information* field);
tag_document_undo_state* block_delete_all_undo_state_new(block_information* block);
tag_document_undo_state* block_insert_undo_state_new(block_information* block, long previous_index, bool with_data);
tag_document_undo_state* block_delete_undo_state_new(block_information* block);

#endif // __TAG_DOCUMENT_UNDO_STATE_H__
