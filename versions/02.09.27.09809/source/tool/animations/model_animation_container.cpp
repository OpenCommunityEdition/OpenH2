/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_animation_container.h"

#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_animation_container.cpp"

#define k_model_animation_tag_load_flags (FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit))

/* ---------- code */

bool c_model_animation_container::open_for_reading(char const *name)
{
	match_assert(THIS_FILE, 13, !tag_is_open());

	bool result = false;
	m_tag_index = c_model_animation_graph::load(name, k_model_animation_tag_load_flags);
	if (m_tag_index != NONE)
	{
		tag_orphan(m_tag_index);
		m_flags |= FLAG(_open_for_reading);
		result = true;
	}

	return result;
}

bool c_model_animation_container::exists(char const *name) const
{
	return tag_exists(MODEL_ANIMATION_GRAPH_TAG, name);
}

bool c_model_animation_container::save() const
{
	bool result;

	match_assert(THIS_FILE, 71, m_tag_index != NONE);

	result = false;
	if (m_tag_index != NONE && TEST_BIT(m_flags, _open_for_writing))
	{
		result = tag_save(m_tag_index);
	}

	return result;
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

bool c_model_animation_container::open_for_writing(char const *name)
{
	match_assert(THIS_FILE, 35, !tag_is_open());

	bool result = false;

	if (tag_exists(MODEL_ANIMATION_GRAPH_TAG, name))
	{
		m_tag_index = c_model_animation_graph::load(name, k_model_animation_tag_load_flags);
	}
	else
	{
		m_tag_index = c_model_animation_graph::create(name);
	}

	if (m_tag_index != NONE)
	{
		if (tool_can_save_tag(m_tag_index, false))
		{
			m_flags |= FLAG(_open_for_writing);
			result = true;
		}
		else
		{
			printf("the model animation tag '%s' is read-only (maybe you need to check it out)\n", tag_get_name(m_tag_index));
			close();
		}
	}

	return result;
}
