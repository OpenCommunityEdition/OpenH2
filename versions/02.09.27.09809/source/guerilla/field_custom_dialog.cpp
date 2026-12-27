/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/field_custom_dialog.h"
#include <afxtempl.h>
#include "guerilla/biquad_graph_dialog.h"
#include "guerilla/bitmap_show_dialog.h"
#include "guerilla/editor_tag_command_dialog.h"
#include "guerilla/field_function_dialog.h"
#include "guerilla/hud_interface_show_dialog.h"
#include "guerilla/marker_play_dialog.h"
#include "guerilla/model_bulk_import_dialog.h"
#include "guerilla/sound_permutation_dialog.h"
#include "guerilla/sound_playback_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_template_field_dialog.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

static CMap<unsigned long, unsigned long, CRuntimeClass*, CRuntimeClass*> custom_handler_map;

/* ---------- code */

static void initialize_custom_handler_map()
{
	if (custom_handler_map.IsEmpty())
	{
		custom_handler_map.SetAt('bshw', RUNTIME_CLASS(bitmap_show_dialog));
		custom_handler_map.SetAt('whis', RUNTIME_CLASS(hud_interface_show_dialog));
		custom_handler_map.SetAt('ghis', RUNTIME_CLASS(hud_interface_show_dialog));
		custom_handler_map.SetAt('uhis', RUNTIME_CLASS(hud_interface_show_dialog));
		custom_handler_map.SetAt('sply', RUNTIME_CLASS(sound_playback_dialog));
		custom_handler_map.SetAt('fned', RUNTIME_CLASS(c_field_function_dialog));
		custom_handler_map.SetAt('tmpl', RUNTIME_CLASS(c_tag_template_field_dialog));
		custom_handler_map.SetAt('hlmt', RUNTIME_CLASS(c_model_bulk_import_dialog));
		custom_handler_map.SetAt('edit', RUNTIME_CLASS(c_editor_tag_command_dialog));
		custom_handler_map.SetAt('mkpl', RUNTIME_CLASS(c_marker_play_dialog));
		custom_handler_map.SetAt('biqu', RUNTIME_CLASS(c_biquad_graph_dialog));
		custom_handler_map.SetAt('snpl', RUNTIME_CLASS(c_sound_permutation_dialog));
	}
}

CRuntimeClass* field_custom_dialog::get_custom_dialog_class(const field_information* field)
{
	initialize_custom_handler_map();

	return custom_handler_map[field->field->id];
}
