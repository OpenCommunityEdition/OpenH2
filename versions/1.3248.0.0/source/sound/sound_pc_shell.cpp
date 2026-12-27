#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"
#include "sound/sound_xbox_shell.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_pc_shell.cpp"

enum
{
	k_magic_xbox_sound_memory_size = 0xCC
};

/* ---------- globals */

void *g_shell_sound_memory;
bool g_shell_sound_memory_in_use;

/* ---------- public code */

void shell_sound_memory_initialize(void)
{
	match_assert(THIS_FILE, 21, g_shell_sound_memory==NULL);
	g_shell_sound_memory = runtime_state_malloc_aligned("dsound", NULL, k_magic_xbox_sound_memory_size, 4);
	match_malloc_assert(THIS_FILE, 23, g_shell_sound_memory);
	g_shell_sound_memory_in_use = false;
}

void shell_sound_memory_dispose(void)
{
	match_assert(THIS_FILE, 31, !g_shell_sound_memory_in_use);
	g_shell_sound_memory = NULL;
}
