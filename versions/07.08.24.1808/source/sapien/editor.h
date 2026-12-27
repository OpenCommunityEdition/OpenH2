#ifndef __EDITOR_H__
#define __EDITOR_H__
#pragma once

/* ---------- headers */

#include "editor/editor_stubs.h"
#include "game/game_options.h"
#include "render/render_cameras.h"

/* ---------- constants */

#define EDITOR_H "e:\\h2v\\main\\source\\h2sapien\\editor.h"

enum
{
	NUMBER_OF_EDITOR_COMMANDS = 5
};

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

wchar_t const *editor_current_directory(void);
bool editor_get_command_active_state(dword command_index);
void editor_set_active_commands(dword commands);
real_rgb_color *editor_get_palette_color(int color_index, real_rgb_color *color);
long editor_get_structure_bsp_index(void);
bool editor_get_scenario_name(CString &name);
bool editor_get_scenario(bool keep_current);
bool editor_set_scenario(wchar_t const *file_name);
bool editor_exit_requested(void);
long editor_get_object_index_from_scenario_datum(e_object_type object_type, long scenario_datum_index);

/* ---------- prototypes/EDITOR_REGISTRY.CPP */

void editor_initialize_registry(void);
bool editor_get_registry_binary(wchar_t const *name, void *data, int size);
bool editor_set_registry_binary(wchar_t const *name, void const *data, int size);
bool editor_get_registry_string(wchar_t const *name, wchar_t *string, int *size);
bool editor_set_registry_string(wchar_t const *name, wchar_t const *string);

/* ---------- globals */

extern wchar_t directory[];
extern wchar_t current_directory[];
extern render_projection editor_render_projection;
extern render_camera editor_render_camera;
extern editor_data editor_globals;
extern wchar_t old_map_name[];
extern bool editor_map_is_loaded;
extern bool editor_is_switching_structure_bsp;

/* ---------- templates */

template<class type>
bool editor_set_registry_data(wchar_t const *name, type const &source)
{
	return editor_set_registry_binary(name, &source, sizeof(source));
}

template<class type>
bool editor_get_registry_data(wchar_t const *name, type *dest)
{
	match_assert(EDITOR_H, 106, dest);

	return editor_get_registry_binary(name, dest, sizeof(*dest));
}

#endif // __EDITOR_H__
