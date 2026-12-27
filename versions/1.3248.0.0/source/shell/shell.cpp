#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/threads.h"
#include "shell/shell_pc.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "shell/halo_guid.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell.cpp"
#define BUILD_TARGET "halo2_pc_cache_"
#define BUILD_STRING "untracked version"
#define BUILD_NUMBER NONE
#define BUILD_CONFIGURATION "debug"
#define BUILD_PLATFORM "pc"
#define BUILD_DATE "Jul 12 2023"
#define BUILD_TIME "20:06:28"

enum e_shell_tool_type
{
	_shell_tool_invalid = 0,
	_shell_tool_interactive,
	_shell_tool_command_line,
	k_shell_tool_count
};

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

enum e_shell_command_line_flag
{
	_shell_command_line_flag_windowed = 0,
	_shell_command_line_flag_no_sound = 2,
	_shell_command_line_flag_no_vsync = 5,
	_shell_command_line_flag_monitor = 22,
	_shell_command_line_flag_seconds_before_sign_change = 26,
	_shell_command_line_flag_debug_shaders = 28,
	_shell_command_line_flag_screen_width = 29,
	_shell_command_line_flag_screen_height = 30,
	k_number_of_shell_command_line_flags
};

enum
{
	k_maximum_command_line_length = 32768,
	k_maximum_command_line_arguments = 1024,
	k_maximum_monitor_index = 9
};

// The parser state names are inferred.
enum e_command_line_state
{
	_command_line_state_white_space = 0,
	_command_line_state_argument,
	_command_line_state_quote_opened,
	_command_line_state_quote_closed,
	_command_line_state_quoted_argument,
	_command_line_state_finished
};

struct s_compatible_build
{
	long build_number;
	char const *build_string;
};

struct s_game_state_host;
extern s_game_state_host *g_game_state_host;

void cseries_initialize(void);
void cseries_dispose(void);
void errors_initialize(void);
void errors_dispose(void);
void real_math_initialize(void);
void real_math_dispose(void);
void main_time_reset(void);
void global_preferences_initialize(void);
void global_preferences_dispose(void);
void font_initialize(void);
void font_dispose(void);
void game_state_initialize(void);
void game_state_dispose(void);
void network_configuration_initialize(void);
bool input_initialize(void);
void input_dispose(void);
void sound_disable(void);
void sound_initialize(void);
void sound_dispose(void);
bool rasterizer_initialize(void);
void rasterizer_dispose(void);
bool tag_files_open(void);
void tag_files_close(void);
bool shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(bool paused);

// Both of these hooks are empty in this build. Names inferred from call order.
void shell_initialize_before_cseries(void);
void shell_dispose_before_cseries(void);

static s_compatible_build const k_compatible_builds[] =
{
	{ 11012, "11012.07.03.16.1501.main" },
	{ BUILD_NUMBER, BUILD_STRING }
};

static bool shell_application_paused = false;
static long shell_command_line_flags[k_number_of_shell_command_line_flags];

static byte shell_unknown_data[32];

extern bool g_shell_game_start_requested;
extern bool g_shell_console_input_suppressed;

void shell_dispose(void)
{
	game_state_dispose();
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
	real_math_dispose();
	tag_files_close();
	errors_dispose();
	font_dispose();
	global_preferences_dispose();
	async_dispose();
	shell_platform_dispose();
	runtime_state_shell_dispose();
	shell_dispose_before_cseries();
	cseries_dispose();
}

bool shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(bool paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);

		if (!paused)
		{
			main_time_reset();
		}
	}
}

e_shell_application_type shell_application_type(void)
{
	return _shell_application_game;
}

e_shell_tool_type shell_tool_type(void)
{
	return _shell_tool_invalid;
}

char const *shell_get_version(void)
{
	return BUILD_TARGET "  " BUILD_CONFIGURATION " " BUILD_PLATFORM " " BUILD_STRING "  " BUILD_DATE " " BUILD_TIME;
}

char const *shell_get_target(void)
{
	return BUILD_TARGET;
}

bool shell_build_number_is_compatible(long build_number)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (build_number == k_compatible_builds[build_index].build_number)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool shell_build_string_is_compatible(char const *build_string)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (strcmp_debug(build_string, k_compatible_builds[build_index].build_string) == 0)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool is_dedicated_server(void)
{
	return false;
}

bool shell_command_line_flag_is_set(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 915, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag] != 0;
}

long shell_command_line_flag_get(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 921, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag];
}

// Its purpose is unknown. The name and size follow Vista.
void *shell_get_unknown_data(void)
{
	return shell_unknown_data;
}

// The names of these host, console and game start queries are inferred from callers.
bool shell_console_input_suppressed(void)
{
	return g_shell_console_input_suppressed;
}

bool shell_game_start_requested(void)
{
	return g_shell_game_start_requested;
}

void shell_clear_game_start_request(void)
{
	g_shell_game_start_requested = false;
}

void *shell_get_game_engine(void)
{
	return g_game_state_host;
}

bool shell_has_external_host(void)
{
	return g_game_state_host != NULL;
}

bool debug_assert_if_has_external_host(void)
{
	if (shell_has_external_host())
	{
		match_vassert(THIS_FILE, 948, false, "debug_assert_if_has_external_host");
		return true;
	}
	return false;
}

static void parse_command_line(wchar_t *command_line, wchar_t **arguments, long maximum_argument_count, long *argument_count)
{
	wchar_t *source = command_line;
	wchar_t *destination = NULL;
	long count = 0;
	long state = _command_line_state_white_space;

	while (state != _command_line_state_finished)
	{
		switch (state)
		{
		case _command_line_state_white_space:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_opened;
				break;
			default:
				state = _command_line_state_argument;
				break;
			}

			if (state == _command_line_state_quote_opened || state == _command_line_state_argument)
			{
				count++;

				if (count < maximum_argument_count)
				{
					arguments[count - 1] = source;
				}
				else
				{
					state = _command_line_state_finished;
				}
			}
			break;
		case _command_line_state_argument:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				*source = '\0';
				source++;
				state = _command_line_state_white_space;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_opened:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case '"':
				destination = source;
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_closed:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				*destination = '\0';
				state = _command_line_state_white_space;
				break;
			case '"':
				source++;
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			default:
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			}
			break;
		case _command_line_state_quoted_argument:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				*destination = *source;
				destination++;
				source++;
				break;
			}
			break;
		}
	}

	*argument_count = count;
}

extern "C"
{
	__declspec(dllimport) wchar_t *GetCommandLineW(void);
	__declspec(dllimport) int wcsncpy_s(wchar_t *, size_t, wchar_t const *, size_t);
	__declspec(dllimport) int _wcsicmp(wchar_t const *, wchar_t const *);
	__declspec(dllimport) int _wcsnicmp(wchar_t const *, wchar_t const *, size_t);
	__declspec(dllimport) int _wtoi(wchar_t const *);
}

// The caller at 0x1800c7ab0 reserves 0x50 bytes for the host display settings.
// Only width and height are read here.
struct s_shell_resolution
{
	long width;
	long height;
	byte unknown08[0x48];
};

struct s_shell_display;
struct s_shell_display_vtable
{
	void *unknown;
	unsigned long (*add_ref)(s_shell_display *);
	void *unused[10];
	void (*get_resolution)(s_shell_display *, s_shell_resolution *);
};

struct s_shell_display
{
	s_shell_display_vtable *vtable;
};

extern s_shell_display *g_shell_display;
extern bool g_shell_use_host_resolution;
void rasterizer_dispose_for_resolution_change(void);
void rasterizer_set_display_resolution(long width, long height);
bool rasterizer_initialize_for_resolution_change(void);
// The routine visits each of 12 fonts with the string L"0123456789".
void font_preload_digits(void);

void shell_apply_display_resolution(void)
{
	s_shell_resolution resolution;
	g_shell_display->vtable->get_resolution(g_shell_display, &resolution);
	rasterizer_set_display_resolution(resolution.width, resolution.height);
}

void shell_refresh_display_resolution(void)
{
	if (g_shell_use_host_resolution && g_shell_display)
	{
		rasterizer_dispose_for_resolution_change();
		shell_apply_display_resolution();
		rasterizer_initialize_for_resolution_change();
	}
}

bool shell_initialize(void)
{
	bool success = false;
	shell_initialize_before_cseries();
	cseries_initialize();
	runtime_state_shell_initialize();
	system_debug_memory_internal("after cseries_initialize()", THIS_FILE, 268);

	for (long flag_index = 0; flag_index < k_number_of_shell_command_line_flags; flag_index++)
	{
		shell_command_line_flags[flag_index] = 0;
	}


	if (!shell_has_external_host())
	{
		shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
	}

	wchar_t *system_command_line = GetCommandLineW();

	if (system_command_line)
	{
		wchar_t command_line[k_maximum_command_line_length];

		wcsncpy_s(command_line, NUMBEROF(command_line), system_command_line, (size_t)-1);

		wchar_t *args[k_maximum_command_line_arguments] = { NULL };
		long argc;

		parse_command_line(command_line, args, NUMBEROF(args), &argc);

		for (long argument_index = 0; argument_index < argc; argument_index++)
		{
			if (_wcsicmp(args[argument_index], L"-windowed") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-novsync") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_no_vsync] = 1;
			}
			else if (_wcsnicmp(args[argument_index], L"-monitor:", 9) == 0)
			{
				long monitor_index = _wtoi(args[argument_index] + 9);

				monitor_index = monitor_index < 0 ? 0 : MIN(monitor_index, k_maximum_monitor_index);
				shell_command_line_flags[_shell_command_line_flag_monitor] = monitor_index;
			}
			else if (_wcsnicmp(args[argument_index], L"-sy:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_height] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsnicmp(args[argument_index], L"-sx:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_width] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsicmp(args[argument_index], L"-nosound") == 0)
			{
				sound_disable();
				shell_command_line_flags[_shell_command_line_flag_no_sound] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-debugshaders") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_debug_shaders] = 1;
			}
		}
	}

	if (shell_platform_initialize())
	{
		system_debug_memory_internal("after shell_platform_initialize()", THIS_FILE, 470);
		errors_initialize();
		system_debug_memory_internal("after errors_initialize()", THIS_FILE, 474);
		if (shell_command_line_flag_is_set(_shell_command_line_flag_seconds_before_sign_change))
		{
			system_milliseconds_start_before_sign_change(shell_command_line_flag_get(_shell_command_line_flag_seconds_before_sign_change) * 1000);
		}

		real_math_initialize();
		system_debug_memory_internal("after real_math_initialize()", THIS_FILE, 484);
		async_initialize();
		system_debug_memory_internal("after async_initialize()", THIS_FILE, 486);
		global_preferences_initialize();
		system_debug_memory_internal("after global_preferences_initialize()", THIS_FILE, 488);
		font_initialize();
		system_debug_memory_internal("after font_initialize()", THIS_FILE, 491);
		system_debug_memory_internal("after tag_files_open()", THIS_FILE, 498);
		system_debug_memory_internal("after animation_cache_new()", THIS_FILE, 505);
		game_state_initialize();
		system_debug_memory_internal("after game_state_initialize()", THIS_FILE, 507);
		network_configuration_initialize();
		system_debug_memory_internal("after network_configuration_initialize()", THIS_FILE, 514);

		bool rasterizer_ready = rasterizer_initialize();
		if (rasterizer_ready)
		{
			shell_refresh_display_resolution();
		}
		font_preload_digits();

		if (rasterizer_ready && tag_files_open())
		{
			system_debug_memory_internal("after rasterizer_initialize()", THIS_FILE, 534);
			input_initialize();
			system_debug_memory_internal("after input_initialize()", THIS_FILE, 537);
			sound_initialize();
			system_debug_memory_internal("after sound_initialize()", THIS_FILE, 539);
			shell_platform_verify();
			success = true;
		}
	}
	return success;
}

// Partial view of the shell's external host. Callback names are inferred from
// the call sites. The original engine reports completion from its game thread.
struct s_shell_host
{
	virtual void begin_frame();
	virtual void end_frame(void *, void *);
	virtual void unknown02();
	virtual void notify(long);
	virtual void complete(long, void *);
	virtual void unknown05();
	virtual void unknown06();
	virtual void unknown07();
	virtual void unknown08();
	virtual void unknown09();
	virtual void unknown10();
	virtual void set_game_variant(void *variant);
	virtual void set_map_variant(void *variant);
	virtual void unknown13();
	virtual void unknown14();
	virtual void save_training_data(long index, void const *data);
	virtual bool get_map(s_halo_guid *map, short *insertion_point, wchar_t const **value, long *index);
	virtual void unknown17();
	virtual void unknown18();
	virtual void unknown19();
	virtual void unknown20();
	virtual void unknown21();
	virtual void unknown22();
	virtual void launch_progress(long state, float progress);
	virtual void unknown24();
	virtual void unknown25();
	virtual void unknown26();
	virtual void unknown27();
	virtual void unknown28();
	virtual void unknown29();
	virtual void unknown30();
	virtual void unknown31();
	virtual void unknown32();
	virtual void unknown33();
	virtual void unknown34();
	virtual void unknown35();
	virtual void unknown36();
	virtual void unknown37();
	virtual void unknown38();
	virtual void set_vibration(unsigned long index, word const *speeds);
	virtual void unknown40();
	virtual void unknown41();
	virtual void unknown42();
	virtual void unknown43();
	virtual void unknown44();
	virtual void unknown45();
	virtual void unknown46();
	virtual bool get_path(long, wchar_t *, size_t);
};

static s_shell_host *shell_host(void)
{
	return (s_shell_host *)g_game_state_host;
}

struct s_shell_launch_player
{
	unsigned __int64 identifier;
	byte unknown08[8];
	long team;
	long unknown14;
	long index;
	long unknown1C;
};

// Partial view of the launch options. Players begin at +0xF0. The following
// fields at +0x2F0 and +0x2F4 are used to look up the local player's identifier.
struct s_shell_launch_parameters
{
	byte flags;
	byte flags_high;
	byte unknown02[2];
	byte mode;
	byte unknown05[6];
	byte option;
	long session_type;
	byte unknown10[0x38];
	unsigned __int64 skull_flags;
	byte unknown50[0x98];
	unsigned long required_peer_count;
	byte unknownEC[4];
	s_shell_launch_player players[16];
	unsigned long player_count;
	long player_index;
	byte unknown2F8[0x2BF20 - 0x2F8];
	char const *film_path;
	byte unknown2BF28[8];
};

static_assert(sizeof(s_shell_launch_parameters) == 0x2BF30, "s_shell_launch_parameters");
static_assert(sizeof(s_shell_launch_player) == 0x20, "s_shell_launch_player");

class c_halo2_data_access;
c_halo2_data_access *shell_create_data_access(void);
void main_loop(void);
void shell_configure_launch(s_shell_launch_parameters const *parameters);
long wide_to_ascii(wchar_t const *string, long length, char *ascii_buffer, long buffer_size);
extern "C" size_t wcslen(wchar_t const *string);

extern bool g_shell_frame_started;
extern bool g_shell_launch_flag;
extern long g_shell_exit_reason;
extern void *g_shell_exit_context;
extern void (*g_shell_game_complete)(s_shell_host *);

bool shell_interface_engine_is_using_s3d(void)
{
	return !g_shell_use_host_resolution;
}

bool shell_interface_engine_is_using_legacy(void)
{
	return g_shell_use_host_resolution;
}

bool shell_get_host_path(char *buffer, long size)
{
	wchar_t path[256];
	if (shell_host()->get_path(1, path, NUMBEROF(path)))
	{
		wide_to_ascii(path, (long)wcslen(path), buffer, size);
		return true;
	}
	return false;
}

bool shell_get_save_path(wchar_t *buffer, long size)
{
	return shell_host() && shell_host()->get_path(2, buffer, size);
}

void shell_begin_frame(void)
{
	shell_host()->begin_frame();
	g_shell_frame_started = true;
}

void shell_end_frame(void *first, void *second)
{
	if (shell_host())
	{
		if (!g_shell_frame_started)
		{
			shell_host()->begin_frame();
		}
		shell_host()->end_frame(first, second);
		g_shell_frame_started = false;
	}
}

unsigned long __stdcall shell_game_thread(void *parameter)
{
	if (shell_initialize())
	{
		main_loop();
		shell_dispose();
		if (shell_host())
		{
			shell_host()->notify(5);
		}
		if (g_shell_game_complete)
		{
			g_shell_game_complete(shell_host());
		}
		else if (shell_host())
		{
			shell_host()->complete(g_shell_exit_reason, g_shell_exit_context);
		}
	}
	return 0;
}

extern "C" int CreateDataAccess(c_halo2_data_access **out)
{
	*out = shell_create_data_access();
	return 70;
}

// Shell initialization uses the first two semaphores in rasterizer_globals.
struct s_rasterizer_globals;
extern s_rasterizer_globals rasterizer_globals;
struct s_shell_rasterizer_globals
{
	byte unknown0[8];
	s_semaphore_handle render_semaphore;
	s_semaphore_handle secondary_semaphore;
};

void shell_set_window(HWND__ *wnd, long width, long height, long unknown20, long unknown1c);
void shell_set_instance(HINSTANCE__ *hInstance);

struct ID3D11Device;
struct ID3D11DeviceContext;
struct s_shell_resource;

class c_legacy_game_engine
{
public:
	c_legacy_game_engine() : m_thread(k_invalid_thread_handle)
	{
	}

	virtual void dispose();
	virtual void initialize(ID3D11Device *device, ID3D11DeviceContext *context, s_shell_display *pSwapChain, s_shell_resource *resource);
	virtual void launch(s_game_state_host *host, s_shell_launch_parameters const *parameters);
	virtual void post_event(long event_type, void const *pContext);
	virtual void unknown4();
	virtual void unknown5();
	virtual void unknown6();
	virtual void unknown7();
	virtual void unknown8();
	virtual void post_command(char const *command);
	virtual void unknown10();

private:
	s_thread_handle m_thread;
};

static_assert(sizeof(c_legacy_game_engine) == 0x10, "c_legacy_game_engine");
c_legacy_game_engine *g_pLegacyGameEngine;

int shell_create_legacy_game_engine(c_legacy_game_engine **out)
{
	match_assert(THIS_FILE, 3096, !g_pLegacyGameEngine);
	g_pLegacyGameEngine = new c_legacy_game_engine;
	*out = g_pLegacyGameEngine;
	return 70;
}

void c_legacy_game_engine::dispose()
{
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (semaphore_valid(globals.render_semaphore))
	{
		semaphore_dispose(globals.render_semaphore);
		globals.render_semaphore.handle = NULL;
	}
	if (semaphore_valid(globals.secondary_semaphore))
	{
		semaphore_dispose(globals.secondary_semaphore);
		globals.secondary_semaphore.handle = NULL;
	}
	if (thread_valid(m_thread))
	{
		thread_join(m_thread);
		thread_dispose(m_thread);
		m_thread = k_invalid_thread_handle;
	}
	shell_set_window(NULL, 0, 0, 0, 0);
	shell_set_instance(NULL);
	delete g_pLegacyGameEngine;
	g_pLegacyGameEngine = NULL;
}

void c_legacy_game_engine::launch(s_game_state_host *host, s_shell_launch_parameters const *parameters)
{
	if (!g_game_state_host)
	{
		g_game_state_host = host;
	}
	if ((parameters->flags & 0x48) == 0x48)
	{
		g_shell_launch_flag = true;
	}
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (!globals.render_semaphore.handle)
	{
		globals.render_semaphore = semaphore_create(1);
		semaphore_release(globals.render_semaphore);
	}
	if (!globals.secondary_semaphore.handle)
	{
		globals.secondary_semaphore = semaphore_create(1);
		semaphore_release(globals.secondary_semaphore);
	}
	shell_configure_launch(parameters);
	m_thread = thread_create(4 * 1024 * 1024, shell_game_thread, NULL);
}

extern "C"
{
	__declspec(dllimport) HWND__ *GetWindow(HWND__ *, unsigned int);
	__declspec(dllimport) int IsWindowVisible(HWND__ *);
	__declspec(dllimport) unsigned long GetWindowThreadProcessId(HWND__ *, unsigned long *);
	__declspec(dllimport) int EnumWindows(int (*)(HWND__ *, __int64), __int64);
}

struct s_window_search
{
	unsigned long process_id;
	HWND__ *window;
};

int shell_is_main_window(HWND__ *window)
{
	return GetWindow(window, 4) == NULL && IsWindowVisible(window);
}

#pragma strict_gs_check(push, on)
int shell_find_window_callback(HWND__ *window, __int64 parameter)
{
	s_window_search *search = (s_window_search *)parameter;
	unsigned long process_id = 0;
	GetWindowThreadProcessId(window, &process_id);
	if (search->process_id != process_id || !shell_is_main_window(window))
	{
		return 1;
	}
	search->window = window;
	return 0;
}

HWND__ *shell_find_main_window(unsigned long process_id)
{
	s_window_search search;
	search.process_id = process_id;
	search.window = NULL;
	EnumWindows(shell_find_window_callback, (__int64)&search);
	return search.window;
}
#pragma strict_gs_check(pop)

// Shell events are pooled in an aligned queue of 32 entries. The two pending
// lists are flushed in order before recycling entries on the free list.
struct __declspec(align(16)) s_shell_event
{
	s_shell_event *next;
	long type;
	bool is_command;
	union
	{
		char *command;
		unsigned __int64 value;
		struct
		{
			unsigned __int64 first;
			unsigned __int64 second;
		} pair;
	};
};

struct __declspec(align(16)) s_shell_event_list
{
	unsigned __int64 header[2];
};

extern "C"
{
	__declspec(dllimport) void InitializeSListHead(s_shell_event_list *);
	__declspec(dllimport) s_shell_event *InterlockedPushEntrySList(s_shell_event_list *, s_shell_event *);
	__declspec(dllimport) s_shell_event *InterlockedPopEntrySList(s_shell_event_list *);
	__declspec(dllimport) char *_strdup(char const *);
}

class c_shell_event_queue
{
public:
	void initialize()
	{
		if (!m_initialized)
		{
			InitializeSListHead(&m_deferred);
			InitializeSListHead(&m_pending);
			InitializeSListHead(&m_free);
			for (long i = 0; i < NUMBEROF(m_events); ++i)
			{
				m_events[i].next = NULL;
			}
			for (long i = 0; i < NUMBEROF(m_events); ++i)
			{
				InterlockedPushEntrySList(&m_free, &m_events[i]);
			}
			m_initialized = true;
		}
	}

	s_shell_event *allocate()
	{
		return InterlockedPopEntrySList(&m_free);
	}

	void post(s_shell_event *event_ptr)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\multithreading\\event_queue.h", 387, valid_event(event_ptr));
		InterlockedPushEntrySList(&m_pending, event_ptr);
	}

	bool valid_event(s_shell_event const *event_ptr) const;

private:
	s_shell_event m_events[32];
	s_shell_event_list m_deferred;
	s_shell_event_list m_pending;
	s_shell_event_list m_free;
	bool m_initialized;
};

bool c_shell_event_queue::valid_event(s_shell_event const *event_ptr) const
{
	return event_ptr && event_ptr >= &m_events[0] && event_ptr <= &m_events[NUMBEROF(m_events) - 1]
		&& (size_t)event_ptr % 16 == 0;
}

static_assert(sizeof(s_shell_event) == 0x20, "s_shell_event");
static_assert(sizeof(c_shell_event_queue) == 0x440, "c_shell_event_queue");
extern c_shell_event_queue g_shell_event_queue;

void shell_interface_initialize(void)
{
	g_shell_event_queue.initialize();
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (!globals.render_semaphore.handle)
	{
		globals.render_semaphore = semaphore_create(1);
		semaphore_release(globals.render_semaphore);
	}
	if (!globals.secondary_semaphore.handle)
	{
		globals.secondary_semaphore = semaphore_create(1);
		semaphore_release(globals.secondary_semaphore);
	}
}

bool main_is_suspending(void);
bool main_is_suspended(void);
void main_suspend(void);
void main_resume(void);
void main_set_suspended(bool suspended);
void shell_host_suspend(void);
void shell_host_resume(void);

void shell_interface_post_event(long event_type, void const *pContext)
{
	if (event_type == 6 || event_type == 7)
	{
		if (!main_is_suspending() && event_type == 6)
		{
			if (shell_interface_engine_is_using_legacy())
			{
				main_suspend();
			}
			if (shell_interface_engine_is_using_s3d())
			{
				shell_host_suspend();
				main_set_suspended(true);
			}
			return;
		}
		if (event_type == 7)
		{
			if (shell_interface_engine_is_using_legacy())
			{
				main_resume();
			}
			if (shell_interface_engine_is_using_s3d() && main_is_suspended())
			{
				shell_host_resume();
				main_set_suspended(false);
			}
			return;
		}
	}

	s_shell_event *event_ptr = g_shell_event_queue.allocate();
	if (event_ptr)
	{
		event_ptr->type = event_type;
		event_ptr->is_command = false;
		event_ptr->value = 0;
		switch (event_type)
		{
		case 16:
		case 17:
			event_ptr->value = *(unsigned __int64 const *)pContext;
			break;
		case 18:
			memcpy(&event_ptr->pair, pContext, sizeof(event_ptr->pair));
			break;
		case 19:
			event_ptr->value = *(unsigned __int64 const *)pContext;
			break;
		default:
			match_assert(THIS_FILE, 2540, !pContext);
			break;
		}
		g_shell_event_queue.post(event_ptr);
	}
}

void shell_interface_post_command(char const *command)
{
	s_shell_event *event_ptr = g_shell_event_queue.allocate();
	if (event_ptr)
	{
		event_ptr->type = NONE;
		event_ptr->is_command = true;
		event_ptr->command = _strdup(command);
		g_shell_event_queue.post(event_ptr);
	}
}

void c_legacy_game_engine::post_event(long event_type, void const *pContext)
{
	shell_interface_post_event(event_type, pContext);
}

void c_legacy_game_engine::post_command(char const *command)
{
	shell_interface_post_command(command);
}

extern "C" double fabs(double);

static long shell_round_dimension(long value, long limit)
{
	long remainder = value % 4;
	if (remainder)
	{
		value = limit < (value - remainder + 4) ? limit : (value - remainder + 4);
	}
	return value;
}

void shell_fit_display(long width, long height, long *left, long *top, long *view_width, long *view_height)
{
	long w = width;
	long h = height;
	float ratio = (float)height / width;
	if ((float)fabs(ratio - 9.0f / 16.0f) > 0.01f)
	{
		if (ratio > 9.0f / 16.0f)
		{
			w = shell_round_dimension(w, width);
			h = shell_round_dimension((long)(w * (9.0f / 16.0f)), height);
		}
		else
		{
			h = shell_round_dimension(h, height);
			w = shell_round_dimension((long)(h * (16.0f / 9.0f)), width);
		}
	}
	*left = (width - w) / 2;
	*top = (height - h) / 2;
	*view_width = w;
	*view_height = h;
}

enum e_controller_index
{
	_controller0 = 0,
	_controller1,
	_controller2,
	_controller3,
	k_number_of_controllers,
	k_no_controller = NONE,
	k_any_controller = 0xFF
};

inline e_controller_index next_controller(e_controller_index controller_index)
{
	e_controller_index next_controller_index = k_no_controller;
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\controllers.h", 45, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));
	if (controller_index >= 0 && controller_index < k_number_of_controllers - 1)
	{
		next_controller_index = (e_controller_index)(controller_index + 1);
	}
	return next_controller_index;
}

long input_abstraction_get_button_frames(e_controller_index controller, long button);
short virtual_code_to_key_code(byte code);

bool shell_button_held(void)
{
	return input_abstraction_get_button_frames(_controller0, 33) > 0;
}

void shell_translate_key(word code, long *device, short *key)
{
	if (code == 0xAF)
	{
		*device = 0;
		*key = 12;
	}
	else if (code == 0xAE)
	{
		*device = 0;
		*key = 13;
	}
	else
	{
		*device = 1;
		*key = virtual_code_to_key_code((byte)code);
	}
}

bool host_set_controller_vibration(unsigned long user_index, word left, word right, word left_trigger, word right_trigger)
{
	if (shell_host())
	{
		word speeds[] = {left, right, left_trigger, right_trigger};
		shell_host()->set_vibration(user_index, speeds);
		return true;
	}
	return false;
}

struct s_player_profile;

// The MCC profile is cleared by the shell's profile loader. Its training data
// has the same size as s_player_training_profile_data from the PC version.
struct s_shell_profile
{
	byte unknown0000[0x122C];
	dword training_profile_data[8];
	byte unknown124C[0x90];
};

static_assert(sizeof(s_shell_profile) == 0x12DC, "s_shell_profile");

bool input_has_gamepad(short controller, bool *connected);
bool user_interface_controller_sign_in_profile(e_controller_index controller, long profile, bool sign_in);
bool user_interface_controller_is_player_profile_valid(e_controller_index controller);
bool user_interface_controller_set_player_profile(e_controller_index controller, s_player_profile *profile, long index, bool update);
bool shell_load_player_profile(e_controller_index controller, s_player_profile *profile);

struct s_shell_training_profile
{
	struct
	{
		dword training_profile_data[8];
	} training;
	dword reserved[56];
};

void shell_save_training_data(long index, s_player_profile const *player_profile, long profile_index)
{
	s_shell_profile const *profile = (s_shell_profile const *)player_profile;
	s_shell_training_profile data = {0};
	memcpy(&data, profile->training_profile_data, sizeof(profile->training_profile_data));
	shell_host()->save_training_data(index, &data);
}

bool shell_sign_in_profiles(void)
{
	for (e_controller_index controller = _controller0; controller != k_no_controller; controller = next_controller(controller))
	{
		if (input_has_gamepad((short)controller, NULL))
		{
			user_interface_controller_sign_in_profile(controller, controller, true);
			if (user_interface_controller_is_player_profile_valid(controller))
			{
				s_shell_profile profile;
				if (shell_load_player_profile(controller, (s_player_profile *)&profile))
				{
					user_interface_controller_set_player_profile(controller, (s_player_profile *)&profile, controller, true);
				}
			}
		}
	}
	return true;
}

extern bool (*g_shell_sign_in_profiles)(void);
extern bool (*g_shell_load_player_profile)(e_controller_index, s_player_profile *);
extern void (*g_shell_save_training_data)(long, s_player_profile const *, long);

void shell_initialize_profile_callbacks(void)
{
	g_shell_sign_in_profiles = shell_sign_in_profiles;
	g_shell_load_player_profile = shell_load_player_profile;
	g_shell_save_training_data = shell_save_training_data;
}

extern "C"
{
	__declspec(dllimport) HINSTANCE__ *LoadLibraryExW(wchar_t const *, void *, unsigned long);
	__declspec(dllimport) unsigned long GetCurrentProcessId();
	__declspec(dllimport) __int64 GetWindowLongPtrW(HWND__ *, int);
}

struct s_shell_resource
{
	virtual void query_interface();
	virtual unsigned long add_ref();
};

ID3D11Device **rasterizer_get_d3d_device(void);
void **rasterizer_get_device_address(void);
void shell_set_window_size(long width, long height);
extern void (*g_rasterizer_begin_frame)(void);
extern void (*g_rasterizer_end_frame)(void *, void *);
extern s_shell_display *g_rasterizer_display;
extern s_shell_resource *g_rasterizer_resource;
extern s_shell_resource *g_shell_resource;

void c_legacy_game_engine::initialize(ID3D11Device *device, ID3D11DeviceContext *context, s_shell_display *pSwapChain, s_shell_resource *resource)
{
	shell_interface_initialize();
	shell_initialize_profile_callbacks();
	LoadLibraryExW(L"halo2\\mss64.dll", NULL, 0x1200);
	LoadLibraryExW(L"halo2\\mss64dsp.flt", NULL, 0x1200);
	g_rasterizer_begin_frame = shell_begin_frame;
	g_rasterizer_end_frame = shell_end_frame;

	match_assert(THIS_FILE, 2953, pSwapChain != NULL);
	s_shell_resolution resolution;
	pSwapChain->vtable->get_resolution(pSwapChain, &resolution);
	long width = resolution.width;
	long height = resolution.height;
	HWND__ *window = shell_find_main_window(GetCurrentProcessId());
	shell_set_window(window, width, height, 0, 0);
	shell_set_window_size(width, height);
	shell_set_instance((HINSTANCE__ *)GetWindowLongPtrW(window, -6));

	g_shell_display = pSwapChain;
	g_rasterizer_display = pSwapChain;
	g_rasterizer_resource = resource;
	g_shell_resource = resource;
	pSwapChain->vtable->add_ref(pSwapChain);
	if (g_rasterizer_resource)
	{
		g_rasterizer_resource->add_ref();
	}
	*rasterizer_get_d3d_device() = device;
	((s_shell_resource *)*rasterizer_get_d3d_device())->add_ref();
	*rasterizer_get_device_address() = context;
	((s_shell_resource *)*rasterizer_get_device_address())->add_ref();
	g_shell_use_host_resolution = true;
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

extern s_shell_launch_parameters g_shell_launch_parameters;
extern long g_shell_restart_reason;

s_shell_launch_parameters const *shell_get_launch_parameters(void)
{
	s_shell_launch_parameters const *parameters = NULL;
	if (shell_has_external_host())
	{
		parameters = &g_shell_launch_parameters;
	}
	return parameters;
}

void shell_set_restart_override(long reason, void *context)
{
	if (!g_shell_exit_reason && g_shell_restart_reason != 2)
	{
		g_shell_exit_reason = reason;
		g_shell_exit_context = context;
	}
	else if (g_shell_exit_reason != reason)
	{
		error(_error_silent, "Trying to set a second restart override reason ignoring new reason,  current: %d   -  new: %d", g_shell_exit_reason, reason);
	}
}

void main_exit_game(void);

void shell_ready_to_restart(long reason, void *context);

bool shell_flag_14(void)
{
	return (g_shell_launch_parameters.flags_high & FLAG(6)) != 0;
}

byte shell_launch_option(void)
{
	return g_shell_launch_parameters.option;
}

long shell_launch_player_team(unsigned __int64 identifier)
{
	long team = NONE;
	if (shell_has_external_host() && (g_shell_launch_parameters.flags & FLAG(3)))
	{
		for (long i = 0; i < g_shell_launch_parameters.player_count; ++i)
		{
			if (g_shell_launch_parameters.players[i].identifier == identifier)
			{
				team = g_shell_launch_parameters.players[i].team;
				break;
			}
		}
	}
	return team;
}

bool shell_launch_mode_4(void)
{
	bool result = false;
	if (shell_has_external_host() && g_shell_launch_parameters.mode == 4)
	{
		result = true;
	}
	return result;
}

bool shell_flag_4(void)
{
	if (shell_has_external_host())
	{
		return (g_shell_launch_parameters.flags & FLAG(4)) != 0;
	}
	return false;
}

bool shell_flag_6(void)
{
	if (shell_has_external_host())
	{
		return (g_shell_launch_parameters.flags & FLAG(6)) != 0;
	}
	return false;
}

bool shell_sound_disabled(void)
{
	return false;
}

extern s_halo_guid const k_shell_special_map_id;

long shell_compare_guids(s_halo_guid const &a, s_halo_guid const &b);

#pragma strict_gs_check(push, on)
bool shell_get_host_map(s_halo_guid *map, short *insertion_point, wchar_t const **value, long *index)
{
	if (shell_host())
	{
		s_halo_guid id;
		short point;
		wchar_t const *data;
		long slot;
		if (shell_host()->get_map(&id, &point, &data, &slot))
		{
			if (shell_compare_guids(id, k_shell_special_map_id) == 0)
			{
				id = k_empty_map_id;
			}
			*map = id;
			*insertion_point = point;
			*value = data;
			*index = slot;
			return true;
		}
	}
	return false;
}
#pragma strict_gs_check(pop)

void network_reset_timeouts(void);
void shell_reset_network_timeouts(void)
{
	if (shell_get_launch_parameters()->session_type != 3)
	{
		network_reset_timeouts();
	}
}

bool network_connection_player_booted_return_to_uui(void)
{
	static c_network_event event;
	if (event.query(_network_event_level_message))
	{
		event.generate("h2a2: network_connection_player_booted_return_to_uui");
	}
	shell_ready_to_restart(6, NULL);
	return true;
}

struct game_options;
bool game_is_cooperative(void);
bool game_in_progress(void);
bool main_game_change_in_progress(void);
bool main_game_change_immediate(game_options const *options);
bool main_exit_game_requested(void);
void game_set_return_to_menu_reason(long reason);

void h2a2_return_to_menu(long reason);

void h2a2_safely_return_to_menu(long reason)
{
	if (reason == 11 && (g_shell_restart_reason == 2 || g_shell_restart_reason == 13))
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: return to main menu ignoring lost_connection reason because earlier the co-op client actually requested to exit, using none instead");
		}
		reason = 0;
	}
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: ******************h2a2_safely_return_to_menu %d*************************", reason);
		}
	}
	if (main_game_change_in_progress())
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: return to main menu blocked by map loading %d", reason);
		}
	}
	else
	{
		h2a2_return_to_menu(reason);
	}
}

void shell_update_external_launch(void);
void network_set_external_launch(bool enabled);
extern void (*g_shell_update_external_launch)(void);
extern void (*h2a2_on_disconect)(long);
extern void (*g_shell_reset_network_timeouts)(void);
extern bool (*g_shell_player_booted)(void);
extern long (*g_shell_launch_player_team)(unsigned __int64);
extern bool g_shell_external_launch;
extern bool g_shell_launch_active;
extern bool g_shell_network_active;

void shell_initialize_network_callbacks(void)
{
	g_shell_update_external_launch = shell_update_external_launch;
	h2a2_on_disconect = h2a2_safely_return_to_menu;
	g_shell_reset_network_timeouts = shell_reset_network_timeouts;
	g_shell_player_booted = network_connection_player_booted_return_to_uui;
	g_shell_launch_player_team = shell_launch_player_team;
	network_set_external_launch(true);
	g_shell_external_launch = true;
	g_shell_launch_active = true;
	g_shell_network_active = true;
}

__declspec(noinline) void shell_ready_to_restart(long reason, void *context)
{
	shell_set_restart_override(reason, context);
	if (shell_has_external_host())
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("shell_ready_to_restart(%d) calling main_exit_game", g_shell_exit_reason);
		}
		main_exit_game();
	}
}

__declspec(noinline) void h2a2_return_to_menu(long reason)
{
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: ******************h2a2_return_to_menu %d*************************", reason);
		}
	}
	game_set_return_to_menu_reason(reason);
	if (!main_exit_game_requested())
	{
		if (reason == 11 && game_in_progress() && game_is_cooperative())
		{
			shell_set_restart_override(8, NULL);
		}
		if (main_game_change_immediate(NULL))
		{
			static c_network_event event;
			if (event.query(_network_event_level_message))
			{
				event.generate("h2a2: main_game_change_immediate returned TRUE in h2a2_return_to_menu WTF");
			}
		}
	}
}

struct s_network_search_criteria;
bool user_interface_squad_exists(void);
bool network_life_cycle_create_system_link_squad(bool advertise);
bool network_life_cycle_create_offline_squad(void);
bool network_search_start(bool online, long type, s_network_search_criteria const *criteria);
void network_event_set_log_level_by_name(char const *name, long level);
void main_game_change_abort(void);
void main_game_launch_menu(void);
void shell_prepare_session(void);
extern bool g_shell_network_initialize;
extern bool g_shell_menu_initialized;
extern bool g_shell_menu_option_a;
extern bool g_shell_menu_option_b;

bool shell_initialize_session(void)
{
	if (g_shell_network_initialize)
	{
		g_shell_network_initialize = false;
		network_event_set_log_level_by_name("channel", 0);
		network_event_set_log_level_by_name("session", 0);
		network_event_set_log_level_by_name("logic", 0);
		network_event_set_log_level_by_name("h2a2", 1);
		network_event_set_log_level_by_name("networking", 1);
		network_event_set_log_level_by_name("simulation", 1);
		network_event_set_log_level_by_name("lifecycle", 2);

		if (!shell_get_launch_parameters()->film_path)
		{
			s_shell_launch_parameters const *parameters = shell_get_launch_parameters();
			if (parameters->flags & FLAG(3))
			{
				if (!user_interface_squad_exists())
				{
					bool created = g_shell_external_launch
						? network_life_cycle_create_system_link_squad(parameters->session_type != 1)
						: network_life_cycle_create_offline_squad();
					if (!created)
					{
						static c_network_event event;
						if (event.query(_network_event_level_message))
						{
							event.generate("h2a2: failed to create squad");
						}
					}
				}
			}
			else if (!network_search_start(false, 1, NULL))
			{
				static c_network_event event;
				if (event.query(_network_event_level_message))
				{
					event.generate("h2a2: failed to start network search");
				}
			}
			shell_host()->launch_progress(1, 0.0f);
		}
		if (!g_shell_menu_initialized)
		{
			g_shell_menu_initialized = true;
			g_shell_menu_option_a = false;
			g_shell_menu_option_b = false;
			main_game_launch_menu();
			g_shell_menu_option_b = true;
			g_shell_menu_option_a = true;
		}
		shell_prepare_session();
	}
	main_game_change_abort();
	return true;
}

// Launch flags are in host order. The game uses its own skull indices.
void cheats_set_skull(long skull, bool enabled);

void shell_apply_skulls(s_shell_launch_parameters const *parameters)
{
	unsigned __int64 skulls = parameters->skull_flags;
	if (skulls & (1ULL << 0))
	{
		cheats_set_skull(13, true);
	}
	if (skulls & (1ULL << 1))
	{
		cheats_set_skull(2, true);
	}
	if (skulls & (1ULL << 2))
	{
		cheats_set_skull(15, true);
	}
	if (skulls & (1ULL << 3))
	{
		cheats_set_skull(8, true);
	}
	if (skulls & (1ULL << 4))
	{
		cheats_set_skull(6, true);
	}
	if (skulls & (1ULL << 6))
	{
		cheats_set_skull(16, true);
	}
	if (skulls & (1ULL << 7))
	{
		cheats_set_skull(9, true);
	}
	if (skulls & (1ULL << 9))
	{
		cheats_set_skull(0, true);
	}
	if (skulls & (1ULL << 10))
	{
		cheats_set_skull(17, true);
	}
	if (skulls & (1ULL << 11))
	{
		cheats_set_skull(4, true);
	}
	if (skulls & (1ULL << 12))
	{
		cheats_set_skull(28, true);
	}
	if (skulls & (1ULL << 13))
	{
		cheats_set_skull(18, true);
	}
	if (skulls & (1ULL << 15))
	{
		cheats_set_skull(7, true);
	}
	if (skulls & (1ULL << 16))
	{
		cheats_set_skull(1, true);
	}
	if (skulls & (1ULL << 17))
	{
		cheats_set_skull(20, true);
	}
	if (skulls & (1ULL << 18))
	{
		cheats_set_skull(11, true);
	}
	if (skulls & (1ULL << 19))
	{
		cheats_set_skull(5, true);
	}
	if (skulls & (1ULL << 20))
	{
		cheats_set_skull(25, true);
	}
	if (skulls & (1ULL << 22))
	{
		cheats_set_skull(30, true);
	}
	if (skulls & (1ULL << 23))
	{
		cheats_set_skull(12, true);
	}
	if (skulls & (1ULL << 26))
	{
		cheats_set_skull(22, true);
	}
	if (skulls & (1ULL << 24))
	{
		cheats_set_skull(21, true);
	}
	if (skulls & (1ULL << 27))
	{
		cheats_set_skull(26, true);
	}
	if (skulls & (1ULL << 28))
	{
		cheats_set_skull(31, true);
	}
	if (skulls & (1ULL << 29))
	{
		cheats_set_skull(10, true);
	}
	if (skulls & (1ULL << 30))
	{
		cheats_set_skull(24, true);
	}
	if (skulls & (1ULL << 34))
	{
		cheats_set_skull(3, true);
	}
	if (skulls & (1ULL << 32))
	{
		cheats_set_skull(14, true);
	}
	if (skulls & (1ULL << 21))
	{
		cheats_set_skull(23, true);
	}
	if (skulls & (1ULL << 33))
	{
		cheats_set_skull(33, true);
	}
	if (skulls & (1ULL << 25))
	{
		cheats_set_skull(32, true);
	}
	if (skulls & (1ULL << 5))
	{
		cheats_set_skull(29, true);
	}
	if (skulls & (1ULL << 31))
	{
		cheats_set_skull(27, true);
	}
	if (skulls & (1ULL << 37))
	{
		cheats_set_skull(34, true);
	}
	if (skulls & (1ULL << 14))
	{
		cheats_set_skull(19, true);
	}
}

extern unsigned long g_external_launch_state_start_ms;
extern long g_external_launch_state;

__declspec(noinline) void shell_change_external_launch_state(long state)
{
	unsigned long now = system_milliseconds();
	if (g_external_launch_state != state)
	{
		static c_network_event event;
		if (event.query(_network_event_level_status))
		{
			event.generate("h2a2: shell_change_external_launch_state(%d -> %d) after %u ms",
				g_external_launch_state, state, g_external_launch_state_start_ms != NONE ? now - g_external_launch_state_start_ms : 0);
		}
	}
	g_external_launch_state_start_ms = now;
	g_external_launch_state = state;
}

// The shell reads just the session peer count and the next game's map.
struct s_network_session_membership;
struct s_network_game_description;
struct s_shell_membership
{
	byte unknown0[0x14];
	long peer_count;
};

class c_network_session
{
public:
	bool established() const;
	s_network_session_membership const *get_session_membership(long *local_peer_index, long *host_peer_index) const;
	bool get_game_map(wchar_t const **scenario_path) const;
	long get_next_games(s_network_game_description const **games) const;
	void leave_session(bool disconnect);
};

enum e_session_game_start_status : int;
bool user_interface_squad_can_set_game_settings(void);
e_session_game_start_status user_interface_get_session_game_start_status(float *progress);
bool user_interface_is_active_mode_coop(void);
bool network_life_cycle_in_squad_session(c_network_session **session);
long network_session_interface_get_peer_status(long *local_status);
void user_interface_start_game(long options);

#pragma strict_gs_check(push, on)
void try_start_game(void)
{
	if (user_interface_squad_can_set_game_settings())
	{
		e_session_game_start_status status = user_interface_get_session_game_start_status(NULL);
		if (status == 10)
		{
			c_network_session *session = NULL;
			if (network_life_cycle_in_squad_session(&session) && session->established())
			{
				s_shell_membership const *membership = (s_shell_membership const *)session->get_session_membership(NULL, NULL);
				long required = shell_get_launch_parameters()->required_peer_count;
				long count = membership->peer_count;
				long peer_status = network_session_interface_get_peer_status(NULL);
				if (count >= required && peer_status == 2)
				{
					g_shell_launch_active = false;
					static c_network_event event;
					if (event.query(_network_event_level_message))
					{
						event.generate("h2a2: ******************try_start_game*************************");
					}
					user_interface_start_game(0);
					g_shell_game_start_requested = true;
					shell_change_external_launch_state(10);
				}
			}
		}
		else if (status == 8)
		{
			c_network_session *session = NULL;
			if (network_life_cycle_in_squad_session(&session) && session->established())
			{
				s_shell_membership const *membership = (s_shell_membership const *)session->get_session_membership(NULL, NULL);
				if (membership->peer_count == 1 && user_interface_is_active_mode_coop())
				{
					session->leave_session(false);
				}
			}
		}
	}
	shell_host()->launch_progress(4, 0.0f);
}
#pragma strict_gs_check(pop)

// Partial view of the virtual interface defined in shell_halo_interface_data_access.cpp.
struct s_shell_data_access
{
	virtual void dispose();
	virtual void unknown1();
	virtual void *create_map_variant(s_halo_guid const &id);
	virtual void unknown3();
	virtual void *read_game_variant(void const *data, long size);
};

struct s_halo_variant_data;
void shell_publish_game_variant(s_halo_variant_data const *data)
{
	s_shell_data_access *access = (s_shell_data_access *)shell_create_data_access();
	shell_host()->set_game_variant(access->read_game_variant(data, 0x350));
	access->dispose();
}

long levels_constants_get_mcc_map_id_from_path(wchar_t const *scenario_path);
bool game_is_multiplayer(void);
bool game_is_authoritative(void);

#pragma strict_gs_check(push, on)
void shell_publish_map_variant(void)
{
	if (game_is_multiplayer() && !game_is_authoritative())
	{
		s_shell_data_access *access = (s_shell_data_access *)shell_create_data_access();
		c_network_session *session = NULL;
		wchar_t const *scenario_path = NULL;
		if (network_life_cycle_in_squad_session(&session) && session->get_game_map(&scenario_path))
		{
			long map_id = levels_constants_get_mcc_map_id_from_path(scenario_path);
			s_halo_guid id;
			if (map_id == NONE)
			{
				s_network_game_description const *games;
				if (session->get_next_games(&games) > 0)
				{
					id = *(s_halo_guid const *)games;
				}
			}
			else
			{
				s_halo_guid builtin;
				builtin.data1 = map_id;
				builtin.data2 = 0;
				builtin.data3 = 0x8888;
				id = builtin;
			}
			void *map = access->create_map_variant(id);
			shell_host()->set_map_variant(map);
		}
		access->dispose();
	}
}
#pragma strict_gs_check(pop)
