#include "cseries/cseries.h"
#include "saved_games/game_state_procs.h"

/* The callback tables are in .data. MCC adds one post-save callback,
   one pre-load callback and four post-load callbacks. */
typedef void (*game_state_proc)(long);
extern game_state_proc before_save_procs[4];
extern game_state_proc after_save_procs[2];
extern game_state_proc before_load_procs[6];
extern game_state_proc after_load_procs[24];

struct s_game_state_host;
struct s_game_state_host_vtable
{
	void *unknown[22];
	void (*before_load)(s_game_state_host *);
};

struct s_game_state_host
{
	s_game_state_host_vtable *vtable;
};

extern s_game_state_host *g_game_state_host;
extern void (*g_game_state_after_load_callback)(void);
bool cache_file_suppresses_weather_callback(void);
void game_state_reset_frame_buffers(void);

void game_state_call_before_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(before_save_procs); index++)
	{
		before_save_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_save_procs); index++)
	{
		after_save_procs[index](game_state_proc_flags);
	}
}

void game_state_call_before_load_procs(long game_state_proc_flags)
{
	if (g_game_state_host)
		g_game_state_host->vtable->before_load(g_game_state_host);

	for (short index = 0; index < NUMBEROF(before_load_procs); index++)
	{
		before_load_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_load_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_load_procs); index++)
	{
		after_load_procs[index](game_state_proc_flags);
	}

	if (g_game_state_after_load_callback && !cache_file_suppresses_weather_callback())
		g_game_state_after_load_callback();

	game_state_reset_frame_buffers();
}
