/* ---------- headers */

#include "stdafx.h"
#include "guerilla/ai_dialogue_document.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "guerilla/guerilla_application.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "units/dialogue_definitions.h"

#include <algorithm>

/* ---------- constants */

enum
{
	_vocalization_sound_new_bit = 0
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_ai_dialogue_document, CDocument)

BEGIN_MESSAGE_MAP(c_ai_dialogue_document, CDocument)
END_MESSAGE_MAP()

/* ---------- code */

c_ai_dialogue_document::c_ai_dialogue_document() :
	m_tag_index(NONE)
{
}

c_ai_dialogue_document::~c_ai_dialogue_document()
{
	if (m_tag_index != NONE)
	{
		tags_interface::tag_close(m_tag_index);
	}

	close_sounds();
}

BOOL c_ai_dialogue_document::OnNewDocument()
{
	if (!CDocument::OnNewDocument())
	{
		return FALSE;
	}

	return TRUE;
}

BOOL c_ai_dialogue_document::DoSave(LPCTSTR path, BOOL replace)
{
	return CDocument::DoSave("hackyhackyhackysack", replace);
}

void c_ai_dialogue_document::close_sounds()
{
	std::for_each(m_sounds.begin(), m_sounds.end(), tags_interface::tag_close_weak);
	m_sounds.clear();
	m_new_sound_elements.clear();
	m_new_sounds.clear();
}

void c_ai_dialogue_document::set_sound_modified(long tag_index)
{
	SetModifiedFlag(TRUE);
	m_modified_sounds.insert(tag_index);
}

BOOL c_ai_dialogue_document::OnSaveDocument(LPCTSTR path)
{
	errors_clear();

	std::set<long> unsaved_sounds;
	std::set<long>::const_iterator end = m_modified_sounds.end();

	for (std::set<long>::const_iterator sound = m_modified_sounds.begin(); sound != end; ++sound)
	{
		if (!tags_interface::tag_save(*sound, NULL))
		{
			unsaved_sounds.insert(*sound);
		}
		else
		{
			m_new_sounds.erase(*sound);

			if (m_new_sound_elements.find(*sound) != m_new_sound_elements.end())
			{
				long element_index = m_new_sound_elements[*sound];
				s_dialogue_definition *dialogue = dialogue_definition_get(m_tag_index);

				if (PIN(element_index, 0, dialogue->vocalizations.count - 1) == element_index)
				{
					s_vocalization_sound *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue->vocalizations, element_index, s_vocalization_sound);

					SET_FLAG(vocalization->flags, _vocalization_sound_new_bit, false);
				}
			}
		}
	}

	tags_interface::tag_save(m_tag_index, NULL);
	m_modified_sounds.clear();
	m_modified_sounds.swap(unsaved_sounds);
	guerilla_application::display_error(NULL);
	SetModifiedFlag(!m_modified_sounds.empty());

	return m_modified_sounds.empty();
}

void c_ai_dialogue_document::open_sounds(bool update_views)
{
	close_sounds();

	if (m_tag_index != NONE)
	{
		s_dialogue_definition *dialogue = dialogue_definition_get(m_tag_index);

		progress_new("opening dialogue sounds");

		for (long element_index = 0; element_index < dialogue->vocalizations.count; element_index++)
		{
			progress_update(element_index, dialogue->vocalizations.count);

			s_vocalization_sound *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue->vocalizations, element_index, s_vocalization_sound);
			long tag_index = tags_interface::tag_open_weak(vocalization->sound.group_tag, vocalization->sound.name);

			if (tag_index != NONE)
			{
				m_sounds.push_back(tag_index);

				if (TEST_FLAG(vocalization->flags, _vocalization_sound_new_bit))
				{
					m_new_sounds.insert(tag_index);
					m_new_sound_elements[tag_index] = element_index;
				}
			}
		}

		progress_done();
	}

	if (update_views)
	{
		UpdateAllViews(NULL);
	}
}

BOOL c_ai_dialogue_document::OnOpenDocument(LPCTSTR path)
{
	BOOL success = FALSE;
	CString name;
	tag_group const *group;

	if (path_to_name_and_group(path, name, &group) && group->group_tag == DIALOGUE_DEFINITION_TAG)
	{
		m_tag_index = tags_interface::tag_open(DIALOGUE_DEFINITION_TAG, name);

		if (m_tag_index != NONE)
		{
			open_sounds(false);
			success = TRUE;
		}
	}

	return success;
}
