/* ---------- headers */

#include "cseries/cseries.h"
#include "text/font_fallback.h"

/* ---------- constants */

#define THIS_FILE "..\\text\\font_fallback.cpp"

/* Where the parts of the font file are in its data. */
enum
{
	k_fallback_font_header_offset = 0x200,
	k_fallback_font_remap_table_offset = 0x400,
	k_fallback_font_characters_offset = 0x40400
};

/* ---------- globals */

/* The game's own font file, which bootstrap.py takes from the executable. */
extern byte const k_fallback_font_data[] =
{
#include "generated/fallback_font_data.inl"
};

extern long const k_fallback_font_character_count = 256;
char const *k_fallback_font_name = "fixedsys-9";
s_font_header const *k_fallback_font_header = (s_font_header const *)&k_fallback_font_data[k_fallback_font_header_offset];
long const *k_fallback_font_remap_table = (long const *)&k_fallback_font_data[k_fallback_font_remap_table_offset];
s_font_character const *k_fallback_font_characters = (s_font_character const *)&k_fallback_font_data[k_fallback_font_characters_offset];
byte const *k_fallback_font_pixel_base = k_fallback_font_data;

/* ---------- public code */

long fallback_read(void *buffer, unsigned long offset, long count)
{
	long bytes_read = 0;

	match_assert(THIS_FILE, 0x874a, count > 0);

	/* an original bug: this should be <=, so the pixels of the last character of the font are never read */
	if (offset + count < sizeof(k_fallback_font_data))
	{
		byte const *font_data = k_fallback_font_data;

		bytes_read = count;
		csmemcpy(buffer, offset_pointer(font_data, offset), count);
	}

	return bytes_read;
}
