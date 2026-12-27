/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/field_custom_dialog.h"
#include <afxtempl.h>
#include "guerilla/bitmap_show_dialog.h"
#include "guerilla/field_function_dialog.h"
#include "guerilla/hud_interface_show_dialog.h"
#include "guerilla/sound_playback_dialog.h"
#include "guerilla/tag_information.h"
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
	}
}

CRuntimeClass* field_custom_dialog::get_custom_dialog_class(const field_information* field)
{
	initialize_custom_handler_map();

	return custom_handler_map[field->field->id];
}
