#ifndef __GAME_ENGINE_MULTIPLAYER_SOUNDS_H__
#define __GAME_ENGINE_MULTIPLAYER_SOUNDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_sound_event_stop_reason;
struct s_game_engine_event_data;

/* ---------- prototypes */

void game_engine_on_announcer_sound_stop_proc(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason);
void game_engine_intialize_queued_sounds(void);
void game_engine_update_multiplayer_sound(void);
void game_engine_play_multiplayer_sound(long sound_tag_index, long delay_in_ticks, s_game_engine_event_data const *event_data, bool is_announcer);

#endif // __GAME_ENGINE_MULTIPLAYER_SOUNDS_H__
