#ifndef __AI_DIALOGUE_QUEUE_H__
#define __AI_DIALOGUE_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct ai_information_packet;

/* ---------- prototypes */

void ai_dialogue_queue_vocalization_interrupted(long unit_index, long record_index);
void ai_dialogue_queue_update(void);
void ai_dialogue_queue_handle_object_deleted(long object_deleted_index);
void ai_dialogue_queue_handle_unit_death(long unit_index);
void ai_dialogue_queue_obsess(long unit_index);
void ai_dialogue_render_queue(void);
void ai_dialogue_initialize_queues(void);
real ai_dialogue_queue_unit_vocalization_weight(long unit_index, short vocalization_index);
void ai_dialogue_queue_vocalization_finished(long unit_index, long record_index);
void ai_dialogue_queue_vocalization_notify(long unit_index, long record_index, ai_information_packet *ai_information);
long ai_queue_dialogue(long unit_index, short vocalization_index, long sound_definition_index, long desired_start_time, long responding_to_record_index, ai_information_packet *ai_packet);

#endif // __AI_DIALOGUE_QUEUE_H__
