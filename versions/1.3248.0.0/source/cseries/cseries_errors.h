#pragma once

/* The names are those of Halo 1, but the values rise with importance here: 0 leaves out the date, 1 only goes to the
   files, 2 is displayed and kept in the message buffer, 3 is displayed in red and written to disk at once. */
enum e_error_priority
{
	_error_immediate = 0,
	_error_delayed,
	_error_silent,
	_error_log,
	k_error_priority_count
};

enum e_error_category
{
	_error_category_generic = 0,
	_error_category_internal_full,
	_error_category_internal_subfolder,
	_error_category_animation,
	_error_category_ai,
	_error_category_shaders,
	_error_category_geometry,
	_error_category_environment,
	_error_category_objects,
	_error_category_networking,
	_error_category_tags,
	_error_category_ui,
	_error_category_sound,
	_error_category_multiplayer,
	_error_category_effects,
	_error_category_animation_audio_content,
	_error_category_environment_materials,
	_error_category_object_materials,
	_error_category_design,
	_error_category_localization,
	k_error_category_count
};

void error(e_error_priority priority, char const *format, ...);
void error(e_error_category category, e_error_priority priority, char const *format, ...);
