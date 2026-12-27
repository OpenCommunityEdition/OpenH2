#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries_errors.cpp"
#define REPORT_FILE_EXTENSION ".txt"

#define IN_RANGE(value, begin, end) (((value) < (begin) ? (begin) : MIN(value, end)) == (value))
#define LONG_MAX 0x7fffffffL

char const *shell_get_version(void);

struct s_error_report_output_buffers;
class c_file_output_buffer;
void write_to_error_file_cache_internal(s_error_report_output_buffers *output_buffers, e_error_category category, char const *string, char const *date, bool flush);
void write_error_file_cache_entry(s_error_report_output_buffers *output_buffers, e_error_category category, char const *string, char const *date, bool flush);
void write_raw_to_error_file(c_file_output_buffer *file_buffer, e_error_category category, char const *string, char const *date, bool flush);

struct utf8;

void console_warning(char const *format, ...);
void stack_walk_dispose(void);
void utf8_string_to_wchar_string(utf8 const *src, wchar_t *dst, long count);
void wchar_string_to_utf8_string(wchar_t const *src, utf8 *dst, long count);
int cvsnzprintf(wchar_t *, size_t, wchar_t const *, va_list);
char *csstrnzcat(char *, char const *, size_t);
void error_va(e_error_category category, e_error_priority priority, char const *format, va_list arguments);
void error_va(e_error_category category, e_error_priority priority, wchar_t const *format, va_list arguments);
void flush_error_file_cache(void);
void write_to_error_file_cache(e_error_category category, char const *string, char const *date, bool flush);
s_file_reference *acquire_report_file_reference(e_error_category category);
void release_report_file_reference(e_error_category category, bool close_reference);

enum
{
	k_error_message_buffer_maximum_size = 2048,
	k_maximum_error_message_length = 1024,
	k_error_subfolder_length = 128,
	k_number_of_fatal_error_callbacks = 32,

	k_file_output_buffer_size = 2048,
	k_maximum_error_report_size = 0x200000,

	k_maximum_error_file_cache_entries = 1024,
	k_error_file_cache_string_buffer_size = 32768,
	k_maximum_error_file_cache_write_timeout = 5000,

	k_maximum_errors_per_interval = 5,
	k_error_interval_milliseconds = 2000,
	k_error_reset_milliseconds = 10000
};

struct s_error_category_constants
{
	e_error_category category;
	char const *name;
	real_rgb_color color;
	char const *path;
};

class c_file_output_buffer
{
public:
	c_file_output_buffer();
	~c_file_output_buffer();

	void initialize_from_reference(s_file_reference *reference);
	void release_reference();
	void write(long buffer_size, void const *buffer);
	void flush();

private:
	s_file_reference *m_file;
	char m_buffer[k_file_output_buffer_size];
	long m_buffer_length;
};

struct s_error_global_data
{
	bool initialized;
	bool output_to_debug_file;
	bool display_state;
	bool recursion_lock;
	bool overflow_suppression;
	bool streaming_restricted;
	bool cache_file_output;
	bool display_to_standard_error;
	short message_buffer_size;
	char message_buffer[k_error_message_buffer_maximum_size];
	wchar_t wide_message_buffer[k_error_message_buffer_maximum_size];
	long callback_count;
	void (*callbacks[k_number_of_fatal_error_callbacks])(void);
	bool display_disabled[k_error_category_count];
	bool output_to_generic_file_disabled[k_error_category_count];
	char subfolder[k_error_subfolder_length];
	s_mutex_handle mutex;
};

struct s_error_file_cache_entry
{
	e_error_category category;
	char const *string;
	char const *date;
};

struct s_error_file_cache
{
	unsigned long last_flush_time;
	c_flags<e_error_category, unsigned long, k_error_category_count> cached_categories;
	c_static_stack<s_error_file_cache_entry, k_maximum_error_file_cache_entries> entry_stack;
	char entry_string_cache[k_error_file_cache_string_buffer_size];
	long entry_string_cache_size;
};

struct s_error_report_output_buffers
{
	c_static_array<c_file_output_buffer, k_error_category_count> buffers;
};

static_assert(sizeof(s_error_global_data) == 0x19C0, "error globals");
static_assert(sizeof(s_error_file_cache) == 0xE018, "error file cache");

s_error_global_data error_globals;
s_error_file_cache g_error_file_cache;
extern s_error_report_output_buffers g_error_report_buffers;

struct s_error_report_globals
{
	c_static_array<s_file_reference, k_error_category_count> files;
	c_static_array<bool, k_error_category_count> file_opened_at_least_once;
	c_static_array<bool, k_error_category_count> first_line_written;
	c_static_array<bool, k_error_category_count> file_open;
};

s_error_report_globals g_error_report_globals;

static s_error_category_constants k_category_constants[k_error_category_count] =
{
	{ _error_category_generic, "generic", { 1.0f, 1.0f, 1.0f }, "" },
	{ _error_category_internal_full, "generic", { 1.0f, 1.0f, 1.0f }, "" },

	{ _error_category_internal_subfolder, "generic", { 1.0f, 1.0f, 1.0f }, "debug" REPORT_FILE_EXTENSION },
	{ _error_category_animation, "animation", { 1.0f, 1.0f, 0.0f }, "animation_debug" REPORT_FILE_EXTENSION },
	{ _error_category_ai, "ai", { 1.0f, 0.63f, 0.48f }, "ai_debug" REPORT_FILE_EXTENSION },
	{ _error_category_shaders, "shaders", { 0.0f, 0.0f, 1.0f }, "shaders_debug" REPORT_FILE_EXTENSION },
	{ _error_category_geometry, "geometry", { 0.0f, 0.0f, 0.8f }, "geometry_debug" REPORT_FILE_EXTENSION },
	{ _error_category_environment, "environment", { 0.0f, 0.0f, 0.6f }, "environment_debug" REPORT_FILE_EXTENSION },
	{ _error_category_objects, "objects", { 0.4f, 0.1f, 0.4f }, "objects_debug" REPORT_FILE_EXTENSION },
	{ _error_category_networking, "networking", { 1.0f, 0.4f, 0.7f }, "networking_debug_%s" REPORT_FILE_EXTENSION },
	{ _error_category_tags, "tags", { 1.0f, 0.0f, 1.0f }, "tag_debug" REPORT_FILE_EXTENSION },
	{ _error_category_ui, "ui", { 1.0f, 0.5f, 0.0f }, "ui_debug" REPORT_FILE_EXTENSION },
	{ _error_category_sound, "sound", { 0.7f, 0.7f, 0.7f }, "sound_debug" REPORT_FILE_EXTENSION },
	{ _error_category_multiplayer, "multiplayer", { 0.8f, 0.1f, 0.6f }, "multiplayer_debug" REPORT_FILE_EXTENSION },
	{ _error_category_effects, "effects", { 0.0f, 0.0f, 0.8f }, "effects_debug" REPORT_FILE_EXTENSION },
	{ _error_category_animation_audio_content, "animation_audio_content", { 0.7f, 0.7f, 0.5f }, "animation_audio_content_debug" REPORT_FILE_EXTENSION },
	{ _error_category_environment_materials, "environment_materials", { 0.0f, 0.0f, 0.6f }, "environment_materials_debug" REPORT_FILE_EXTENSION },
	{ _error_category_object_materials, "object_materials", { 0.4f, 0.1f, 0.4f }, "object_materials_debug" REPORT_FILE_EXTENSION },
	{ _error_category_design, "design", { 1.0f, 0.63f, 0.48f }, "design_debug" REPORT_FILE_EXTENSION },
	{ _error_category_localization, "localization", { 0.0f, 0.0f, 0.0f }, "localization_debug" REPORT_FILE_EXTENSION }
};

c_file_output_buffer::c_file_output_buffer()
{
	m_file = NULL;
	m_buffer_length = 0;
}

c_file_output_buffer::~c_file_output_buffer()
{
	flush();
}

void c_file_output_buffer::initialize_from_reference(s_file_reference *reference)
{
	match_assert(THIS_FILE, 248, reference);

	flush();
	m_file = reference;
	m_buffer_length = 0;
}

void c_file_output_buffer::release_reference()
{
	if (m_file)
	{
		flush();
		m_file = NULL;
		m_buffer_length = 0;
	}
}

void c_file_output_buffer::write(long buffer_size, void const *buffer)
{
	match_assert(THIS_FILE, 273, m_file);

	if (m_file)
	{
		if (m_buffer_length + buffer_size > sizeof(m_buffer))
		{
			flush();
		}

		if (m_buffer_length + buffer_size <= sizeof(m_buffer))
		{
			csmemcpy(&m_buffer[m_buffer_length], buffer, buffer_size);
			m_buffer_length += buffer_size;
		}
		else
		{
			match_assert(THIS_FILE, 289, m_buffer_length==0);

			file_write(m_file, buffer_size, buffer);
		}
	}
}

void c_file_output_buffer::flush()
{
	if (m_buffer_length > 0)
	{
		match_assert(THIS_FILE, 302, m_file);

		if (m_file)
		{
			file_write(m_file, m_buffer_length, m_buffer);
		}

		m_buffer_length = 0;
	}
}

void error_specificy_subfolder(char const *subfolder)
{
	if (!subfolder)
	{
		error_globals.subfolder[0] = '\0';
	}
	else
	{
		csstrnzcpy(error_globals.subfolder, subfolder, sizeof(error_globals.subfolder));
	}
}

void errors_dispose(void)
{
	flush_error_file_cache();
	stack_walk_dispose();

	error_globals.initialized = false;

	mutex_dispose(error_globals.mutex);
	error_globals.mutex = k_invalid_mutex_handle;
}

void errors_flush(void)
{
	flush_error_file_cache();
}

bool errors_add_fatal_error_callback(void (*proc)(void))
{
	bool success = false;

	match_assert(THIS_FILE, 619, error_globals.callback_count >= 0);

	if (error_globals.callback_count < k_number_of_fatal_error_callbacks)
	{
		error_globals.callbacks[error_globals.callback_count] = proc;
		error_globals.callback_count++;
		success = true;
	}
	else
	{
		match_vwarn(THIS_FILE, 630, false, NULL);
	}

	return success;
}

void call_fatal_error_callbacks(void)
{
	for (long callback_index = 0; callback_index < error_globals.callback_count; callback_index++)
	{
		if (error_globals.callbacks[callback_index])
		{
			error_globals.callbacks[callback_index]();
		}
	}
}

void error(e_error_priority priority, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(_error_category_generic, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_category category, e_error_priority priority, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(category, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_priority priority, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(_error_category_generic, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_category category, e_error_priority priority, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(category, priority, format, arglist);
	va_end(arglist);
}

real_rgb_color error_color(e_error_category category)
{
	match_assert(THIS_FILE, 718, category < NUMBEROF(k_category_constants));

	return k_category_constants[category].color;
}

void error_enable_display(e_error_category category, bool enable)
{
	match_assert(THIS_FILE, 728, (category >= 0) && (category < k_error_category_count));

	error_globals.display_disabled[category] = !enable;
}

void error_enable_output_to_generic_file(e_error_category category, bool enable)
{
	match_assert(THIS_FILE, 741, category>=0 && category<k_error_category_count);

	error_globals.output_to_generic_file_disabled[category] = !enable;
}

e_error_category error_category_from_string(char const *name)
{
	e_error_category result = k_error_category_count;

	for (e_error_category category = _error_category_generic; category < k_error_category_count; category = (e_error_category)(category + 1))
	{
		if (csstricmp(name, k_category_constants[category].name) == 0)
		{
			result = category;
			break;
		}
	}

	return result;
}

void error_enable_display_by_string(char const *name, bool enable)
{
	e_error_category category = error_category_from_string(name);

	if (category >= 0 && category < k_error_category_count)
	{
		error_enable_display(category, enable);
	}
	else
	{
		console_warning("category %s was unknown", name);
	}
}

void error_va(e_error_category category, e_error_priority priority, wchar_t const *format, va_list arguments)
{
	wchar_t w_buffer[k_maximum_error_message_length + 3];
	char utf8_buffer[k_maximum_error_message_length + 3];

	cvsnzprintf(w_buffer, k_maximum_error_message_length, format, arguments);
	wchar_string_to_utf8_string(w_buffer, (utf8 *)utf8_buffer, sizeof(utf8_buffer));
	error(category, priority, "%s", utf8_buffer);
}

void errors_output_to_debug_file(bool output_to_debug_file)
{
	error_globals.output_to_debug_file = output_to_debug_file;
}

void errors_overflow_suppression_enable(bool overflow_suppression)
{
	error_globals.overflow_suppression = overflow_suppression;
}

char const *error_get(void)
{
	return error_globals.message_buffer;
}

/* the name is ours */
wchar_t const *error_get_wide(void)
{
	utf8_string_to_wchar_string((utf8 const *)error_globals.message_buffer, error_globals.wide_message_buffer, NUMBEROF(error_globals.wide_message_buffer));

	return error_globals.wide_message_buffer;
}

static void reset_error_state(void)
{
	error_globals.message_buffer_size = 0;
	error_globals.message_buffer[0] = '\0';
}

void errors_clear(void)
{
	flush_error_file_cache();
	reset_error_state();
}

void errors_idle(void)
{
	if (error_globals.cache_file_output)
	{
		unsigned long current_time = system_milliseconds();

		if (current_time - g_error_file_cache.last_flush_time >= k_maximum_error_file_cache_write_timeout)
		{
			flush_error_file_cache();
		}
	}
}

void write_to_error_file(e_error_category category, e_error_priority priority, char const *string, bool date)
{
	bool flush = priority > NONE;

	char const *date_string = NULL;
	char date_buffer[256];

	match_assert(THIS_FILE, 1246, _error_category_internal_full != category);
	match_assert(THIS_FILE, 1247, _error_category_internal_subfolder != category);

	if (date)
	{
		system_get_date_and_time(date_buffer, sizeof(date_buffer), false);
		date_string = date_buffer;
		write_to_error_file_cache(category, string, date_buffer, flush);
	}
	else
	{
		write_to_error_file_cache(category, string, "", flush);
	}
}

void errors_allow_streaming(void)
{
	error_globals.streaming_restricted = false;
}

void write_raw_to_error_file(c_file_output_buffer *file_buffer, e_error_category category, char const *string, char const *date, bool flush)
{
	if (error_globals.output_to_debug_file)
	{
		char const *output_string = NULL;
		char buffer[1024];

		if (date)
		{
			csstrnzcpy(buffer, date, sizeof(buffer));
			csstrnzcat(buffer, "  ", sizeof(buffer));
			csstrnzcat(buffer, string, sizeof(buffer));
			output_string = buffer;
		}
		else
		{
			output_string = string;
		}

		match_assert(THIS_FILE, 1090, output_string);

		if (file_buffer)
		{
			file_buffer->write(strlen_debug(output_string), output_string);
		}
		else
		{
			s_file_reference *file = acquire_report_file_reference(category);

			file_write(file, strlen_debug(output_string), output_string);
			release_report_file_reference(category, flush);
		}
	}
}

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

char const *k_report_directory = "reports\\";
char const *k_debug_output_filename = "debug.txt";
char const *k_full_debug_output_filename = "debug_full.txt";

// The two directory buffers and the method names are inferred from the path helpers.
class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

extern "C" int memcmp(void const *, void const *, size_t);

template<long k_maximum_count>
char const *c_static_string<k_maximum_count>::print(char const *format, ...)
{
	match_assert(STATIC_ARRAYS_H, 845, format);

	va_list arglist;
	va_start(arglist, format);
	cvsnzprintf(m_string, k_maximum_count, k_maximum_count, format, arglist);
	va_end(arglist);

	return m_string;
}

template char const *c_static_string<256>::print(char const *format, ...);

static __forceinline void append_path_separator(char *path)
{
	if (*path)
	{
		size_t suffix_length = csstrnlen("\\", 256);
		long length = (long)csstrnlen(path, 255);
		if (memcmp("\\", path + length - suffix_length, suffix_length))
		{
			csstrnzcat(path, "\\", 256);
		}
	}
}

char const *build_report_path(c_static_string<256> &path, char const *name, bool report_directory)
{
	char *buffer = (char *)path.get_string();
	if (report_directory || error_globals.subfolder[0])
	{
		c_report_directory directory;
		path.print("%s", directory.get_path(k_report_directory));
	}
	else
	{
		c_report_directory directory;
		path.print("%s", directory.get_path());
	}

	if (error_globals.subfolder[0])
	{
		csstrnzcat(buffer, error_globals.subfolder, 256);
		csstrnzcat(buffer, "\\", 256);
	}
	else
	{
		append_path_separator(buffer);
	}

	csstrnzcat(buffer, name, 256);
	return buffer;
}

static __forceinline s_file_reference *create_report_file_reference_from_path_impl(s_file_reference *reference, char const *path)
{
	s_file_reference *result = file_reference_create_from_path(reference, path, false);
	match_assert(THIS_FILE, 364, result != NULL);

	if (result)
	{
		file_create_parent_directories_if_not_present(result);
	}
	return result;
}

s_file_reference *create_report_file_reference(s_file_reference *reference, char const *name)
{
	c_static_string<256> path;
	char *buffer = (char *)path.get_string();
	c_report_directory directory;
	path.print("%s", directory.get_path(k_report_directory));
	append_path_separator(buffer);

	if (error_globals.subfolder[0])
	{
		csstrnzcat(buffer, error_globals.subfolder, 256);
		csstrnzcat(buffer, "\\", 256);
	}

	csstrnzcat(buffer, name, 256);
	return create_report_file_reference_from_path_impl(reference, buffer);
}

s_file_reference *acquire_report_file_reference(e_error_category category)
{
	s_file_reference *file = &g_error_report_globals.files[category];
	unsigned long error_code;
	bool trim_file = !g_error_report_globals.file_opened_at_least_once[category];

	if (!g_error_report_globals.file_open[category])
	{
		if (category == _error_category_generic)
		{
			c_report_directory directory;
			file_reference_create_from_path(file, directory.get_path(k_debug_output_filename), false);
		}
		else if (category == _error_category_internal_full)
		{
			c_static_string<256> path;
			build_report_path(path, k_full_debug_output_filename, true);
			create_report_file_reference_from_path_impl(file, path.get_string());
		}
		else
		{
			create_report_file_reference(file, k_category_constants[category].path);
		}

		if (!file_exists(file))
		{
			file_create_parent_directories_if_not_present(file);
		}

		if (category != _error_category_internal_full && trim_file)
		{
			file_create(file);
		}
		else if (!file_exists(file))
		{
			file_create(file);
		}

		if (trim_file)
		{
			file_trim(file, k_maximum_error_report_size);
		}

		if (file_open(file, FLAG(_permission_write_bit) | FLAG(_permission_write_append_bit) | FLAG(_permission_write_allow_read_bit), &error_code))
		{
			g_error_report_globals.file_open[category] = true;
			g_error_report_globals.file_opened_at_least_once[category] = true;
		}
	}

	return file;
}

void release_report_file_reference(e_error_category category, bool close_reference)
{
	if ((close_reference || error_globals.streaming_restricted) && g_error_report_globals.file_open[category])
	{
		s_file_reference *file = &g_error_report_globals.files[category];

		file_close(file);
		g_error_report_globals.file_open[category] = false;
	}
}

long upload_error_file_start(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;

	if (maximum_file_count > 0)
	{
		c_static_string<256> path;
		s_file_reference *file = &out_file_list[file_count++];
		build_report_path(path, k_full_debug_output_filename, true);
		create_report_file_reference_from_path_impl(file, path.get_string());
	}

	for (e_error_category category = _error_category_animation; category < k_error_category_count; category = (e_error_category)(category + 1))
	{
		if (file_count >= maximum_file_count)
		{
			break;
		}

		create_report_file_reference(&out_file_list[file_count++], k_category_constants[category].path);
	}

	return file_count;
}

void upload_error_file_complete(void)
{
}

static void error_files_close(void)
{
	flush_error_file_cache();
	write_to_error_file_cache_internal(NULL, _error_category_generic, "", "", true);

	write_to_error_file_cache_internal(NULL, _error_category_internal_full, "", "", true);

	for (e_error_category category = _error_category_animation; category < k_error_category_count; category = (e_error_category)(category + 1))
	{
		write_to_error_file_cache_internal(NULL, category, "", "", true);

	}
}

void errors_close_and_restrict_streaming(void)
{
	error_files_close();
	error_globals.streaming_restricted = true;
}

void write_to_error_file_cache(e_error_category category, char const *string, char const *date, bool flush)
{
	match_assert(THIS_FILE, 1268, string);

	long string_size = strlen_debug(string) + 1;
	long date_size = date ? strlen_debug(date) + 1 : 0;

	match_vassert(THIS_FILE, 1275, g_error_file_cache.entry_string_cache_size < LONG_MAX - string_size && g_error_file_cache.entry_string_cache_size + string_size < LONG_MAX - date_size, "arithmetic overflow error");

	if (flush ||
		!error_globals.cache_file_output ||
		g_error_file_cache.entry_stack.full() ||
		g_error_file_cache.entry_string_cache_size + string_size + date_size > sizeof(g_error_file_cache.entry_string_cache))
	{
		flush_error_file_cache();
	}

	match_assert(THIS_FILE, 1285, !g_error_file_cache.entry_stack.full());

	if (!flush &&
		error_globals.cache_file_output &&
		g_error_file_cache.entry_string_cache_size + string_size + date_size <= sizeof(g_error_file_cache.entry_string_cache))
	{
		long string_offset = g_error_file_cache.entry_string_cache_size;
		s_error_file_cache_entry *cache_entry;
		char *string_buffer;

		g_error_file_cache.entry_stack.push();
		cache_entry = g_error_file_cache.entry_stack.get_top();
		cache_entry->category = category;
		g_error_file_cache.cached_categories.set(category, true);

		string_buffer = &g_error_file_cache.entry_string_cache[string_offset];
		csstrnzcpy(string_buffer, string, string_size);
		cache_entry->string = string_buffer;
		string_offset += string_size;

		if (date_size > 0)
		{
			char *date_buffer = &g_error_file_cache.entry_string_cache[string_offset];

			csstrnzcpy(date_buffer, date, date_size);
			cache_entry->date = date_buffer;
			string_offset += date_size;
		}

		g_error_file_cache.entry_string_cache_size += string_size + date_size;
		g_error_file_cache.last_flush_time = system_milliseconds();
	}
	else
	{
		match_assert(THIS_FILE, 1318, g_error_file_cache.entry_stack.empty());

		write_error_file_cache_entry(NULL, category, string, date, flush);
	}
}

void write_error_file_cache_entry(s_error_report_output_buffers *output_buffers, e_error_category category, char const *string, char const *date, bool flush)
{
	if (category == _error_category_generic || !error_globals.output_to_generic_file_disabled[category])
	{
		write_to_error_file_cache_internal(output_buffers, _error_category_generic, string, date, flush);
		write_to_error_file_cache_internal(output_buffers, _error_category_internal_full, string, date, flush);
	}

	if (category != _error_category_generic)
	{
		write_to_error_file_cache_internal(output_buffers, category, string, date, flush);
	}
	else if (error_globals.subfolder[0])
	{
		write_to_error_file_cache_internal(output_buffers, _error_category_internal_subfolder, string, date, flush);
	}
}

void write_to_error_file_cache_internal(s_error_report_output_buffers *output_buffers, e_error_category category, char const *string, char const *date, bool flush)
{
	c_mutex_lock mutex_lock(error_globals.mutex);
	c_file_output_buffer *file_buffer = output_buffers ? &output_buffers->buffers[category] : NULL;
	bool needs_header = !g_error_report_globals.first_line_written[category];

	if (needs_header)
	{
		g_error_report_globals.first_line_written[category] = true;

		write_raw_to_error_file(file_buffer, category, "\r\n\r\n", NULL, flush);
		write_raw_to_error_file(file_buffer, category, "============================================================================================\r\n", NULL, flush);
		write_raw_to_error_file(file_buffer, category, shell_get_version(), date, flush);
		write_raw_to_error_file(file_buffer, category, "\r\n", NULL, flush);
		write_raw_to_error_file(file_buffer, category, "============================================================================================\r\n", NULL, flush);
		write_raw_to_error_file(file_buffer, category, "\r\n\r\n", NULL, flush);

	}

	write_raw_to_error_file(file_buffer, category, string, date, flush);
}

void __cdecl flush_error_file_cache(void)
{
	c_mutex_lock mutex_lock(error_globals.mutex);
	unsigned long category_flags = 0;

	for (long category = 0; category < k_error_category_count; category++)
	{
		if ((g_error_file_cache.cached_categories.test((e_error_category)category) ||
			IN_RANGE(category, _error_category_generic, _error_category_internal_subfolder)) &&
			(category != _error_category_internal_subfolder || error_globals.subfolder[0]))
		{
			g_error_report_buffers.buffers[category].initialize_from_reference(acquire_report_file_reference((e_error_category)category));
			category_flags |= FLAG(category);
		}
	}

	for (long entry_index = 0, cache_entry_count = g_error_file_cache.entry_stack.count(); entry_index < cache_entry_count; entry_index++)
	{
		s_error_file_cache_entry *entry = g_error_file_cache.entry_stack.get(entry_index);

		write_error_file_cache_entry(&g_error_report_buffers, entry->category, entry->string, entry->date, false);
	}

	for (long category = 0; category < k_error_category_count; category++)
	{
		if (category_flags & FLAG(category))
		{
			g_error_report_buffers.buffers[category].release_reference();
			release_report_file_reference((e_error_category)category, !error_globals.cache_file_output);
		}
	}

	g_error_file_cache.last_flush_time = system_milliseconds();
	g_error_file_cache.entry_stack.clear();
	g_error_file_cache.entry_string_cache_size = 0;
	g_error_file_cache.cached_categories.clear();
}

s_file_reference *create_report_file_reference_from_path(s_file_reference *reference, char const *path)
{
	return create_report_file_reference_from_path_impl(reference, path);
}

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

e_shell_application_type shell_application_type(void);
void stack_walk_initialize(void);

struct tm
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};

extern "C" __declspec(dllimport) __int64 _time64(__int64 *);
extern "C" __declspec(dllimport) tm *_localtime64(__int64 const *);
extern "C" __declspec(dllimport) size_t strftime(char *, size_t, char const *, tm const *);
extern "C" int sprintf_s(char *, size_t, char const *, ...);
extern "C" char *strchr(char const *, int);

static char g_error_category_paths[k_error_category_count][260];

void errors_initialize(void)
{
	error_globals.output_to_debug_file = true;
	error_globals.streaming_restricted = false;
	error_globals.cache_file_output = false;
	error_globals.overflow_suppression = shell_application_type() != _shell_application_tool;
	error_globals.display_to_standard_error = shell_application_type() == _shell_application_tool;

	for (e_error_category category = _error_category_generic; category < k_error_category_count; category = (e_error_category)(category + 1))
	{
		match_assert(THIS_FILE, 563, k_category_constants[category].category == category);
		match_assert(THIS_FILE, 564, k_category_constants[category].name != NULL);
		match_assert(THIS_FILE, 565, k_category_constants[category].path != NULL);

		if (strchr(k_category_constants[category].path, '%'))
		{
			__int64 now = _time64(NULL);
			tm local_time = *_localtime64(&now);
			char timestamp[80];
			strftime(timestamp, sizeof(timestamp), "%m-%d-%H-%M", &local_time);
			sprintf_s(g_error_category_paths[category], sizeof(g_error_category_paths[category]), k_category_constants[category].path, timestamp);
			k_category_constants[category].path = g_error_category_paths[category];
		}
	}

	g_error_file_cache.last_flush_time = system_milliseconds();
	error_globals.mutex = mutex_create();
	match_vwarn(THIS_FILE, 581, mutex_valid(error_globals.mutex), "### WARNING: failed to create error system mutex...");

	reset_error_state();
	stack_walk_initialize();
	error_globals.initialized = true;
}

enum e_network_event_level
{
	_network_event_level_verbose = 0,
	_network_event_level_status,
	_network_event_level_message,
	_network_event_level_warning,
	_network_event_level_error,
	_network_event_level_critical,
	k_network_event_level_count,
	_network_event_level_none = NONE
};

class c_network_event
{
public:
	c_network_event(void);
	bool query(e_network_event_level event_level);
	void generate(char *format, ...);

private:
	e_network_event_level m_event_level;
	bool m_category_initialized;
	long m_event_category_index;
};

extern real_argb_color const *global_real_argb_white;
extern real_rgb_color const *global_real_rgb_red;
void terminal_printf(real_argb_color const *color, char const *format, ...);
void status_printf(char const *format, ...);
void memmove_guarded(void *destination, void const *source, size_t size, void *buffer, size_t buffer_size);
extern "C" __declspec(dllimport) void __stdcall OutputDebugStringA(char const *);
extern "C" __declspec(dllimport) void __stdcall DebugBreak(void);
struct _iobuf;
extern "C" __declspec(dllimport) _iobuf *__acrt_iob_func(unsigned);
extern "C" int fprintf(_iobuf *, char const *, ...);

static bool error_category_displayed(e_error_category category)
{
	match_assert(THIS_FILE, 710, (category >= 0) && (category < k_error_category_count));

	return !error_globals.display_disabled[category];
}

void error_va(e_error_category category, e_error_priority priority, char const *format, va_list arguments)
{
	if (error_globals.initialized)
	{
		if (!error_globals.recursion_lock)
		{
			c_mutex_lock mutex_lock(error_globals.mutex);

			error_globals.recursion_lock = true;

			match_assert(THIS_FILE, 829, category>=0 && category<k_error_category_count);
			match_assert(THIS_FILE, 830, priority>=0 && priority<k_error_priority_count);
			match_assert(THIS_FILE, 831, format);

			if (priority < _error_log)
			{
				if (!error_category_displayed(category))
				{
					priority = MIN(priority, _error_delayed);
				}

				if (error_globals.overflow_suppression)
				{
					static long last_reset_time[k_error_category_count];
					static long last_error_time[k_error_category_count];
					static long error_count[k_error_category_count];
					long current_time = system_milliseconds();

					if (error_count[category] == 0)
					{
						last_error_time[category] = current_time;
					}

					error_count[category]++;

					if (error_count[category] < k_maximum_errors_per_interval &&
						current_time > last_error_time[category] + k_error_interval_milliseconds)
					{
						long interval_count = (current_time - last_error_time[category]) / k_error_interval_milliseconds;

						error_count[category] = FLOOR(error_count[category] - interval_count, 0);
						/* adds a number of errors to a time: the length of the interval was meant */
						last_error_time[category] += interval_count * k_maximum_errors_per_interval;
					}

					if (current_time > last_reset_time[category] + k_error_reset_milliseconds)
					{
						error_count[category] = 0;
						last_reset_time[category] = current_time;
					}

					if (error_count[category] == k_maximum_errors_per_interval)
					{
						terminal_printf(global_real_argb_white, "too many errors, only printing to debug.txt");
					}

					if (error_count[category] >= k_maximum_errors_per_interval)
					{
						status_printf("suppressing errors");
						priority = MIN(priority, _error_delayed);
					}
				}
			}

			{
				char buffer[k_maximum_error_message_length + 3];

				cvsnzprintf(buffer, k_maximum_error_message_length, format, arguments);

				if (priority > _error_delayed)
				{

					static c_network_event event;
					if (event.query(_network_event_level_message))
					{
						event.generate("error: %s", buffer);
					}
				}

				display_debug_string(buffer);
				csstrnzcat(buffer, "\r\n", sizeof(buffer));

				if (priority > _error_delayed)
				{
					if (error_globals.display_to_standard_error)
					{
						fprintf(__acrt_iob_func(2), "%s", buffer);
					}
					else
					{
						real_argb_color color = *global_real_argb_white;

						if (priority >= _error_log)
						{
							color.rgb = *global_real_rgb_red;
						}
						else
						{
							color.rgb = error_color(category);
						}

						terminal_printf(&color, "%s", buffer);
					}
				}

				write_to_error_file(category, priority, buffer, true);

				if (priority >= _error_silent)
				{
					long new_size = strlen_debug(buffer);

					if (error_globals.message_buffer_size + new_size >= k_error_message_buffer_maximum_size)
					{
						char const *prefix = "[...too many errors to print...]\r\n";
						long prefix_size = strlen_debug(prefix);
						long copy_offset;
						long copy_size;
						char *search_from = error_globals.message_buffer + PIN(prefix_size + new_size + k_error_message_buffer_maximum_size / 2, 0, error_globals.message_buffer_size - 1);
						char *copy_begin = strchr(search_from, '\n');

						if (copy_begin == NULL)
						{
							copy_offset = error_globals.message_buffer_size;
						}
						else
						{
							copy_offset = copy_begin - error_globals.message_buffer + 1;
						}

						copy_size = error_globals.message_buffer_size - copy_offset;

						match_assert(THIS_FILE, 967, prefix_size + copy_size + new_size < k_error_message_buffer_maximum_size);

						csmemcpy(error_globals.message_buffer, prefix, prefix_size);

						if (copy_size > 0)
						{
							memmove_guarded(error_globals.message_buffer + prefix_size, copy_begin, copy_size, error_globals.message_buffer, sizeof(error_globals.message_buffer));
						}

						error_globals.message_buffer[prefix_size + copy_size] = '\0';
						error_globals.message_buffer_size = (short)(prefix_size + copy_size);
					}

					if (error_globals.message_buffer_size + new_size < k_error_message_buffer_maximum_size)
					{
						csstrnzcpy(error_globals.message_buffer + error_globals.message_buffer_size, buffer, k_error_message_buffer_maximum_size - error_globals.message_buffer_size);
						error_globals.message_buffer_size += new_size;
					}
				}
			}

			error_globals.recursion_lock = false;
		}
	}
	else if (is_debugger_present())
	{
		OutputDebugStringA("some kind of error is occurring at initialization time");
		DebugBreak();
	}
}
