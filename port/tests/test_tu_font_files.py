"""Check TU font tables, blocking header reads and cleanup on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUFontFiles(unittest.TestCase):
    def test_font_files(self):
        group = "text/font_group.cpp"
        header = "text/font_group.h"
        series = "cseries/cseries.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <string.h>
#include <wctype.h>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
#define BIT_VECTOR_SIZE_IN_LONGS(bits) (((bits) + 31) / 32)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define NONE (-1)
#define MEG (1024 * 1024)
#define INVALID_FILE_SIZE 0xFFFFFFFFUL
#define csmemcpy memcpy
#define csmemset memset
typedef unsigned char byte;
typedef int BOOL;
struct s_file_handle { long handle; };
struct csstrtok_data { char *next_string; };
""",
            section(header, "enum\n{\n\tk_font_version", "long pixel_address;\n};"),
            section(group, "enum\n{\n\tk_maximum_font_name", "\n};"),
            section(group, "struct s_font_header_global\n", "char filename[k_maximum_font_name + 1];\n};"),
            section(series, "int csstricmp("),
            section(series, "char *csstrtok("),
            r"""
typedef font_load_task s_async_task;
typedef s_async_task async_task;
enum e_async_completion { _async_completion_done, _async_completion_retry };
enum { GENERIC_READ, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, FILE_BEGIN };
static const char *k_hard_drive_font_directory = "";
static e_font_index g_font_indices[k_public_font_id_count];
static s_font_header_global font_header_globals[k_maximum_font_index_count];
static bool g_fonts_initialized;
static s_font_header file;
static long closed, caches, errors;
static unsigned long length, read_size = sizeof(file);
static bool file_handle_is_valid(s_file_handle f) { return f.handle != 0; }
static void invalidate_file_handle(s_file_handle *f) { f->handle = 0; }
static long CreateFile(const char *, ...) { return 1; }
static void CloseHandle(long f) { assert(f); closed++; }
static unsigned long SetFilePointer(long, long offset, void *, long) { return offset; }
static unsigned long GetFileSize(long, void *) { return length; }
static bool ReadFile(long, void *data, long size, unsigned long *count, void *)
{
	assert(size == sizeof(file));
	memcpy(data, &file, read_size);
	*count = read_size;
	return true;
}
static void csnzprintf(char *, long, const char *, ...) {}
static void font_header_validate(s_font_header *h) { assert(h->version == file.version); }
static void font_invalidate_cached_fonts() {}
static void damaged_media_halt_and_display_error() { errors++; }
static void font_cache_new() { caches++; }
""",
            section(group, "static bool font_table_valid("),
            section(group, "static bool font_file_valid("),
            section(group, "static void font_close_files("),
            section(group, "static void font_load_failed("),
            section(group, "static e_async_completion font_load_callback(s_async_task *in_task)\n{"),
            r"""
int main()
{
	auto table = [](const char *text) { return font_table_valid(text, strlen(text)); };
	assert(table("a b c d e f g h i j a"));
	assert(!table("a b c d e f g h i j k"));
	assert(!table("a b c d e f g h i j a b"));
	assert(!table("a A") && !table(" ") && !font_table_valid("a\0b", 3));
	assert(!table("a/b") && !table(".."));
	assert(!font_table_valid("a", k_maximum_font_table_size));
	file.version = k_font_version;
	file.character_count = 1;
	file.total_packed_character_size = 1;
	length = 0x40400 + sizeof(s_font_character) + 1;
	s_async_task task = {};
	auto load = [&](long index) {
		task.font = (e_font_index)index;
		font_header_globals[index].loading_started = true;
		assert(font_load_callback(&task) == _async_completion_retry);
		assert(font_load_callback(&task) == _async_completion_done);
		return font_header_globals[index].loading_started;
	};
	assert(load(0));
	length--;
	assert(!load(1) && closed == 1);
	assert(!font_header_globals[1].public_header.version);
	font_load_failed();
	assert(closed == 2 && errors == 1 && caches == 1);
	assert(g_font_indices[0] == _font_index_fallback);
	length++;
	read_size--;
	assert(!load(0) && closed == 3);
	read_size++;
	file.kerning_pair_count = k_font_maximum_number_of_kerning_pairs + 1;
	assert(!load(0));
	file.kerning_pair_count--;
	assert(load(0));
	font_close_files();
	assert(closed == 5);
}
""",
        ))
        run_probe(source)
