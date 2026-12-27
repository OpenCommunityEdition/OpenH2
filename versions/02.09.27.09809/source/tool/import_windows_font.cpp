/* ---------- headers */

/* GLYPHSET and the functions for it came with Windows 2000 */
#define _WIN32_WINNT 0x0500
#define WINVER 0x0500

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "tool/import_windows_font.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/static_arrays.h"
#include "math/color_math.h"
#include "tag_files/files.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "tool/tool.h"
#include "toolbox/file_helpers.h"

#include <commdlg.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* cl expands the real function */
#undef memset

/* ---------- constants */

#define THIS_FILE ".\\import_windows_font.cpp"

enum
{
	NUMBER_OF_UTF16_CHARACTERS = 0x10000,
	NUMBER_OF_CHARACTER_SETS = 19,
	MAXIMUM_WINDOWS_KERNING_PAIRS = 768,
	MAXIMUM_GLYPH_OUTLINE_SIZE = 0x10000,
	POINTS_PER_INCH = 72,

	/* with the option -ea the characters before this one come from a second font */
	FIRST_EAST_ASIAN_CHARACTER = 0x3000,

	MAXIMUM_FONT_ICONS = 512,
	MAXIMUM_CHARACTER_PIXELS = 10000,
	FONT_FILE_BLOCK_SIZE = 512,
	k_font_file_public_header_offset = 512,
	FONT_FILE_CHARACTER_INDICES_OFFSET = 1024,
	FONT_FILE_CHARACTERS_OFFSET = FONT_FILE_CHARACTER_INDICES_OFFSET + NUMBER_OF_UTF16_CHARACTERS * sizeof(long),
	k_font_maximum_unpacked_pixel_count = 0x4000
};

/* ---------- types */

typedef c_static_flags<NUMBER_OF_UTF16_CHARACTERS> c_character_flags;
typedef c_static_flags<NUMBER_OF_CHARACTER_SETS> c_character_set_flags;

/* where a character is in the bitmap of the whole font */
struct font_glyph
{
	word character;
	short x;
	short y;
	short width;
	short height;
	short origin_x;
	short pixel_width;
	short character_width;
};

struct s_exported_kerning_pair
{
	word first_character;
	word second_character;

	bool operator<(s_exported_kerning_pair const &other) const
	{
		return first_character < other.first_character || (other.first_character >= first_character && second_character < other.second_character);
	}
};

/* ---------- prototypes */

static bool import_font(char const *file_name, char const *option);
static void calculate_font_texture_size(HDC context, HFONT font, HFONT english_font, long height, unsigned long const *character_bv, long maximum_character_count, unsigned long *texture_width_out, unsigned long *texture_height_out);
static int __cdecl kerning_pairs_sort_proc(void const *a, void const *b);
bool character_needs_kerning(char character);
static bool kerning_pair_is_useful(char first_character, char second_character);
void font_write_glyph(s_font_header *header, s_file_reference *file, pixel32 const *pixels, long texture_width, TEXTMETRICA const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer);
void font_write_icon(s_font_header *header, s_file_reference *file, bitmap_data const *icon_bitmap, TEXTMETRICA const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer);
static bool font_load_icons(bitmap_data **icon_bitmaps, unsigned long const *characters, long *icon_characters, long maximum_icon_count, long *icon_count);
long font_get_available_characters(HDC context, long maximum_character_count, unsigned long *vector);
static long font_replace_english_characters(HFONT font, unsigned long *vector, HDC context);
static void font_print_information(HDC context);
static long font_get_kerning_pairs(HDC context, KERNINGPAIR *kerning_pairs);

/* ---------- classes */

/* Writes every glyph of a font as a TIFF with a text of its measures, and the pairs of characters that are kerned. */
class c_windows_font_exporter
{
public:
	c_windows_font_exporter(void)
	{
	}

	~c_windows_font_exporter(void)
	{
	}

	bool initialize(char const *output_directory_name, char const *input_font_name, char const *typeface_name, long point_size);
	void dispose(void);
	void export_font(void);

private:
	static int CALLBACK enumerate_character_set(LOGFONTW const *logical_font, TEXTMETRICW const *metrics, DWORD font_type, LPARAM user_data);

	void export_character_set(long character_set_index);
	long export_glyphs(long character_count, unsigned long const *bit_vector);
	void add_kerning_pairs(void);
	void export_kerning_pairs(void);

	c_character_flags m_exported_characters;
	HDC m_context;
	LOGFONTW m_logical_font;
	long m_exported_character_count;
	s_file_reference m_directory;
	std::map<s_exported_kerning_pair, long> m_kerning_pairs;
};

/* ---------- globals */

static long const character_sets[NUMBER_OF_CHARACTER_SETS] =
{
	ANSI_CHARSET,
	BALTIC_CHARSET,
	CHINESEBIG5_CHARSET,
	DEFAULT_CHARSET,
	EASTEUROPE_CHARSET,
	GB2312_CHARSET,
	GREEK_CHARSET,
	HANGUL_CHARSET,
	MAC_CHARSET,
	OEM_CHARSET,
	RUSSIAN_CHARSET,
	SHIFTJIS_CHARSET,
	SYMBOL_CHARSET,
	TURKISH_CHARSET,
	VIETNAMESE_CHARSET,
	JOHAB_CHARSET,
	HEBREW_CHARSET,
	ARABIC_CHARSET,
	THAI_CHARSET
};

static char const *character_set_names[NUMBER_OF_CHARACTER_SETS] =
{
	"ANSI",
	"BALTIC",
	"CHINESEBIG5",
	"DEFAULT",
	"EASTEUROPE",
	"GB2312",
	"GREEK",
	"HANGUL",
	"MAC",
	"OEM",
	"RUSSIAN",
	"SHIFTJIS",
	"SYMBOL",
	"TURKISH",
	"VIETNAMESE",
	"JOHAB",
	"HEBREW",
	"ARABIC",
	"THAI"
};

/* ---------- code */

/* Not static as long as the import, which uses it too, is missing. */
static void calculate_font_texture_size(HDC context, HFONT font, HFONT english_font, long height, unsigned long const *character_bv, long maximum_character_count, unsigned long *texture_width_out, unsigned long *texture_height_out)
{
	unsigned long texture_width = *texture_width_out;
	unsigned long texture_height = *texture_height_out;
	bool too_small;

	match_assert(THIS_FILE, 145, texture_width && texture_height);

	do
	{
		long x = 0;
		long y = 0;

		too_small = false;

		for (long character = 0; !too_small && character < maximum_character_count; character++)
		{
			if (character == 0)
			{
				if (english_font && !SelectObject(context, english_font))
				{
					error(_error_silent, "### ERROR SelectObject() failed on the font handle, aborting");
				}
			}
			else if (character == FIRST_EAST_ASIAN_CHARACTER && english_font)
			{
				if (!SelectObject(context, font))
				{
					error(_error_silent, "### ERROR SelectObject() failed on the font handle, aborting");
				}
			}

			if (BIT_VECTOR_TEST_FLAG(character_bv, character))
			{
				wchar_t string[2] = L"x";
				SIZE size;
				ABC abc;

				string[0] = (wchar_t)character;
				GetTextExtentPoint32W(context, string, 1, &size);

				if (x + 2 * size.cx + 1 > texture_width)
				{
					x = 0;
					y += height + 1;

					if (y + height + 1 > texture_height)
					{
						if (texture_width < texture_height)
						{
							texture_width *= 2;
						}
						else
						{
							texture_height *= 2;
						}

						too_small = true;
					}
				}

				if (!GetCharABCWidthsW(context, string[0], string[0], &abc))
				{
					x += size.cx + 2;
				}
				else
				{
					x += abc.abcB + 2;
				}
			}
		}
	}
	while (too_small);

	*texture_width_out = texture_width;
	*texture_height_out = texture_height;
}

static int __cdecl kerning_pairs_sort_proc(void const *a, void const *b)
{
	KERNINGPAIR const *pair0 = (KERNINGPAIR const *)a;
	KERNINGPAIR const *pair1 = (KERNINGPAIR const *)b;

	int result;

	if (pair0->wFirst < pair1->wFirst)
	{
		result = -1;
	}
	else if (pair0->wFirst > pair1->wFirst)
	{
		result = 1;
	}
	else if (pair0->wSecond < pair1->wSecond)
	{
		result = -1;
	}
	else if (pair0->wSecond > pair1->wSecond)
	{
		result = 1;
	}
	else
	{
		result = 0;
	}

	return result;
}

bool character_needs_kerning(char character)
{
	bool result = false;

	char const important_characters[] =
	{
		'A', 'B', 'D', 'F', 'Y', 'W', 'V', 'U', 'T', 'F',
		'a', 'e', 'y', 'l', 'o', 'm', 'n', 'r', 'u', 'v'
	};

	for (unsigned long i = 0; i < NUMBEROF(important_characters); i++)
	{
		if (character == important_characters[i])
		{
			result = true;
		}
	}

	return result;
}

static inline bool character_can_be_kerned(char character)
{
	bool lowercase = false;
	if (character == '.' || character == ',' || character == ':' || character == ';')
		return true;
	if (character >= 'a' && character <= 'z')
		lowercase = true;
	return (character >= 'A' && character <= 'Z') || lowercase;
}

static bool kerning_pair_is_useful(char first_character, char second_character)
{
	bool useful = false;

	if (character_can_be_kerned(first_character) && character_can_be_kerned(second_character))
	{
		if (character_needs_kerning(first_character) || character_needs_kerning(second_character))
		{
			useful = true;
		}
	}

	return useful;
}

void font_write_glyph(s_font_header *header, s_file_reference *file, pixel32 const *pixels, long texture_width, TEXTMETRICA const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer)
{
	long data_size = *pixel_data_size;
	long unpacked_size = *total_unpacked_size;
	byte *data_buffer = *pixel_data_buffer;
	s_font_character character;
	long unpacked_pixel_count;
	long packed_pixel_count;
	bool success;
	byte packed_buffer[MAXIMUM_CHARACTER_PIXELS];
	unsigned short unpacked_buffer[MAXIMUM_CHARACTER_PIXELS];
	unsigned short verify_buffer[MAXIMUM_CHARACTER_PIXELS];

	csmemset(&character, 0, sizeof(character));
	character.character_width = glyph->character_width;
	character.bitmap_width = glyph->width;
	character.bitmap_height = glyph->height;
	character.initial_offset = glyph->origin_x;
	character.bitmap_origin_y = (short)text_metrics->tmAscent;
	character.pixel_address = pixel_data_offset + data_size;
	font_character_validate(&character);

	unpacked_pixel_count = 0;

	for (long row = 0; row < character.bitmap_height; row++)
	{
		long y = glyph->y + row;

		for (long column = 0; column < character.bitmap_width; column++)
		{
			pixel32 pixel = pixels[y * texture_width + glyph->x + column];

			// white, the brightness is the alpha
			unpacked_buffer[unpacked_pixel_count++] = (unsigned short)(((pixel & 0xff) << 8) | 0xfff);
		}
	}

	packed_pixel_count = font_pack_character_pixels(unpacked_pixel_count, unpacked_buffer, packed_buffer);
	match_assert(THIS_FILE, 396, unpacked_pixel_count == font_unpack_character_pixels(packed_pixel_count, packed_buffer, NULL));
	match_assert(THIS_FILE, 397, packed_pixel_count < k_font_maximum_packed_byte_count);
	match_assert(THIS_FILE, 398, unpacked_pixel_count < k_font_maximum_unpacked_pixel_count);
	character.packed_size = (word)packed_pixel_count;
	font_unpack_character_pixels(packed_pixel_count, packed_buffer, verify_buffer);
	success = file_write(file, sizeof(character), &character);
	match_assert(THIS_FILE, 405, success);

	header->maximum_packed_character_size = MAX(packed_pixel_count, header->maximum_packed_character_size);
	header->maximum_unpacked_character_size = MAX(unpacked_pixel_count, header->maximum_unpacked_character_size);

	data_buffer = (byte *)debug_realloc(data_buffer, data_size + packed_pixel_count, 0, THIS_FILE, 410, NULL, NULL, NULL);
	match_vassert(THIS_FILE, 411, data_buffer != NULL, "pixel_data_buffer != NULL");
	csmemcpy(data_buffer + data_size, packed_buffer, packed_pixel_count);

	*pixel_data_size = data_size + packed_pixel_count;
	*total_unpacked_size = unpacked_size + unpacked_pixel_count;
	*pixel_data_buffer = data_buffer;
}

void font_write_icon(s_font_header *header, s_file_reference *file, bitmap_data const *icon_bitmap, TEXTMETRICA const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer)
{
	long data_size = *pixel_data_size;
	long unpacked_size = *total_unpacked_size;
	byte *data_buffer = *pixel_data_buffer;
	s_font_character character;
	long unpacked_pixel_count = 0;
	long packed_pixel_count;
	bool success;
	byte packed_buffer[MAXIMUM_CHARACTER_PIXELS];
	unsigned short unpacked_buffer[MAXIMUM_CHARACTER_PIXELS];
	unsigned short verify_buffer[MAXIMUM_CHARACTER_PIXELS];

	csmemset(&character, 0, sizeof(character));
	character.character_width = icon_bitmap->width;
	character.bitmap_width = icon_bitmap->width;
	character.bitmap_height = icon_bitmap->height;
	character.initial_offset = 0;
	character.bitmap_origin_y = (short)text_metrics->tmAscent;
	character.pixel_address = pixel_data_offset + data_size;
	font_character_validate(&character);

	for (long row = 0; row < icon_bitmap->height; row++)
	{
		for (long column = 0; column < icon_bitmap->width; column++)
		{
			byte const *pixels = (byte const *)bitmap_2d_address(icon_bitmap, 0, (short)row, 0);

			unpacked_buffer[unpacked_pixel_count++] = (word)(((((((unsigned long)(pixels[column * 4 + 3] >> 4) << 4) | (pixels[column * 4 + 2] >> 4)) << 4) | (pixels[column * 4 + 1] >> 4)) << 4) | ((*(pixel32 const *)&pixels[column * 4] >> 4) & 0xf));
		}
	}

	packed_pixel_count = font_pack_character_pixels(unpacked_pixel_count, unpacked_buffer, packed_buffer);
	match_assert(THIS_FILE, 484, unpacked_pixel_count == font_unpack_character_pixels(packed_pixel_count, packed_buffer, NULL));
	character.packed_size = (word)packed_pixel_count;
	font_unpack_character_pixels(packed_pixel_count, packed_buffer, verify_buffer);
	success = file_write(file, sizeof(character), &character);
	match_assert(THIS_FILE, 491, success);

	header->maximum_packed_character_size = MAX(packed_pixel_count, header->maximum_packed_character_size);
	header->maximum_unpacked_character_size = MAX(unpacked_pixel_count, header->maximum_unpacked_character_size);

	data_buffer = (byte *)debug_realloc(data_buffer, data_size + packed_pixel_count, 0, THIS_FILE, 496, NULL, NULL, NULL);
	match_vassert(THIS_FILE, 497, data_buffer != NULL, "pixel_data_buffer != NULL");
	csmemcpy(data_buffer + data_size, packed_buffer, packed_pixel_count);

	*pixel_data_size = data_size + packed_pixel_count;
	*total_unpacked_size = unpacked_size + unpacked_pixel_count;
	*pixel_data_buffer = data_buffer;
}

static bool font_load_icons(bitmap_data **icon_bitmaps, unsigned long const *characters, long *icon_characters, long maximum_icon_count, long *icon_count)
{
	long count = 0;
	wchar_t const *icon_names[] =
	{
		L"a-button",
		L"b-button",
		L"x-button",
		L"y-button",
		L"black-button",
		L"white-button",
		L"left-trigger",
		L"right-trigger",
		L"dpad-up",
		L"dpad-down",
		L"dpad-left",
		L"dpad-right",
		L"start-button",
		L"back-button",
		L"left-thumb",
		L"right-thumb",
		L"left-stick",
		L"right-stick",
		L"battle_rifle",
		L"bomb",
		L"brute_shot",
		L"carbine",
		L"flag",
		L"flak_cannon",
		L"flamethrower",
		L"fuel_rod",
		L"magnum",
		L"needler",
		L"oddball",
		L"plasma_pistol",
		L"plasma_rifle",
		L"plasma_sword",
		L"rocket_launcher",
		L"shotgun",
		L"smg",
		L"sniper",
		L"beam_rifle",
		L"disintegrator",
		L"sentinel_beam_weapon",
		L"sentinel_needle_weapon",
		L"sentinel_grenade_weapon",
		L"sentinel_charge_weapon",
		L"brute_plasma_rifle",
		L"silenced_smg",
		L"animating_left_thumbstick0",
		L"animating_left_thumbstick1",
		L"animating_left_thumbstick2",
		L"animating_right_thumbstick0",
		L"animating_right_thumbstick1",
		L"animating_right_thumbstick2"
	};
	long const icon_name_characters[] =
	{
		_unicode_private_font_icon_a_button,
		_unicode_private_font_icon_b_button,
		_unicode_private_font_icon_x_button,
		_unicode_private_font_icon_y_button,
		_unicode_private_font_icon_black_button,
		_unicode_private_font_icon_white_button,
		_unicode_private_font_icon_left_trigger,
		_unicode_private_font_icon_right_trigger,
		_unicode_private_font_icon_dpad_up,
		_unicode_private_font_icon_dpad_down,
		_unicode_private_font_icon_dpad_left,
		_unicode_private_font_icon_dpad_right,
		_unicode_private_font_icon_start_button,
		_unicode_private_font_icon_back_button,
		_unicode_private_font_icon_left_thumb,
		_unicode_private_font_icon_right_thumb,
		_unicode_private_font_icon_left_stick,
		_unicode_private_font_icon_right_stick,
		_unicode_private_font_icon_weapon_battle_rifle,
		_unicode_private_font_icon_weapon_bomb,
		_unicode_private_font_icon_weapon_brute_shot,
		_unicode_private_font_icon_weapon_carbine,
		_unicode_private_font_icon_weapon_flag,
		_unicode_private_font_icon_weapon_flak_cannon,
		_unicode_private_font_icon_weapon_flamethrower,
		_unicode_private_font_icon_weapon_fuel_rod,
		_unicode_private_font_icon_weapon_magnum,
		_unicode_private_font_icon_weapon_needler,
		_unicode_private_font_icon_weapon_oddball,
		_unicode_private_font_icon_weapon_plasma_pistol,
		_unicode_private_font_icon_weapon_plasma_rifle,
		_unicode_private_font_icon_weapon_plasma_sword,
		_unicode_private_font_icon_weapon_rocket_launcher,
		_unicode_private_font_icon_weapon_shotgun,
		_unicode_private_font_icon_weapon_smg,
		_unicode_private_font_icon_weapon_sniper,
		_unicode_private_font_icon_weapon_beam_rifle,
		_unicode_private_font_icon_weapon_disintegrator,
		_unicode_private_font_icon_weapon_sentinel_beam,
		_unicode_private_font_icon_weapon_sentinel_needle,
		_unicode_private_font_icon_weapon_sentinel_grenade,
		_unicode_private_font_icon_weapon_sentinel_charge,
		_unicode_private_font_icon_weapon_brute_plasma_rifle,
		_unicode_private_font_icon_weapon_silenced_smg,
		_unicode_private_font_icon_animating_left_thumbstick0,
		_unicode_private_font_icon_animating_left_thumbstick1,
		_unicode_private_font_icon_animating_left_thumbstick2,
		_unicode_private_font_icon_animating_right_thumbstick0,
		_unicode_private_font_icon_animating_right_thumbstick1,
		_unicode_private_font_icon_animating_right_thumbstick2
	};
	bool success = true;
	s_file_reference directory;
	s_file_reference file;
	s_find_file_data find_file_data;

	for (; count < NUMBEROF(icon_names) && count < maximum_icon_count; count++)
	{
		char icon_name[256];
		char icon_file_name[256];
		s_file_reference icon_file;

		wchar_string_to_ascii_string(icon_names[count], icon_name, sizeof(icon_name));
		csnzprintf(icon_file_name, sizeof(icon_file_name), "data\\font_icons\\%s.tif", icon_name);

		s_file_reference *file = file_reference_create_from_path(&icon_file, icon_file_name, false);

		icon_bitmaps[count] = NULL;
		tiff_import(file, &icon_bitmaps[count], NULL, _bitmap_format_a8r8g8b8);

		if (!icon_bitmaps[count])
		{
			error(_error_silent, "### ERROR failed to open font icon file '%s'", icon_file_name);
			success = false;
		}

		icon_characters[count] = icon_name_characters[count];
	}

	// icons of other characters: custom_icon_<number of the character>.tif
	file_reference_create_from_path(&directory, "data\\font_icons", true);
	find_files_start(&find_file_data, FLAG(_find_files_recursive_bit), &directory);

	while (find_files_next(&find_file_data, &file, NULL))
	{
		char name[256] = { 0 };
		char extension[256] = { 0 };

		file_reference_get_name(&file, FLAG(_name_filename_bit), name);
		file_reference_get_name(&file, FLAG(_name_extension_bit), extension);

		bool is_custom_icon = strncmp(name, "custom_icon_", strlen("custom_icon_")) == 0;
		bool is_tiff = strcmp(extension, "tif") == 0;

		if (is_custom_icon && is_tiff)
		{
			char const *character_name = name + strlen("custom_icon_");
			long character = NONE;

			sscanf(character_name, "%x", &character);

			if (character != NONE && count < maximum_icon_count && character < NUMBER_OF_UTF16_CHARACTERS)
			{
				if (!BIT_VECTOR_TEST_FLAG(characters, character))
				{
					icon_characters[count] = character;
					tiff_import(&file, &icon_bitmaps[count], NULL, _bitmap_format_a8r8g8b8);
					count++;
				}
			}
			else
			{
				success = false;
			}
		}
	}

	*icon_count = count;

	return success;
}

long font_get_available_characters(HDC context, long maximum_character_count, unsigned long *vector)
{
	long available_count = 0, skipped_count = 0;
	GLYPHSET *glyph_set = (GLYPHSET *)match_malloc(THIS_FILE, 716, GetFontUnicodeRanges(context, NULL));

	GetFontUnicodeRanges(context, glyph_set);
	csmemset(vector, 0, BIT_VECTOR_SIZE_IN_BYTES(maximum_character_count));

	for (unsigned long range_index = 0; range_index < glyph_set->cRanges; range_index++)
	{
		for (long character_index = 0; character_index < glyph_set->ranges[range_index].cGlyphs; character_index++)
		{
			long character = glyph_set->ranges[range_index].wcLow + character_index;

			if (character < maximum_character_count)
			{
				wchar_t string[2];
				WORD wGlyphIndex;

				string[0] = (wchar_t)character;
				string[1] = 0;
				GetGlyphIndicesW(context, string, 1, &wGlyphIndex, GGI_MARK_NONEXISTING_GLYPHS);

				if (wGlyphIndex == 0)
				{
					skipped_count++;
				}
				else if (wGlyphIndex == 0xffff)
				{
					skipped_count++;
				}
				else
				{
					BIT_VECTOR_SET_FLAG(vector, character, true);
					available_count++;
				}
			}
		}
	}

	match_free(THIS_FILE, 756, glyph_set);

	if (skipped_count > 0)
	{
		error(_error_silent, "skipped %d characters", skipped_count);
	}

	return available_count;
}

/* Takes the characters before the East Asian ones from another font; returns by how much the number of characters changes. */
static long font_replace_english_characters(HFONT font, unsigned long *vector, HDC context)
{
	long difference = 0;

	if (!SelectObject(context, font))
	{
		error(_error_silent, "### ERROR SelectObject() failed on the font handle, aborting");
	}

	for (long character = 0; character < FIRST_EAST_ASIAN_CHARACTER; character++)
	{
		wchar_t string[2];
		WORD wGlyphIndex;

		string[0] = (wchar_t)character;
		string[1] = 0;
		GetGlyphIndicesW(context, string, 1, &wGlyphIndex, GGI_MARK_NONEXISTING_GLYPHS);

		if (wGlyphIndex == 0)
		{
			if (BIT_VECTOR_TEST_FLAG(vector, character))
			{
				BIT_VECTOR_SET_FLAG(vector, character, false);
				difference--;
			}
		}
		else if (wGlyphIndex == 0xffff)
		{
			if (BIT_VECTOR_TEST_FLAG(vector, character))
			{
				BIT_VECTOR_SET_FLAG(vector, character, false);
				difference--;
			}
		}
		else if (!BIT_VECTOR_TEST_FLAG(vector, character))
		{
			BIT_VECTOR_SET_FLAG(vector, character, true);
			difference++;
		}
	}

	return difference;
}

static void font_print_information(HDC context)
{
	unsigned long language_info;

	printf("GetFontLanguageInfo() returned ");
	language_info = GetFontLanguageInfo(context);

	if (language_info == 0)
	{
		printf("0 (font is 'normalized')\n");
	}
	else if (language_info == GCP_ERROR)
	{
		printf("GCP_ERROR\n");
	}
	else
	{
		if (language_info & GCP_DBCS)
		{
			printf("GCP_DBCS (the character set is DBCS)\n");
		}

		if (language_info & GCP_DIACRITIC)
		{
			printf("GCP_DIACRITIC (the font/language contains diacritic glyphs)\n");
		}

		if (language_info & FLI_GLYPHS)
		{
			printf("FLI_GLYPHS (the font contains extra glyphs)\n");
		}

		if (language_info & GCP_GLYPHSHAPE)
		{
			printf("GCP_GLYPHSHAPE (the font/language contains multiple glyphs per code page)\n");
		}

		if (language_info & GCP_KASHIDA)
		{
			printf("GCP_KASHIDA (the font/language permits Kashidas)\n");
		}

		if (language_info & GCP_LIGATE)
		{
			printf("GCP_LIGATE (the font/language contains ligation glyphs\n");
		}

		if (language_info & GCP_USEKERNING)
		{
			printf("GCP_USEKERNING\n");
		}

		if (language_info & GCP_REORDER)
		{
			printf("GCP_REORDER (font requires reordering for display)\n");
		}
	}

	printf("GetTextCharset() returned ");

	switch (GetTextCharset(context))
	{
		case ANSI_CHARSET:
			printf("ANSI_CHARSET\n");
			break;

		case BALTIC_CHARSET:
			printf("BALTIC_CHARSET\n");
			break;

		case CHINESEBIG5_CHARSET:
			printf("CHINESEBIG5_CHARSET\n");
			break;

		case DEFAULT_CHARSET:
			printf("DEFAULT_CHARSET\n");
			break;

		case EASTEUROPE_CHARSET:
			printf("EASTEUROPE_CHARSET\n");
			break;

		case GB2312_CHARSET:
			printf("GB2312_CHARSET\n");
			break;

		case GREEK_CHARSET:
			printf("GREEK_CHARSET\n");
			break;

		case HANGUL_CHARSET:
			printf("HANGUL_CHARSET\n");
			break;

		case MAC_CHARSET:
			printf("MAC_CHARSET\n");
			break;

		case OEM_CHARSET:
			printf("OEM_CHARSET\n");
			break;

		case RUSSIAN_CHARSET:
			printf("RUSSIAN_CHARSET\n");
			break;

		case SHIFTJIS_CHARSET:
			printf("SHIFTJIS_CHARSET\n");
			break;

		case SYMBOL_CHARSET:
			printf("SYMBOL_CHARSET\n");
			break;

		case TURKISH_CHARSET:
			printf("TURKISH_CHARSET\n");
			break;

		case JOHAB_CHARSET:
			printf("JOHAB_CHARSET\n");
			break;

		case HEBREW_CHARSET:
			printf("HEBREW_CHARSET\n");
			break;

		case ARABIC_CHARSET:
			printf("ARABIC_CHARSET\n");
			break;

		case THAI_CHARSET:
			printf("THAI_CHARSET\n");
			break;

		default:
			printf("an unknown return code\n");
			break;
	}
}

/* The pairs that the game has a use for, sorted. */
static long font_get_kerning_pairs(HDC context, KERNINGPAIR *kerning_pairs)
{
	KERNINGPAIR temp_kerning_pairs[MAXIMUM_WINDOWS_KERNING_PAIRS];
	unsigned long windows_kerning_pair_count = GetKerningPairsA(context, MAXIMUM_WINDOWS_KERNING_PAIRS, temp_kerning_pairs);
	unsigned long kerning_pair_count = windows_kerning_pair_count;
	unsigned long i;

	// the pairs that the game has no use for go to the end
	for (i = 0; i < windows_kerning_pair_count; i++)
	{
		if (!kerning_pair_is_useful((char)temp_kerning_pairs[i].wFirst, (char)temp_kerning_pairs[i].wSecond) ||
			temp_kerning_pairs[i].iKernAmount == 0 ||
			temp_kerning_pairs[i].wFirst > UNSIGNED_CHAR_MAX ||
			temp_kerning_pairs[i].wSecond > UNSIGNED_CHAR_MAX)
		{
			temp_kerning_pairs[i].wFirst = temp_kerning_pairs[i].wSecond = UNSIGNED_CHAR_MAX + 1;
			kerning_pair_count--;
		}
	}

	if (windows_kerning_pair_count == 0)
	{
		printf("this font has no kerning pairs\n");
	}
	else
	{
		if (kerning_pair_count > k_font_maximum_number_of_kerning_pairs)
		{
			error(_error_silent, "### WARNING this font has more kerning pairs than the game font file format can support; some will be lost");
		}

		qsort(temp_kerning_pairs, windows_kerning_pair_count, sizeof(KERNINGPAIR), kerning_pairs_sort_proc);

		if (kerning_pair_count > k_font_maximum_number_of_kerning_pairs)
		{
			kerning_pair_count = k_font_maximum_number_of_kerning_pairs;
		}

		for (i = 0; i < kerning_pair_count; i++)
		{
			kerning_pairs[i] = temp_kerning_pairs[i];
			uprintf(L"kerning pair: %c%c : %d\n", kerning_pairs[i].wFirst, kerning_pairs[i].wSecond, kerning_pairs[i].iKernAmount);
		}
	}

	return kerning_pair_count;
}

static bool import_font(char const *file_name, char const *option)
{
	bool success;
	long point_size = 0;
	long line_height = 0;
	long weight = FW_NORMAL;
	bool italic = false;
	CHOOSEFONTW choose_font = { 0 };
	LOGFONTW log_font = { 0 };
	long english_point_size = 0;
	long english_line_height = 0;
	long english_weight = FW_NORMAL;
	bool english_italic = false;
	CHOOSEFONTW choose_font_override = { 0 };
	LOGFONTW log_font_override = { 0 };
	HFONT english_font = NULL;
	long east_asian_offset = 0;
	bool has_english_font = false;

	// -ea:n: the first font is only for East Asian characters, n pixels lower than the second
	if (option && strncmp(option, "-ea:", 4) == 0)
	{
		has_english_font = true;
		east_asian_offset = atoi(option + 4);
	}

	choose_font.lStructSize = sizeof(choose_font);
	choose_font.lpLogFont = &log_font;
	choose_font.Flags = CF_SCREENFONTS;
	success = ChooseFontW(&choose_font) == TRUE;

	if (success)
	{
		uprintf(L"importing '%s'\n", choose_font.lpLogFont->lfFaceName);
		point_size = choose_font.iPointSize / 10;
		weight = choose_font.lpLogFont->lfWeight;
		italic = choose_font.lpLogFont->lfItalic != 0;
	}

	if (has_english_font)
	{
		choose_font_override.lStructSize = sizeof(choose_font_override);
		choose_font_override.lpLogFont = &log_font_override;
		choose_font_override.Flags = CF_SCREENFONTS;
		success = ChooseFontW(&choose_font_override) == TRUE;

		if (success)
		{
			uprintf(L"importing '%s'\n", choose_font_override.lpLogFont->lfFaceName);
			english_point_size = choose_font_override.iPointSize / 10;
			english_weight = choose_font_override.lpLogFont->lfWeight;
			english_italic = choose_font_override.lpLogFont->lfItalic != 0;
		}
	}

	if (success)
	{
		HDC context = CreateCompatibleDC(NULL);
		long number_of_glyphs = 0;
		font_glyph *glyphs = NULL;
		HBITMAP bitmap = NULL;
		bitmap_data *icon_bitmaps[MAXIMUM_FONT_ICONS] = { 0 };
		long icon_values[MAXIMUM_FONT_ICONS] = { NONE };
		unsigned long in_use_bitvector[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_UTF16_CHARACTERS)];
		long custom_icon_count = 0;
		BITMAPINFO bitmap_info_temp = { 0 };
		void *bitmap_bits_temp = NULL;
		HBITMAP measure_bitmap;
		wchar_t string[2] = L"A";
		SIZE size;
		HFONT font;
		long height;

		// a bitmap must be selected before the text can be measured
		bitmap_info_temp.bmiHeader.biSize = sizeof(bitmap_info_temp.bmiHeader);
		bitmap_info_temp.bmiHeader.biWidth = 1;
		bitmap_info_temp.bmiHeader.biHeight = -1;
		bitmap_info_temp.bmiHeader.biPlanes = 1;
		bitmap_info_temp.bmiHeader.biBitCount = 32;
		bitmap_info_temp.bmiHeader.biCompression = BI_RGB;
		measure_bitmap = CreateDIBSection(context, &bitmap_info_temp, DIB_RGB_COLORS, &bitmap_bits_temp, NULL, 0);

		// the original reports this without looking at the result
		error(_error_silent, "### ERROR CreateDIBSection() failed, aborting");

		if (!SelectObject(context, measure_bitmap))
		{
			error(_error_silent, "### ERROR SelectObject() failed on the GDI bitmap, aborting");
		}

		height = -MulDiv(point_size, GetDeviceCaps(context, LOGPIXELSY), POINTS_PER_INCH);
		font = CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font.lpLogFont->lfFaceName);

		if (!font)
		{
			error(_error_silent, "### ERROR CreateFont() failed, aborting");
		}
		else
		{
			if (!SelectObject(context, font))
			{
				error(_error_silent, "### ERROR failed to set font of device context");
			}

			if (!GetTextExtentPoint32W(context, string, 1, &size))
			{
				error(_error_silent, "### ERROR GetTextExtentPoint32() failed, aborting");
			}

			line_height = size.cy;
		}

		if (has_english_font)
		{
			long english_height = MulDiv(english_point_size, GetDeviceCaps(context, LOGPIXELSY), POINTS_PER_INCH);

			english_font = CreateFontW(-english_height, 0, 0, 0, english_weight, english_italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font_override.lpLogFont->lfFaceName);

			if (!english_font)
			{
				error(_error_silent, "### ERROR CreateFont() failed, aborting");
			}

			if (!SelectObject(context, english_font))
			{
				error(_error_silent, "### ERROR failed to set font of device context");
			}

			if (!GetTextExtentPoint32W(context, string, 1, &size))
			{
				error(_error_silent, "### ERROR GetTextExtentPoint32() failed, aborting");
			}

			english_line_height = size.cy;
			line_height += east_asian_offset;

			if (!SelectObject(context, font))
			{
				error(_error_silent, "### ERROR failed to set font of device context");
			}
		}

		if (context)
		{
			long total_character_count;

			font_print_information(context);
			number_of_glyphs = font_get_available_characters(context, NUMBER_OF_UTF16_CHARACTERS, in_use_bitvector);

			if (has_english_font)
			{
				number_of_glyphs += font_replace_english_characters(english_font, in_use_bitvector, context);
			}

			success = font_load_icons(icon_bitmaps, in_use_bitvector, icon_values, MAXIMUM_FONT_ICONS, &custom_icon_count);

			if (!success)
			{
				error(_error_silent, "failed to load icon bitmaps");

				goto done;
			}

			printf("%ld glyphs being exported from this font\n", number_of_glyphs);

			total_character_count = custom_icon_count + number_of_glyphs;
			glyphs = (font_glyph *)match_malloc(THIS_FILE, 1177, total_character_count * sizeof(font_glyph));

			if (glyphs)
			{
				if (!SelectObject(context, font))
				{
					error(_error_silent, "### ERROR SelectObject() failed on the font handle, aborting");
					success = false;
				}

				if (SetTextAlign(context, TA_TOP) == GDI_ERROR)
				{
					GetLastError();
					error(_error_silent, "### WARNING SetTextAlign() failed, font bitmap may be damaged");
				}

				if (!SetMapMode(context, MM_TEXT))
				{
					error(_error_silent, "### WARNING SetMapMode() failed, font bitmap may be damaged");
				}

				if (success == true)
				{
					unsigned long texture_width = 128;
					unsigned long texture_height = 128;
					long maximum_line_height = has_english_font ? MAX(line_height, english_line_height) : line_height;

					calculate_font_texture_size(context, font, english_font, maximum_line_height, in_use_bitvector, NUMBER_OF_UTF16_CHARACTERS, &texture_width, &texture_height);
					DeleteObject(font);
					font = CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font.lpLogFont->lfFaceName);

					if (font)
					{
						BITMAPINFO bitmap_info = { 0 };
						pixel32 *bitmap_bits = NULL;

						bitmap_info.bmiHeader.biSize = sizeof(bitmap_info.bmiHeader);
						bitmap_info.bmiHeader.biWidth = texture_width;
						bitmap_info.bmiHeader.biHeight = -(long)texture_height;
						bitmap_info.bmiHeader.biPlanes = 1;
						bitmap_info.bmiHeader.biCompression = BI_RGB;
						bitmap_info.bmiHeader.biBitCount = 32;
						bitmap = CreateDIBSection(context, &bitmap_info, DIB_RGB_COLORS, (void **)&bitmap_bits, NULL, 0);

						if (!bitmap)
						{
							error(_error_silent, "### ERROR CreateDIBSection() failed, aborting");
							success = false;
						}

						if (!SelectObject(context, bitmap))
						{
							error(_error_silent, "### ERROR SelectObject() failed on the GDI bitmap, aborting");
							success = false;
						}

						if (!SelectObject(context, font))
						{
							error(_error_silent, "### ERROR SelectObject() failed on the font handle, aborting");
							success = false;
						}

						if (SetTextColor(context, RGB(255, 255, 255)) == CLR_INVALID)
						{
							error(_error_silent, "### WARNING SetTextColor() failed, font bitmap may be damaged");
						}

						if (SetBkColor(context, RGB(0, 0, 0)) == CLR_INVALID)
						{
							error(_error_silent, "### WARNING SetBkColor() failed, font bitmap may be damaged");
						}

						if (!SetBkMode(context, TRANSPARENT))
						{
							error(_error_silent, "### WARNING SetBkMode(TRANSPARENT) failed");
						}

						if (SetTextAlign(context, TA_TOP) == GDI_ERROR)
						{
							error(_error_silent, "### WARNING SetTextAlign(TA_TOP) failed");
						}

						if (!SetMapMode(context, MM_TEXT))
						{
							error(_error_silent, "### WARNING SetMapMode(MM_TEXT) failed");
						}

						if (success)
						{
							KERNINGPAIR kerning_pairs[k_font_maximum_number_of_kerning_pairs];
							long kerning_pair_count = font_get_kerning_pairs(context, kerning_pairs);
							unsigned long x = 0;
							unsigned long y = 0;
							long glyph_index = 0;
							long glyph_height = maximum_line_height + 1;
							long icon_index;
							long i;

							for (long character = 0; character < NUMBER_OF_UTF16_CHARACTERS; character++)
							{
								if (BIT_VECTOR_TEST_FLAG(in_use_bitvector, character))
								{
									long offset = 0;
									ABC abc;

									if (has_english_font)
									{
										HGDIOBJ old_font;

										if (character < FIRST_EAST_ASIAN_CHARACTER)
										{
											offset = 0;
											old_font = SelectObject(context, english_font);
										}
										else
										{
											offset = east_asian_offset;
											old_font = SelectObject(context, font);
										}

										if (!old_font)
										{
											printf("failed to set font of device context\n");
											break;
										}
									}

									string[0] = (wchar_t)character;

									if (!GetTextExtentPoint32W(context, string, 1, &size))
									{
										error(_error_silent, "### WARNING GetTextExtentPoint32() failed, the font bitmap will be damaged!");
									}

									if (x + 2 * size.cx + 1 > texture_width)
									{
										x = 0;
										y += glyph_height;
									}

									if (!GetCharABCWidthsW(context, string[0], string[0], &abc))
									{
										abc.abcA = 0;
										abc.abcB = size.cx;
										abc.abcC = 0;
									}

									glyphs[glyph_index].character = (word)character;
									glyphs[glyph_index].x = (short)x;
									glyphs[glyph_index].y = (short)y;
									glyphs[glyph_index].width = (short)abc.abcB;
									glyphs[glyph_index].height = (short)glyph_height;
									glyphs[glyph_index].origin_x = (short)abc.abcA;
									glyphs[glyph_index].pixel_width = (short)abc.abcB;
									glyphs[glyph_index].character_width = (short)(abc.abcB + abc.abcC);
									glyph_index++;

									if (!ExtTextOutW(context, x - abc.abcA, y + offset, ETO_OPAQUE, NULL, string, 1, NULL))
									{
										error(_error_silent, "### WARNING error rendering character %s, the font bitmap will be damaged!", string);
									}

									x += abc.abcB + 2;
								}
							}

							// the whole font as a picture, to look at
							{
								bitmap_data *font_image = bitmap_2d_new((short)texture_width, (short)texture_height, 0, _bitmap_format_x8r8g8b8, 0);
								pixel32 const *source = bitmap_bits;
								s_file_reference file_ref;

								for (y = 0; y < texture_height; y++)
								{
									for (x = 0; x < texture_width; x++)
									{
										pixel32 *pixel = (pixel32 *)bitmap_2d_address(font_image, (short)x, (short)y, 0);

										*pixel = *source++;
									}
								}

								file_reference_create_from_path(&file_ref, "font_image.tif", false);
								tiff_export(&file_ref, font_image);
								bitmap_delete(font_image);
							}

							for (icon_index = 0; icon_index < custom_icon_count; icon_index++)
							{
								long icon_width = icon_bitmaps[icon_index]->width;

								glyph_height = icon_bitmaps[icon_index]->height;

								if (x + icon_width > texture_width)
								{
									x = 0;
									y += glyph_height;
								}

								glyphs[glyph_index].character = (word)icon_values[icon_index];
								glyphs[glyph_index].x = (short)x;
								glyphs[glyph_index].y = (short)y;
								glyphs[glyph_index].width = (short)icon_width;
								glyphs[glyph_index].height = (short)glyph_height;
								glyphs[glyph_index].origin_x = 0;
								glyphs[glyph_index].pixel_width = (short)icon_width;
								glyphs[glyph_index].character_width = (short)icon_width;
								glyph_index++;

								x += icon_width;
							}

							{
								TEXTMETRICA font_metrics = { 0 };
								byte zero_table[FONT_FILE_BLOCK_SIZE] = { 0 };
								s_font_header header = { 0 };
								s_file_reference file;
								unsigned long dwErrorCode = 0;
								long *character_indices;
								long missing_character_index;
								byte *pixel_data_buffer;
								long packed_size_of_pixel_data;
								long pixel_data_offset;
								long unpacked_size_of_pixel_data;

								file_reference_create_from_path(&file, file_name, false);
								success = file_create(&file);
								if (success)
								{
									success = file_open(&file, FLAG(_permission_write_bit), &dwErrorCode);
								}
								match_assert(THIS_FILE, 1425, success);
								success = GetTextMetricsA(context, &font_metrics) != 0;
								match_assert(THIS_FILE, 1428, success);

								if (has_english_font)
								{
									TEXTMETRICA font_metrics_override = { 0 };
									long total_height;
									long english_total_height;

									if (!SelectObject(context, english_font))
									{
										printf("failed to set font of device context\n");
									}

									success = GetTextMetricsA(context, &font_metrics_override) != 0;
									match_assert(THIS_FILE, 1439, success);

									// the lines must have room for the characters of both fonts
									total_height = font_metrics.tmAscent + font_metrics.tmDescent + font_metrics.tmExternalLeading + east_asian_offset;
									english_total_height = font_metrics_override.tmAscent + font_metrics_override.tmDescent + font_metrics_override.tmExternalLeading;

									if (total_height > english_total_height)
									{
										font_metrics.tmDescent += font_metrics.tmExternalLeading - font_metrics_override.tmExternalLeading - font_metrics_override.tmAscent + font_metrics.tmAscent + east_asian_offset;
									}
									else
									{
										font_metrics.tmDescent = font_metrics_override.tmDescent;
									}

									font_metrics.tmAscent = font_metrics_override.tmAscent;
									font_metrics.tmExternalLeading = font_metrics_override.tmExternalLeading;
								}

								header.ascending_height = (short)font_metrics.tmAscent;
								header.descending_height = (short)font_metrics.tmDescent;
								header.leading_height = (short)font_metrics.tmExternalLeading;
								header.leading_width = 0;

								// the header is written again when it is complete
								success = file_set_position(&file, 0, false);
								if (success)
								{
									success = file_write(&file, sizeof(zero_table), zero_table);
								}
								match_assert(THIS_FILE, 1483, success);
								success = file_set_position(&file, k_font_file_public_header_offset, false);
								if (success)
								{
									success = file_write(&file, sizeof(zero_table), zero_table);
								}
								match_assert(THIS_FILE, 1491, success);

								missing_character_index = 0;
								character_indices = (long *)match_malloc(THIS_FILE, 1496, NUMBER_OF_UTF16_CHARACTERS * sizeof(long));
								memset(character_indices, NONE, NUMBER_OF_UTF16_CHARACTERS * sizeof(long));

								for (i = 0; i < total_character_count; i++)
								{
									character_indices[glyphs[i].character] = i;

									// characters that the font does not have are drawn as a white square
									if (glyphs[i].character == 0x25a1)
									{
										missing_character_index = i;
									}
								}

								for (i = 0; i < NUMBER_OF_UTF16_CHARACTERS; i++)
								{
									if (character_indices[i] == NONE)
									{
										character_indices[i] = missing_character_index;
									}
								}

								success = file_set_position(&file, FONT_FILE_CHARACTER_INDICES_OFFSET, false);
								if (success)
								{
									success = file_write(&file, NUMBER_OF_UTF16_CHARACTERS * sizeof(long), character_indices);
								}
								match_assert(THIS_FILE, 1528, success);
								match_free(THIS_FILE, 1529, character_indices);

								packed_size_of_pixel_data = 0;
								unpacked_size_of_pixel_data = 0;
								pixel_data_buffer = (byte *)match_malloc(THIS_FILE, 1535, 1);
								pixel_data_offset = FONT_FILE_CHARACTERS_OFFSET + total_character_count * sizeof(s_font_character);
								success = file_set_position(&file, FONT_FILE_CHARACTERS_OFFSET, false);
								match_assert(THIS_FILE, 1540, success);

								for (i = 0; i < number_of_glyphs; i++)
								{
									font_write_glyph(&header, &file, bitmap_bits, texture_width, &font_metrics, &packed_size_of_pixel_data, &unpacked_size_of_pixel_data, pixel_data_offset, &glyphs[i], &pixel_data_buffer);
								}

								for (icon_index = 0; icon_index < custom_icon_count; icon_index++)
								{
									font_write_icon(&header, &file, icon_bitmaps[icon_index], &font_metrics, &packed_size_of_pixel_data, &unpacked_size_of_pixel_data, pixel_data_offset, &glyphs[i + icon_index], &pixel_data_buffer);
								}

								success = file_write(&file, packed_size_of_pixel_data, pixel_data_buffer);
								match_assert(THIS_FILE, 1575, success);
								match_free(THIS_FILE, 1576, pixel_data_buffer);

								header.version = k_font_version;
								header.character_count = total_character_count;
								header.total_packed_character_size = packed_size_of_pixel_data;
								header.total_unpacked_character_size = unpacked_size_of_pixel_data;
								header.kerning_pair_count = kerning_pair_count;

								for (i = 0; i < kerning_pair_count; i++)
								{
									match_assert(THIS_FILE, 1588, kerning_pairs[i].wFirst<=UNSIGNED_CHAR_MAX);
									match_assert(THIS_FILE, 1589, kerning_pairs[i].wSecond<=UNSIGNED_CHAR_MAX);
									match_assert(THIS_FILE, 1590, kerning_pairs[i].iKernAmount != 0);
									header.kerning_pairs[i].first_character = (byte)kerning_pairs[i].wFirst;
									header.kerning_pairs[i].second_character = (byte)kerning_pairs[i].wSecond;
									header.kerning_pairs[i].offset = (short)kerning_pairs[i].iKernAmount;
									BIT_VECTOR_SET_FLAG(header.character_has_kerning_pair, header.kerning_pairs[i].first_character, true);
								}

								font_header_validate(&header);
								success = file_set_position(&file, k_font_file_public_header_offset, false);
								if (success)
								{
									success = file_write(&file, sizeof(header), &header);
								}
								match_assert(THIS_FILE, 1605, success);

								printf("font stats:\n");
								printf("header.maximum_packed_character_size = %d\n", header.maximum_packed_character_size);
								printf("header.maximum_unpacked_character_size = %d\n", header.maximum_unpacked_character_size);
								printf("header.total_packed_character_size = %d\n", header.total_packed_character_size);
								printf("header.total_unpacked_character_size = %d\n", header.total_unpacked_character_size);
								file_close(&file);
								printf("font saved as '%s' in your working folder\n", file_name);
							}
						}
					}
					else
					{
						error(_error_silent, "### ERROR CreateFont() failed");
						success = false;
					}
				}
			}
			else
			{
				success = false;
			}

		}
		else
		{
			success = false;
		}

		if (context)
		{
			DeleteDC(context);
		}

		if (bitmap)
		{
			DeleteObject(bitmap);
		}

		if (measure_bitmap)
		{
			DeleteObject(measure_bitmap);
		}

		if (font)
		{
			DeleteObject(font);
		}

		if (english_font)
		{
			DeleteObject(english_font);
		}

		if (glyphs)
		{
			match_free(THIS_FILE, 1671, glyphs);
		}

		for (long icon_index = 0; icon_index < custom_icon_count; icon_index++)
		{
			if (icon_bitmaps[icon_index])
			{
				bitmap_delete(icon_bitmaps[icon_index]);
			}
		}
	}

done:
	return success;
}

void import_windows_font(char **arguments)
{
	import_font(arguments[0], arguments[1]);
}

bool c_windows_font_exporter::initialize(char const *output_directory_name, char const *input_font_name, char const *typeface_name, long point_size)
{
	bool success = false;

	{
		c_static_string<256> new_export_path;

		new_export_path.print("%s\\exported", output_directory_name);
		tool_build_paths(new_export_path.get_string(), NULL, &m_directory, NULL, NULL);
	}

	if (file_exists(&m_directory) || (file_create_parent_directories_if_not_present(&m_directory), file_create(&m_directory)))
	{
		success = true;

		if (input_font_name && *input_font_name)
		{
			s_file_reference font_file;

			file_reference_create_from_path(&font_file, input_font_name, false);
			if (file_exists(&font_file))
			{
				success = AddFontResourceExA(input_font_name, FR_PRIVATE, NULL) != 0;
			}
		}
	}

	if (success)
	{
		wchar_t font_name[LF_FACESIZE];

		usnzprintf(font_name, LF_FACESIZE, L"%hs", typeface_name);
		uprintf(L"importing '%s'\n", font_name);

		m_context = CreateCompatibleDC(NULL);
		if (m_context)
		{
			long height = MulDiv(point_size, GetDeviceCaps(m_context, LOGPIXELSY), POINTS_PER_INCH);

			m_exported_characters.clear();
			m_kerning_pairs.clear();
			m_exported_character_count = 0;

			m_logical_font.lfHeight = -height;
			m_logical_font.lfWidth = 0;
			m_logical_font.lfEscapement = 0;
			m_logical_font.lfOrientation = 0;
			m_logical_font.lfWeight = FW_NORMAL;
			m_logical_font.lfItalic = FALSE;
			m_logical_font.lfUnderline = FALSE;
			m_logical_font.lfStrikeOut = FALSE;
			m_logical_font.lfCharSet = DEFAULT_CHARSET;
			m_logical_font.lfOutPrecision = OUT_DEFAULT_PRECIS;
			m_logical_font.lfClipPrecision = CLIP_DEFAULT_PRECIS;
			m_logical_font.lfQuality = ANTIALIASED_QUALITY;
			m_logical_font.lfPitchAndFamily = VARIABLE_PITCH;
			ustrnzcpy(m_logical_font.lfFaceName, font_name, LF_FACESIZE);
		}
		else
		{
			success = false;
		}
	}

	if (!success)
	{
		dispose();
	}

	return success;
}

void c_windows_font_exporter::dispose(void)
{
	if (m_context)
	{
		DeleteDC(m_context);
		m_context = NULL;
	}
}

int CALLBACK c_windows_font_exporter::enumerate_character_set(LOGFONTW const *logical_font, TEXTMETRICW const *metrics, DWORD font_type, LPARAM user_data)
{
	c_character_set_flags *flags = (c_character_set_flags *)user_data;
	long const *character_set = character_sets;

	do
	{
		if (*character_set == logical_font->lfCharSet)
		{
			break;
		}

		character_set++;
	}
	while (character_set != character_sets + NUMBER_OF_CHARACTER_SETS);

	long character_set_index = character_set - character_sets;

	if (IN_RANGE(character_set_index, 0, NUMBER_OF_CHARACTER_SETS - 1))
	{
		flags->set(character_set_index, true);
	}

	return 1;
}

void c_windows_font_exporter::export_font(void)
{
	c_character_set_flags flags;

	flags.clear();

	LOGFONTW logical_font = m_logical_font;

	logical_font.lfCharSet = DEFAULT_CHARSET;
	logical_font.lfPitchAndFamily = 0;
	EnumFontFamiliesExW(m_context, &logical_font, (FONTENUMPROCW)enumerate_character_set, (LPARAM)&flags, 0);

	for (long character_set_index = 0; character_set_index < NUMBER_OF_CHARACTER_SETS; character_set_index++)
	{
		if (flags.test(character_set_index))
		{
			export_character_set(character_set_index);
		}
	}

	export_kerning_pairs();
}

void c_windows_font_exporter::export_character_set(long character_set_index)
{
	LOGFONTW logical_font = m_logical_font;
	HFONT font;

	logical_font.lfCharSet = (BYTE)character_sets[character_set_index];
	font = CreateFontIndirectW(&logical_font);
	if (font)
	{
		HGDIOBJ old_font = SelectObject(m_context, font);

		if (old_font != HGDI_ERROR)
		{
			unsigned long characters[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_UTF16_CHARACTERS)];

			font_get_available_characters(m_context, NUMBER_OF_UTF16_CHARACTERS, characters);
			m_exported_character_count += export_glyphs(NUMBER_OF_UTF16_CHARACTERS, characters);
			add_kerning_pairs();
			SelectObject(m_context, old_font);
			DeleteObject(font);
		}
		else
		{
			error(_error_silent, "### ERROR failed to set font of device context");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to create font for character set %s", character_set_names[character_set_index]);
	}
}

long c_windows_font_exporter::export_glyphs(long character_count, unsigned long const *bit_vector)
{
	long exported_count = 0;

	for (long character = 0; character < character_count; character++)
	{
		if (BIT_VECTOR_TEST_FLAG(bit_vector, character))
		{
			long character_code = (word)character;

			if (!m_exported_characters.test(character_code))
			{
				byte pixels[MAXIMUM_GLYPH_OUTLINE_SIZE];
				GLYPHMETRICS gm;
				MAT2 transform;
				DWORD outline_size;

				memset(&transform, 0, sizeof(transform));
				transform.eM11.value = 1;
				transform.eM22.value = 1;
				outline_size = GetGlyphOutlineW(m_context, character_code, GGO_GRAY8_BITMAP, &gm, 0, pixels, &transform);
				if (outline_size != GDI_ERROR)
				{
					if (outline_size > 0)
					{
						outline_size = GetGlyphOutlineW(m_context, character_code, GGO_GRAY8_BITMAP, &gm, sizeof(pixels), pixels, &transform);
					}

					if (outline_size > 0)
					{
						char text_directory_name[k_maximum_filename_length];
						s_file_reference glyph_file;
						unsigned long row_size = (gm.gmBlackBoxX + 3) & ~3;
						ABC abc;

						if (!GetCharABCWidthsW(m_context, character_code, character_code, &abc))
						{
							error(_error_silent, "### WARNING could not get ABC widths for character %d", character_code);
							abc.abcA = 0;
							abc.abcB = gm.gmCellIncX;
							abc.abcC = 0;
						}

						unsigned long error_code;
						c_static_string<256> glyph_data_path;

						file_reference_get_name(&m_directory, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), text_directory_name);
						glyph_data_path.print("%s\\%.4x.txt", text_directory_name, character_code);
						file_reference_create_from_path(&glyph_file, glyph_data_path.get_string(), false);

						if (file_exists(&glyph_file) && file_read_only(&glyph_file))
						{
							error(_error_silent, "### WARNING skipping glyph text for #%d", character_code);
						}
						else if (file_create(&glyph_file) && file_open(&glyph_file, FLAG(_permission_write_bit), &error_code))
						{
							file_printf(&glyph_file, "%d %d %d %d %d", gm.gmptGlyphOrigin.x, gm.gmptGlyphOrigin.y, abc.abcA, abc.abcB, abc.abcB + abc.abcC);
							file_close(&glyph_file);
						}
						else
						{
							error(_error_silent, "### ERROR failed to create glyph text file for #%d", character_code);
						}

						c_static_string<256> file_name;
						char temp_string[k_maximum_filename_length];
						s_file_reference glyph_tiff_file;

						file_reference_get_name(&m_directory, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), temp_string);
						file_name.print("%s\\%.4x.tif", temp_string, character_code);
						file_reference_create_from_path(&glyph_tiff_file, file_name.get_string(), false);
						if (file_exists(&glyph_tiff_file) && file_read_only(&glyph_tiff_file))
						{
							error(_error_silent, "### WARNING skipping glyph bitmap for #%d", character_code);
						}
						else
						{
							bitmap_data *bitmap = bitmap_2d_new((short)gm.gmBlackBoxX, (short)gm.gmBlackBoxY, 0, _bitmap_format_a8r8g8b8, 0);

							bitmap_fill(bitmap, 0x00ff0000);
							for (unsigned long y = 0; y < gm.gmBlackBoxY; y++)
							{
								byte const *row = &pixels[y * row_size];

								for (unsigned long x = 0; x < gm.gmBlackBoxX; x++)
								{
									unsigned long *pixel = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);
									long alpha = 255 * row[x] / 64;

									*pixel = (PIN(alpha, 0, 255) << 24) | 0x00ffffff;
								}
							}

							file_create(&glyph_tiff_file);
							tiff_export(&glyph_tiff_file, bitmap);
							bitmap_delete(bitmap);
						}
					}

					exported_count++;
					m_exported_characters.set(character_code, true);
				}
			}
		}
	}

	return exported_count;
}

void c_windows_font_exporter::add_kerning_pairs(void)
{
	KERNINGPAIR temp_kerning_pairs[MAXIMUM_WINDOWS_KERNING_PAIRS];
	unsigned long pair_count = GetKerningPairsA(m_context, MAXIMUM_WINDOWS_KERNING_PAIRS, temp_kerning_pairs);

	for (unsigned long i = 0; i < pair_count; i++)
	{
		if (temp_kerning_pairs[i].iKernAmount)
		{
			s_exported_kerning_pair character_pair;
			long *old_kern_amount;

			character_pair.first_character = temp_kerning_pairs[i].wFirst;
			character_pair.second_character = temp_kerning_pairs[i].wSecond;
			old_kern_amount = &m_kerning_pairs[character_pair];

			if (*old_kern_amount)
			{
				match_assert(THIS_FILE, 2059, *old_kern_amount==temp_kerning_pairs[i].iKernAmount);
			}
			else
			{
				uprintf(L"kerning pair: %c%c : %d\n", character_pair.first_character, character_pair.second_character, temp_kerning_pairs[i].iKernAmount);
				*old_kern_amount = temp_kerning_pairs[i].iKernAmount;
			}
		}
	}
}

void c_windows_font_exporter::export_kerning_pairs(void)
{
	s_file_reference kerning_file;
	unsigned long error_code;

	file_reference_create(&kerning_file, NONE);
	file_reference_copy(&kerning_file, &m_directory);
	file_reference_set_name(&kerning_file, "kerning.txt");

	if (file_exists(&kerning_file) && file_read_only(&kerning_file))
	{
		error(_error_silent, "### WARNING skipping kerning pairs");
	}
	else if (file_create(&kerning_file) && file_open(&kerning_file, FLAG(_permission_write_bit), &error_code))
	{
		{
			c_file_formatted_output output(&kerning_file);

			for (std::map<s_exported_kerning_pair, long>::iterator iter = m_kerning_pairs.begin(), end = m_kerning_pairs.end(); iter != end; ++iter)
			{
				uprintf(L"kerning pair: %c%c : %d\n", iter->first.first_character, iter->first.second_character, iter->second);
				output.printf("%d %d %d\r\n", iter->first.first_character, iter->first.second_character, iter->second);
			}
		}

		file_close(&kerning_file);
	}
}

void export_windows_font(char **arguments)
{
	long point_size = atoi(arguments[3]);
	c_windows_font_exporter exporter;

	if (exporter.initialize(arguments[0], arguments[1], arguments[2], point_size))
	{
		exporter.export_font();
		exporter.dispose();
	}
}
