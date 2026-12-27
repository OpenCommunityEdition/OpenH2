#ifndef __DATA_MINING_H__
#define __DATA_MINING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The indices of the event table; some of its names differ. */
enum e_data_mine_event
{
	_event_texture_stab = 0,
	_event_generic_text_location,
	_event_actor_behavior_change,
	_event_multiplayer_death,
	_event_multiplayer_game_start,
	_event_multiplayer_game_finish,
	_event_multiplayer_statistics,
	_event_game_crash,
	_event_sp_game_start,
	_event_sp_game_finish,
	_event_sp_game_map_reset,
	_event_sp_game_level_completed,
	_event_sp_game_checkpoint_save,
	_event_sp_game_checkpoint_load,
	_event_sp_game_player_death,
	_event_sp_game_actor_death_by_player,
	_event_sp_game_player_status,
	_event_sp_debug_menu_prompt,
	_event_sp_audio_scripted_sound_start,
	_event_sp_audio_scripted_sound_stop,
	_event_sp_audio_scripted_looping_sound_start,
	_event_sp_audio_scripted_looping_sound_stop,
	_event_sp_audio_unit_speech,
	_event_sp_game_equipment_pickup,
	_event_sp_game_weapon_pickup,
	_event_sp_game_ammo_pickup,
	_event_sp_game_grenade_pickup,
	_event_sp_game_weapon_reload,
	_event_sp_game_weapon_switch,
	_event_sp_unit_dialogue,
	_event_network_event_gamma,
	_event_qos_service_new,
	_event_map_loaded,
	_event_file_upload,
	_event_matchmaking_player_result
};

/* ---------- forward declarations */

enum e_data_mine_data_type;
enum e_online_nat_type;
enum e_xml_record_parse_result;
enum e_network_event_level;
struct s_file_reference;

struct player_datum;
union real_argb_color;
union real_point3d;
struct s_damage_aftermath_result_data;
struct s_data_mine_data_file_header;
struct s_data_mine_record;
struct s_game_variant;
struct s_mp_player_status;
struct s_player_positions_2;
struct s_record_data_type_member_description;
struct s_sp_player_death_3;
struct s_sp_player_status_3;
struct s_transport_qos_result;
struct s_unit_speech;
struct s_weapon_status;

/* ---------- types */

/* What a machine reports about one of its players after a matchmaking game. */
struct s_data_mine_matchmaking_player_result
{
	unsigned __int64 game_instance;
	long host_index;
	long peer_index;
	long hopper;
	long score;
	long standing;
	long player_experience;
	long player_experience_delta;
	long player_skill_level;
	long player_games_played_increment;
	long player_games_completed_increment;
	long player_games_won_increment;
	long team_index;
	long team_score;
	long team_standing;
	char xuid[64];
	char gamertag[64];
};

/* ---------- prototypes */

void data_mine_initialize(void);
void data_mine_dispose(void);
void data_mine_initialize_for_new_map(void);
void data_mine_dispose_from_old_map(void);
void data_mine_initialize_for_new_structure_bsp(void);
void data_mine_dispose_from_old_structure_bsp(void);
void data_mine_update(void);
void data_mine_render_mission_segment(void);
void data_mine_get_global_values(void);
void data_mine_insert(e_data_mine_event event, void *data);
void data_mine_upload_to_debug_server(void);
void data_mine_render(void);
void data_mine_set_mission_segment(char const *mission_segment);
void data_mine_set_user_experience_setting(char const *user_experience);
void data_mine_insert_memory_usage(char const *description, long size);
void data_mine_insert_generic_text_position(char const *text);
void data_mine_insert_stab(e_data_mine_event event, char const *tag_name);
void data_mine_insert_behavior(long actor_index, short behavior_index);
void data_mine_insert_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data);
void data_mine_insert_multiplayer_game_options(bool game_start, s_game_variant const *variant);
void data_mine_insert_multiplayer_statistics(long const *player_indices, long player_count);
void data_mine_insert_game_crash(void);
void get_player_position(long player_index, real_point3d *position);
void get_player_positions(s_player_positions_2 *player_positions);
void data_mine_insert_single_player_game_options(e_data_mine_event event);
void data_mine_insert_sp_map_reset(void);
void data_mine_insert_sp_level_completed(void);
void get_weapon_status(long weapon_index, s_weapon_status *weapon_status);
void get_sp_player_status(player_datum *player, s_sp_player_status_3 *player_status);
void get_mp_player_status(player_datum *player, s_mp_player_status *mp_player_status);
void data_mine_insert_sp_player_status(void);
void data_mine_insert_sp_checkpoint_save(void);
void data_mine_insert_sp_checkpoint_load(void);
void fill_player_death_with_killer_data(s_sp_player_death_3 *player_death, long unit_index, s_damage_aftermath_result_data const *result_data);
void fill_player_death_with_player_data(s_sp_player_death_3 *player_death, long unit_index);
void data_mine_insert_sp_player_death(long unit_index, s_damage_aftermath_result_data const *result_data);
void data_mine_insert_sp_actor_death_by_player(long unit_index, s_damage_aftermath_result_data const *result_data);
void data_mine_insert_sp_audio_event(e_data_mine_event audio_event, long definition_index, long object_index, real scale);
void data_mine_insert_equipment_event(e_data_mine_event equipment_event, long player_index, long definition_index);
void data_mine_insert_network_event(e_network_event_level event_level, char const *event_text);
void data_mine_insert_qos_service(s_transport_qos_result const *qos_result, e_online_nat_type nat_type);
void data_mine_insert_map_loaded_event(wchar_t const *map_name);
void data_mine_upload_matchmaking_player_results(s_data_mine_matchmaking_player_result const *player_result);
void insert_unit_dialogue_data_mine_event(long unit_index, s_unit_speech const *speech, bool spoken);
bool data_mine_active(void);
void data_mine_display_session_data(void);
bool data_mine_has_data_files_to_upload_to_debug_server(void);
bool data_mine_uploading_files(void);
long data_mine_uploading_file_percent(void);
bool data_mine_contains_records(void);
bool data_mine_playback_active(void);
bool data_mine_displaying_event(e_data_mine_event event);
void data_mine_enable(bool setting);
void data_mine_display_disk_writes(bool display);
void data_mine_display_mission_segment(bool display);
void data_mine_playback_last(void);
void data_mine_playback_exit(void);
void data_mine_playback(char const *name);
void data_mine_list_events(void);
void data_mine_show_tracked_events(void);
void data_mine_show_displayed_events(void);
void data_mine_track_event(char const *command);
void data_mine_display_event(char const *command);
void fill_data_mine_record(s_data_mine_record *new_record, e_data_mine_event event, void *data);
void data_mine_open_debug_menu(void);
void data_mine_set_user_experience_setting_and_close_debug_menu(char const *setting);
void verify_data_type_description_table(void);
void verify_event_description_table(void);
void create_data_mining_upload_cache_directory(void);
void create_data_mining_directory(void);
void data_mine_initialize_game_time_start(void);
void data_mine_timed_flush(void);
void data_mine_run_update_procs(void);
void data_mine_initialize_record_storage(void);
void data_mine_get_archive_file_name(char *archive_file_name, long archive_file_name_size, long file_index);
void build_data_file_name(char *out, long out_size, long file_index);
void data_mine_upload_file_internal(char const *file_path);
void build_data_mining_file_path(char const *file_name, char *file_path);
void data_mine_purge_session_data_files(void);
void add_data_mine_cache_files_to_zip(void *zf);
void add_stale_data_mining_files_to_zip(void *zf);
bool data_mine_add_file_to_zip(void *zf, s_file_reference *file);
long data_mine_archive(char const *archive_file_name);
void data_mine_flush_and_upload_to_debug_server(void);
bool data_mine_write_data_file_header(s_file_reference *data_mine_file);
long extract_build_number_from_build_string(char const *build_string);
bool data_mine_read_data_file_header(s_file_reference *data_mine_file_reference, s_data_mine_data_file_header *data_file_header);
bool data_mine_read_record_data_file(s_file_reference *data_mine_file_reference, s_data_mine_data_file_header *data_file_header, unsigned long record_index);
bool data_mine_flush_name(char const *name);
bool data_mine_flush(void);
bool data_mine_load_data_file(s_file_reference *data_mine_file_reference);
bool get_event_index_by_command(char const *command, long *index);
bool get_event_index_by_description(char const *command, long *index);
void print_event_list(bool tracked_events, bool displayed_events, bool all_events);
e_data_mine_data_type get_data_type_by_event(e_data_mine_event event);
bool fixup_record_event_index(s_data_mine_record *record, char event_table[][64], long event_count);
bool fixup_record_data_type_index(s_data_mine_record *record, char data_type_table[][64], long *data_type_size_table, long data_type_count);
void print_matching_event_commands(char const *command);
bool data_mine_load_xml_file(char const *xml_file);
long get_non_gamma_data_mine_record_count(void);
bool data_mine_write_records_bcp_xml(s_file_reference *out_bcp_file_reference, s_file_reference *out_xml_file_reference);
bool data_mine_write_records_xml(s_file_reference *out_file_reference);
bool write_xml_file_header(s_file_reference *out_file);
bool write_xml_file_footer(s_file_reference *out_file);
bool read_xml_file_header(s_file_reference *in_file, unsigned long *file_position);
bool read_xml_file_footer(s_file_reference *in_file, unsigned long *file_position);
bool write_xml_record_header(s_file_reference *out_file, s_data_mine_record *record, unsigned long record_id);
bool write_xml_record_data(s_file_reference *out_file, s_data_mine_record *record);
bool write_xml_member_data(s_file_reference *out_file, s_record_data_type_member_description *member, void *data);
bool write_xml_record_footer(s_file_reference *out_file);
e_xml_record_parse_result read_xml_record_header(s_file_reference *in_file, unsigned long *file_position, s_data_mine_record *record, unsigned long record_index);
bool skip_to_xml_record_footer(s_file_reference *in_file, unsigned long *file_position);
bool read_xml_record_footer(s_file_reference *in_file, unsigned long *file_position);
bool read_xml_record_data_header(s_file_reference *in_file, unsigned long *file_position);
bool read_xml_record_data(s_file_reference *in_file, unsigned long *file_position, s_data_mine_record *record);
bool read_xml_member_data(s_file_reference *in_file, unsigned long *file_position, s_record_data_type_member_description *member, void *data);
bool read_xml_record_data_footer(s_file_reference *in_file, unsigned long *file_position);
bool read_xml_line_from_file(s_file_reference *in_file, unsigned long *in_file_position, char *out_buffer);
bool get_member_type_from_xml_line(char const *xml_line, char *out_buffer);
bool get_value_by_name_from_xml_line(char const *xml_line, char const *keyword, char *out_buffer);
bool get_value_from_xml_line(char const *xml_line, char const *keyword, char *out_buffer);
bool read_xml_tag_and_advance_file_position(s_file_reference *in_file, unsigned long *in_file_position, char const *xml_tag);
void render_multiplayer_death(s_data_mine_record *record, real_argb_color const *color);
void render_actor_behavior_change(s_data_mine_record *record, real_argb_color const *color);
void render_debug_sphere_at_position(s_data_mine_record *record, real_argb_color const *color);
bool data_mine_tracking_event(e_data_mine_event event);
void data_mine_upload_file(char const *name, char const *filename);
long data_mine_upload_debug_init(long maximum_file_count, s_file_reference *out_file_list);
void data_mine_upload_debug_cleanup(void);
char const *data_mine_get_mission_segment(void);

/* ---------- globals */

extern bool g_data_mine_delete_uploaded_zip_files;
extern unsigned long g_sp_debug_menu_update_interval;
extern unsigned long g_sp_player_update_interval;

#endif // __DATA_MINING_H__
