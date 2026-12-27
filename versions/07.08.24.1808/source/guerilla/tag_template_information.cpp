/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_template_information.h"
#include "bitmaps/bitmaps.h"
#include "math/real_math.h"
#include "tag_files/string_ids.h"
#include "tool/tags_interface.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_template_information.cpp";

#define SOURCE_FILE ".\\tag_template_information.cpp"

/* ---------- code */

c_tag_template_reference_information::c_tag_template_reference_information(block_information* parent, tag_reference_definition const* definition, c_tag_with_template_information* tag_info) :
	field_information(parent, &m_field, NONE, NONE, NULL, tag_info),
	m_tag_with_template_info(tag_info)
{
	m_field.name = "template";
	m_field.type = _field_tag_reference;
	m_field.definition = definition;
}

void* c_tag_template_reference_information::fixup_address(void* address, field_address_type type) const
{
	return address ? m_tag_with_template_info->get_template_reference() : NULL;
}

unsigned long c_tag_template_reference_information::get_field_render_flags(void* address, void* default_address) const
{
	return 0;
}

void c_tag_template_reference_information::reset_field(void* address)
{
	tag_reference_set(m_tag_with_template_info->get_template_reference(), NONE, "");
}

c_tag_template_category_information::c_tag_template_category_information(block_information* parent, c_tag_with_template_information* tag_info, s_tag_template_category* category) :
	field_information(parent, &m_field, NONE, NONE, NULL, tag_info),
	m_category_index(category->index),
	m_tag_with_template_info(tag_info)
{
	string_id_get_string(category->name, m_name);
	m_field.name = m_name;
	m_field.type = _field_explanation;
	m_field.definition = category->explanation;
	m_field.id = NONE;
}

void* c_tag_template_category_information::fixup_address(void* address, field_address_type type) const
{
	return NULL;
}

void c_tag_template_category_information::reset_address(void* address)
{
}

void* c_tag_template_category_information::get_default_parameter(long parameter_index)
{
	void* parameter = m_tag_with_template_info->get_default_parameter(m_category_index, parameter_index);

	return parameter;
}

void* c_tag_template_category_information::get_parameter(long parameter_index, unsigned long flags)
{
	return m_tag_with_template_info->get_parameter(m_category_index, parameter_index, flags);
}

c_tag_template_parameter_information::c_tag_template_parameter_information(c_tag_template_category_information* category, c_tag_with_template_information* tag_info, s_tag_template_parameter* parameter) :
	field_information(category->get_parent_field(), &m_field, NONE, NONE, NULL, tag_info),
	m_tag_with_template_info(tag_info),
	m_category(category),
	m_parameter_index(parameter->index),
	m_help_valid_flags(0),
	m_help_refreshed_flags(0)
{
	csmemset(m_help, 0, sizeof(m_help));
	string_id_get_string(parameter->name, m_name);
	m_field.name = m_name;
	m_field.type = (e_field_type)parameter->type;
	m_field.definition = parameter->definition;
	m_field.id = parameter->id;
	reset_address(NULL);
}

c_tag_template_parameter_information::~c_tag_template_parameter_information()
{
	for (long type = 0; type < k_tag_template_help_type_count; type++)
	{
		reset_parameter_help((e_tag_template_help_type)type);
	}
}

long c_tag_template_parameter_information::get_indent() const
{
	return 1;
}

unsigned long c_tag_template_parameter_information::get_field_render_flags(void* address, void* default_address) const
{
	unsigned long flags = 0;
	void* default_parameter = m_category->get_default_parameter(m_parameter_index);

	SET_FLAG(flags, 1, address == default_parameter && default_address);

	switch (field->type)
	{
		case _field_rgb_color:
		case _field_argb_color:
		case _field_real_rgb_color:
		case _field_real_argb_color:
		case _field_real_hsv_color:
		case _field_real_ahsv_color:
			SET_FLAG(flags, 4, true);
			break;
	}
	if (field->id == 'fned')
	{
		SET_FLAG(flags, 5, true);
	}

	return flags;
}

void* c_tag_template_parameter_information::fixup_address(void* address, field_address_type type) const
{
	void* result = NULL;

	if (m_field.id == 'fned')
	{
		result = address ? m_category->get_parameter(m_parameter_index, 0) : m_category->get_default_parameter(m_parameter_index);
		if (!result && address && (type == _field_address_type_2 || type == _field_address_type_3))
		{
			result = m_category->get_parameter(m_parameter_index, FLAG(_tag_template_get_parameter_create_bit));
			tags_interface::tag_set_modified(tag_info->tag_index, true);
		}
	}
	else
	{
		switch (type)
		{
			case _field_address_type_0:
			case _field_address_type_3:
			case _field_address_type_4:
			case _field_address_type_5:
				result = address;
				break;

			case _field_address_type_1:
			case _field_address_type_2:
				if (!address)
				{
					result = m_category->get_default_parameter(m_parameter_index);
				}
				else
				{
					result = m_category->get_parameter(m_parameter_index, 0);

					if (!result)
					{
						result = m_category->get_default_parameter(m_parameter_index);
					}
				}
				break;

			default:
				match_vassert(SOURCE_FILE, 168, FALSE, "template parameter info can't handle this field address type");
				break;
		}
	}

	return result;
}

void c_tag_template_parameter_information::reset_field(void* address)
{
	m_category->clear_parameter(m_parameter_index);
	reset_parameter_help(_tag_template_help_type_value);
}

void c_tag_template_parameter_information::reset_address(void* address)
{
	this->address = m_category->get_parameter(m_parameter_index, 0);
}

void c_tag_template_parameter_information::parse(file_parser* parser, void* address)
{
	if (address)
	{
		field_information::parse(parser, m_category->get_parameter(m_parameter_index, FLAG(_tag_template_get_parameter_create_bit)));
		refresh_parameter_help(_tag_template_help_type_value);
	}
}

s_tag_template_parameter_help const* c_tag_template_parameter_information::get_cell_help(e_tag_template_help_type type)
{
	if (!TEST_FLAG(m_help_refreshed_flags, type))
	{
		refresh_parameter_help(type);
	}

	return IN_RANGE(type, 0, NUMBEROF(m_help) - 1) && TEST_FLAG(m_help_valid_flags, type) ? &m_help[type] : NULL;
}

void c_tag_template_parameter_information::reset_parameter_help(e_tag_template_help_type type)
{
	if (IN_RANGE(type, 0, NUMBEROF(m_help) - 1))
	{
		s_tag_template_parameter_help* help = &m_help[type];

		if (TEST_FLAG(help->flags, _tag_template_parameter_help_bitmap_bit))
		{
			bitmap_delete(help->bitmap);
			help->bitmap = NULL;
		}

		csmemset(help, 0, sizeof(*help));
		SET_FLAG(m_help_valid_flags, type, false);
		SET_FLAG(m_help_refreshed_flags, type, false);
	}
}

void c_tag_template_parameter_information::refresh_parameter_help(e_tag_template_help_type type)
{
	reset_parameter_help(type);

	bool valid = m_category->get_parameter_help(m_parameter_index, type, &m_help[type]);

	SET_FLAG(m_help_valid_flags, type, valid);
	SET_FLAG(m_help_refreshed_flags, type, true);
}

c_tag_with_template_information::~c_tag_with_template_information()
{
}

void c_tag_with_template_information::tag_close()
{
	tag_information::tag_close();
	tags_interface::tag_close_weak(m_template_tag_index);
}

bool c_tag_with_template_information::create_tag_fields_recursive(block_information* parent, field_information** link, tag_field* fields, void* address)
{
	bool result = true;

	if (fields == tag_group_get(get_group_tag())->header_block_definition->current_field_set->field_ptr)
	{
		match_assert(SOURCE_FILE, 375, m_template_interface);

		field_information** next_field_link = link;

		m_template_interface->initialize(tag_index, m_template_block_offset);

		tag_reference_definition const* reference_definition = NULL;
		tag_reference* reference = m_template_interface->get_template_reference(&reference_definition);

		if (reference)
		{
			if (m_template_tag_index != NONE)
			{
				tags_interface::tag_close_weak(m_template_tag_index);
			}

			wchar_t name_wide[260];

			if (!MultiByteToWideChar(CP_UTF8, 0, reference->name, -1, name_wide, NUMBEROF(name_wide)))
			{
				match_assert(SOURCE_FILE, 394, false);
			}

			m_template_tag_index = tags_interface::tag_open_weak(reference->group_tag, name_wide);

			field_information* reference_information = match_debug_new(398) c_tag_template_reference_information(parent, reference_definition, this);

			*next_field_link = reference_information;
			next_field_link = &reference_information->next_field;

			if (m_template_tag_index != NONE)
			{
				csmemset(&m_layout, 0, sizeof(m_layout));
				if (m_template_interface->fill_layout(m_template_tag_index, &m_layout))
				{
					long category_count = m_layout.category_count;

					for (long category_index = 0; category_index < category_count; category_index++)
					{
						s_tag_template_category* category = &m_layout.categories[category_index];
						c_tag_template_category_information* new_category = match_debug_new(415) c_tag_template_category_information(parent, this, category);

						match_assert(SOURCE_FILE, 416, new_category);

						*next_field_link = new_category;
						next_field_link = &new_category->next_field;

						long parameter_count = category->parameter_count;

						for (long parameter_index = 0; parameter_index < parameter_count; parameter_index++)
						{
							s_tag_template_parameter* parameter = &category->parameters[parameter_index];
							field_information* parameter_info = match_debug_new(428) c_tag_template_parameter_information(new_category, this, parameter);

							match_assert(SOURCE_FILE, 429, parameter_info);

							*next_field_link = parameter_info;
							next_field_link = &parameter_info->next_field;
						}
					}
				}
			}
		}
	}
	else
	{
		result = tag_information::create_tag_fields_recursive(parent, link, fields, address);
	}

	return result;
}

c_tag_with_template_information::c_tag_with_template_information(boost::shared_ptr<c_tag_template_interface> template_interface) :
	m_template_tag_index(NONE),
	m_template_block_offset(NONE),
	m_template_interface(template_interface)
{
	match_assert(SOURCE_FILE, 476, m_template_interface);
}

void c_tag_with_template_information::set_template_block_offset(__int64 block_offset)
{
	m_template_block_offset = block_offset;
}
