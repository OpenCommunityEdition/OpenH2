#ifndef __EDITOR_H__
#define __EDITOR_H__
#pragma once

/* ---------- headers */

#include "editor/editor_stubs.h"
#include "game/game_options.h"
#include "render/render_cameras.h"

/* ---------- constants */

#define EDITOR_H "..\\..\\source\\sapien\\editor.h"

/* ---------- types */

struct editor_data
{
	game_options options;
	bool unknown_180;
	bool scenario_modified;
	long input_deactivate_countdown;
	bool no_render;
	bool expert_mode;
	bool hexadecimal_integers;
};

/* ---------- prototypes/EDITOR.CPP */

char const *editor_current_directory(void);
bool editor_get_command_active_state(dword command_index);
void editor_set_active_commands(dword commands);
real_rgb_color *editor_get_palette_color(int color_index, real_rgb_color *color);
long editor_get_structure_bsp_index(void);
void editor_get_scenario(bool keep_current);
bool editor_set_scenario(char const *file_name);
bool editor_exit_requested(void);

/* ---------- prototypes/EDITOR_REGISTRY.CPP */

void editor_initialize_registry(void);
bool editor_get_registry_binary(char const *name, void *data, int size);
bool editor_set_registry_binary(char const *name, void const *data, int size);
bool editor_get_registry_string(char const *name, char *string, int *size);
bool editor_set_registry_string(char const *name, char *string);

/* ---------- globals */

extern char directory[];
extern char current_directory[];
extern render_projection editor_render_projection;
extern render_camera editor_render_camera;
extern editor_data editor_globals;
extern char old_map_name[];
extern bool editor_map_is_loaded;
extern bool editor_is_switching_structure_bsp;

/* ---------- templates */

template<class type>
bool editor_set_registry_data(char const *name, type const &source)
{
	return editor_set_registry_binary(name, &source, sizeof(source));
}

template<class type>
bool editor_get_registry_data(char const *name, type *dest)
{
	match_assert(EDITOR_H, 104, dest);

	return editor_get_registry_binary(name, dest, sizeof(*dest));
}

#endif // __EDITOR_H__
