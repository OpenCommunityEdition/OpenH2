/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/byte_swapping.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\text\\text_group.cpp"

#ifdef TAG_BUILD

enum
{
	STRING_LIST_VERSION = 1,
	UNICODE_STRING_LIST_VERSION = 1,
	MAXIMUM_STRINGS_PER_STRING_LIST = 1024,
	MAXIMUM_UNICODE_STRINGS_PER_STRING_LIST = 1024,
	MAXIMUM_FORMATTED_STRING_LENGTH = 32
};

#define MAXIMUM_STRING_DATA_SIZE 4096
#define MAXIMUM_UNICODE_STRING_DATA_SIZE 32768

enum
{
	_unicode_byte_order_mark = 0xFEFF,
	_unicode_swapped_byte_order_mark = 0xFFFE
};

/* ---------- macros */

/* the characters of tag files are in the byte order of the PC */
#define UNICODE_FILE_CHARACTER(character) (character)

/* ---------- prototypes */

static char *format_string_reference_block_element(long tag_index, tag_block *block, long element_index, char *string);
static char *format_unicode_string_reference_block_element(long tag_index, tag_block *block, long element_index, char *string);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_string_list_reference, STRING_LISTS_GROUP_TAG);

static TAG_DATA_DEFINITION(string_data_definition, FLAG(_tag_data_is_text_bit), 0, MAXIMUM_STRING_DATA_SIZE, NULL, NULL);

TAG_BLOCK_NAMED(string_list_string_reference_block, "string reference", MAXIMUM_STRINGS_PER_STRING_LIST, sizeof(string_list_string_reference), NULL, format_string_reference_block_element, NULL)
{
	{ _field_data, "string", &string_data_definition },
	FIELD_TERMINATOR
};

TAG_GROUP(string_list, STRING_LISTS_GROUP_TAG, STRING_LIST_VERSION, sizeof(string_list_group_header), 0, NONE, NULL)
{
	{ _field_block, "string references", &string_list_string_reference_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_unicode_string_list_reference, UNICODE_STRING_LISTS_GROUP_TAG);

static TAG_DATA_DEFINITION(unicode_string_data_definition, 0, 0, MAXIMUM_UNICODE_STRING_DATA_SIZE, NULL, NULL);

TAG_BLOCK_NAMED(unicode_string_list_string_reference_block, "string reference", MAXIMUM_UNICODE_STRINGS_PER_STRING_LIST, sizeof(unicode_string_list_string_reference), NULL, format_unicode_string_reference_block_element, NULL)
{
	{ _field_data, "string", &unicode_string_data_definition },
	FIELD_TERMINATOR
};

TAG_GROUP(unicode_string_list, UNICODE_STRING_LISTS_GROUP_TAG, UNICODE_STRING_LIST_VERSION, sizeof(unicode_string_list_group_header), 0, NONE, NULL)
{
	{ _field_block, "string references", &unicode_string_list_string_reference_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

static char *format_string_reference_block_element(long tag_index, tag_block *block, long element_index, char *string)
{
	string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(block, element_index, string_list_string_reference);

	if (reference->string.address && reference->string.size && strlen((char *)reference->string.address))
	{
		strncpy(string, (char *)reference->string.address, MAXIMUM_FORMATTED_STRING_LENGTH - 1);
		string[MAXIMUM_FORMATTED_STRING_LENGTH - 1] = '\0';
	}
	else
	{
		strcpy(string, "<empty string>");
	}

	return string;
}

#endif // TAG_BUILD

char *string_list_get_string(long tag_index, short string_index)
{
	char *string = "<missing string>";

	if (tag_index != NONE)
	{
		string_list_group_header *string_list = (string_list_group_header *)tag_get(STRING_LISTS_GROUP_TAG, tag_index);

		if (string_index >= 0 && string_index < string_list->string_references.count)
		{
			string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(&string_list->string_references, string_index, string_list_string_reference);

			if (reference->string.size > 0)
			{
				string = (char *)reference->string.address;
			}
		}
	}

	return string;
}

#ifdef TAG_BUILD

void string_list_add_string(string_list_group_header *string_list, char *string)
{
	short string_index = (short)tag_block_add_element(&string_list->string_references);

	if (string_index != NONE)
	{
		string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(&string_list->string_references, string_index, string_list_string_reference);

		if (tag_data_resize(&reference->string, strlen(string) + 1))
		{
			strcpy((char *)reference->string.address, string);
		}
	}
}

static char *format_unicode_string_reference_block_element(long tag_index, tag_block *block, long element_index, char *string)
{
	unicode_string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(block, element_index, unicode_string_list_string_reference);
	wchar_t buffer[MAXIMUM_FORMATTED_STRING_LENGTH] = { 0 };

	if (reference->string.address && reference->string.size && ustrlen((wchar_t *)reference->string.address))
	{
		usnzprintf(buffer, NUMBEROF(buffer), L"%d: %s", element_index, (wchar_t *)reference->string.address);
		if (!wide_to_ascii(buffer, string, MAXIMUM_FORMATTED_STRING_LENGTH))
		{
			strcpy(string, "<unprintable string>");
		}
	}
	else
	{
		strcpy(string, "<empty string>");
	}

	return string;
}

void byteswap_unicode_data(void *block_element, wchar_t *string, long size)
{
	long character_index;

	match_assert(THIS_FILE, 172, string && !(size&1));

	for (character_index = size / sizeof(wchar_t) - 1; character_index >= 0; character_index--)
	{
		string[character_index] = UNICODE_FILE_CHARACTER(string[character_index]);
	}
}

void unicode_string_list_add_string(unicode_string_list_group_header *string_list, wchar_t *string)
{
	short string_index = (short)tag_block_add_element(&string_list->string_references);

	if (string_index != NONE)
	{
		unicode_string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(&string_list->string_references, string_index, unicode_string_list_string_reference);

		if (tag_data_resize(&reference->string, (ustrlen(string) + 1) * sizeof(wchar_t)))
		{
			ustrcpy((wchar_t *)reference->string.address, string);
		}
	}
}

void import_unicode(void *data, long size)
{
	wchar_t *string = (wchar_t *)data;
	long character_count;

	match_assert(THIS_FILE, 205, data && (size>0) && !(size&1));

	character_count = size / sizeof(wchar_t);
	switch (string[0])
	{
	case _unicode_byte_order_mark:
		break;
	case _unicode_swapped_byte_order_mark:
		while (--character_count >= 0)
		{
			string[character_count] = SWAP2(string[character_count]);
		}
		break;
	default:
		match_vassert(THIS_FILE, 217, false, "this is not a unicode string");
	}
}

bool import_unicode_tag_data(void const *source_data, long size, tag_data *data)
{
	bool success = false;

	if (tag_data_resize(data, size))
	{
		csmemcpy(data->address, source_data, size);
		import_unicode(data->address, size);

		// drop the byte order mark
		csmemmove(data->address, (wchar_t *)data->address + 1, size - sizeof(wchar_t));
		tag_data_resize(data, size - sizeof(wchar_t));
		success = true;
	}

	return success;
}

#endif // TAG_BUILD

wchar_t *unicode_string_list_get_string(long tag_index, short string_index)
{
	wchar_t *string = L"<missing string>";

	if (tag_index != NONE)
	{
		unicode_string_list_group_header *string_list = (unicode_string_list_group_header *)tag_get(UNICODE_STRING_LISTS_GROUP_TAG, tag_index);

		if (string_index >= 0 && string_index < string_list->string_references.count)
		{
			unicode_string_list_string_reference *reference = TAG_BLOCK_GET_ELEMENT(&string_list->string_references, string_index, unicode_string_list_string_reference);

			if (reference->string.size > 0)
			{
				string = (wchar_t *)reference->string.address;
			}
		}
	}

	return string;
}
