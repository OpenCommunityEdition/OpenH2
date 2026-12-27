/* ---------- headers */

/* for GetFontUnicodeRanges */
#define _WIN32_WINNT 0x0500

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "tool/import_windows_font.h"

#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "import_windows_font.cpp"

enum
{
	NUMBER_OF_FONT_ICONS = k_last_unicode_private_font_icon - k_first_unicode_private_font_icon + 1,
	NUMBER_OF_UTF16_CHARACTERS = 0x10000,
	MAXIMUM_ICON_WIDTH = 256,
	MAXIMUM_CHARACTER_PIXELS = 10000,
	MAXIMUM_WINDOWS_KERNING_PAIRS = 768,
	FONT_FILE_BLOCK_SIZE = 512,
	POINTS_PER_INCH = 72
};

/* ---------- types */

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

static bool import_font(char const *file_name);
static void calculate_font_texture_size(HDC context, HFONT font, GLYPHSET *glyph_set, bitmap_data *const icon_bitmaps[], unsigned long *texture_width, unsigned long *texture_height);
static int __cdecl kerning_pairs_sort_proc(void const *a, void const *b);

/* ---------- globals */

static wchar_t font_name[256];

/* ---------- code */

void import_windows_font(char **arguments)
{
	import_font(arguments[0]);
}

static void calculate_font_texture_size(HDC context, HFONT font, GLYPHSET *glyph_set, bitmap_data *icon_bitmaps[], unsigned long *texture_width, unsigned long *texture_height)
{
	unsigned long x = 0;
	unsigned long y = 0;
	unsigned long range;

	match_assert(THIS_FILE, 77, texture_width && texture_height);

	for (range = 0; range < glyph_set->cRanges; range++)
	{
		for (unsigned long glyph = 0; glyph < glyph_set->ranges[range].cGlyphs; glyph++)
		{
			wchar_t string[2] = L"x";
			SIZE size;
			ABC abc;

			string[0] = (wchar_t)(glyph_set->ranges[range].wcLow + glyph);
			GetTextExtentPoint32W(context, string, 1, &size);

			if (x + 2 * size.cx + 1 > *texture_width)
			{
				y += size.cy + 1;
				x = 0;

				if (y + size.cy + 1 > *texture_height)
				{
					if (*texture_width < *texture_height)
					{
						*texture_width *= 2;
					}
					else
					{
						*texture_height *= 2;
					}

					calculate_font_texture_size(context, font, glyph_set, icon_bitmaps, texture_width, texture_height);
					break;
				}
			}

			if (!GetCharABCWidths(context, string[0], string[0], &abc))
			{
				x += size.cx + 2;
			}
			else
			{
				x += abc.abcB + 2;
			}
		}
	}

	for (range = 0; range < NUMBER_OF_FONT_ICONS; range++)
	{
		match_assert(THIS_FILE, 126, icon_bitmaps[range] != NULL);

		if (x + icon_bitmaps[range]->width > *texture_width)
		{
			y += icon_bitmaps[range]->height;
			x = 0;

			if (y + icon_bitmaps[range]->height > *texture_height)
			{
				if (*texture_width < *texture_height)
				{
					*texture_width *= 2;
				}
				else
				{
					*texture_height *= 2;
				}

				calculate_font_texture_size(context, font, glyph_set, icon_bitmaps, texture_width, texture_height);
				break;
			}
		}

		x += icon_bitmaps[range]->width;
	}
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

static bool import_font(char const *file_name)
{
	bool success;
	CHOOSEFONT choose_font = { 0 };
	LOGFONT log_font = { 0 };

	choose_font.lStructSize = sizeof(choose_font);
	choose_font.lpLogFont = &log_font;
	choose_font.Flags = CF_SCREENFONTS;
	success = ChooseFont(&choose_font) == TRUE;

	if (success)
	{
		usnzprintf(font_name, NUMBEROF(font_name), L"%hs", choose_font.lpLogFont->lfFaceName);
		uprintf(L"importing '%s'\n", font_name);

		long point_size = choose_font.iPointSize / 10;
		long weight = choose_font.lpLogFont->lfWeight;
		bool italic = choose_font.lpLogFont->lfItalic != 0;
		HDC context = CreateCompatibleDC(NULL);
		long number_of_glyphs = 0;
		font_glyph *glyphs = NULL;
		HBITMAP bitmap = NULL;
		long x = 0;
		long y = 0;
		long glyph_index = 0;
		wchar_t string[2] = L"A";
		SIZE size;
		GLYPHSET *glyph_set = NULL;
		bitmap_data *icon_bitmaps[NUMBER_OF_FONT_ICONS] = { 0 };
		long height = -MulDiv(point_size, GetDeviceCaps(context, LOGPIXELSY), POINTS_PER_INCH);
		HFONT font = CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, font_name);

		if (!font)
		{
			error(_error_silent, "### ERROR CreateFont() failed, aborting");
			success = false;
			goto cleanup;
		}

		if (!SelectObject(context, font))
		{
			error(_error_silent, "### ERROR failed to set font of device context");
			success = false;
			goto cleanup;
		}

		{
			wchar_t const *icon_names[NUMBER_OF_FONT_ICONS] =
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
				L"right-stick"
			};

			for (short i = 0; i < NUMBER_OF_FONT_ICONS; i++)
			{
				char icon_name[256];
				char icon_file_name[256];
				file_reference icon_file;

				_snprintf(icon_file_name, sizeof(icon_file_name), "data\\font_icons\\%s.tga", wide_to_ascii(icon_names[i], icon_name, sizeof(icon_name)));
				icon_bitmaps[i] = targa_import(file_reference_create_from_path(&icon_file, icon_file_name, false));

				if (icon_bitmaps[i])
				{
					match_assert(THIS_FILE, 309, icon_bitmaps[i]->width<=256);

					for (long top = 0, bottom = icon_bitmaps[i]->height - 1; top < bottom; top++, bottom--)
					{
						pixel32 swap_buffer[MAXIMUM_ICON_WIDTH];
						void *top_row = bitmap_2d_address(icon_bitmaps[i], 0, (short)top, 0);
						void *bottom_row = bitmap_2d_address(icon_bitmaps[i], 0, (short)bottom, 0);

						csmemcpy(swap_buffer, top_row, icon_bitmaps[i]->width * sizeof(pixel32));
						csmemcpy(top_row, bottom_row, icon_bitmaps[i]->width * sizeof(pixel32));
						csmemcpy(bottom_row, swap_buffer, icon_bitmaps[i]->width * sizeof(pixel32));
					}
				}
				else
				{
					error(_error_silent, "### ERROR failed to open font icon file '%s'", icon_file_name);
					success = false;
				}
			}
		}

		if (!success)
		{
			success = false;
			goto cleanup;
		}

		glyph_set = (GLYPHSET *)match_malloc(THIS_FILE, 330, GetFontUnicodeRanges(context, NULL));

		if (!glyph_set || !context)
		{
			success = false;
			goto cleanup;
		}

		printf("GetFontLanguageInfo() returned ");

		switch (GetFontLanguageInfo(context))
		{
			case 0:
				printf("0 (font is 'normalized')\n");
				break;

			case GCP_DBCS:
				printf("GCP_DBCS (the character set is DBCS)\n");
				break;

			case GCP_DIACRITIC:
				printf("GCP_DIACRITIC (the font/language contains diacritic glyphs)\n");
				break;

			case FLI_GLYPHS:
				printf("FLI_GLYPHS (the font contains extra glyphs)\n");
				break;

			case GCP_GLYPHSHAPE:
				printf("GCP_GLYPHSHAPE (the font/language contains multiple glyphs per code page)\n");
				break;

			case GCP_KASHIDA:
				printf("GCP_KASHIDA (the font/language permits Kashidas)\n");
				break;

			case GCP_LIGATE:
				printf("GCP_LIGATE (the font/language contains ligation glyphs\n");
				break;

			case GCP_USEKERNING:
				printf("GCP_USEKERNING\n");
				break;

			case GCP_REORDER:
				printf("GCP_REORDER (font requires reordering for display)\n");
				break;

			case GCP_ERROR:
				printf("GCP_ERROR\n");
				break;

			default:
				printf("an unknown return code\n");
				break;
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

		GetFontUnicodeRanges(context, glyph_set);

		{
			for (unsigned long range = 0; range < glyph_set->cRanges; range++)
			{
				number_of_glyphs += glyph_set->ranges[range].cGlyphs;
			}
		}

		match_assert(THIS_FILE, 419, number_of_glyphs == glyph_set->cGlyphsSupported);
		printf("%ld glyphs being exported from this font\n", number_of_glyphs);

		long total_character_count = number_of_glyphs + NUMBER_OF_FONT_ICONS;

		glyphs = (font_glyph *)match_malloc(THIS_FILE, 422, total_character_count * sizeof(font_glyph));

		if (!glyphs)
		{
			success = false;
			goto cleanup;
		}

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

			calculate_font_texture_size(context, font, glyph_set, icon_bitmaps, &texture_width, &texture_height);
			DeleteObject(font);
			font = CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, font_name);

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

				if (!GetTextExtentPoint32W(context, string, 1, &size))
				{
					error(_error_silent, "### ERROR GetTextExtentPoint32() failed, aborting");
					success = false;
					goto cleanup;
				}

				if (success == true)
				{
					KERNINGPAIR kerning_pairs[MAXIMUM_WINDOWS_KERNING_PAIRS];
					unsigned long kerning_pair_count = GetKerningPairs(context, MAXIMUM_WINDOWS_KERNING_PAIRS, kerning_pairs);
					unsigned long windows_kerning_pair_count = kerning_pair_count;
					unsigned long i;

					// the pairs that the game has no use for go to the end
					for (i = 0; i < windows_kerning_pair_count; i++)
					{
						if (kerning_pairs[i].iKernAmount == 0 ||
							kerning_pairs[i].wFirst > UNSIGNED_CHAR_MAX ||
							kerning_pairs[i].wSecond > UNSIGNED_CHAR_MAX)
						{
							kerning_pairs[i].wFirst = kerning_pairs[i].wSecond = UNSIGNED_CHAR_MAX + 1;
							kerning_pair_count--;
						}
					}

					if (kerning_pair_count == 0)
					{
						printf("this font has no kerning pairs\n");
					}
					else
					{
						if (kerning_pair_count > MAXIMUM_KERNING_PAIRS)
						{
							error(_error_silent, "### WARNING this font has more kerning pairs than the game font file format can support; some will be lost");
						}

						qsort(kerning_pairs, windows_kerning_pair_count, sizeof(KERNINGPAIR), kerning_pairs_sort_proc);

						if (kerning_pair_count > MAXIMUM_KERNING_PAIRS)
						{
							kerning_pair_count = MAXIMUM_KERNING_PAIRS;
						}

						for (i = 0; i < kerning_pair_count; i++)
						{
							uprintf(L"kerning pair: %c%c : %d\n", kerning_pairs[i].wFirst, kerning_pairs[i].wSecond, kerning_pairs[i].iKernAmount);
						}
					}

					for (unsigned long range = 0; range < glyph_set->cRanges; range++)
					{
						for (long glyph = 0; glyph < glyph_set->ranges[range].cGlyphs; glyph++)
						{
							ABC abc;

							string[0] = (wchar_t)(glyph_set->ranges[range].wcLow + glyph);

							if (!GetTextExtentPoint32W(context, string, 1, &size))
							{
								error(_error_silent, "### WARNING GetTextExtentPoint32() failed, the font bitmap will be damaged!");
							}

							if (x + 2 * size.cx + 1 > texture_width)
							{
								x = 0;
								y += size.cy + 1;
							}

							if (!GetCharABCWidths(context, string[0], string[0], &abc))
							{
								abc.abcA = 0;
								abc.abcB = size.cx;
								abc.abcC = 0;
							}

							long height = size.cy + 1;

							glyphs[glyph_index].character = (word)(glyph_set->ranges[range].wcLow + glyph);
							glyphs[glyph_index].x = (short)x;
							glyphs[glyph_index].y = (short)y;
							glyphs[glyph_index].width = (short)(abc.abcB + 1);
							glyphs[glyph_index].height = (short)height;
							glyphs[glyph_index].origin_x = (short)abc.abcA;
							glyphs[glyph_index].pixel_width = (short)abc.abcB;
							glyphs[glyph_index].character_width = (short)(abc.abcB + abc.abcC);
							glyph_index++;

							if (!ExtTextOutW(context, x - abc.abcA, y, ETO_OPAQUE, NULL, string, 1, NULL))
							{
								error(_error_silent, "### WARNING error rendering character %s, the font bitmap will be damaged!", string);
							}

							x += abc.abcB + 2;
						}
					}

					for (long icon_index = 0; icon_index < NUMBER_OF_FONT_ICONS; icon_index++)
					{
						long width = icon_bitmaps[icon_index]->width;
						long height = icon_bitmaps[icon_index]->height;

						if (x + width > texture_width)
						{
							x = 0;
							y += height;
						}

						glyphs[glyph_index].character = (word)(k_first_unicode_private_font_icon + icon_index);
						glyphs[glyph_index].x = (short)x;
						glyphs[glyph_index].y = (short)y;
						glyphs[glyph_index].width = (short)width;
						glyphs[glyph_index].height = (short)height;
						glyphs[glyph_index].origin_x = 0;
						glyphs[glyph_index].pixel_width = (short)width;
						glyphs[glyph_index].character_width = (short)width;
						glyph_index++;

						x += width;
					}

					{
						TEXTMETRIC font_metrics = { 0 };
						byte zero_table[FONT_FILE_BLOCK_SIZE] = { 0 };
						font_header header = { 0 };
						file_reference file;
						unsigned long dwErrorCode = 0;
						long *character_indices;
						byte *pixel_data_buffer;
						long packed_size_of_pixel_data;
						long pixel_data_offset;
						long unpacked_size_of_pixel_data;
						font_character character;
						long unpacked_pixel_count;
						long packed_pixel_count;
						byte packed_buffer[MAXIMUM_CHARACTER_PIXELS];
						byte unpacked_buffer[MAXIMUM_CHARACTER_PIXELS];
						byte verify_buffer[MAXIMUM_CHARACTER_PIXELS];

						file_reference_create_from_path(&file, file_name, false);
						success = file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &dwErrorCode);
						match_assert(THIS_FILE, 639, success);
						success = GetTextMetrics(context, &font_metrics) != 0;
						match_assert(THIS_FILE, 641, success);

						header.ascending_height = (short)font_metrics.tmAscent;
						header.descending_height = (short)font_metrics.tmDescent;
						header.leading_height = (short)font_metrics.tmExternalLeading;
						header.leading_width = 0;

						// the header is written again when it is complete
						success = file_set_position(&file, 0, false) && file_write(&file, sizeof(zero_table), zero_table);
						match_assert(THIS_FILE, 651, success);
						success = file_set_position(&file, k_font_file_public_header_offset, false) && file_write(&file, sizeof(zero_table), zero_table);
						match_assert(THIS_FILE, 656, success);

						character_indices = (long *)match_malloc(THIS_FILE, 661, NUMBER_OF_UTF16_CHARACTERS * sizeof(long));
						csmemset(character_indices, 0, NUMBER_OF_UTF16_CHARACTERS * sizeof(long));

						for (glyph_index = 0; glyph_index < number_of_glyphs; glyph_index++)
						{
							character_indices[glyphs[glyph_index].character] = glyph_index;
						}

						for (short icon_index = 0; icon_index < NUMBER_OF_FONT_ICONS; icon_index++)
						{
							character_indices[k_first_unicode_private_font_icon + icon_index] = glyph_index++;
						}

						success = file_set_position(&file, FONT_FILE_CHARACTER_INDICES_OFFSET, false) && file_write(&file, NUMBER_OF_UTF16_CHARACTERS * sizeof(long), character_indices);
						match_assert(THIS_FILE, 677, success);
						match_free(THIS_FILE, 678, character_indices);

						packed_size_of_pixel_data = 0;
						unpacked_size_of_pixel_data = 0;
						pixel_data_buffer = (byte *)match_malloc(THIS_FILE, 684, 1);
						pixel_data_offset = FONT_FILE_CHARACTERS_OFFSET + (number_of_glyphs + NUMBER_OF_FONT_ICONS) * sizeof(font_character);
						success = file_set_position(&file, FONT_FILE_CHARACTERS_OFFSET, false);
						match_assert(THIS_FILE, 696, success);

						for (glyph_index = 0; glyph_index < number_of_glyphs; glyph_index++)
						{
							font_glyph *glyph = &glyphs[glyph_index];

							csmemset(&character, 0, sizeof(character));
							character.character_width = glyph->character_width;
							character.bitmap_width = glyph->width;
							character.bitmap_height = glyph->height;
							character.bitmap_origin_x = glyph->origin_x;
							character.bitmap_origin_y = (short)font_metrics.tmAscent;
							character.pixel_address = pixel_data_offset + packed_size_of_pixel_data;
							font_character_validate(&character);

							unpacked_pixel_count = 0;

							for (short row = 0; row < character.bitmap_height; row++)
							{
								long y = glyph->y + row;

								for (short column = 0; column < character.bitmap_width; column++)
								{
									long x = glyph->x + column;

									unpacked_buffer[unpacked_pixel_count++] = (byte)bitmap_bits[y * texture_width + x];
								}
							}

							packed_pixel_count = font_pack_character_pixels(unpacked_pixel_count, unpacked_buffer, packed_buffer);
							match_assert(THIS_FILE, 729, unpacked_pixel_count == font_unpack_character_pixels(packed_pixel_count, packed_buffer, NULL));
							character.packed_size = (word)packed_pixel_count;
							font_unpack_character_pixels(packed_pixel_count, packed_buffer, verify_buffer);
							success = file_write(&file, sizeof(character), &character);
							match_assert(THIS_FILE, 757, success);

							if (packed_pixel_count > header.maximum_packed_character_size)
							{
								header.maximum_packed_character_size = packed_pixel_count;
							}

							if (unpacked_pixel_count > header.maximum_unpacked_character_size)
							{
								header.maximum_unpacked_character_size = unpacked_pixel_count;
							}

							pixel_data_buffer = (byte *)debug_realloc(pixel_data_buffer, packed_size_of_pixel_data + packed_pixel_count, 0, THIS_FILE, 762, NULL, NULL, NULL);
							match_assert(THIS_FILE, 763, pixel_data_buffer != NULL);
							csmemcpy(pixel_data_buffer + packed_size_of_pixel_data, packed_buffer, packed_pixel_count);
							packed_size_of_pixel_data += packed_pixel_count;
							unpacked_size_of_pixel_data += unpacked_pixel_count;
						}

						for (short icon_index = 0; icon_index < NUMBER_OF_FONT_ICONS; icon_index++, glyph_index++)
						{
							font_glyph *glyph = &glyphs[glyph_index];

							csmemset(&character, 0, sizeof(character));
							character.character_width = icon_bitmaps[icon_index]->width;
							character.bitmap_width = icon_bitmaps[icon_index]->width;
							character.bitmap_height = icon_bitmaps[icon_index]->height;
							character.bitmap_origin_x = 0;
							character.bitmap_origin_y = (short)font_metrics.tmAscent;
							character.pixel_address = pixel_data_offset + packed_size_of_pixel_data;

							for (y = 0; y < glyph->height; y++)
							{
								pixel32 *destination = &bitmap_bits[(glyph->y + y) * texture_width + glyph->x];
								void *source = bitmap_2d_address(icon_bitmaps[icon_index], 0, (short)y, 0);

								csmemcpy(destination, source, glyph->width * sizeof(pixel32));
							}

							font_character_validate(&character);
							unpacked_pixel_count = 0;

							for (y = 0; y < icon_bitmaps[icon_index]->height; y++)
							{
								for (x = 0; x < icon_bitmaps[icon_index]->width; x++)
								{
									unpacked_buffer[unpacked_pixel_count++] = (byte)((pixel32 *)bitmap_2d_address(icon_bitmaps[icon_index], 0, (short)y, 0))[x];
								}
							}

							packed_pixel_count = font_pack_character_pixels(unpacked_pixel_count, unpacked_buffer, packed_buffer);
							match_assert(THIS_FILE, 808, unpacked_pixel_count == font_unpack_character_pixels(packed_pixel_count, packed_buffer, NULL));
							character.packed_size = (word)packed_pixel_count;
							font_unpack_character_pixels(packed_pixel_count, packed_buffer, verify_buffer);
							success = file_write(&file, sizeof(character), &character);
							match_assert(THIS_FILE, 815, success);

							if (packed_pixel_count > header.maximum_packed_character_size)
							{
								header.maximum_packed_character_size = packed_pixel_count;
							}

							if (unpacked_pixel_count > header.maximum_unpacked_character_size)
							{
								header.maximum_unpacked_character_size = unpacked_pixel_count;
							}

							pixel_data_buffer = (byte *)debug_realloc(pixel_data_buffer, packed_size_of_pixel_data + packed_pixel_count, 0, THIS_FILE, 820, NULL, NULL, NULL);
							match_assert(THIS_FILE, 821, pixel_data_buffer != NULL);
							csmemcpy(pixel_data_buffer + packed_size_of_pixel_data, packed_buffer, packed_pixel_count);
							packed_size_of_pixel_data += packed_pixel_count;
							unpacked_size_of_pixel_data += unpacked_pixel_count;
						}

						success = file_write(&file, packed_size_of_pixel_data, pixel_data_buffer);
						match_assert(THIS_FILE, 830, success);
						match_free(THIS_FILE, 831, pixel_data_buffer);

						header.version = FONT_VERSION;
						header.character_count = total_character_count;
						header.total_packed_character_size = packed_size_of_pixel_data;
						header.total_unpacked_character_size = unpacked_size_of_pixel_data;
						header.kerning_pair_count = kerning_pair_count;

						for (i = 0; i < kerning_pair_count; i++)
						{
							match_assert(THIS_FILE, 843, kerning_pairs[i].wFirst<=UNSIGNED_CHAR_MAX);
							match_assert(THIS_FILE, 844, kerning_pairs[i].wSecond<=UNSIGNED_CHAR_MAX);
							match_assert(THIS_FILE, 845, kerning_pairs[i].iKernAmount != 0);
							header.kerning_pairs[i].first_character = (byte)kerning_pairs[i].wFirst;
							header.kerning_pairs[i].second_character = (byte)kerning_pairs[i].wSecond;
							header.kerning_pairs[i].offset = (short)kerning_pairs[i].iKernAmount;
							BIT_VECTOR_SET_FLAG(header.kerned_first_characters, header.kerning_pairs[i].first_character, true);
						}

						font_header_validate(&header);
						success = file_set_position(&file, k_font_file_public_header_offset, false) && file_write(&file, sizeof(header), &header);
						match_assert(THIS_FILE, 857, success);

						printf("font stats:\n");
						printf("header.maximum_packed_character_size = %d\n", header.maximum_packed_character_size);
						printf("header.maximum_unpacked_character_size = %d\n", header.maximum_unpacked_character_size);
						printf("header.total_packed_character_size = %d\n", header.total_packed_character_size);
						printf("header.total_unpacked_character_size = %d\n", header.total_unpacked_character_size);
						file_close(&file);
						printf("font saved as '%s' in your working folder\n", file_name);

						// the whole font as a picture, to look at
						if (file_reference_create_from_path(&file, "font_pixmap.tga", false) &&
							file_create(&file) &&
							file_open(&file, FLAG(_permission_write_bit), &dwErrorCode))
						{
							tga_header targa_header = { 0 };

							targa_header.image_type = _tga_image_type_uncompressed_true_color;
							targa_header.width = (word)texture_width;
							targa_header.height = (word)texture_height;
							targa_header.depth = 32;
							targa_header.image_descriptor = 8 | FLAG(_tga_image_descriptor_vertical_orientation_bit);
							file_write(&file, sizeof(targa_header), &targa_header);
							file_write(&file, texture_width * texture_height * sizeof(pixel32), bitmap_bits);
							file_close(&file);
						}
					}
				}
			}
			else
			{
				error(_error_silent, "### ERROR CreateFont() failed");
				success = false;
			}
		}

cleanup:
		if (context)
		{
			DeleteDC(context);
		}

		if (bitmap)
		{
			DeleteObject(bitmap);
		}

		if (font)
		{
			DeleteObject(font);
		}

		if (glyphs)
		{
			match_free(THIS_FILE, 921, glyphs);
		}

		if (glyph_set)
		{
			match_free(THIS_FILE, 922, glyph_set);
		}

		for (long icon_index = 0; icon_index < NUMBER_OF_FONT_ICONS; icon_index++)
		{
			if (icon_bitmaps[icon_index])
			{
				bitmap_delete(icon_bitmaps[icon_index]);
			}
		}
	}

	return success;
}
