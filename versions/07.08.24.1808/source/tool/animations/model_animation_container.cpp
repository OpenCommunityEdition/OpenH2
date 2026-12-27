/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_animation_container.h"

#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_animation_container.cpp"

#define k_model_animation_tag_load_flags (FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit))

/* ---------- code */

bool c_model_animation_container::open_for_reading(wchar_t const *name)
{
	match_assert(THIS_FILE, 14, !tag_is_open());

	bool result = false;
	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 20, false);
	}

	m_tag_index = c_model_animation_graph::load(name_char, k_model_animation_tag_load_flags);
	if (m_tag_index != NONE)
	{
		tag_orphan(m_tag_index);
		SET_BIT(m_flags, _open_for_reading, true);
		result = true;
	}

	return result;
}

bool c_model_animation_container::exists(wchar_t const *name) const
{
	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 39, false);
	}

	return tag_exists(MODEL_ANIMATION_GRAPH_TAG, name_char);
}

bool c_model_animation_container::open_for_writing(wchar_t const *name)
{
	match_assert(THIS_FILE, 46, !tag_is_open());

	bool result = false;
	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 53, false);
	}

	if (exists(name))
	{
		m_tag_index = c_model_animation_graph::load(name_char, k_model_animation_tag_load_flags);
	}
	else
	{
		m_tag_index = c_model_animation_graph::create(name_char);
	}

	if (m_tag_index != NONE)
	{
		if (tool_can_save_tag(m_tag_index, false))
		{
			SET_BIT(m_flags, _open_for_writing, true);
			result = true;
		}
		else
		{
			wprintf(c_string_resource(3294).c_str(), c_string_converter(tag_get_name(m_tag_index)).get_wide()); // "the model animation tag '%s' is read-only (maybe you need to check it out)\n"
		}

		if (!result)
		{
			close();
		}
	}

	return result;
}

bool c_model_animation_container::save() const
{
	bool result;

	match_assert(THIS_FILE, 87, m_tag_index != NONE);

	result = false;
	if (m_tag_index != NONE && TEST_BIT(m_flags, _open_for_writing))
	{
		result = tag_save(m_tag_index);
	}

	return result;
}

/* the tag stays loaded when the container is closed */
void c_model_animation_container::use_tag(long tag_index, unsigned long flags)
{
	match_assert(THIS_FILE, 100, m_tag_index == NONE);

	m_tag_index = tag_index;
	m_flags = flags | FLAG(_keep_loaded);
}

void c_model_animation_container::close()
{
	if (m_tag_index != NONE)
	{
		if (!TEST_BIT(m_flags, _keep_loaded))
		{
			tag_unload(m_tag_index);
		}
		m_tag_index = NONE;
		m_flags = 0;
	}
}
