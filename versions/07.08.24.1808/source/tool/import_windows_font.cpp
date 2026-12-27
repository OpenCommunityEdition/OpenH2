/* ---------- headers */

/* GLYPHSET and the functions for it came with Windows 2000 */
#define _WIN32_WINNT 0x0500
#define WINVER 0x0500

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_platform.h"
#include "tool/import_windows_font.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/static_arrays.h"
#include "math/color_math.h"
#include "tag_files/files.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "tool/tool.h"
#include "toolbox/file_helpers.h"

#include <algorithm>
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
	k_font_file_header_size = 512,
	k_font_file_public_header_offset = 512,
	FONT_FILE_CHARACTER_INDICES_OFFSET = 1024,
	FONT_FILE_CHARACTERS_OFFSET = FONT_FILE_CHARACTER_INDICES_OFFSET + NUMBER_OF_UTF16_CHARACTERS * sizeof(long)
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

/* ---------- prototypes */

static bool import_font(char const *file_name, char const *option);
static void calculate_font_texture_size(HDC context, HFONT font, HFONT english_font, long height, long *character_bv, long maximum_character_count, unsigned long *texture_width_out, unsigned long *texture_height_out);
static int __cdecl kerning_pairs_sort_proc(void const *a, void const *b);
bool character_needs_kerning(char character);
static bool kerning_pair_is_useful(char first_character, char second_character);
void font_write_glyph(s_font_header *header, s_file_reference *file, pixel32 const *pixels, long texture_width, TEXTMETRICW const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer);
void font_write_icon(s_font_header *header, s_file_reference *file, bitmap_data const *icon_bitmap, TEXTMETRICW const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer);
static bool font_load_icons(long const *characters, bitmap_data **icon_bitmaps, long *icon_characters, long maximum_icon_count, long *icon_count);
long font_get_available_characters(HDC context, long maximum_character_count, long *vector);
static long font_replace_english_characters(HDC context, HFONT font, long maximum_character_count, long *vector);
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

	bool initialize(wchar_t const *output_directory_name, wchar_t const *input_font_name, wchar_t const *typeface_name, long point_size);
	void dispose(void);
	void export_font(void);

private:
	static int CALLBACK enumerate_character_set(LOGFONTW const *logical_font, TEXTMETRICW const *metrics, DWORD font_type, LPARAM user_data);

	void export_character_set(long character_set_index);
	long export_glyphs(long character_count, long *bit_vector);
	void add_kerning_pairs(void);
	void export_kerning_pairs(void);

	c_character_flags m_exported_characters;
	HDC m_context;
	LOGFONTW m_logical_font;
	long m_exported_character_count;
	s_file_reference m_directory;
	std::map<std::pair<word, word>, long> m_kerning_pairs;
};

/* ---------- globals */

static int const character_sets[NUMBER_OF_CHARACTER_SETS] =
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
static void calculate_font_texture_size(HDC context, HFONT font, HFONT english_font, long height, long *character_bv, long maximum_character_count, unsigned long *texture_width_out, unsigned long *texture_height_out)
{
	unsigned long texture_width = *texture_width_out;
	unsigned long texture_height = *texture_height_out;
	bool too_small;

	match_assert(THIS_FILE, 144, texture_width && texture_height);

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
					error(_error_silent, c_string_resource(3132).c_str());
				}
			}
			else if (character == FIRST_EAST_ASIAN_CHARACTER && english_font)
			{
				if (!SelectObject(context, font))
				{
					error(_error_silent, c_string_resource(3132).c_str());
				}
			}

			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 173, character_bv), character))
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

static bool character_can_be_kerned(char character)
{
	bool result = false;
	char const good_character[] = { '.', ',', ':', ';' };

	for (unsigned long i = 0; i < NUMBEROF(good_character); i++)
	{
		if (character == good_character[i])
		{
			result = true;
		}
	}

	if (character >= 'a' && character <= 'z')
	{
		result = true;
	}

	if (character >= 'A' && character <= 'Z')
	{
		result = true;
	}

	return result;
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

/* 2007 writes no pixels any more: this function and the next one are empty in the original, but for a variable of four bytes that is never set (its name is a guess) */
void font_write_glyph(s_font_header *header, s_file_reference *file, pixel32 const *pixels, long texture_width, TEXTMETRICW const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer)
{
	bool success;
}

void font_write_icon(s_font_header *header, s_file_reference *file, bitmap_data const *icon_bitmap, TEXTMETRICW const *text_metrics, long *pixel_data_size, long *total_unpacked_size, long pixel_data_offset, font_glyph const *glyph, byte **pixel_data_buffer)
{
	bool success;
}

/* the import of TIFF files is gone, so there are no icons, and the import of a font fails */
static bool font_load_icons(long const *characters, bitmap_data **icon_bitmaps, long *icon_characters, long maximum_icon_count, long *icon_count)
{
	return false;
}

long font_get_available_characters(HDC context, long maximum_character_count, long *vector)
{
	long available_count = 0;
	long skipped_count = 0;
	GLYPHSET *glyph_set = NULL;

	glyph_set = (GLYPHSET *)match_malloc(THIS_FILE, 736, GetFontUnicodeRanges(context, NULL));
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
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 769, vector), character, true);
					available_count++;
				}
			}
		}
	}

	match_free(THIS_FILE, 776, glyph_set);

	if (skipped_count > 0)
	{
		error(_error_silent, c_string_resource(3136).c_str(), skipped_count);
	}

	return available_count;
}

/* Takes the characters before the East Asian ones from another font; returns by how much the number of characters changes. */
static long font_replace_english_characters(HDC context, HFONT font, long maximum_character_count, long *vector)
{
	long difference = 0;
	long character;

	if (!SelectObject(context, font))
	{
		error(_error_silent, c_string_resource(3132).c_str());
	}

	for (character = 0; character < FIRST_EAST_ASIAN_CHARACTER; character++)
	{
		wchar_t string[2];
		WORD wGlyphIndex;

		string[0] = (wchar_t)character;
		string[1] = 0;
		GetGlyphIndicesW(context, string, 1, &wGlyphIndex, GGI_MARK_NONEXISTING_GLYPHS);

		if (wGlyphIndex == 0)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 812, vector), character))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 814, vector), character, false);
				difference--;
			}
		}
		else if (wGlyphIndex == 0xffff)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 820, vector), character))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 822, vector), character, false);
				difference--;
			}
		}
		else if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 828, vector), character))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 830, vector), character, true);
			difference++;
		}
	}

	return difference;
}

static inline bool language_info_has_flag(unsigned long language_info, unsigned long flag)
{
	return (language_info & flag) == flag;
}

static void font_print_information(HDC context)
{
	unsigned long language_info;

	wprintf(c_string_resource(3137).c_str());
	language_info = GetFontLanguageInfo(context);

	if (language_info == 0)
	{
		wprintf(c_string_resource(3138).c_str());
	}
	else if (language_info == GCP_ERROR)
	{
		wprintf(c_string_resource(3139).c_str());
	}
	else
	{
		if (language_info_has_flag(language_info, GCP_DBCS))
		{
			wprintf(c_string_resource(3140).c_str());
		}

		if (language_info_has_flag(language_info, GCP_DIACRITIC))
		{
			wprintf(c_string_resource(3141).c_str());
		}

		if (language_info_has_flag(language_info, FLI_GLYPHS))
		{
			wprintf(c_string_resource(3142).c_str());
		}

		if (language_info_has_flag(language_info, GCP_GLYPHSHAPE))
		{
			wprintf(c_string_resource(3143).c_str());
		}

		if (language_info_has_flag(language_info, GCP_KASHIDA))
		{
			wprintf(c_string_resource(3144).c_str());
		}

		if (language_info_has_flag(language_info, GCP_LIGATE))
		{
			wprintf(c_string_resource(3145).c_str());
		}

		if (language_info_has_flag(language_info, GCP_USEKERNING))
		{
			wprintf(c_string_resource(3146).c_str());
		}

		if (language_info_has_flag(language_info, GCP_REORDER))
		{
			wprintf(c_string_resource(3147).c_str());
		}
	}

	wprintf(c_string_resource(3148).c_str());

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
	long const maximum_kerning_pair_count = MAXIMUM_WINDOWS_KERNING_PAIRS;
	KERNINGPAIR temp_kerning_pairs[maximum_kerning_pair_count];
	unsigned long kerning_pair_count;
	unsigned long windows_kerning_pair_count;

	kerning_pair_count = windows_kerning_pair_count = GetKerningPairsW(context, maximum_kerning_pair_count, temp_kerning_pairs);

	// the pairs that the game has no use for go to the end
	for (unsigned long i = 0; i < windows_kerning_pair_count; i++)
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
		wprintf(c_string_resource(3149).c_str());
	}
	else
	{
		if (kerning_pair_count > k_font_maximum_number_of_kerning_pairs)
		{
			error(_error_silent, c_string_resource(3150).c_str());
		}

		qsort(temp_kerning_pairs, windows_kerning_pair_count, sizeof(KERNINGPAIR), kerning_pairs_sort_proc);

		kerning_pair_count = MIN(kerning_pair_count, k_font_maximum_number_of_kerning_pairs);

		for (unsigned long i = 0; i < kerning_pair_count; i++)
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
	HFONT font = NULL;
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
		long i;
		long number_of_glyphs = 0;
		font_glyph *glyphs = NULL;
		HBITMAP bitmap = NULL;
		HBITMAP measure_bitmap = NULL;
		wchar_t string[2] = L"A";
		SIZE size;
		bitmap_data *icon_bitmaps[MAXIMUM_FONT_ICONS] = { 0 };
		long icon_values[MAXIMUM_FONT_ICONS] = { NONE };
		long custom_icon_count = 0;
		long const maximum_character_count = NUMBER_OF_UTF16_CHARACTERS;
		long in_use_bitvector[BIT_VECTOR_SIZE_IN_LONGS(maximum_character_count)];
		BITMAPINFO bitmap_info_temp = { 0 };
		void *bitmap_bits_temp = NULL;

		// a bitmap must be selected before the text can be measured
		bitmap_info_temp.bmiHeader.biSize = sizeof(bitmap_info_temp.bmiHeader);
		bitmap_info_temp.bmiHeader.biWidth = 1;
		bitmap_info_temp.bmiHeader.biHeight = -1;
		bitmap_info_temp.bmiHeader.biPlanes = 1;
		bitmap_info_temp.bmiHeader.biCompression = BI_RGB;
		bitmap_info_temp.bmiHeader.biBitCount = 32;
		measure_bitmap = CreateDIBSection(context, &bitmap_info_temp, DIB_RGB_COLORS, &bitmap_bits_temp, NULL, 0);

		// the original tests the wrong bitmap, so this always fails
		if (!bitmap)
		{
			error(_error_silent, c_string_resource(3151).c_str());
			success = false;
		}

		if (!SelectObject(context, measure_bitmap))
		{
			error(_error_silent, c_string_resource(3152).c_str());
			success = false;
		}

		point_size = MulDiv(point_size, GetDeviceCaps(context, LOGPIXELSY), POINTS_PER_INCH);
		font = CreateFontW(-point_size, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font.lpLogFont->lfFaceName);

		if (!font)
		{
			error(_error_silent, c_string_resource(3153).c_str());
			success = false;
		}
		else
		{
			if (!SelectObject(context, font))
			{
				error(_error_silent, c_string_resource(3154).c_str());
				success = false;
			}

			if (!GetTextExtentPoint32W(context, string, 1, &size))
			{
				error(_error_silent, c_string_resource(3155).c_str());
				success = false;
			}

			line_height = size.cy;
		}

		if (has_english_font)
		{
			english_point_size = MulDiv(english_point_size, GetDeviceCaps(context, LOGPIXELSY), POINTS_PER_INCH);
			english_font = CreateFontW(-english_point_size, 0, 0, 0, english_weight, english_italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font_override.lpLogFont->lfFaceName);

			if (!english_font)
			{
				error(_error_silent, c_string_resource(3153).c_str());
				success = false;
			}

			if (!SelectObject(context, english_font))
			{
				error(_error_silent, c_string_resource(3154).c_str());
				success = false;
			}

			if (!GetTextExtentPoint32W(context, string, 1, &size))
			{
				error(_error_silent, c_string_resource(3155).c_str());
				success = false;
			}

			english_line_height = size.cy;
			line_height += east_asian_offset;

			if (!SelectObject(context, font))
			{
				error(_error_silent, c_string_resource(3154).c_str());
				success = false;
			}
		}

		if (context)
		{
			font_print_information(context);
			number_of_glyphs = font_get_available_characters(context, NUMBER_OF_UTF16_CHARACTERS, in_use_bitvector);

			if (has_english_font)
			{
				number_of_glyphs += font_replace_english_characters(context, english_font, NUMBER_OF_UTF16_CHARACTERS, in_use_bitvector);
			}

			success = font_load_icons(in_use_bitvector, icon_bitmaps, icon_values, MAXIMUM_FONT_ICONS, &custom_icon_count);

			if (!success)
			{
				error(_error_silent, c_string_resource(3156).c_str());

				goto done;
			}

			wprintf(c_string_resource(3157).c_str(), number_of_glyphs);

			glyphs = (font_glyph *)match_malloc(THIS_FILE, 1197, (number_of_glyphs + custom_icon_count) * sizeof(font_glyph));

			if (glyphs)
			{
				if (!SelectObject(context, font))
				{
					error(_error_silent, c_string_resource(3132).c_str());
					success = false;
				}

				if (SetTextAlign(context, TA_TOP) == GDI_ERROR)
				{
					DWORD last_error = GetLastError();

					error(_error_silent, c_string_resource(3158).c_str());
				}

				if (!SetMapMode(context, MM_TEXT))
				{
					error(_error_silent, c_string_resource(3159).c_str());
				}

				if (success == true)
				{
					unsigned long texture_width = 128;
					unsigned long texture_height = 128;
					long maximum_line_height;

					if (has_english_font)
					{
						maximum_line_height = MAX(line_height, english_line_height);
					}
					else
					{
						maximum_line_height = line_height;
					}

					calculate_font_texture_size(context, font, english_font, maximum_line_height, in_use_bitvector, NUMBER_OF_UTF16_CHARACTERS, &texture_width, &texture_height);
					DeleteObject(font);
					font = CreateFontW(-point_size, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, choose_font.lpLogFont->lfFaceName);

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
							error(_error_silent, c_string_resource(3151).c_str());
							success = false;
						}

						if (!SelectObject(context, bitmap))
						{
							error(_error_silent, c_string_resource(3152).c_str());
							success = false;
						}

						if (!SelectObject(context, font))
						{
							error(_error_silent, c_string_resource(3132).c_str());
							success = false;
						}

						if (SetTextColor(context, RGB(255, 255, 255)) == CLR_INVALID)
						{
							error(_error_silent, c_string_resource(3160).c_str());
						}

						if (SetBkColor(context, RGB(0, 0, 0)) == CLR_INVALID)
						{
							error(_error_silent, c_string_resource(3161).c_str());
						}

						if (!SetBkMode(context, TRANSPARENT))
						{
							error(_error_silent, c_string_resource(3162).c_str());
						}

						if (SetTextAlign(context, TA_TOP) == GDI_ERROR)
						{
							error(_error_silent, c_string_resource(3163).c_str());
						}

						if (!SetMapMode(context, MM_TEXT))
						{
							error(_error_silent, c_string_resource(3164).c_str());
						}

						if (success)
						{
							KERNINGPAIR kerning_pairs[k_font_maximum_number_of_kerning_pairs];
							long kerning_pair_count = font_get_kerning_pairs(context, kerning_pairs);
							unsigned long x = 0;
							unsigned long y = 0;
							long glyph_index = 0;
							long icon_index;
							long glyph_width;
							long glyph_height = maximum_line_height + 1;

							for (long character = 0; character < NUMBER_OF_UTF16_CHARACTERS; character++)
							{
								if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1312, in_use_bitvector), character))
								{
									ABC abc;
									long offset = 0;

									if (has_english_font)
									{
										if (character < FIRST_EAST_ASIAN_CHARACTER)
										{
											offset = 0;

											if (!SelectObject(context, english_font))
											{
												wprintf(c_string_resource(3165).c_str());
												break;
											}
										}
										else
										{
											offset = east_asian_offset;

											if (!SelectObject(context, font))
											{
												wprintf(c_string_resource(3165).c_str());
												break;
											}
										}
									}

									string[0] = (wchar_t)character;

									if (!GetTextExtentPoint32W(context, string, 1, &size))
									{
										error(_error_silent, c_string_resource(3166).c_str());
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

									glyph_width = abc.abcB;
									glyphs[glyph_index].character = (word)character;
									glyphs[glyph_index].x = (short)x;
									glyphs[glyph_index].y = (short)y;
									glyphs[glyph_index].width = (short)glyph_width;
									glyphs[glyph_index].height = (short)glyph_height;
									glyphs[glyph_index].origin_x = (short)abc.abcA;
									glyphs[glyph_index].pixel_width = (short)abc.abcB;
									glyphs[glyph_index].character_width = (short)(abc.abcB + abc.abcC);
									glyph_index++;

									if (!ExtTextOutW(context, x - abc.abcA, y + offset, ETO_OPAQUE, NULL, string, 1, NULL))
									{
										error(_error_silent, c_string_resource(3167).c_str(), c_string_converter(string).get_wide());
									}

									x += abc.abcB + 2;
								}
							}

							// a picture of the whole font: 2007 fills it, but does not write it any more
							{
								s_file_reference file_ref;
								bitmap_data *font_image = bitmap_2d_new((short)texture_width, (short)texture_height, 0, _bitmap_format_x8r8g8b8, 0);
								pixel32 const *source = bitmap_bits;

								for (y = 0; y < texture_height; y++)
								{
									for (x = 0; x < texture_width; x++)
									{
										pixel32 *pixel = (pixel32 *)bitmap_2d_address(font_image, (short)x, (short)y, 0);

										*pixel = *source++;
									}
								}

								bitmap_delete(font_image);
							}

							for (icon_index = 0; icon_index < custom_icon_count; icon_index++)
							{
								glyph_width = icon_bitmaps[icon_index]->width;
								glyph_height = icon_bitmaps[icon_index]->height;

								if (x + glyph_width > texture_width)
								{
									x = 0;
									y += glyph_height;
								}

								glyphs[glyph_index].character = (word)icon_values[icon_index];
								glyphs[glyph_index].x = (short)x;
								glyphs[glyph_index].y = (short)y;
								glyphs[glyph_index].width = (short)glyph_width;
								glyphs[glyph_index].height = (short)glyph_height;
								glyphs[glyph_index].origin_x = 0;
								glyphs[glyph_index].pixel_width = (short)glyph_width;
								glyphs[glyph_index].character_width = (short)glyph_width;
								glyph_index++;

								x += glyph_width;
							}

							{
								TEXTMETRICW font_metrics = { 0 };
								byte zero_table[k_font_file_header_size] = { 0 };
								s_font_header header = { 0 };
								s_file_reference file;
								unsigned long dwErrorCode = 0;

								file_reference_create_from_path(&file, file_name, false);
								success = file_create(&file);
								if (success)
								{
									success = file_open(&file, FLAG(_permission_write_bit), &dwErrorCode);
								}
								match_assert(THIS_FILE, 1447, success);
								success = GetTextMetricsW(context, &font_metrics);
								match_assert(THIS_FILE, 1450, success);

								if (has_english_font)
								{
									TEXTMETRICW font_metrics_override = { 0 };

									if (!SelectObject(context, english_font))
									{
										wprintf(c_string_resource(3165).c_str());
									}

									success = GetTextMetricsW(context, &font_metrics_override);
									match_assert(THIS_FILE, 1461, success);

									// the lines must have room for the characters of both fonts
									if (font_metrics.tmAscent + font_metrics.tmDescent + font_metrics.tmExternalLeading + east_asian_offset >
										font_metrics_override.tmAscent + font_metrics_override.tmDescent + font_metrics_override.tmExternalLeading)
									{
										font_metrics.tmDescent = font_metrics.tmAscent + font_metrics.tmDescent + font_metrics.tmExternalLeading + east_asian_offset - font_metrics_override.tmAscent - font_metrics_override.tmExternalLeading;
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
								match_assert(THIS_FILE, 1505, success);
								success = file_set_position(&file, k_font_file_public_header_offset, false);
								if (success)
								{
									success = file_write(&file, sizeof(zero_table), zero_table);
								}
								match_assert(THIS_FILE, 1513, success);

								long missing_character_index = 0;
								long *character_indices = (long *)match_malloc(THIS_FILE, 1519, NUMBER_OF_UTF16_CHARACTERS * sizeof(long));

								for (long character = 0; character < NUMBER_OF_UTF16_CHARACTERS; character++)
								{
									character_indices[character] = NONE;
								}

								for (long index = 0; index < number_of_glyphs + custom_icon_count; index++)
								{
									character_indices[glyphs[index].character] = index;

									// characters that the font does not have are drawn as a white square
									if (glyphs[index].character == 0x25a1)
									{
										missing_character_index = index;
									}
								}

								for (long character = 0; character < NUMBER_OF_UTF16_CHARACTERS; character++)
								{
									if (character_indices[character] == NONE)
									{
										character_indices[character] = missing_character_index;
									}
								}

								success = file_set_position(&file, FONT_FILE_CHARACTER_INDICES_OFFSET, false);
								if (success)
								{
									success = file_write(&file, NUMBER_OF_UTF16_CHARACTERS * sizeof(long), character_indices);
								}
								match_assert(THIS_FILE, 1551, success);
								match_free(THIS_FILE, 1552, character_indices);

								long glyph_index = 0;
								long packed_size_of_pixel_data = 0;
								long unpacked_size_of_pixel_data = 0;
								byte *pixel_data_buffer = (byte *)match_malloc(THIS_FILE, 1559, 1);
								long pixel_data_offset = FONT_FILE_CHARACTERS_OFFSET + (number_of_glyphs + custom_icon_count) * sizeof(s_font_character);

								success = file_set_position(&file, FONT_FILE_CHARACTERS_OFFSET, false);
								match_assert(THIS_FILE, 1565, success);

								for (glyph_index = 0; glyph_index < number_of_glyphs; glyph_index++)
								{
									font_write_glyph(&header, &file, bitmap_bits, texture_width, &font_metrics, &packed_size_of_pixel_data, &unpacked_size_of_pixel_data, pixel_data_offset, &glyphs[glyph_index], &pixel_data_buffer);
								}

								for (icon_index = 0; icon_index < custom_icon_count; icon_index++, glyph_index++)
								{
									font_write_icon(&header, &file, icon_bitmaps[icon_index], &font_metrics, &packed_size_of_pixel_data, &unpacked_size_of_pixel_data, pixel_data_offset, &glyphs[glyph_index], &pixel_data_buffer);
								}

								success = file_write(&file, packed_size_of_pixel_data, pixel_data_buffer);
								match_assert(THIS_FILE, 1600, success);
								match_free(THIS_FILE, 1601, pixel_data_buffer);

								header.version = k_font_version;
								header.character_count = number_of_glyphs + custom_icon_count;
								header.total_packed_character_size = packed_size_of_pixel_data;
								header.total_unpacked_character_size = unpacked_size_of_pixel_data;
								match_assert(THIS_FILE, 1609, sizeof(s_font_header)<=k_font_file_header_size);
								header.kerning_pair_count = kerning_pair_count;

								for (i = 0; i < kerning_pair_count; i++)
								{
									match_assert(THIS_FILE, 1613, kerning_pairs[i].wFirst<=UNSIGNED_CHAR_MAX);
									match_assert(THIS_FILE, 1614, kerning_pairs[i].wSecond<=UNSIGNED_CHAR_MAX);
									match_assert(THIS_FILE, 1615, kerning_pairs[i].iKernAmount != 0);
									header.kerning_pairs[i].first_character = (byte)kerning_pairs[i].wFirst;
									header.kerning_pairs[i].second_character = (byte)kerning_pairs[i].wSecond;
									header.kerning_pairs[i].offset = (short)kerning_pairs[i].iKernAmount;
									BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1619, header.character_has_kerning_pair), header.kerning_pairs[i].first_character, true);
								}

								font_header_validate(&header);
								success = file_set_position(&file, k_font_file_public_header_offset, false);
								if (success)
								{
									success = file_write(&file, sizeof(header), &header);
								}
								match_assert(THIS_FILE, 1630, success);

								wprintf(c_string_resource(3168).c_str());
								wprintf(c_string_resource(3169).c_str(), header.maximum_packed_character_size);
								wprintf(c_string_resource(3170).c_str(), header.maximum_unpacked_character_size);
								wprintf(c_string_resource(3171).c_str(), header.total_packed_character_size);
								wprintf(c_string_resource(3172).c_str(), header.total_unpacked_character_size);
								file_close(&file);
								wprintf(c_string_resource(3173).c_str(), c_string_converter(file_name).get_wide());
							}
						}
					}
					else
					{
						error(_error_silent, c_string_resource(3174).c_str());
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
			match_free(THIS_FILE, 1696, glyphs);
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
	bool success = import_font(arguments[0], arguments[1]);
}

bool c_windows_font_exporter::initialize(wchar_t const *output_directory_name, wchar_t const *input_font_name, wchar_t const *typeface_name, long point_size)
{
	bool success = false;

	{
		c_static_wchar_string<k_maximum_filename_length> new_export_path;

		new_export_path.print(L"%s\\exported", output_directory_name);
		tool_build_paths(new_export_path.get_string(), NULL, &m_directory, NULL, NULL);
	}

	if (file_exists(&m_directory) || (file_create_parent_directories_if_not_present(&m_directory), file_create(&m_directory)))
	{
		success = true;

		if (input_font_name && *input_font_name)
		{
			s_file_reference font_file;
			char input_font_name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, input_font_name, NONE, input_font_name_char, sizeof(input_font_name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 1774, false);
			}

			file_reference_create_from_path(&font_file, input_font_name_char, false);
			if (file_exists(&font_file))
			{
				success = AddFontResourceExW(input_font_name, FR_PRIVATE, NULL) != 0;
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
	}

	if (!success && m_context)
	{
		DeleteDC(m_context);
		m_context = NULL;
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
	long character_set_index = std::find(character_sets, character_sets + NUMBER_OF_CHARACTER_SETS, logical_font->lfCharSet) - character_sets;

	if (IN_RANGE(character_set_index, 0, NUMBER_OF_CHARACTER_SETS - 1))
	{
		flags->set(character_set_index, true);
	}

	return 1;
}

void c_windows_font_exporter::export_font(void)
{
	c_character_set_flags available_character_sets;

	available_character_sets.clear();

	LOGFONTW lf = m_logical_font;

	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfPitchAndFamily = 0;
	EnumFontFamiliesExW(m_context, &lf, (FONTENUMPROCW)enumerate_character_set, (LPARAM)&available_character_sets, 0);

	for (long character_set_index = 0; character_set_index < NUMBER_OF_CHARACTER_SETS; character_set_index++)
	{
		if (available_character_sets.test(character_set_index))
		{
			export_character_set(character_set_index);
		}
	}

	export_kerning_pairs();
}

void c_windows_font_exporter::export_character_set(long character_set_index)
{
	LOGFONTW lf = m_logical_font;
	HFONT font;

	lf.lfCharSet = (BYTE)character_sets[character_set_index];
	font = CreateFontIndirectW(&lf);
	if (font)
	{
		HGDIOBJ old_font = SelectObject(m_context, font);

		if (old_font != HGDI_ERROR)
		{
			long const maximum_character_count = NUMBER_OF_UTF16_CHARACTERS;
			long in_use_bitvector[BIT_VECTOR_SIZE_IN_LONGS(maximum_character_count)];

			font_get_available_characters(m_context, NUMBER_OF_UTF16_CHARACTERS, in_use_bitvector);
			m_exported_character_count += export_glyphs(NUMBER_OF_UTF16_CHARACTERS, in_use_bitvector);
			add_kerning_pairs();
			SelectObject(m_context, old_font);
			DeleteObject(font);
		}
		else
		{
			error(_error_silent, c_string_resource(3154).c_str());
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3175).c_str(), c_string_converter(character_set_names[character_set_index]).get_wide());
	}
}

long c_windows_font_exporter::export_glyphs(long character_count, long *bit_vector)
{
	long exported_count = 0;

	for (long character = 0; character < character_count; character++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1922, bit_vector), character))
		{
			wchar_t character_code = (wchar_t)character;

			if (!m_exported_characters.test(character_code))
			{
				ABC abc;
				GLYPHMETRICS gm;
				byte *pixels = new byte[MAXIMUM_GLYPH_OUTLINE_SIZE];
				MAT2 transform = {};
				DWORD outline_size;

				transform.eM11.value = 1;
				transform.eM22.value = 1;
				outline_size = GetGlyphOutlineW(m_context, character_code, GGO_GRAY8_BITMAP, &gm, 0, pixels, &transform);

				if (outline_size != GDI_ERROR)
				{
					if (outline_size > 0)
					{
						// the original gives the size of the pointer
						outline_size = GetGlyphOutlineW(m_context, character_code, GGO_GRAY8_BITMAP, &gm, sizeof(pixels), pixels, &transform);
					}

					if (outline_size > 0)
					{
						unsigned long row_size = align_up(gm.gmBlackBoxX, 2);

						if (!GetCharABCWidthsW(m_context, character_code, character_code, &abc))
						{
							error(_error_silent, c_string_resource(3176).c_str(), character_code);
							abc.abcA = 0;
							abc.abcB = gm.gmCellIncX;
							abc.abcC = 0;
						}

						{
							s_file_reference glyph_file;
							char temp_string[k_maximum_filename_length];
							c_static_string<256> glyph_data_path;

							file_reference_get_path(&m_directory, temp_string);
							glyph_data_path.print("%s\\%.4x.txt", temp_string, character_code);
							file_reference_create_from_path(&glyph_file, glyph_data_path.get_string(), false);

							if (!file_exists(&glyph_file) || !file_read_only(&glyph_file))
							{
								unsigned long error_code;

								if (file_create(&glyph_file) && file_open(&glyph_file, FLAG(_permission_write_bit), &error_code))
								{
									file_printf(&glyph_file, "%d %d %d %d %d", gm.gmptGlyphOrigin.x, gm.gmptGlyphOrigin.y, abc.abcA, abc.abcB, abc.abcB + abc.abcC);
									file_close(&glyph_file);
								}
								else
								{
									error(_error_silent, c_string_resource(3177).c_str(), character_code);
								}
							}
							else
							{
								error(_error_silent, c_string_resource(3178).c_str(), character_code);
							}
						}

						{
							s_file_reference glyph_tiff_file;
							char temp_string[k_maximum_filename_length];
							c_static_string<256> file_name;

							file_reference_get_path(&m_directory, temp_string);
							file_name.print("%s\\%.4x.tif", temp_string, character_code);
							file_reference_create_from_path(&glyph_tiff_file, file_name.get_string(), false);

							if (!file_exists(&glyph_tiff_file) || !file_read_only(&glyph_tiff_file))
							{
								// 2007 fills the picture, but does not write it any more
								bitmap_data *bitmap = bitmap_2d_new((short)gm.gmBlackBoxX, (short)gm.gmBlackBoxY, 0, _bitmap_format_a8r8g8b8, 0);

								bitmap_fill(bitmap, 0x00ff0000);

								for (unsigned long y = 0; y < gm.gmBlackBoxY; y++)
								{
									byte const *row = pixels + y * row_size;

									for (unsigned long x = 0; x < gm.gmBlackBoxX; x++)
									{
										pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);
										long alpha = PIN(row[x] * 255 / 64, 0, 255);

										*pixel = (alpha << 24) | (0xff << 16) | (0xff << 8) | 0xff;
									}
								}

								bitmap_delete(bitmap);
							}
							else
							{
								error(_error_silent, c_string_resource(3179).c_str(), character_code);
							}
						}
					}

					exported_count++;
					m_exported_characters.set(character_code, true);
				}

				delete[] pixels;
			}
		}
	}

	return exported_count;
}

void c_windows_font_exporter::add_kerning_pairs(void)
{
	long const maximum_kerning_pair_count = MAXIMUM_WINDOWS_KERNING_PAIRS;
	KERNINGPAIR temp_kerning_pairs[maximum_kerning_pair_count];
	unsigned long kerning_pair_count;
	unsigned long windows_kerning_pair_count;

	kerning_pair_count = windows_kerning_pair_count = GetKerningPairsW(m_context, maximum_kerning_pair_count, temp_kerning_pairs);

	for (unsigned long i = 0; i < windows_kerning_pair_count; i++)
	{
		if (temp_kerning_pairs[i].iKernAmount)
		{
			std::pair<word, word> character_pair(temp_kerning_pairs[i].wFirst, temp_kerning_pairs[i].wSecond);
			long *old_kern_amount = &m_kerning_pairs[character_pair];

			if (*old_kern_amount)
			{
				match_assert(THIS_FILE, 2094, *old_kern_amount==temp_kerning_pairs[i].iKernAmount);
			}
			else
			{
				uprintf(L"kerning pair: %c%c : %d\n", character_pair.first, character_pair.second, temp_kerning_pairs[i].iKernAmount);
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

	if (!file_exists(&kerning_file) || !file_read_only(&kerning_file))
	{
		if (file_create(&kerning_file) && file_open(&kerning_file, FLAG(_permission_write_bit), &error_code))
		{
			// never deleted in the original
			c_file_formatted_output *output = new c_file_formatted_output(&kerning_file);

			for (std::map<std::pair<word, word>, long>::const_iterator iter = m_kerning_pairs.begin(), end = m_kerning_pairs.end(); iter != end; ++iter)
			{
				uprintf(L"kerning pair: %c%c : %d\n", iter->first.first, iter->first.second, iter->second);
				output->printf("%d %d %d\r\n", iter->first.first, iter->first.second, iter->second);
			}

			file_close(&kerning_file);
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3180).c_str());
	}
}

void export_windows_font(wchar_t **arguments)
{
	long point_size = _wtoi(arguments[3]);
	c_windows_font_exporter dumper;

	if (dumper.initialize(arguments[0], arguments[1], arguments[2], point_size))
	{
		dumper.export_font();
		dumper.dispose();
	}
}
