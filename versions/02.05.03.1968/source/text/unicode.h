#ifndef __UNICODE_H__
#define __UNICODE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_utf32
{
	_unicode_utf32_identifier_character = -16777217,
	_unicode_utf32_byte_swapped_character = -2,
	_unicode_control_character_start_of_heading = 1,
	_unicode_control_character_start_of_text = 2,
	_unicode_control_character_end_of_text = 3,
	_unicode_control_character_end_of_transmission = 4,
	_unicode_control_character_enquiry = 5,
	_unicode_control_character_acknowledge = 6,
	_unicode_control_character_bell = 7,
	_unicode_control_character_backspace = 8,
	_unicode_control_character_line_tabulation = 11,
	_unicode_control_character_form_feed = 12,
	_unicode_control_character_shift_out = 14,
	_unicode_control_character_shift_in = 15,
	_unicode_control_character_data_link_escape = 16,
	_unicode_control_character_device_control_one = 17,
	_unicode_control_character_device_control_two = 18,
	_unicode_control_character_device_control_three = 19,
	_unicode_control_character_device_control_four = 20,
	_unicode_control_character_negative_acknowledge = 21,
	_unicode_control_character_synchronous_idle = 22,
	_unicode_control_character_end_of_transmission_block = 23,
	_unicode_control_character_cancel = 24,
	_unicode_control_character_end_of_medium = 25,
	_unicode_control_character_substitute = 26,
	_unicode_control_character_escape = 27,
	_unicode_control_character_information_seperator_four = 28,
	_unicode_control_character_information_seperator_three = 29,
	_unicode_control_character_information_seperator_two = 30,
	_unicode_control_character_information_seperator_one = 31,
	_unicode_end_of_line = 13,
	_unicode_end_of_column = 9,
	_unicode_end_of_string = 0,
	_unicode_newline_ignored = 10,
	_unicode_character_latin_small_letter_e_with_acute = 233,
	_unicode_character_latin_capital_letter_e_with_acute = 201,
	_unicode_character_latin_small_letter_o_with_acute = 243,
	_unicode_character_latin_capital_letter_o_with_acute = 211,
	_unicode_character_not_found = 9633,
	_unicode_character_black_star = 9733,
	_unicode_character_white_star = 9734,
	_unicode_character_ballot_box = 9744,
	_unicode_character_ballot_box_with_check = 9745,
	_unicode_character_white_frowning_face = 9785,
	_unicode_character_white_smiling_face = 9786,
	_unicode_character_black_smiling_face = 9787,
	_unicode_character_heavy_check_mark = 10004,
	_unicode_character_ballot_x = 10007,
	_unicode_character_white_flag = 9872,
	_unicode_character_black_flag = 9873,

	k_first_unicode_private_use_character = 0xE000,
	_unicode_private_use_style_plain = 0xE000,
	_unicode_private_use_style_italic = 0xE001,
	_unicode_private_use_style_bold = 0xE002,
	_unicode_private_use_style_condense = 0xE003,
	_unicode_private_use_style_underline = 0xE004,
	_unicode_private_use_justification_left = 0xE005,
	_unicode_private_use_justification_right = 0xE006,
	_unicode_private_use_justification_center = 0xE007,
	k_first_unicode_private_font_icon = 0xE008,
	_unicode_private_font_icon_a_button = 0xE008,
	_unicode_private_font_icon_b_button = 0xE009,
	_unicode_private_font_icon_x_button = 0xE00A,
	_unicode_private_font_icon_y_button = 0xE00B,
	_unicode_private_font_icon_black_button = 0xE00C,
	_unicode_private_font_icon_white_button = 0xE00D,
	_unicode_private_font_icon_left_trigger = 0xE00E,
	_unicode_private_font_icon_right_trigger = 0xE00F,
	_unicode_private_font_icon_dpad_up = 0xE010,
	_unicode_private_font_icon_dpad_down = 0xE011,
	_unicode_private_font_icon_dpad_left = 0xE012,
	_unicode_private_font_icon_dpad_right = 0xE013,
	_unicode_private_font_icon_start_button = 0xE014,
	_unicode_private_font_icon_back_button = 0xE015,
	_unicode_private_font_icon_left_thumb = 0xE016,
	_unicode_private_font_icon_right_thumb = 0xE017,
	_unicode_private_font_icon_left_stick = 0xE018,
	_unicode_private_font_icon_right_stick = 0xE019,
	k_last_unicode_private_font_icon = 0xE019,
	k_last_unicode_private_use_character = 0xF8FF
};

/* ---------- types */

struct utf16
{
	word character;
};

struct utf32
{
	unsigned long character;
};

/* ---------- forward declarations */

struct _iobuf;

/* ---------- prototypes */

wchar_t *ustrcpy(wchar_t *dest, wchar_t const *src);
wchar_t *ustrcat(wchar_t *dest, wchar_t const *src);
int ustrcmp(wchar_t const *string1, wchar_t const *string2);
unsigned int ustrlen(wchar_t const *string);
unsigned int ustrnlen(wchar_t const *string, unsigned int count);
wchar_t *ustrchr(wchar_t const *string, wchar_t c);
int ustrcoll(wchar_t const *string1, wchar_t const *string2);
unsigned int ustrcspn(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrncat(wchar_t *dest, wchar_t const *src, unsigned int count);
int ustrncmp(wchar_t const *string1, wchar_t const *string2, unsigned int count);
wchar_t *ustrncpy(wchar_t *dest, wchar_t const *src, unsigned int count);
wchar_t *ustrnzcpy(wchar_t *dest, wchar_t const *src, unsigned int count);
wchar_t *ustrpbrk(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrrchr(wchar_t const *string, wchar_t c);
unsigned int ustrspn(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrstr(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrtok(wchar_t *string, wchar_t const *delimiters);
unsigned int ustrxfrm(wchar_t *dest, wchar_t const *src, unsigned int count);
wchar_t *ustrlwr(wchar_t *string);
wchar_t *ustrupr(wchar_t *string);
wchar_t *ustrnlwr(wchar_t *string, unsigned int count);
wchar_t *ustrnupr(wchar_t *string, unsigned int count);
int ustricmp(wchar_t const *string1, wchar_t const *string2);
int ustrnicmp(wchar_t const *string1, wchar_t const *string2, unsigned int count);
int uisalpha(wchar_t c);
int uisupper(wchar_t c);
int uislower(wchar_t c);
int uisdigit(wchar_t c);
int uisxdigit(wchar_t c);
int uisspace(wchar_t c);
int uispunct(wchar_t c);
int uisalnum(wchar_t c);
int uisprint(wchar_t c);
int uisgraph(wchar_t c);
int uiscntrl(wchar_t c);
int utoupper(wchar_t c);
int utolower(wchar_t c);
wchar_t ufgetc(_iobuf *stream);
wchar_t ufputc(wchar_t c, _iobuf *stream);
wchar_t uungetc(wchar_t c, _iobuf *stream);
wchar_t *ufgets(wchar_t *string, int size, _iobuf *stream);
int ufputs(wchar_t const *string, _iobuf *stream);
wchar_t *ugets(wchar_t *string);
int uputs(wchar_t const *string);
int ufprintf(_iobuf *stream, wchar_t const *format, ...);
int uprintf(wchar_t const *format, ...);
int usprintf(wchar_t *string, wchar_t const *format, ...);
int usnprintf(wchar_t *string, unsigned int size, wchar_t const *format, ...);
int usnzprintf(wchar_t *string, unsigned int size, wchar_t const *format, ...);
int uvfprintf(_iobuf *stream, wchar_t const *format, char *args);
int uvprintf(wchar_t const *format, char *args);
int uvsnprintf(wchar_t *string, unsigned int size, wchar_t const *format, char *args);
int uvsprintf(wchar_t *string, wchar_t const *format, char *args);
_iobuf *ufdopen(int fd, wchar_t const *path);
_iobuf *ufopen(wchar_t const *path, wchar_t const *mode);
int ufclose(_iobuf *stream);
_iobuf *ufreopen(wchar_t const *path, wchar_t const *mode, _iobuf *stream);
void uperror(wchar_t const *string);
_iobuf *upopen(wchar_t const *command, wchar_t const *mode);
int uremove(wchar_t const *path);
wchar_t *utmpnam(wchar_t *string);
long ustrtol(wchar_t const *nptr, wchar_t **endptr, int base);
unsigned long ustrtoul(wchar_t const *nptr, wchar_t **endptr, int base);
double ustrtod(wchar_t const *nptr, wchar_t **endptr);
int uatoi(wchar_t const *string);
char *wide_to_ascii(wchar_t const *unicode, char *ascii, unsigned int ascii_length);
wchar_t *ascii_to_wide(char const *ascii, wchar_t *unicode, unsigned int unicode_length);

#endif // __UNICODE_H__
