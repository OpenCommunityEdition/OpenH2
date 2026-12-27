#ifndef __IMPORT_SOUND_COMMANDS_H__
#define __IMPORT_SOUND_COMMANDS_H__
#pragma once

/* ---------- prototypes */

long string_list_find(char const *string, long string_count, char const *string_list[]);
void reimport_sound_tags(char **arguments);
void reimport_sounds_single(char **arguments);
void import_sounds_single(char **arguments);
void import_sounds_one_shot(char **arguments);
void import_sounds_single_layer(char **arguments);
void import_sounds_single_mixed(char **arguments);
void import_sounds_multi_layer(char **arguments);
void import_sounds_looping(char **arguments);
void import_sounds_looping_scenery(char **arguments);
void import_sounds_music(char **arguments);

/* ---------- globals */

extern char const *g_split_sound_options[];

#endif // __IMPORT_SOUND_COMMANDS_H__
