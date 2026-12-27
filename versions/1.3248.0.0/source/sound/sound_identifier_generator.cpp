#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_identifier_generator.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_identifier_generator.cpp"

/* ---------- prototypes */

inline unsigned short generate_sound_identifier_salt(e_sound_identifier_type identifier_type);

/* ---------- public code */

long create_sound_identifier(long datum_index, e_sound_identifier_type type)
{
	match_assert(THIS_FILE, 30, datum_index!=NONE);
	match_assert(THIS_FILE, 31, IN_RANGE(type, 0, k_number_of_sound_identifier_types-1));

	return generate_sound_identifier_salt(type) | datum_index;
}

e_sound_identifier_type sound_identifier_get_type(long sound_identifier)
{
	return (e_sound_identifier_type)((sound_identifier & k_sound_identifier_type_mask) >> k_sound_identifier_type_shift);
}

long sound_identifier_get_datum_index(long sound_identifier, e_sound_identifier_type type)
{
	match_assert(THIS_FILE, 44, sound_identifier_get_type(sound_identifier)==type);

	return sound_identifier & ~generate_sound_identifier_salt(type);
}

inline unsigned short generate_sound_identifier_salt(e_sound_identifier_type identifier_type)
{
	return (unsigned short)((identifier_type << k_sound_identifier_type_shift) & k_sound_identifier_type_mask);
}
