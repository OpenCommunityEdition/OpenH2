/* The remote commands for tags. This file has no guard: hs_remote_glue.cpp and hs_remote_command_class_factory.inl include it several times, each time
with other definitions of the macros, for the classes, their data, their methods and the functions that create them. The first argument of each
macro is the line of the original. The assertions show the lines, the commands and the texts; the names of the macros and of the members are ours. */

#define REMOTE_COMMANDS_FILE "e:\\h2v\\main\\source\\hs\\remote\\hs_remote_commands.h"

BEGIN_REMOTE_TAG_COMMANDS(12, sound_looping_commands, sound_looping)
	REMOTE_LAYOUT(13, begin_vertical)
	REMOTE_STRING(15, object, NULL, "Object", FLAG(_hs_remote_field_never_updates_bit), "NONE")
	REMOTE_REAL(16, scale, &m_set_scale, "Input scale [0,1]", FLAG(_hs_remote_field_no_update_bit), 0.0f, 1.0f, 1000, 1.0f)
	REMOTE_LAYOUT(17, begin_vertical)
	REMOTE_LAYOUT(18, begin_horizontal)
	REMOTE_COMMAND_3(19, start, "sound_looping_start", "Play", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_object, &m_scale)
	REMOTE_COMMAND_2(20, set_alternate, "sound_looping_set_alternate", NULL, FLAG(_hs_remote_field_hidden_bit), &m_tag, &m_alternate)
	REMOTE_COMMAND_2(21, set_scale, "sound_looping_set_scale", NULL, FLAG(_hs_remote_field_hidden_bit), &m_tag, &m_scale)
	REMOTE_COMMAND_1(22, stop, "sound_looping_stop", "Stop", FLAG(_hs_remote_field_no_update_bit) | FLAG(_hs_remote_field_unchanged_after_update_bit), &m_tag)
	REMOTE_COMMAND_1(23, stop_immediately, "sound_looping_stop_immediately", NULL, FLAG(_hs_remote_field_no_update_bit) | FLAG(_hs_remote_field_unchanged_after_update_bit) | FLAG(_hs_remote_field_hidden_bit) | FLAG(_hs_remote_field_update_on_close_bit), &m_tag)
	REMOTE_LAYOUT(24, end)
	REMOTE_VALUE(25, alternate, bool, &m_set_alternate, "Play alternate tracks", FLAG(_hs_remote_field_constant_bit) | FLAG(_hs_remote_field_no_update_bit))
	REMOTE_LAYOUT(26, end)
	REMOTE_LAYOUT(27, end)
END_REMOTE_COMMANDS()

BEGIN_REMOTE_TAG_COMMANDS(30, damage_effect_commands, damage_effect)
	REMOTE_LAYOUT(31, begin_horizontal)
	REMOTE_COMMAND_1(33, play, "damage_players", "Play", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag)
	REMOTE_LAYOUT(34, end)
END_REMOTE_COMMANDS()

BEGIN_REMOTE_TAG_COMMANDS(37, sound_commands, sound)
	REMOTE_LAYOUT(39, begin_vertical)
	REMOTE_VALUE(40, effect, string, NULL, "Effect", FLAG(_hs_remote_field_never_updates_bit))
	REMOTE_STRING(41, object, NULL, "Object", FLAG(_hs_remote_field_never_updates_bit), "NONE")
	REMOTE_REAL(42, scale, NULL, "Input scale [0,1]", 0, 0.0f, 1.0f, 1000, 1.0f)
	REMOTE_LONG(43, count, NULL, "Count [1,16]", 0, 1, 16, 1)
	REMOTE_REAL(44, azimuth, NULL, "Azimuth [0,360]", 0, 0.0f, 360.0f, 360, 0.0f)
	REMOTE_LAYOUT(45, begin_horizontal)
	REMOTE_COMMAND_3(46, start, "sound_impulse_start", "Play", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_none, &m_scale)
	REMOTE_COMMAND_3(47, start_on_object, "sound_impulse_start", "Play on object", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_object, &m_scale)
	REMOTE_COMMAND_4(48, trigger, "sound_impulse_trigger", "Trigger", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_object, &m_scale, &m_count)
	REMOTE_COMMAND_4(49, start_effect, "sound_impulse_start_effect", "Play w/ Effect", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_object, &m_scale, &m_effect)
	REMOTE_COMMAND_3(50, start_3d, "sound_impulse_start_3d", "Play 3D", FLAG(_hs_remote_field_changed_after_update_bit), &m_tag, &m_azimuth, &m_scale)
	REMOTE_COMMAND_1(51, stop, "sound_impulse_stop", "Stop", FLAG(_hs_remote_field_no_update_bit) | FLAG(_hs_remote_field_unchanged_after_update_bit) | FLAG(_hs_remote_field_update_on_close_bit), &m_tag)
	REMOTE_LAYOUT(52, end)
	REMOTE_LAYOUT(53, end)
END_REMOTE_COMMANDS()

BEGIN_REMOTE_TAG_COMMANDS(56, sound_fx_commands, sound_effect_collection)
	REMOTE_LAYOUT(58, begin_vertical)
	REMOTE_VALUE(59, effect, string, NULL, "Effect", FLAG(_hs_remote_field_never_updates_bit))
	REMOTE_REAL(60, scale, &m_set_scale, "Input scale [0,1]", FLAG(_hs_remote_field_no_update_bit), 0.0f, 1.0f, 1000, 1.0f)
	REMOTE_LAYOUT(61, begin_horizontal)
	REMOTE_COMMAND_2(62, start, "sound_set_global_effect", "Start", FLAG(_hs_remote_field_changed_after_update_bit), &m_effect, &m_scale)
	REMOTE_COMMAND_2(63, set_scale, "sound_set_global_effect_scale", NULL, FLAG(_hs_remote_field_hidden_bit), &m_effect, &m_scale)
	REMOTE_LAYOUT(64, end)
	REMOTE_LAYOUT(65, end)
END_REMOTE_COMMANDS()

#undef REMOTE_COMMANDS_FILE
