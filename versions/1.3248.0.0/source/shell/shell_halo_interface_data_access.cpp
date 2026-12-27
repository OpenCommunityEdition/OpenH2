#include "mcc/vista.h"
#include <string.h>
#include "cseries/cseries.h"
#include "saved_games/game_variant.h"
#include "shell/halo_guid.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"

class c_halo2_map_variant;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell_halo_interface_data_access.cpp"
#define WRAPPED_ARRAYS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"
#undef memset
#undef memcpy

#define SHIDA_SET_BIT(flags, bit, value) ((flags) = (value) ? ((flags) | (1UL << (bit))) : ((flags) & ~(1UL << (bit))))

enum
{
	k_levels_a_item_count = 9,
	k_levels_a_chunk_count = 0x40,
	k_levels_a_blf_size = 0x9e1,

	k_levels_b_item_count = 9,
	k_levels_b_flag_item_count = 0xc,
	k_levels_b_byte_count = 0xe,
	k_levels_b_blf_size = 0x511,
};

struct s_shida_flags32
{
	unsigned long value;
	bool test(int bit) const
	{
		return (value >> bit) & 1;
	}
	void set(int bit, bool on)
	{
		if (on)
		{
			value |= (1UL << bit);
		}
		else
		{
			value &= ~(1UL << bit);
		}
	}
};

struct s_blf_header
{
	byte bytes[0x30];
};

struct s_blf_chunk_end_of_file_union
{
	byte bytes[0x111];
};

struct s_levels_a_entry
{
	byte bytes[0x80];
};

struct s_levels_a_data
{
	byte bytes[0x420];
	s_levels_a_entry entries[9];
};

struct s_levels_a_blf
{
	s_blf_header header;
	s_levels_a_data data;
	s_blf_chunk_end_of_file_union eof;
};

struct s_levels_b_entry
{
	byte bytes[0x40];
};

struct s_levels_b_flag_item
{
	byte value;
	byte pad[7];
};

struct s_levels_b_data
{
	byte bytes_000[0x120];
	signed char byte_array[14];
	byte bytes_12e[2];
	s_levels_b_entry entries[9];
	s_levels_b_flag_item flag_items[12];
};

struct s_levels_b_blf
{
	s_blf_header header;
	s_levels_b_data data;
	s_blf_chunk_end_of_file_union eof;
};

struct s_halo_interface_flags_11
{
	unsigned long bits;
};

struct s_halo_interface_flag_out
{
	byte bits;
};

struct s_game_variant_options_16
{
	byte bytes[16];
};

struct s_blf_buffer_view
{
	byte *data;
	long size;
	byte byte_swap;
};

struct s_blf_chunk_query
{
	unsigned long type;
	unsigned short version;
};

struct s_blf_chunk_ref
{
	unsigned long type;
	long offset;
	long size;
	unsigned short version;
	unsigned short pad;
};

struct c_wrapped_byte_array
{
	byte *m_elements;
	unsigned __int64 m_size;

	byte *get_range(unsigned __int64 offset, unsigned __int64 size);
};

long blf_eof_chunk_size(long authentication_type);
bool blf_read_start_of_file_chunk(byte *buffer, long size, byte *out_byte_swap, unsigned long *out_version);
bool blf_verify_end_of_file_chunk(byte *buffer, long size, byte byte_swap, byte *eof_buffer, long auth_type);

// The interface and method names are inferred from the virtual table at 0x181647b30.
// Slots 11, 27 and 28 refer directly to this source file in their assertions.
struct s_variant_metadata
{
	__int64 creation_time;
	__int64 author;
	__int64 modification_time;
	__int64 editor;
};

struct s_halo_variant_data
{
	s_game_variant variant;
	wchar_t name[128];
	wchar_t description[128];
	s_variant_metadata metadata;
};

struct s_halo_variant_buffer
{
	byte unknown0[0x300];
	s_halo_variant_data data;
};

struct s_variant_value_definition
{
	long unknown0;
	long value;
	wchar_t const *name;
	wchar_t const *description;
};

struct s_variant_setting_definition
{
	e_game_variant_parameter parameter;
	wchar_t const *name;
	wchar_t const *description;
	long value_count;
	s_variant_value_definition const *values;
};

struct s_variant_setting_group;

struct s_variant_setting
{
	bool is_setting;
	bool is_group;
	wchar_t const *name;
	wchar_t const *description;
	s_variant_setting_group const *group;
	s_variant_setting_definition const *setting;
	byte unknown28[0x70];
};

struct s_variant_value
{
	wchar_t const *name;
	wchar_t const *description;
	s_variant_value_definition const *value;
	byte unknown18[0x78];
};

struct s_variant_limits;

struct s_variant_equipment
{
	void set_primary(long equipment);
};

bool game_engine_variant_validate(s_game_variant *variant);
void variant_clear_unused_string_data(s_halo_variant_data *data);

class c_halo2_game_variant
{
public:
	explicit c_halo2_game_variant(s_halo_variant_data const &data) : m_data(data)
	{
	}

	virtual void dispose();
	virtual wchar_t const *get_name() const;
	virtual void set_name(wchar_t const *name);
	virtual wchar_t const *get_description() const;
	virtual void set_description(wchar_t const *description);
	virtual bool get_metadata(s_variant_metadata *metadata) const;
	virtual bool set_metadata(s_variant_metadata const *metadata);
	virtual void copy_to_buffer(s_halo_variant_buffer *buffer) const;
	virtual bool get_data(void **data, long *size);
	virtual bool get_serialized_data(void **data, long *size);
	virtual wchar_t const *unknown10() const;
	virtual long get_game_type() const;
	virtual bool unknown12() const;
	virtual bool is_special_variant() const;
	virtual bool teams_enabled() const;
	virtual bool set_teams_enabled(bool enabled);
	virtual long get_maximum_teams(long map_id) const;
	virtual long unknown17() const;
	virtual long enumerate_settings(s_variant_setting const *parent, s_variant_setting *out) const;
	virtual long enumerate_values(s_variant_setting const *setting, s_variant_value *out) const;
	virtual bool get_setting_value(s_variant_setting const *setting, s_variant_value *out) const;
	virtual bool set_setting_value(s_variant_setting const *setting, s_variant_value const *value);
	virtual bool values_equal(s_variant_value const *a, s_variant_value const *b) const;
	virtual long unknown23() const;
	virtual bool unknown24() const;
	virtual void unknown25() const;
	virtual long unknown26() const;
	virtual bool get_limits(s_variant_limits *limits) const;
	virtual bool copy_team_settings(c_halo2_game_variant const *inGameVariant);
	virtual bool get_equipment(s_variant_equipment *equipment) const;
	virtual long unknown30() const;

private:
	s_halo_variant_data m_data;
};

static_assert(sizeof(s_halo_variant_data) == 0x350, "s_halo_variant_data");
static_assert(sizeof(c_halo2_game_variant) == 0x358, "c_halo2_game_variant");
static_assert(sizeof(s_variant_value_definition) == 0x18, "s_variant_value_definition");
static_assert(sizeof(s_variant_setting) == 0x98, "s_variant_setting");
static_assert(sizeof(s_variant_value) == 0x90, "s_variant_value");

void c_halo2_game_variant::dispose()
{
	delete this;
}

wchar_t const *c_halo2_game_variant::get_name() const
{
	if (m_data.name[0] != 0)
	{
		return m_data.name;
	}
	return m_data.variant.name;
}

void c_halo2_game_variant::set_name(wchar_t const *name)
{
	csnzprintf(m_data.name, NUMBEROF(m_data.name), L"%s", name);
	csnzprintf(m_data.variant.name, NUMBEROF(m_data.variant.name), L"%s", m_data.name);
}

wchar_t const *c_halo2_game_variant::get_description() const
{
	return m_data.description;
}

void c_halo2_game_variant::set_description(wchar_t const *description)
{
	csnzprintf(m_data.description, NUMBEROF(m_data.description), L"%s", description);
}

bool c_halo2_game_variant::get_metadata(s_variant_metadata *metadata) const
{
	*metadata = m_data.metadata;
	return true;
}

bool c_halo2_game_variant::set_metadata(s_variant_metadata const *metadata)
{
	m_data.metadata = *metadata;
	return true;
}

void c_halo2_game_variant::copy_to_buffer(s_halo_variant_buffer *buffer) const
{
	buffer->data = m_data;
}

bool c_halo2_game_variant::get_data(void **data, long *size)
{
	__int64 const default_time = 0x5DE61600;
	if (m_data.metadata.creation_time == 0)
	{
		m_data.metadata.creation_time = default_time;
	}
	if (m_data.metadata.modification_time == 0 && m_data.metadata.editor != 0)
	{
		m_data.metadata.modification_time = default_time;
	}
	variant_clear_unused_string_data(&m_data);
	*data = &m_data;
	*size = sizeof(m_data);
	return true;
}

bool c_halo2_game_variant::get_serialized_data(void **data, long *size)
{
	return get_data(data, size);
}

wchar_t const *c_halo2_game_variant::unknown10() const
{
	return L"";
}

long c_halo2_game_variant::get_game_type() const
{
	if (c_halo2_game_variant::is_special_variant())
	{
		return 26;
	}
	switch (m_data.variant.game_engine_index)
	{
	case _game_engine_type_none: return NONE;
	case _game_engine_type_ctf: return 0;
	case _game_engine_type_slayer: return 1;
	case _game_engine_type_oddball: return 2;
	case _game_engine_type_king: return 3;
	case _game_engine_type_juggernaut: return 4;
	case _game_engine_type_territories: return 15;
	case _game_engine_type_assault: return 16;
	case _game_engine_type_race: return 7;
	case _game_engine_type_headhunter: return 22;
	case _game_engine_type_vip: return 14;
	case _game_engine_type_infection: return 5;
	case _game_engine_type_medic: return NONE;
	default:
		match_vassert(THIS_FILE, 177, false, "invalid or unhandled game engine type");
		return NONE;
	}
}

bool c_halo2_game_variant::unknown12() const
{
	return false;
}

bool c_halo2_game_variant::is_special_variant() const
{
	return TEST_BIT(m_data.variant.game_engine_flags.get_unsafe(), 19);
}

bool c_halo2_game_variant::teams_enabled() const
{
	return m_data.variant.game_engine_flags.test(_game_engine_teams_enabled_bit);
}

bool c_halo2_game_variant::set_teams_enabled(bool enabled)
{
	m_data.variant.game_engine_flags.set(_game_engine_teams_enabled_bit, enabled);
	return true;
}

long c_halo2_game_variant::get_maximum_teams(long map_id) const
{
	long teams = m_data.variant.maximum_allowable_teams;
	switch (m_data.variant.game_engine_index)
	{
	case _game_engine_type_ctf:
	case _game_engine_type_assault:
		return map_id == 54 || map_id == 55 || map_id == 57 ? 4 : 2;
	case _game_engine_type_infection:
		return 2;
	default:
		return teams == 0 ? 8 : teams;
	}
}

long c_halo2_game_variant::unknown17() const
{
	return 0;
}

bool c_halo2_game_variant::copy_team_settings(c_halo2_game_variant const *inGameVariant)
{
	match_assert(THIS_FILE, 394, inGameVariant);
	s_game_variant &dest = m_data.variant;
	s_game_variant const &source = inGameVariant->m_data.variant;
	dest.game_engine_flags.set(_game_engine_team_changing_bit, source.game_engine_flags.test(_game_engine_team_changing_bit));
	dest.game_engine_flags.set(_game_engine_friendly_fire_bit, source.game_engine_flags.test(_game_engine_friendly_fire_bit));
	dest.team_score_setting = source.team_score_setting;
	dest.team_respawn_setting = source.team_respawn_setting;
	dest.betrayal_penalty = source.betrayal_penalty;
	dest.unusedB0 = source.unusedB0;
	dest.maximum_allowable_teams = source.maximum_allowable_teams;
	return true;
}

bool c_halo2_game_variant::get_equipment(s_variant_equipment *equipment) const
{
	equipment->set_primary((byte)get_text_value_pair_value_from_variant_parameter_value(&m_data.variant, _game_variant_parameter_equipment_primary_starting_equipment));
	return true;
}

bool c_halo2_game_variant::values_equal(s_variant_value const *a, s_variant_value const *b) const
{
	return a->value == b->value;
}

bool c_halo2_game_variant::set_setting_value(s_variant_setting const *setting, s_variant_value const *value)
{
	set_variant_parameter_value_from_text_value_pair_value(&m_data.variant, setting->setting->parameter, value->value->value);
	return true;
}

bool c_halo2_game_variant::get_setting_value(s_variant_setting const *setting, s_variant_value *out) const
{
	long value = get_text_value_pair_value_from_variant_parameter_value(&m_data.variant, setting->setting->parameter);
	long index = 0;
	for (long i = 0; i < setting->setting->value_count; ++i)
	{
		if (value == setting->setting->values[i].value)
		{
			index = i;
			break;
		}
	}
	s_variant_value_definition const *definition = &setting->setting->values[index];
	memset(out, 0, sizeof(*out));
	out->name = definition->name;
	out->description = definition->description;
	out->value = definition;
	return true;
}

long c_halo2_game_variant::enumerate_values(s_variant_setting const *setting, s_variant_value *out) const
{
	long count = 0;
	if (setting->setting)
	{
		for (long i = 0; i < setting->setting->value_count; ++i)
		{
			s_variant_value *value = &out[count++];
			memset(value, 0, sizeof(*value));
			value->name = setting->setting->values[i].name;
			value->description = setting->setting->values[i].description;
			value->value = &setting->setting->values[i];
		}
	}
	return count;
}

long c_halo2_game_variant::unknown23() const
{
	return 2;
}

bool c_halo2_game_variant::unknown24() const
{
	return false;
}

long c_halo2_game_variant::unknown26() const
{
	return NONE;
}

long c_halo2_game_variant::unknown30() const
{
	return 0;
}

// Helpers and wrapper classes ported from local-waves-1-7.
__declspec(noinline) bool blf_buffer_view_is_valid(s_blf_buffer_view const *view)
{
	return view != NULL && view->data != NULL && view->size > 0;
}

byte *c_wrapped_byte_array::get_range(unsigned __int64 offset, unsigned __int64 size)
{
	if (!(offset <= m_size))
	{
		match_display_assert(WRAPPED_ARRAYS_FILE, 720, false, "IN_RANGE_INCLUSIVE(offset, 0, this->size())", true);
	}
	if (!(offset + size <= m_size))
	{
		match_display_assert(WRAPPED_ARRAYS_FILE, 721, false, "IN_RANGE_INCLUSIVE(offset+size, 0, this->size())", true);
	}
	return m_elements + offset;
}

class c_levels_a_entries_wrapper
{
public:
	virtual long get_count(void);
	virtual long get_item_size(void);
	virtual void *get_item(unsigned long index);

	s_levels_a_entry *m_entries;
};

long c_levels_a_entries_wrapper::get_count(void)
{
	return k_levels_a_item_count;
}

long c_levels_a_entries_wrapper::get_item_size(void)
{
	return 0x40;
}

void *c_levels_a_entries_wrapper::get_item(unsigned long index)
{
	if (index < k_levels_a_item_count)
	{
		return &m_entries[index];
	}
	return NULL;
}

class c_levels_a_wrapper
{
public:
	virtual void destroy(void);
	virtual bool serialize(byte **out_buffer, long *out_size);
	virtual void *get_entries(void);
	virtual void *v3(void);
	virtual long get_chunk_count(void);
	virtual void *get_header_ptr(void);
	virtual void *get_chunk(unsigned long index);
	virtual void finalize(void);

	s_levels_a_data m_data;
	c_levels_a_entries_wrapper m_entries;
	s_levels_a_blf m_blf;
};

static_assert(sizeof(c_levels_a_wrapper) == 0x12a0, "c_levels_a_wrapper");

void c_levels_a_wrapper::destroy(void)
{
	delete this;
}

bool c_levels_a_wrapper::serialize(byte **out_buffer, long *out_size)
{
	bool result = false;
	if (out_size != NULL)
	{
		*out_size = k_levels_a_blf_size;
		result = true;
	}
	if (out_buffer != NULL && out_size != NULL)
	{
		finalize();
		*out_buffer = reinterpret_cast<byte *>(&m_blf);
		result = true;
	}
	return result;
}

void *c_levels_a_wrapper::get_entries(void)
{
	return &m_entries;
}

void *c_levels_a_wrapper::v3(void)
{
	return NULL;
}

long c_levels_a_wrapper::get_chunk_count(void)
{
	return k_levels_a_chunk_count;
}

void *c_levels_a_wrapper::get_header_ptr(void)
{
	return reinterpret_cast<byte *>(&m_data) + 0x10;
}

void *c_levels_a_wrapper::get_chunk(unsigned long index)
{
	if (index < k_levels_a_chunk_count)
	{
		return reinterpret_cast<byte *>(this) + 0x28 + (static_cast<unsigned __int64>(index) << 4);
	}
	return NULL;
}

class c_levels_b_entries_wrapper
{
public:
	virtual long get_count(void);
	virtual long get_item_size(void);
	virtual void *get_item(unsigned long index);

	s_levels_b_entry *m_entries;
};

long c_levels_b_entries_wrapper::get_count(void)
{
	return k_levels_b_item_count;
}

long c_levels_b_entries_wrapper::get_item_size(void)
{
	return 0x20;
}

void *c_levels_b_entries_wrapper::get_item(unsigned long index)
{
	if (index < k_levels_b_item_count)
	{
		return &m_entries[index];
	}
	return NULL;
}

class c_levels_b_flag_item_wrapper
{
public:
	virtual s_halo_interface_flag_out get_flags(void);
	virtual void set_flags(s_halo_interface_flag_out flags);
	virtual long v2(void);
	virtual void *v3(void);
	virtual long v4(void);
	virtual long v5(void);
	virtual long v6(void);
	virtual bool v7(void);

	byte *m_flag_ptr;
};

void c_levels_b_flag_item_wrapper::set_flags(s_halo_interface_flag_out flags)
{
	*m_flag_ptr = flags.bits & 1;
}

long c_levels_b_flag_item_wrapper::v2(void)
{
	return 0;
}

void *c_levels_b_flag_item_wrapper::v3(void)
{
	return NULL;
}

long c_levels_b_flag_item_wrapper::v4(void)
{
	return 0;
}

long c_levels_b_flag_item_wrapper::v5(void)
{
	return 0;
}

long c_levels_b_flag_item_wrapper::v6(void)
{
	return 0;
}

bool c_levels_b_flag_item_wrapper::v7(void)
{
	return false;
}

class c_levels_b_wrapper
{
public:
	virtual void destroy(void);
	virtual bool serialize(byte **out_buffer, long *out_size);
	virtual void *get_entries(void);
	virtual void *v3(void);
	virtual long get_flag_item_count(void);
	virtual long get_byte_count(void);
	virtual long v6(void);
	virtual void *get_ptr_18(void);
	virtual s_halo_interface_flags_11 get_flags_11(void);
	virtual void set_flags_11(s_halo_interface_flags_11 flags);
	virtual void *get_flag_item(unsigned long index);
	virtual void *get_ptr_28(void);
	virtual long get_byte(long index);
	virtual bool set_byte(long index, signed char value);
	virtual long v14(void);
	virtual long v15(void);
	virtual void finalize(void);

	s_levels_b_data m_data;
	c_levels_b_entries_wrapper m_entries;
	s_levels_b_blf m_blf;
	c_levels_b_flag_item_wrapper m_flag_items[k_levels_b_flag_item_count];
};

static_assert(sizeof(c_levels_b_wrapper) == 0x9c0, "c_levels_b_wrapper");

void c_levels_b_wrapper::destroy(void)
{
	delete this;
}

bool c_levels_b_wrapper::serialize(byte **out_buffer, long *out_size)
{
	bool result = false;
	if (out_size != NULL)
	{
		*out_size = k_levels_b_blf_size;
		result = true;
	}
	if (out_buffer != NULL && out_size != NULL)
	{
		finalize();
		*out_buffer = reinterpret_cast<byte *>(&m_blf);
		result = true;
	}
	return result;
}

void *c_levels_b_wrapper::get_entries(void)
{
	return &m_entries;
}

void *c_levels_b_wrapper::v3(void)
{
	return NULL;
}

long c_levels_b_wrapper::get_flag_item_count(void)
{
	return k_levels_b_flag_item_count;
}

long c_levels_b_wrapper::get_byte_count(void)
{
	return k_levels_b_byte_count;
}

long c_levels_b_wrapper::v6(void)
{
	return 0;
}

void *c_levels_b_wrapper::get_ptr_18(void)
{
	return reinterpret_cast<byte *>(&m_data) + 0x10;
}

s_halo_interface_flags_11 c_levels_b_wrapper::get_flags_11(void)
{
	s_shida_flags32 src = { *reinterpret_cast<unsigned long *>(reinterpret_cast<byte *>(this) + 0x14) };
	s_shida_flags32 out = { 0 };
	out.set(0, src.test(0));
	out.set(1, src.test(1));
	out.set(2, src.test(2));
	out.set(3, src.test(3));
	out.set(4, src.test(4));
	out.set(5, src.test(5));
	out.set(6, src.test(6));
	out.set(7, src.test(7));
	out.set(8, src.test(8));
	out.set(9, src.test(9));
	out.set(10, src.test(10));
	s_halo_interface_flags_11 result;
	result.bits = out.value;
	return result;
}

void *c_levels_b_wrapper::get_flag_item(unsigned long index)
{
	if (index < k_levels_b_flag_item_count)
	{
		return &m_flag_items[index];
	}
	return NULL;
}

void *c_levels_b_wrapper::get_ptr_28(void)
{
	return reinterpret_cast<byte *>(&m_data) + 0x20;
}

long c_levels_b_wrapper::get_byte(long index)
{
	if (index >= 0 && static_cast<unsigned long>(index) < k_levels_b_byte_count)
	{
		return m_data.byte_array[index];
	}
	return -1;
}

bool c_levels_b_wrapper::set_byte(long index, signed char value)
{
	if (index >= 0 && static_cast<unsigned long>(index) < k_levels_b_byte_count)
	{
		m_data.byte_array[index] = value;
		return true;
	}
	return false;
}

long c_levels_b_wrapper::v14(void)
{
	return 0;
}

long c_levels_b_wrapper::v15(void)
{
	return 0;
}

class c_default_variant_wrapper
{
public:
	c_default_variant_wrapper(s_game_variant_options_16 const &options)
		: m_options(options)
	{
	}
	virtual void destroy(void);
	virtual wchar_t const *get_name(void);
	virtual void v2(void);
	virtual wchar_t const *get_description(void);
	virtual void v4(void);
	virtual bool v5(void);
	virtual bool v6(void);
	virtual void v7(void);
	virtual bool v8(void);
	virtual bool v9(void);
	virtual bool v10(void);
	virtual bool v11(void);
	virtual void v12(void);
	virtual void *get_options(void);

	s_game_variant_options_16 m_options;
};

static_assert(sizeof(c_default_variant_wrapper) == 0x18, "c_default_variant_wrapper");

void c_default_variant_wrapper::destroy(void)
{
	delete this;
}

wchar_t const *c_default_variant_wrapper::get_name(void)
{
	return L"Default Name";
}

void c_default_variant_wrapper::v2(void)
{
}

wchar_t const *c_default_variant_wrapper::get_description(void)
{
	return L"Default Description";
}

void c_default_variant_wrapper::v4(void)
{
}

bool c_default_variant_wrapper::v5(void)
{
	return true;
}

bool c_default_variant_wrapper::v6(void)
{
	return false;
}

void c_default_variant_wrapper::v7(void)
{
}

bool c_default_variant_wrapper::v8(void)
{
	return false;
}

bool c_default_variant_wrapper::v10(void)
{
	return true;
}

bool c_default_variant_wrapper::v11(void)
{
	return true;
}

void c_default_variant_wrapper::v12(void)
{
}

void *c_default_variant_wrapper::get_options(void)
{
	return &m_options;
}

class c_blf_data_access
{
public:
	virtual void destroy(void);
	virtual long read_start_of_file(s_blf_buffer_view const *buffer, unsigned long *out_version);
	virtual long find_chunk(s_blf_buffer_view const *buffer, s_blf_chunk_query const *query, s_blf_chunk_ref *out_chunk, byte *out_unknown);
	virtual long find_chunk_by_type(s_blf_buffer_view const *buffer, s_blf_chunk_query const *query, s_blf_chunk_ref *out_chunk, byte *out_unknown);
	virtual long verify_end_of_file(s_blf_buffer_view const *buffer, long offset, signed char auth_type);
	virtual long find_end_of_file(s_blf_buffer_view const *buffer, s_blf_chunk_query const *query, s_blf_chunk_ref *out_chunk, long *out_eof_offset, byte *out_unknown);
	virtual long write_end_of_file(byte *buffer, long buffer_size, long unused_param, long offset, signed char auth_type, byte const *auth_data, long auth_data_size);
	virtual long get_eof_chunk_size(signed char auth_type);
	virtual long get_eof_auth_data_size(signed char auth_type);
};

static_assert(sizeof(c_blf_data_access) == 0x8, "c_blf_data_access");

void c_blf_data_access::destroy(void)
{
	delete this;
}

#pragma strict_gs_check(push, on)
long c_blf_data_access::read_start_of_file(s_blf_buffer_view const *buffer, unsigned long *out_version)
{
	long result = 0;
	if (out_version != NULL)
	{
		*out_version = 0xffffffffUL;
	}
	if (!blf_buffer_view_is_valid(buffer))
	{
		result = 3;
	}
	else
	{
		unsigned long version = 0;
		if (!blf_read_start_of_file_chunk(buffer->data, buffer->size, const_cast<byte *>(&buffer->byte_swap), &version))
		{
			result = 4;
		}
		else
		{
			if (out_version != NULL)
			{
				*out_version = version;
			}
			result = 0;
		}
	}
	return result;
}

long c_blf_data_access::verify_end_of_file(s_blf_buffer_view const *buffer, long offset, signed char auth_type)
{
	if (!blf_buffer_view_is_valid(buffer) || offset < 0 || offset >= buffer->size || static_cast<byte>(auth_type) > 3)
	{
		return 3;
	}
	return blf_verify_end_of_file_chunk(buffer->data, buffer->size, buffer->byte_swap, buffer->data + offset, auth_type) ? 0 : 1;
}
#pragma strict_gs_check(pop)

long c_blf_data_access::get_eof_chunk_size(signed char auth_type)
{
	if (static_cast<byte>(auth_type) <= 3)
	{
		return blf_eof_chunk_size(auth_type);
	}
	return -1;
}

long c_blf_data_access::get_eof_auth_data_size(signed char auth_type)
{
	if (static_cast<byte>(auth_type) <= 3)
	{
		switch (auth_type)
		{
		case 1:
			return 0x11;
		case 2:
			return 0x11;
		case 3:
			return 0x11;
		default:
			break;
		}
	}
	return -1;
}

// The two factories at 0x1800cd290 and 0x1800cd370 both install the variant
// vtable above. Their own slots are in the interface at 0x181647f38.
class c_halo2_data_access
{
public:
	virtual void unknown0();
	virtual void *unknown1();
	virtual c_default_variant_wrapper *create_default_variant(s_game_variant_options_16 const *options);
	virtual c_halo2_map_variant *create_empty_map_variant(void const *data);
	virtual c_halo2_game_variant *read_game_variant(void const *buffer, long size);
	virtual c_halo2_game_variant *create_game_variant(s_halo_variant_data const *data);
	virtual bool unknown6();
	virtual void *unknown7();
	virtual bool unknown8();
	virtual c_blf_data_access *create_blf_data_access();
	virtual void unknown10();
	virtual void unknown11();
	virtual bool unknown12();
	virtual long get_engine_type(long game_type) const;
	virtual long map_variant_kind(signed char kind);
	virtual long unknown15();
	virtual long unknown16();
};

void c_halo2_data_access::unknown0()
{
}

void *c_halo2_data_access::unknown1()
{
	return NULL;
}

c_default_variant_wrapper *c_halo2_data_access::create_default_variant(s_game_variant_options_16 const *options)
{
	return new c_default_variant_wrapper(*options);
}

c_halo2_map_variant *c_halo2_data_access::create_empty_map_variant(void const *data)
{
	return reinterpret_cast<c_halo2_map_variant *>(new c_default_variant_wrapper(*reinterpret_cast<s_game_variant_options_16 const *>(&k_empty_map_id)));
}

bool c_halo2_data_access::unknown6()
{
	return true;
}

void *c_halo2_data_access::unknown7()
{
	return NULL;
}

bool c_halo2_data_access::unknown8()
{
	return false;
}

c_blf_data_access *c_halo2_data_access::create_blf_data_access()
{
	return new c_blf_data_access();
}

bool c_halo2_data_access::unknown12()
{
	return false;
}

long c_halo2_data_access::map_variant_kind(signed char kind)
{
	switch (kind)
	{
	case 0:
		return 0;
	case 0x13:
		return 1;
	default:
		return -1;
	}
}

long c_halo2_data_access::unknown15()
{
	return 0;
}

long c_halo2_data_access::unknown16()
{
	return 0;
}

c_halo2_data_access *shell_halo_interface_create_data_access(void)
{
	return new c_halo2_data_access();
}

c_halo2_game_variant *c_halo2_data_access::create_game_variant(s_halo_variant_data const *data)
{
	if (data)
	{
		return new c_halo2_game_variant(*data);
	}
	return NULL;
}

c_halo2_game_variant *c_halo2_data_access::read_game_variant(void const *buffer, long size)
{
	s_halo_variant_data data;
	memset(&data, 0, sizeof(data));
	memcpy(&data, buffer, MIN(sizeof(data), size));
	game_engine_variant_validate(&data.variant);
	return new c_halo2_game_variant(data);
}

long c_halo2_data_access::get_engine_type(long game_type) const
{
	switch (game_type)
	{
	case 18: return _game_engine_type_none;
	case 0: return _game_engine_type_ctf;
	case 1: return _game_engine_type_slayer;
	case 2: return _game_engine_type_oddball;
	case 3: return _game_engine_type_king;
	case 7: return _game_engine_type_race;
	case 22: return _game_engine_type_headhunter;
	case 4: return _game_engine_type_juggernaut;
	case 15: return _game_engine_type_territories;
	case 16: return _game_engine_type_assault;
	case 14: return _game_engine_type_vip;
	case 5: return _game_engine_type_infection;
	case 28: return k_number_of_game_engine_types;
	default: return NONE;
	}
}
