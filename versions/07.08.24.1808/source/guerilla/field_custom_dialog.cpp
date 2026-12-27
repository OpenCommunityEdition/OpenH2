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

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\field_custom_dialog.cpp";

/* ---------- prototypes */

static void initialize_custom_handler_map();

/* ---------- globals */

static CMap<unsigned long, unsigned long, CRuntimeClass*, CRuntimeClass*> custom_handler_map;

/* ---------- code */

CRuntimeClass* field_custom_dialog::get_custom_dialog_class(const field_information* field)
{
	initialize_custom_handler_map();

	return custom_handler_map[field->field->id];
}

static void initialize_custom_handler_map()
{
	if (custom_handler_map.IsEmpty())
	{
		CRuntimeClass* test_value;

		match_afx_assert(THIS_FILE, 58, !custom_handler_map.Lookup('bshw', test_value));
		custom_handler_map.SetAt('bshw', RUNTIME_CLASS(bitmap_show_dialog));

		match_afx_assert(THIS_FILE, 61, !custom_handler_map.Lookup('whis', test_value));
		custom_handler_map.SetAt('whis', RUNTIME_CLASS(hud_interface_show_dialog));

		match_afx_assert(THIS_FILE, 64, !custom_handler_map.Lookup('ghis', test_value));
		custom_handler_map.SetAt('ghis', RUNTIME_CLASS(hud_interface_show_dialog));

		match_afx_assert(THIS_FILE, 67, !custom_handler_map.Lookup('uhis', test_value));
		custom_handler_map.SetAt('uhis', RUNTIME_CLASS(hud_interface_show_dialog));

		match_afx_assert(THIS_FILE, 70, !custom_handler_map.Lookup('sply', test_value));
		custom_handler_map.SetAt('sply', RUNTIME_CLASS(sound_playback_dialog));

		match_afx_assert(THIS_FILE, 73, !custom_handler_map.Lookup('fned', test_value));
		custom_handler_map.SetAt('fned', RUNTIME_CLASS(c_field_function_dialog));

		match_afx_assert(THIS_FILE, 76, !custom_handler_map.Lookup('tmpl', test_value));
		custom_handler_map.SetAt('tmpl', RUNTIME_CLASS(c_tag_template_field_dialog));

		match_afx_assert(THIS_FILE, 79, !custom_handler_map.Lookup('hlmt', test_value));
		custom_handler_map.SetAt('hlmt', RUNTIME_CLASS(c_model_bulk_import_dialog));

		match_afx_assert(THIS_FILE, 87, !custom_handler_map.Lookup('edit', test_value));
		custom_handler_map.SetAt('edit', RUNTIME_CLASS(c_editor_tag_command_dialog));

		match_afx_assert(THIS_FILE, 90, !custom_handler_map.Lookup('mkpl', test_value));
		custom_handler_map.SetAt('mkpl', RUNTIME_CLASS(c_marker_play_dialog));

		match_afx_assert(THIS_FILE, 93, !custom_handler_map.Lookup('biqu', test_value));
		custom_handler_map.SetAt('biqu', RUNTIME_CLASS(c_biquad_graph_dialog));

		match_afx_assert(THIS_FILE, 96, !custom_handler_map.Lookup('snpl', test_value));
		custom_handler_map.SetAt('snpl', RUNTIME_CLASS(c_sound_permutation_dialog));
	}
}
