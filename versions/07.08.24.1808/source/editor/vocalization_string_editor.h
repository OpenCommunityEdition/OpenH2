#ifndef __VOCALIZATION_STRING_EDITOR_H__
#define __VOCALIZATION_STRING_EDITOR_H__
#pragma once

/* ---------- headers */

#include "editor/string_editor_base.h"

#ifdef TAG_BUILD

/* ---------- classes */

/* The vocalizations of the dialogue globals, a menu for each that has children. The name is not known. */
class c_ai_dialogue_vocalization_string_editor : public c_string_editor_base
{
public:
	virtual void initialize(long tag_index);
	virtual void dispose(void);

private:
	void add_vocalizations(long parent_index, tag_block const *vocalizations);
};

/* ---------- globals */

extern c_ai_dialogue_vocalization_string_editor g_vocalization_string_editor;

#endif // TAG_BUILD

#endif // __VOCALIZATION_STRING_EDITOR_H__
