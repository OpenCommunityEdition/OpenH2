/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_definitions.h"
#include "cseries/cseries_errors.h"
#include "editor/vocalization_string_editor.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_dialogue.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\ai_dialogue_definitions.cpp"

/* ---------- types */

struct vocalization_v1
{
	string_id vocalization_name;
	string_id parent_vocalization_name;
	short parent_index;
	short priority;
	long flags;
	byte pad10[0x8];
	short glance_type;
	short listener_glance_type;
	short perception_type;
	short pad1e;
	short animation_impulse;
	short overlap_priority;
	real sound_disallowed_delay;
	byte pad28[0xC];
	real allowable_queue_delay;
	real pre_delay;
	real notification_delay;
	real post_delay;
	real repeat_delay;
	real weight;
	short max_combat_status;
	real speaker_freeze_time;
	real listener_freeze_time;
	short speaker_emotion;
	short listener_emotion;
	real player_skip_fraction;
	real skip_fraction;
	char sample_line[256];
	byte pad164[0xC];
	tag_block responses;                          /* response */
	byte pad17c[0xC];
	tag_block vocalization_children;              /* vocalization_v1 */
};

/* ---------- prototypes */

static bool translate_vocalization_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *format_vocalization_pattern(long tag_index, tag_block *block, long element_index, char *string, long size);
static bool ai_dialogue_definitions_postprocess(long tag_index, bool for_editing);

/* ---------- tag definitions */

extern tag_block_definition g_null_block;
extern enum_definition style_attitude_enum;

enum_definition dialogue_type_enum = { k_dialogue_type_count, g_dialogue_names };

TAG_FLAGS(response_flags, k_response_flags_count)
{
	"nonexclusive",
	"trigger response"
};

GLOBAL_TAG_ENUM(response_type_enum, k_response_type_count)
{
	"friend",
	"enemy",
	"listener",
	"joint",
	"peer"
};

TAG_BLOCK(response_block, 20, sizeof(struct response), NULL, NULL, NULL)
{
	{ _field_string_id, "vocalization name", &g_vocalization_string_editor, 'sted' },
	{ _field_word_flags, "flags", &response_flags },
	{ _field_short_integer, "vocalization index (post process)*" },
	{ _field_enum, "response type", &response_type_enum },
	{ _field_short_integer, "dialogue index (import)*" },
	FIELD_TERMINATOR
};

TAG_ENUM(dialogue_glance_behavior_enum, 7)
{
	"NONE",
	"glance subject short",
	"glance subject long",
	"glance cause short",
	"glance cause long",
	"glance friend short",
	"glance friend long"
};

GLOBAL_TAG_ENUM(dialogue_priority_enum, k_dialogue_priority_count)
{
	"none",
	"recall",
	"idle",
	"comment",
	"idle_response",
	"postcombat",
	"combat",
	"status",
	"respond",
	"warn",
	"act",
	"react",
	"involuntary",
	"scream",
	"scripted",
	"death"
};

TAG_FLAGS(vocalization_flags, 3)
{
	"immediate",
	"interrupt",
	"cancel low priority"
};

GLOBAL_TAG_ENUM(dialogue_perception_type_enum, k_dialogue_perception_type_count)
{
	"none",
	"speaker",
	"listener"
};

GLOBAL_TAG_ENUM(dialogue_combat_status_enum, 10)
{
	"asleep",
	"idle",
	"alert",
	"active",
	"uninspected",
	"definite",
	"certain",
	"visible",
	"clear_los",
	"dangerous"
};

GLOBAL_TAG_ENUM(dialogue_animation_enum, k_dialogue_animation_count)
{
	"none",
	"shakefist",
	"cheer",
	"surprise-front",
	"surprise-back",
	"taunt",
	"brace",
	"point",
	"hold",
	"wave",
	"advance",
	"fallback"
};

GLOBAL_TAG_ENUM(dialogue_emotion_enum, 14)
{
	"none",
	"asleep",
	"amorous",
	"happy",
	"inquisitive",
	"repulsed",
	"disappointed",
	"shocked",
	"scared",
	"arrogant",
	"annoyed",
	"angry",
	"pensive",
	"pain"
};

static tag_field g_vocalization_fields_v1_5[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_5[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "", &g_null_block },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_5_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_5, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_5, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_5, "vocalization_definitions_block_5", 500, vocalization_definitions_block_5_field_sets, NULL, NULL, NULL, NULL);

static tag_field g_vocalization_fields_v1_4[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	{ _field_block, "children", &vocalization_definitions_block_5 },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_4[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "children", &vocalization_definitions_block_5 },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_4_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_4, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_4, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_4, "vocalization_definitions_block_4", 500, vocalization_definitions_block_4_field_sets, NULL, NULL, NULL, NULL);

static tag_field g_vocalization_fields_v1_3[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	{ _field_block, "children", &vocalization_definitions_block_4 },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_3[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "children", &vocalization_definitions_block_4 },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_3_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_3, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_3, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_3, "vocalization_definitions_block_3", 500, vocalization_definitions_block_3_field_sets, NULL, NULL, NULL, NULL);

static tag_field g_vocalization_fields_v1_2[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	{ _field_block, "children", &vocalization_definitions_block_3 },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_2[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "children", &vocalization_definitions_block_3 },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_2_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_2, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_2, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_2, "vocalization_definitions_block_2", 500, vocalization_definitions_block_2_field_sets, NULL, NULL, NULL, NULL);

static tag_field g_vocalization_fields_v1_1[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	{ _field_block, "children", &vocalization_definitions_block_2 },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_1[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "children", &vocalization_definitions_block_2 },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_1_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_1, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_1, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_1, "vocalization_definitions_block_1", 500, vocalization_definitions_block_1_field_sets, NULL, NULL, NULL, NULL);

static tag_field g_vocalization_fields_v1_0[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	FIELD_PAD(8),
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	FIELD_PAD(2),
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	FIELD_PAD(12),
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	FIELD_PAD(2),
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_long_string, "Sample line" },
	FIELD_PAD(12),
	{ _field_block, "reponses", &response_block },
	FIELD_PAD(12),
	{ _field_block, "children", &vocalization_definitions_block_1 },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_fields_v2_0[] =
{
	{ _field_string_id, "vocalization^" },
	{ _field_string_id, "parent vocalization", &g_vocalization_string_editor, 'sted' },
	{ _field_short_integer, "parent index*" },
	{ _field_enum, "priority", &dialogue_priority_enum },
	{ _field_long_flags, "flags", &vocalization_flags },
	{ _field_enum, "glance behavior#how does the speaker of this vocalization direct his gaze?", &dialogue_glance_behavior_enum },
	{ _field_enum, "glance recipient behavior#how does someone who hears me behave?", &dialogue_glance_behavior_enum },
	{ _field_enum, "perception type", &dialogue_perception_type_enum },
	{ _field_enum, "max combat status", &dialogue_combat_status_enum },
	{ _field_enum, "animation impulse", &dialogue_animation_enum },
	{ _field_enum, "overlap priority", &dialogue_priority_enum },
	{ _field_real, "sound repetition delay:minutes#Minimum delay time between playing the same permutation" },
	{ _field_real, "allowable queue delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "pre voc. delay:seconds#How long to wait to actually start the vocalization" },
	{ _field_real, "notification delay:seconds#How long into the vocalization the AI should be notified" },
	{ _field_real, "post voc. delay:seconds#How long speech is suppressed in the speaking unit after vocalizing" },
	{ _field_real, "repeat delay:seconds#How long before the same vocalization can be repeated" },
	{ _field_real, "weight:[0-1]#Inherent weight of this vocalization" },
	{ _field_real, "speaker freeze time#speaker won't move for the given amount of time" },
	{ _field_real, "listener freeze time#listener won't move for the given amount of time (from start of vocalization)" },
	{ _field_enum, "speaker emotion", &dialogue_emotion_enum },
	{ _field_enum, "listener emotion", &dialogue_emotion_enum },
	{ _field_real, "player skip fraction" },
	{ _field_real, "skip fraction" },
	{ _field_string_id, "Sample line" },
	{ _field_block, "reponses", &response_block },
	{ _field_block, "children", &vocalization_definitions_block_1 },
	FIELD_TERMINATOR
};

static tag_field_set vocalization_definitions_block_0_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_fields_v1_0, 0, translate_vocalization_v1_v2, sizeof(struct vocalization_v1)),
	TAG_FIELD_SET(g_vocalization_fields_v2_0, 0, NULL, sizeof(struct vocalization))
};

static TAG_BLOCK_WITH_FIELD_SETS(vocalization_definitions_block_0, "vocalization_definitions_block_0", 500, vocalization_definitions_block_0_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(vocalization_pattern_flags, k_pattern_flag_count)
{
	"subject visible",
	"cause visible",
	"friends present",
	"subject is speaker's target",
	"cause is speaker's target",
	"cause is player or speaker is player ally",
	"speaker is searching",
	"speaker is following player",
	"cause is primary player ally"
};

TAG_ENUM(speaker_type_enum, k_speaker_type_count)
{
	"subject",
	"cause",
	"friend",
	"target",
	"enemy",
	"vehicle",
	"joint",
	"squad",
	"leader",
	"joint_leader",
	"clump",
	"peer"
};

TAG_ENUM(dialogue_hostility_enum, k_dialogue_hostility_count)
{
	"NONE",
	"self",
	"neutral",
	"friend",
	"enemy",
	"traitor"
};

TAG_ENUM(pattern_damage_type_enum, 13)
{
	"NONE",
	"falling",
	"bullet",
	"grenade",
	"explosive",
	"sniper",
	"melee",
	"flame",
	"mounted weapon",
	"vehicle",
	"plasma",
	"needle",
	"shotgun"
};

TAG_ENUM(pattern_danger_level_enum, 9)
{
	"NONE",
	"broadly facing",
	"shooting near",
	"shooting at",
	"extremely close",
	"shield damage",
	"shield extended damage",
	"body damage",
	"body extended damage"
};

TAG_ENUM(pattern_actor_type_enum, 21)
{
	"NONE",
	"elite",
	"jackal",
	"grunt",
	"hunter",
	"engineer",
	"assassin",
	"player",
	"marine",
	"crew",
	"combat form",
	"infection form",
	"carrier form",
	"monitor",
	"sentinel",
	"none",
	"mounted weapon",
	"brute",
	"prophet",
	"bugger",
	"juggernaut"
};

TAG_ENUM(pattern_unit_type_enum, 25)
{
	"NONE",
	"player",
	"actor",
	"biped",
	"body",
	"vehicle",
	"projectile",
	"actor or player",
	"turret",
	"unit in vehicle",
	"unit in turret",
	"driver",
	"gunner",
	"passenger",
	"postcombat",
	"postcombat_won",
	"postcombat_lost",
	"player masterchief",
	"player dervish",
	"heretic",
	"majorly scary",
	"last man in vehicle",
	"male",
	"female",
	"grenade"
};

TAG_ENUM(pattern_spatial_relation_enum, k_pattern_spatial_count)
{
	"none",
	"very near (<1wu)",
	"near (<2.5wus)",
	"medium range (<5wus)",
	"far (<10wus)",
	"very far (>10wus)",
	"in front of",
	"behind",
	"above (delta>1 wu)",
	"below (delta>1 wu)"
};

TAG_FLAGS(pattern_condition_flags, 13)
{
	"asleep",
	"idle",
	"alert",
	"active",
	"uninspected orphan",
	"definite orphan",
	"certain orphan",
	"visible enemy",
	"clear los enemy",
	"dangerous enemy",
	"no vehicle",
	"vehicle driver",
	"vehicle passenger"
};

TAG_BLOCK(vocalization_patterns_block, 1000, sizeof(struct vocalization_pattern), NULL, format_vocalization_pattern, NULL)
{
	{ _field_enum, "dialogue type", &dialogue_type_enum },
	{ _field_short_integer, "vocalization index" },
	{ _field_string_id, "vocalization name", &g_vocalization_string_editor, 'sted' },
	{ _field_enum, "speaker type", &speaker_type_enum },
	{ _field_word_flags, "flags", &vocalization_pattern_flags },
	{ _field_enum, "listener/target#who/what am I speaking to/of?", &speaker_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_enum, "hostility#The relationship between the subject and the cause", &dialogue_hostility_enum },
	{ _field_enum, "damage type", &pattern_damage_type_enum },
	{ _field_enum, "danger level#Speaker must have danger level of at least this much", &pattern_danger_level_enum },
	{ _field_enum, "attitude", &style_attitude_enum },
	FIELD_PAD(4),
	{ _field_enum, "subject actor type", &pattern_actor_type_enum },
	{ _field_enum, "cause actor type", &pattern_actor_type_enum },
	{ _field_enum, "cause type", &pattern_unit_type_enum },
	{ _field_enum, "subject type", &pattern_unit_type_enum },
	{ _field_string_id, "cause ai type name" },
	{ _field_enum, "spatial relation#with respect to the subject, the cause is ...", &pattern_spatial_relation_enum },
	FIELD_PAD(2),
	{ _field_string_id, "subject ai type name" },
	FIELD_PAD(8),
	{ _field_long_flags, "Conditions", &pattern_condition_flags },
	FIELD_TERMINATOR
};

TAG_BLOCK(dialogue_data_block, k_dialogue_type_count, sizeof(struct dialogue_data), NULL, NULL, NULL)
{
	{ _field_short_integer, "start index (postprocess)*" },
	{ _field_short_integer, "length (postprocess)*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(involuntary_data_block, 100, sizeof(struct involuntary_data), NULL, NULL, NULL)
{
	{ _field_short_integer, "involuntary vocalization index*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_GROUP(ai_dialogue_globals, AI_DIALOGUE_DEFINITION_TAG, 1, sizeof(struct ai_dialogue_definitions), FLAG(_tag_group_can_be_reloaded_bit), NONE, ai_dialogue_definitions_postprocess)
{
	{ _field_block, "vocalizations", &vocalization_definitions_block_0 },
	{ _field_block, "patterns", &vocalization_patterns_block },
	FIELD_PAD(12),
	{ _field_block, "dialogue data", &dialogue_data_block },
	{ _field_block, "involuntary data", &involuntary_data_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool translate_vocalization_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	vocalization_v1 *old_vocalization = (vocalization_v1 *)old_elements;
	vocalization *new_vocalization = (vocalization *)new_elements;

	match_assert(THIS_FILE, 366, old_element_size==sizeof(struct vocalization_v1));
	match_assert(THIS_FILE, 367, new_element_size==sizeof(struct vocalization));
	match_assert(THIS_FILE, 368, old_count==1);
	match_assert(THIS_FILE, 369, new_count==1);

	new_vocalization->vocalization_name = old_vocalization->vocalization_name;
	new_vocalization->parent_vocalization_name = old_vocalization->parent_vocalization_name;
	new_vocalization->parent_index = old_vocalization->parent_index;
	new_vocalization->priority = old_vocalization->priority;
	new_vocalization->flags = old_vocalization->flags;
	new_vocalization->glance_type = old_vocalization->glance_type;
	new_vocalization->listener_glance_type = old_vocalization->listener_glance_type;
	new_vocalization->perception_type = old_vocalization->perception_type;
	new_vocalization->max_combat_status = old_vocalization->max_combat_status;
	new_vocalization->animation_impulse = old_vocalization->animation_impulse;
	new_vocalization->overlap_priority = old_vocalization->overlap_priority;
	new_vocalization->sound_disallowed_delay = old_vocalization->sound_disallowed_delay;
	new_vocalization->allowable_queue_delay = old_vocalization->allowable_queue_delay;
	new_vocalization->pre_delay = old_vocalization->pre_delay;
	new_vocalization->notification_delay = old_vocalization->notification_delay;
	new_vocalization->post_delay = old_vocalization->post_delay;
	new_vocalization->repeat_delay = old_vocalization->repeat_delay;
	new_vocalization->weight = old_vocalization->weight;
	new_vocalization->speaker_freeze_time = old_vocalization->speaker_freeze_time;
	new_vocalization->listener_freeze_time = old_vocalization->listener_freeze_time;
	new_vocalization->speaker_emotion = old_vocalization->speaker_emotion;
	new_vocalization->listener_emotion = old_vocalization->listener_emotion;
	new_vocalization->player_skip_fraction = old_vocalization->player_skip_fraction;
	new_vocalization->skip_fraction = old_vocalization->skip_fraction;
	new_vocalization->sample_line = string_id_new(old_vocalization->sample_line);
	new_vocalization->responses = old_vocalization->responses;
	new_vocalization->vocalization_children = old_vocalization->vocalization_children;

	return true;
}

static char *format_vocalization_pattern(long tag_index, tag_block *block, long element_index, char *string, long size)
{
	csstrnzcpy(string, "", size);

	if (block)
	{
		vocalization_pattern *pattern = TAG_BLOCK_GET_ELEMENT(block, element_index, vocalization_pattern);

		if (pattern->dialogue_type != NONE && pattern->dialogue_type < k_dialogue_type_count && pattern->vocalization_name != NONE && pattern->vocalization_name != _string_id_empty_string)
		{
			char name_buffer[128];
			char const *name = string_id_get_string(pattern->vocalization_name, name_buffer);

			if (name)
			{
				csnzprintf(string, size, "%s/%s", g_dialogue_names[pattern->dialogue_type], name);
			}
			else
			{
				csnzprintf(string, size, "%s/invalid", g_dialogue_names[pattern->dialogue_type]);
			}
		}
		else if (pattern->dialogue_type != NONE && pattern->dialogue_type < k_dialogue_type_count)
		{
			csnzprintf(string, size, "%s/NONE", g_dialogue_names[pattern->dialogue_type]);
		}
		else
		{
			csnzprintf(string, size, "Invalid");
		}
	}

	return string;
}

static short vocalization_find_by_name(ai_dialogue_definitions *dialogue_globals, string_id vocalization_name)
{
	short result = NONE;

	for (short i = 0; i < dialogue_globals->vocalizations.count; i++)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, i, struct vocalization);

		if (vocalization->vocalization_name == vocalization_name)
		{
			result = i;
			break;
		}
	}

	return result;
}

/* moves the children of a vocalization, and theirs, to the end of the block of all vocalizations */
static bool flatten_vocalization_children(tag_block *vocalizations, tag_block *block, short vocalization_index, short parent_index)
{
	bool success = true;
	tag_block *children_block = &TAG_BLOCK_GET_ELEMENT(block, vocalization_index, vocalization)->vocalization_children;

	for (short count = (short)children_block->count; count > 0; count--)
	{
		vocalization *child_vocalization = TAG_BLOCK_GET_ELEMENT(children_block, 0, vocalization);
		long new_index;

		child_vocalization->parent_index = NONE;
		new_index = tag_block_add_element(vocalizations);

		/* the block may have moved */
		if (block == vocalizations)
		{
			children_block = &TAG_BLOCK_GET_ELEMENT(block, vocalization_index, vocalization)->vocalization_children;
		}

		if (new_index != NONE)
		{
			vocalization *new_vocalization = TAG_BLOCK_GET_ELEMENT(vocalizations, new_index, vocalization);

			*new_vocalization = *child_vocalization;
			new_vocalization->responses.address = NULL;
			new_vocalization->responses.count = 0;
			if (child_vocalization->responses.count > 0)
			{
				tag_block_move(&new_vocalization->responses, &child_vocalization->responses);
			}
			new_vocalization->vocalization_children.address = NULL;
			new_vocalization->vocalization_children.count = 0;
			new_vocalization->parent_index = parent_index;

			if (child_vocalization->vocalization_children.count > 0)
			{
				success = flatten_vocalization_children(vocalizations, children_block, 0, (short)new_index);
				if (!success)
				{
					break;
				}

				if (block == vocalizations)
				{
					children_block = &TAG_BLOCK_GET_ELEMENT(block, vocalization_index, vocalization)->vocalization_children;
				}
			}

			match_assert(THIS_FILE, 799, child_vocalization->vocalization_children.count == 0);
			tag_block_delete_element(children_block, 0);
		}
		else
		{
			error(_error_silent, "AI ERROR: Failure allocating AI vocalization blocks (tell damian)");
			success = false;
			break;
		}
	}

	match_assert(THIS_FILE, 807, children_block->count == 0);

	return success;
}

static bool flatten_vocalizations(ai_dialogue_definitions *dialogue_globals)
{
	bool success = true;
	short count = (short)dialogue_globals->vocalizations.count;

	for (short i = 0; i < count; i++)
	{
		TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, i, vocalization)->parent_index = NONE;
		success = flatten_vocalization_children(&dialogue_globals->vocalizations, &dialogue_globals->vocalizations, i, i);
		if (!success)
		{
			break;
		}
	}

	return success;
}

static bool resolve_vocalization_names(ai_dialogue_definitions *dialogue_globals)
{
	for (short i = 0; i < dialogue_globals->vocalizations.count; i++)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, i, struct vocalization);

		if (vocalization->parent_vocalization_name != _string_id_empty_string)
		{
			vocalization->parent_index = vocalization_find_by_name(dialogue_globals, vocalization->parent_vocalization_name);
		}
		else if (vocalization->parent_index != NONE)
		{
			vocalization->parent_vocalization_name = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization->parent_index, struct vocalization)->vocalization_name;
		}

		for (short j = 0; j < vocalization->responses.count; j++)
		{
			response *response = TAG_BLOCK_GET_ELEMENT(&vocalization->responses, j, struct response);

			if (!TEST_BIT(response->flags, _response_trigger_bit))
			{
				response->vocalization_index = vocalization_find_by_name(dialogue_globals, response->vocalization_name);
			}
			else
			{
				response->vocalization_index = NONE;
			}
		}
	}

	for (short i = 0; i < dialogue_globals->patterns.count; i++)
	{
		vocalization_pattern *pattern = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->patterns, i, vocalization_pattern);

		if (pattern->vocalization_name != _string_id_empty_string)
		{
			pattern->vocalization_index = vocalization_find_by_name(dialogue_globals, pattern->vocalization_name);
		}
	}

	return true;
}

static bool ai_dialogue_definitions_postprocess(long tag_index, bool for_editing)
{
	ai_dialogue_definitions *dialogue_globals = (ai_dialogue_definitions *)tag_get(AI_DIALOGUE_DEFINITION_TAG, tag_index);

	if (!for_editing)
	{
		short last_dialogue_type = NONE;

		if (flatten_vocalizations(dialogue_globals))
		{
			resolve_vocalization_names(dialogue_globals);
		}

		tag_block_resize(&dialogue_globals->dialogue_data, k_dialogue_type_count);
		for (short i = 0; i < k_dialogue_type_count; i++)
		{
			dialogue_data *data = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->dialogue_data, i, dialogue_data);

			data->start_index = NONE;
			data->length = 0;
		}

		for (short i = 0; i < dialogue_globals->patterns.count; i++)
		{
			vocalization_pattern *pattern = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->patterns, i, vocalization_pattern);

			if (pattern->dialogue_type >= 0 && pattern->dialogue_type < dialogue_globals->dialogue_data.count)
			{
				dialogue_data *data = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->dialogue_data, pattern->dialogue_type, dialogue_data);

				if (last_dialogue_type != pattern->dialogue_type && data->start_index != NONE)
				{
					match_vwarn(THIS_FILE, 923, FALSE, "AI WARNING: Vocalization patterns of the same dialogue type must be contiguous!");
				}

				if (data->start_index == NONE)
				{
					data->start_index = i;
				}
				data->length++;
			}

			last_dialogue_type = pattern->dialogue_type;
		}
	}

	if (tag_block_resize(&dialogue_globals->involuntary_data, k_involuntary_vocalization_count))
	{
		for (short i = 0; i < k_involuntary_vocalization_count; i++)
		{
			involuntary_data *data = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->involuntary_data, i, involuntary_data);

			data->vocalization_index = vocalization_find_by_name(dialogue_globals, g_involuntary_vocalization_names[i]);
		}
	}

	return true;
}

#endif // TAG_BUILD
