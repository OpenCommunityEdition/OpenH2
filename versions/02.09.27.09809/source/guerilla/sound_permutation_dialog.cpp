/* ---------- headers */

#include "stdafx.h"
#include "guerilla/sound_permutation_dialog.h"
#include "guerilla/tag_field_control_helpers.h"
#include "guerilla/tag_information.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

extern enum_definition sound_language_enum;
extern tag_block_definition sound_permutation_raw_info_block;
extern tag_block_definition sound_permutations_block;

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_sound_permutation_dialog, field_dialog)

BEGIN_MESSAGE_MAP(c_sound_permutation_dialog, field_dialog)
	ON_BN_CLICKED(IDC_DATA_PLAY, OnPlay)
	ON_BN_CLICKED(IDC_DATA_STOP, OnStop)
	ON_CBN_SELCHANGE(IDC_SOUND_PERMUTATION_LANGUAGE, OnSelchangeLanguage)
END_MESSAGE_MAP()

/* ---------- code */

int c_sound_permutation_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD, field_info, _field_custom);
}

void c_sound_permutation_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_DATA_SIZE, m_length);
	DDX_Control(data_exchange, IDC_SOUND_PERMUTATION_NAME, m_name);
	DDX_Control(data_exchange, IDC_SOUND_PERMUTATION_LANGUAGE, m_language);
}

BOOL c_sound_permutation_dialog::OnInitDialog()
{
	BOOL result = field_dialog::OnInitDialog();

	if (result)
	{
		tag_field_fill_combo_box(&m_language, &sound_language_enum);
		tag_field_combo_set_enum_value(&m_language, 0);
	}

	return result;
}

s_sound_permutation_raw_info* c_sound_permutation_dialog::get_raw_info()
{
	s_sound_permutation_raw_info* raw_info = NULL;

	if (field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		block_information* block_info = field_info->get_parent_field();

		if (block_info->get_block_definition() == &sound_permutations_block)
		{
			long permutation_index = block_info->get_element();

			if (permutation_index != NONE)
			{
				tag_get(SOUND_DEFINITION_TAG, field_info->tag_info->get_tag_index());

				s_sound_permutation* permutation = TAG_BLOCK_GET_ELEMENT(block_info->get_block(), permutation_index, s_sound_permutation);

				raw_info = sound_definition_try_and_get_permutation_raw_info(field_info->tag_info->tag_index, permutation->permutation_info_index, (e_language)tag_field_combo_get_enum_value(&m_language));
			}
		}
		else if (block_info->get_block_definition() == &sound_permutation_raw_info_block)
		{
			long raw_info_index = block_info->get_element();

			if (raw_info_index != NONE)
			{
				raw_info = TAG_BLOCK_GET_ELEMENT(block_info->get_block(), raw_info_index, s_sound_permutation_raw_info);
			}
		}
	}

	return raw_info;
}

c_sound_permutation_dialog::c_sound_permutation_dialog()
{
}

void c_sound_permutation_dialog::OnPlay()
{
	if (field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		sound_definition* sound = (sound_definition*)tag_get(SOUND_DEFINITION_TAG, field_info->tag_info->get_tag_index());
		s_sound_permutation_raw_info* raw_info = get_raw_info();

		if (raw_info)
		{
			m_player.play(raw_info->samples.address, raw_info->samples.size, sound->sample_rate, sound->encoding, sound->compression);
		}
	}
}

void c_sound_permutation_dialog::OnStop()
{
	m_player.stop();
}

void c_sound_permutation_dialog::update_permutation()
{
	m_player.stop();

	real length = 0.0f;
	string_id name = _string_id_empty_string;

	if (field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		block_information* block_info = field_info->get_parent_field();

		if (block_info->get_block_definition() == &sound_permutations_block)
		{
			long permutation_index = block_info->get_element();
			block_information* pitch_range_info = block_info->get_parent_field();
			long pitch_range_index = pitch_range_info->get_element();

			if (pitch_range_index != NONE && permutation_index != NONE)
			{
				s_sound_permutation_raw_info* raw_info = get_raw_info();

				if (raw_info)
				{
					sound_definition* sound = (sound_definition*)tag_get(SOUND_DEFINITION_TAG, field_info->tag_info->tag_index);
					s_sound_pitch_range* pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

					length = sound_pitch_range_get_default_sample_time(sound, pitch_range, raw_info->samples.size);
					length *= 0.001f;
				}

				s_sound_permutation* permutation = TAG_BLOCK_GET_ELEMENT(block_info->get_block(), permutation_index, s_sound_permutation);

				name = sound_definition_get_current_permutation_raw_info(field_info->tag_info->tag_index, permutation->permutation_info_index)->skip_fraction_name;
			}
		}
	}

	{
		CString length_text;

		length_text.Format("%.4f", length);
		m_length.SetWindowText(length_text);
	}

	m_name.SetWindowText(string_id_get_string_const(name));
}

void c_sound_permutation_dialog::OnSelchangeLanguage()
{
	update_permutation();
}

bool c_sound_permutation_dialog::reset_field_info(field_information* new_field_info)
{
	bool result = field_dialog::reset_field_info(new_field_info);

	update_permutation();

	return result;
}
