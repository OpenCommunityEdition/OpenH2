"""Supplement marked MCC units with Vista declarations in a private build directory.

The original source files are untouched. Replacement headers in the MCC include
directory take precedence over generated headers, then unmodified Vista headers.
"""
from pathlib import Path
import re


VISTA = Path("versions/07.08.24.1808/source")
MARKER = '#include "mcc/vista.h"'
ASSERT_ROOT = r'c:\\mcc\\main\\h2\\prjh2a2\\original\\source'
INCLUDES = re.compile(r'^\s*#\s*include\s+"([\w./-]+)"', re.MULTILINE)
ID = re.compile(r'\b_string_id_\w+')
ID_FILE = 'tag_files/string_ids.h'


def assert_paths(text):
    text = text.replace(r'e:\\h2v\\main\\source', ASSERT_ROOT)
    return re.sub(r'(#define \S+\s+")\.\.(\\\\)', lambda m: m[1] + ASSERT_ROOT + m[2], text)


def adapt_header(name, text):
    text = assert_paths(text).replace("__asm int 3;", "__debugbreak();")
    if name in ("animations/animation_manager.h", "animations/animation_definitions.h"):
        # MCC passes the table capacity as a qword and compares it unsigned at 0x180e872cc.
        text = text.replace("unsigned long model_node_indices_to_animation_node_indices_count",
                            "size_t model_node_indices_to_animation_node_indices_count")
    if name == "ai/path.h":
        # ai_debug_render_failed_link compares the full dword before reading the sector index.
        text = text.replace("struct path_step_source\n{\n\tshort type;", "struct path_step_source\n{\n\tlong type;")
    if name == "math/color_math.h":
        text = text.replace("union real_rgb_color\n{\n\treal n[3];", "union real_rgb_color\n{")
        text = text.replace("union real_argb_color\n{\n\treal n[4];", "union real_argb_color\n{")
    if name == "main/main.h":
        text = text.replace("void main_kick_startup_masking_sequence(", "bool main_kick_startup_masking_sequence(")
    if name == "networking/network_memory.h":
        # network_heap_allocate_block checks all 64 bits of the fourth argument.
        text = text.replace("long block_type, long block_size);", "long block_type, size_t block_size);")
    if name == "objects/damage_owner.h":
        # The grenade placement code sign-extends the unit's team and stores a full dword.
        text = text.replace("short damage_owner_team_index;\n\tshort pad;", "long damage_owner_team_index;")
    if name == "networking/network_utilities.h":
        # The profiler indexes 26 event types, 21 entity creations and 21 entity updates.
        start = text.index("\t_bandwidth_usage_type_simulation_event,")
        end = text.index("\tk_bandwidth_usage_type_count", start)
        text = text[:start] + """\t_bandwidth_usage_type_simulation_event = 3,
\t_bandwidth_usage_type_simulation_entity_creation = 29,
\t_bandwidth_usage_type_simulation_entity_update = 50,
""" + text[end:]
        text = text.replace("k_bandwidth_usage_type_count\n", "k_bandwidth_usage_type_count = 71\n")
        text = text.replace("e_bandwidth_usage_type usage_type, c_bitstream *bitstream",
                            "e_bandwidth_usage_type usage_type, long direction, c_bitstream *bitstream")
    if name == "sound/game_sound_definitions.h":
        text = text.replace("static real_decibel const k_maximum_sound_gain_db = { 0.0f };",
                            "extern real_decibel const k_maximum_sound_gain_db;")
        text = text.replace("static real_decibel const k_minimum_sound_gain_db = { -64.0f };",
                            "extern real_decibel const k_minimum_sound_gain_db;")
    if name == "networking/messages/network_messages_simulation_synchronous.h":
        text = text.replace("struct simulation_update update;", "long my_number;\n\tstruct simulation_update update;")
        text = text.replace("\tbool out_of_sync;\n", "")
        text = text.replace("player_action user_actions[k_number_of_users];",
                            "player_action user_actions[k_number_of_users];\n"
                            "\tunsigned long global_flags;\n\tlong ack_start;\n\tunsigned long ack_mask[8];")
        text += '\nstatic_assert(sizeof(s_network_message_synchronous_update) == 0x14B8);\n'
        text += 'static_assert(sizeof(s_network_message_synchronous_actions) == 0x1B8);\n'
    if name == "networking/messages/network_message_handler.h":
        for kind in ("actions", "update"):
            text = text.replace(f"void handle_synchronous_{kind}(long channel_index,",
                                f"void handle_synchronous_{kind}(long channel_index, transport_address const *incoming_address,")
    if name == "simulation/simulation_view.h":
        text = text.replace("bool handle_synchronous_update(struct simulation_update const *update);",
                            "bool handle_synchronous_update(struct s_network_message_synchronous_update const *message);")
        text = text.replace("bool handle_synchronous_actions(long action_number, long client_update_number, bool out_of_sync, unsigned long valid_user_mask, player_action const *user_actions);",
                            "bool handle_synchronous_actions(struct s_network_message_synchronous_actions const *message);")
    if name == "networking/messages/network_message_gateway.h":
        text = text.replace("virtual bool receive_out_of_band_packet(transport_address const *incoming_address, c_bitstream *packet);",
                            "virtual bool receive_out_of_band_packet(transport_address const *incoming_address, c_bitstream *packet);\n"
                            "\tvirtual unsigned long get_last_receive_time() const;")
    if name == "networking/messages/network_message_handler.h":
        text = text.replace("void handle_out_of_band_message(",
                            "static void h2a2_send_session(transport_address const *incoming_address);\n\tvoid handle_out_of_band_message(")
    if name == "networking/transport/transport_endpoint_winsock.h":
        text = text.replace("unsigned int socket;", "size_t socket;")
        text = text.replace("short type;\n};", "short type;\n\tword port;\n};")
        text += '\nstatic_assert(sizeof(transport_endpoint) == 16);\n'
    if name == "networking/transport/transport.h":
        text = text.replace("dword ipv4_address;", "dword ipv4_address;\n\t\tunsigned __int64 host_address;")
    if name == "networking/transport/transport_private.h":
        text = text.replace("XBOX_MAXIMUM_PAYLOAD_SIZE = 1264", "XBOX_MAXIMUM_PAYLOAD_SIZE = 1192")
    if name == "networking/messages/network_messages.h":
        text = text.replace("struct s_network_message_session_boot\n{\n\ts_transport_secure_identifier session_id;",
                            "struct s_network_message_session_boot\n{\n\ts_transport_secure_identifier session_id;\n\tbyte boot_reason;")
        text = text.replace("s_transport_secure_address boot_peer_address;",
                            "s_transport_secure_address boot_peer_address;\n\tbyte boot_reason;")
        text = text.replace("bool peer_map_updated;",
                            "bool peer_s3d_map_updated;\n\tsigned char peer_s3d_map_status;\n\tbool peer_map_updated;")
        text = text.replace("bool peer_in_session;", "bool peer_in_session;\n\tbool peer_connection_state_is_established;")
        # Session parameter message sizes agree between registration and channel dispatch.
        for kind, start, count in (("update", "long incremental_update_number;", "0x22D0 - 16"),
                                   ("request", "s_transport_secure_identifier session_id;", "0x1110 - 8")):
            offset = text.index(start, text.index("struct s_network_message_parameters_" + kind + "\n{")) + len(start)
            text = text[:offset] + "\n\tbyte unknown[" + count + "];" + text[text.index("\n};", offset):]
        text += '\nstatic_assert(sizeof(s_network_message_membership_update) == 0x3A78);\n'
        text = text.replace("_network_message_broadcast_search,", "_network_message_broadcast_search,\n\t_network_message_directed_search,")
        text = text.replace("\t_network_message_synchronous_join,\n\t_network_message_synchronous_gamestate,\n", "")
        text = text.replace("struct s_network_message_connect_request\n{",
                            "struct s_network_message_connect_request\n{\n\ts_transport_secure_identifier session_id;")
    if name == "networking/delivery/network_channel.h":
        text = "struct s_transport_secure_identifier;\n" + text
        text = text.replace("void open(transport_address const *remote_address, bool initiate_connection);",
                            "void open(transport_address const *remote_address, s_transport_secure_identifier const *session_id, bool initiate_connection);")
    if name == "networking/delivery/network_channel.h":
        text = '#include "networking/transport/transport_security.h"\n' + text
        text = text.replace("transport_address m_remote_address;",
                            "transport_address m_remote_address;\n\ts_transport_secure_identifier m_session_id;")
        text = text.replace("bool get_remote_address(transport_address *address) const",
                            "bool get_remote_address(transport_address *address, s_transport_secure_identifier *session_id = NULL) const")
        text = text.replace("*address = m_remote_address;",
                            "*address = m_remote_address;\n\t\t\tif (session_id)\n\t\t\t\t*session_id = m_session_id;")
    if name == "networking/delivery/network_connection.h":
        # MCC sliding windows occupy 0x28 bytes in the connection and the message queue.
        for direction in ("incoming", "outgoing"):
            window = f"c_sliding_window m_{direction}_window;"
            text = text.replace(window, f"alignas(8) {window}\n\tbyte m_unknown_after_{direction}_window[0x28 - sizeof(c_sliding_window)];")
    if name == "sound/sound_definitions.h":
        text = text.replace("long cache_block_index;", "long uncompressed_sample_size;\n\tlong cache_block_index;")
    if name == "sound/sound_cache_file_definitions.h":
        text = text.replace("geometry_block_info block_info;", "geometry_block_info block_info[k_language_count];")
    if name == "networking/transport/transport_security.h":
        text = text.replace("byte data[6];", "byte data[8];")
    if name == "networking/session/network_observer.h":
        text = text.replace("virtual bool attempt_channel_reconnection(",
                            "virtual bool attempt_channel_connection(long observer_index) const = 0;\n\tvirtual bool attempt_channel_reconnection(")
    if name in ("networking/session/network_session.h", "simulation/simulation_watcher.h"):
        text = text.replace("virtual bool attempt_channel_reconnection(",
                            "virtual bool attempt_channel_connection(long observer_index) const;\n\tvirtual bool attempt_channel_reconnection(")
    if name == "networking/delivery/network_channel.h":
        text = text.replace('network_channel.h", 514,', 'network_channel.h", 510,')
    if name == "sound/sound_definitions.h":
        text = text.replace("struct looping_sound_definition\n{", "struct looping_sound_definition\n{\n\ttag_reference remastered_sound;")
    if name in ("networking/session/network_session.h", "networking/logic/network_session_interface.h"):
        text = "struct s_mcc_game_variant;\nstruct game_player_options;\n" + text
        text = text.replace("network_squad_session_set_coop_game_options(e_campaign_id campaign_id, e_map_id map_id, wchar_t const *scenario_path);",
                            "network_squad_session_set_coop_game_options(s_halo_guid const &campaign_id, s_halo_guid const &mcc_map_id, wchar_t const *scenario_path, game_player_options const *players);")
        text = text.replace("network_squad_session_set_map(e_campaign_id campaign_id, e_map_id map_id,",
                            "network_squad_session_set_map(s_halo_guid const &campaign_id, s_halo_guid const &mcc_map_id,")
        text = text.replace("network_squad_session_set_game_variant(s_game_variant const *variant);",
                            "network_squad_session_set_game_variant(s_game_variant const *variant, s_mcc_game_variant const *mcc_variant);")
        text = text.replace("leader_request_parameters_set_map(e_campaign_id campaign_id, e_map_id map_id,",
                            "leader_request_parameters_set_map(s_halo_guid const &campaign_id, s_halo_guid const &mcc_map_id,")
        text = text.replace("bool leader_request_parameters_set_variant(s_game_variant const *game_variant);",
                            "bool leader_request_parameters_set_variant(s_game_variant const *game_variant, s_mcc_game_variant const *mcc_variant);\n"
                            "\tbool host_parameters_set_persistent_players(game_player_options const *players);")
    if name in ("networking/session/network_session.h", "networking/logic/network_session_interface.h",
                "interface/user_interface_networking.h"):
        text = "struct s_halo_guid;\n" + text
        text = text.replace("get_map(e_campaign_id *campaign_id, e_map_id *map_id,",
                            "get_map(s_halo_guid *mcc_campaign_id, s_halo_guid *mcc_map_id,")
    text = text.replace("operator new(unsigned int size", "operator new(size_t size")
    if name == "camera/observer.h":
        # observer_update_command compares the relative identifier at 0x84.
        # observer_set_camera resets the timer at 0x8C and parameter timers at 0x98.
        text = text.replace("110.0f * k_degrees_to_radians;", "120.0f * k_degrees_to_radians;")
        text = text.replace("long relative_space_identifier;", "long relative_space_identifier;\n\treal field_of_view_override;")
        text = text.replace("_observer_command_relative_bit,", "_observer_command_relative_bit,\n\t_observer_command_field_of_view_override_bit,")
        text += '\nstatic_assert(sizeof(s_observer_command) == 0xb0);\n'
    if name == "sound/miles_sound_system.h":
        text = text.replace("MILES_IMPORT(real *) AIL_sample_channel_levels(HSAMPLE sample, long *level_count);",
                            "MILES_IMPORT(void) AIL_sample_channel_levels(HSAMPLE sample, long const *channels, long const *speakers, real *levels, long level_count);")
        text = text.replace("real *channel_levels, real_vector3d const *source_position", "real *channel_levels, long *speaker_count, real_vector3d const *source_position")
        text = text.replace("real rolloff_factor);", "real rolloff_factor, void *unknown15, void *unknown16);")
        text = text.replace("AIL_set_sample_channel_levels(HSAMPLE sample, real const *levels", "AIL_set_sample_channel_levels(HSAMPLE sample, long const *channels, long const *speakers, real const *levels")
        text = re.sub(r"struct AILSOUNDINFO\n\{.*?\n\};", """struct AILSOUNDINFO
{
	long format;
	void const *data_ptr;
	unsigned long data_len;
	unsigned long rate;
	long bits;
	long channels;
	unsigned long channel_mask;
	unsigned long unknown24[5];
};""", text, flags=re.S)
        text = text.replace("AIL_sample_buffer_ready(", "AIL_sample_buffer_available(")
        text = text.replace("typedef unsigned long HPROVIDER;", "typedef unsigned __int64 HPROVIDER;")
        text = text.replace("char const *name, void *before_value", "char const *name, long channel, void *before_value")
    if name == "math/integer_math.h":
        # The count_bits template is shared with the MCC integer math unit.
        source = Path("versions/1.3248.0.0/source/math/integer_math.cpp").read_text()
        begin = "inline unsigned long count_bits(t_type value)"
        code = source[source.index(begin):].split("\n}", 1)[0]
        text = re.sub(r"inline unsigned long count_bits\(t_type value\).*?\n}", code + "\n}", text, flags=re.S)
    if name == "sound/platform_sound_effect_definitions.h":
        text = text.replace("c_flags_no_init<unsigned long, unsigned long, k_maximum_platform_sound_effect",
                            "c_flags_no_init<long, unsigned long, k_maximum_platform_sound_effect")
    if name == "saved_games/game_state.h":
        text = text.replace("k_maximum_game_state_header_size = 5120", "k_maximum_game_state_header_size = 7168")
    if name == "interface/screens/screen_campaign_options_dialog.h":
        text = text.replace("unsigned long context_data", "size_t context_data")
        text = text.replace("k_campaign_options_persistent_storage_header_size = 0x1400",
                            "k_campaign_options_persistent_storage_header_size = 0x1C00")
        text += '\nstatic_assert(sizeof(c_screen_campaign_options) == 0x3298);\n'
    if name == "interface/screens/screen_variant_game_engine_type.h":
        text = text.replace("_game_engine_category_list_item_ctf,",
                            "_game_engine_category_list_item_headhunter,\n\t_game_engine_category_list_item_ctf,")
        text = text.replace("k_number_of_game_engine_category_list_items\n",
                            "_game_engine_category_list_item_8,\n\t_game_engine_category_list_item_9,\n"
                            "\t_game_engine_category_list_item_10,\n\tk_number_of_game_engine_category_list_items\n")
        text = re.sub(r'(screen_variant_game_engine_type.h", )(\d+)',
                      lambda m: m[1] + str(int(m[2]) + 3), text)
        text += '\nstatic_assert(sizeof(c_screen_game_engine_category) == 0x1450);\n'
    if name == "interface/screens/screen_saved_game_dialog.h":
        text = text.replace("unsigned long context_data", "size_t context_data")
    if name == "interface/user_interface.h":
        text = text.replace("t_saved_game_dialog_update_callback)(unsigned long context_data",
                            "t_saved_game_dialog_update_callback)(size_t context_data")
    if name == "main/map_manager.h":
        text = text.replace("class c_map_manager : public c_map_repository", "class c_map_manager")
        text = text.replace("\ts_map_synchronize_entry *m_synchronize_entries;\n", "")
        text = text.replace("bool initialize(void);", "void initialize(void);")
        text = text.replace("unsigned long map_name_length", "long map_name_length")
    if name == "simulation/game_interface/simulation_game_entities.h":
        # The first virtual method of each definition returns its entity type.
        text = text.replace("_simulation_entity_type_game_engine_player,",
                            "_simulation_entity_type_medic_engine_globals,\n"
                            "\t_simulation_entity_type_infection_engine_globals,\n"
                            "\t_simulation_entity_type_vip_engine_globals,\n"
                            "\t_simulation_entity_type_headhunter_engine_globals,\n"
                            "\t_simulation_entity_type_game_engine_player,")
    if name == "simulation/game_interface/simulation_game_events.h":
        text = re.sub(r"(void simulation_event_generate\([^;]+milliseconds)\);", r"\1, long unknown);", text)
    if name == "simulation/game_interface/simulation_game_objects.h":
        text = text.replace("s_emblem_info emblem_info;", "s_emblem_info emblem_info;\n\tbyte unknown10[4];")
        text += '\nstatic_assert(sizeof(s_simulation_object_creation_data) == 0x14, "s_simulation_object_creation_data");\n'
    if name == "simulation/simulation_entity_database.h":
        # The game-state index occupies +0xC, following the byte fields at +8/+9.
        text = text.replace("short entity_type;", "long entity_type;", 1)
        text = text.replace("long object_index;", "long gamestate_index;", 1)
        text += '\nstatic_assert(sizeof(s_simulation_entity) == 0x40, "s_simulation_entity");\n'
    if name == "networking/replication/replication_entity.h":
        text = text.replace("\tlong collection_next_entity_index;\n", "")
        text += '\nstatic_assert(sizeof(s_replication_entity_data) == 4, "s_replication_entity_data");\n'
    if name == "networking/replication/replication_entity_manager.h":
        for line in range(208, 212):
            text = text.replace(f"REPLICATION_ENTITY_MANAGER_H, {line},", f"REPLICATION_ENTITY_MANAGER_H, {line - 11},")
    if name == "networking/replication/replication_event.h":
        text = text.replace("long m_entity_references[", "long unknown10;\n\tlong m_entity_references[")
        text = text.replace("REPLICATION_EVENT_H, 164,", "REPLICATION_EVENT_H, 178,")
    if name == "networking/replication/replication_encoding.h":
        # build_player_actions advances by 0x44 bytes. The position starts at +8.
        text = text.replace("long predicted_entity_index;", "long predicted_entity_index;\n\tlong predicted_gamestate_index;")
        text = text.replace("player_prediction_encode(c_bitstream *packet, s_player_prediction const *prediction);",
                            "player_prediction_encode(c_bitstream *packet, s_player_prediction const *prediction, bool use_entity_index);")
        text = text.replace("player_prediction_decode(c_bitstream *packet, s_player_prediction *prediction);",
                            "player_prediction_decode(c_bitstream *packet, s_player_prediction *prediction, bool use_entity_index);")
        text += "\nbool player_prediction_compare(s_player_prediction const *prediction_1, s_player_prediction const *prediction_2);\n"
    if name == "simulation/game_interface/simulation_game_interface.h":
        text += "\nvoid simulation_game_resolve_player_prediction(s_player_prediction *player_prediction);\n"
    if name == "simulation/game_interface/simulation_game_entities.h":
        text += "\nlong simulation_entity_get_gamestate_index(long entity_index);\n"
    if name == "simulation/simulation_watcher.h":
        text = text.replace("bool boot_machine(s_machine_identifier const *machine_identifier, bool notify)",
                            "bool boot_machine(s_machine_identifier const *machine_identifier, bool notify, long reason)")
    if name == "simulation/simulation.h":
        text = text.replace("bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify)",
                            "bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify, long reason)")
        text = re.sub(r"void simulation_build_player_updates\(.*\);", "void simulation_build_player_updates();", text)
    if name == "simulation/simulation_entity_definition.h":
        text = text.replace("virtual bool entity_can_be_created(",
                            "virtual void unknown_slot_8();\n\tvirtual bool entity_can_be_created(")
        text = text.replace("virtual bool create_game_entity(",
                            "virtual void unknown_slot_24();\n\tvirtual void unknown_slot_25();\n\tvirtual bool create_game_entity(")
    if name == "simulation/simulation_event_definition.h":
        text = text.replace("virtual bool apply_game_event(",
                            "virtual void unknown_slot_11();\n\tvirtual bool apply_game_event(")
    if name == "interface/screens/screen_postgame_statistics.h":
        text = text.replace("long m_unknown7F80;", "byte unknown_end[12];")
        text += '\nstatic_assert(sizeof(c_screen_pcr) == 0x9b38);\n'
    if name == "camera/director.h":
        text = text.replace("short director_camera_deterministic(", "e_director_perspective director_camera_deterministic(")
        text = text.replace("short director_desired_perspective(", "e_director_perspective director_desired_perspective(")
    if name == "interface/user_interface_widget_window.h":
        text = text.replace("long unknownC;", "size_t unknown18;")
    if name == "cache/cache_files.h":
        text = text.replace("\tk_shared_resource_database_type_count\n", """#ifdef MCC_CACHE_WINDOWS
	_shared_resource_database_type_bitmap,
	_shared_resource_database_type_sound,
	_shared_resource_database_type_sound_gestalt,
	_shared_resource_database_type_sound_alternate,
#endif
	k_shared_resource_database_type_count
""", 1)
        text = text.replace("struct s_cache_file_header\n{", """#ifdef MCC_CACHE_WINDOWS
#include "cache/cache_file_header.h"
#else
struct s_cache_file_header
{""", 1).replace("struct s_cache_file_tag_group\n{", "#endif\n\nstruct s_cache_file_tag_group\n{", 1)
    if name == "game/game_results.h":
        text = text.replace("_game_results_statistic_juggernaut_kills,",
                            "_game_results_statistic_vip_takedowns,\n\t_game_results_statistic_vip_kills_as_vip,\n"
                            "\t_game_results_statistic_vip_guard_time,\n\t_game_results_statistic_vip_time_as_vip,\n"
                            "\t_game_results_statistic_vip_lives_as_vip,\n\t_game_results_statistic_juggernaut_kills,")
    if name == "achievements/achievement_base.h":
        text = text.replace("achievement_viral(long replicated_achievement_index);",
                            "achievement_viral(long replicated_achievement_index, bool requires_host_flag);\n"
                            "\tvirtual void initialize_for_level(game_options const *options, bool from_scratch);")
        text = text.replace("long m_replicated_achievement_index;", "long m_replicated_achievement_index;\n\tbool m_requires_host_flag;")
        text = text.replace("achievement_specific_flavor(long event_type, long event);",
                            "achievement_specific_flavor(long event_type, long event, long mode);\n"
                            "\tvirtual void initialize_for_level(game_options const *options, bool from_scratch);")
        text = text.replace("long m_event_type;\n\tlong m_event;", "long m_event_type;\n\tlong m_event;\n\tlong m_mode;")
    if name == "achievements/achievement_manager.h":
        text = text.replace("void update_player_minimum(void);", "void update_player_minimum(void);\n\tvoid update_local_player_indices(void);")
        text = text.replace("void send_event_to_achievements(s_achievement_event const *event);", "void send_event_to_achievements(s_achievement_event const *event, long player_index);")
        # The constructor and disable loop address 144 pointers starting at 0x18.
        text = '#include "memory/static_arrays.h"\n' + text
        text = text.replace("achievement_base *m_achievements[k_achievement_count];\n\tachievement_live_interface *m_live_interface;",
                            "long m_local_player_indices[4];\n\tc_static_array<achievement_base *, 144> m_achievements;")
        text += '\nstatic_assert(sizeof(achievement_manager) == 0x4a8, "achievement_manager");\n'
        text = text.replace("void handle_event(s_achievement_event const *event);",
                            "void handle_event(s_achievement_event const *event, long player_index = NONE);")
    if name == "sound/platform_sound.h":
        text = text.replace("c_static_flags<128> sources_by_state", "c_static_flags<256> sources_by_state")
    elif name == "sound/sound_manager.h":
        text = text.replace("MAXIMUM_SOUND_SOURCES = 128,", "MAXIMUM_SOUND_SOURCES = 256,")
    elif name == "sound/sound_manager_internals.h":
        for line in (327, 338, 349, 370, 381, 461, 480, 508, 515):
            text = text.replace(f"SOUND_MANAGER_INTERNALS_H, {line},", f"SOUND_MANAGER_INTERNALS_H, {line + 10},")
    elif name == "sound/sound_definitions.h":
        text = text.replace("tag_reference sound_classes_reference;",
                            "tag_reference original_sound_classes_reference;\n\ttag_reference sound_classes_reference;")
        text = text.replace("_sound_definition_use_class_minimum_distance_bit,", "_sound_definition_use_class_minimum_distance_bit = 12,")
    if name == "game/game_results.h":
        text = text.replace("struct s_game_results_player_data\n{", "struct s_game_results_player_data\n{\n\ts_game_results_player_data();")
        # game_results_initialize supplies the updated statistic and medal counts.
        text = text.replace("k_game_results_statistic_count\n", "k_game_results_statistic_count = 54\n")
        text = text.replace("k_game_results_medal_count\n", "_game_results_medal_ctf_first_pickup = 19,\n\t_game_results_medal_oddball_first_pickup = 91,\n\tk_game_results_medal_count = 103\n")
        text = text.replace("struct s_game_results\n{", "struct s_game_results\n{\n\tlong unknown0;")
        text = text.replace("short score;\n};", "short score;\n\tlong ticks_played;\n};", 1)
        text += """
static_assert(sizeof(s_game_results_player_data) == 0x98);
static_assert(sizeof(s_game_results_player_statistics) == 0x40A);
static_assert(sizeof(s_game_results) == 0xE7E8);
"""
    if name == "sound/sound_dsound.h":
        text = text.replace("k_minimum_sound_gain_db.to_real()", "-64.0f")
        text = text.replace("log10(gain)", "log10f(gain)")
    if name == "sound/sound_dsound_pc_mixbin_config.h":
        text = text.replace("SOUND_DSOUND_PC_MIXBIN_CONFIG_H, 31,", "SOUND_DSOUND_PC_MIXBIN_CONFIG_H, 33,")
    if name == "game/game_globals.h":
        text = text.replace("755, gg);", "676, gg);")
    if name == "sound/sound_manager_internals.h":
        text = text.replace("sound_manager_master_gain_db(sound->class_index)", "sound_manager_master_gain_db(sound)")
        text = text.replace("inline real_decibel sound_definition_map_gain_db", "real_decibel sound_manager_master_gain_db(sound_definition const *sound);\ninline real_decibel sound_definition_map_gain_db", 1)
    if name == "sound/game_sound_transmission.h":
        text = text.replace("k_maximum_number_of_game_sound_transmission_sources = 72", "k_maximum_number_of_game_sound_transmission_sources = 256")
    if name == "sound/sound_preferences.h":
        text = text.replace("long stereo_count;", "long stereo_count;\n\tlong codec_count;")
    if name == "sound/sound_manager.h":
        text = text.replace("MAXIMUM_SOUND_CALLBACK_DATA = 48", "MAXIMUM_SOUND_CALLBACK_DATA = 56")
    if name == "sound/sound_manager_internals.h":
        text = text.replace("long fade_upper_time;", "long fade_upper_time;\n\tbool reflection_started;")
        text = text.replace("SOUND_MANAGER_INTERNALS_H, 508)", "SOUND_MANAGER_INTERNALS_H, 518)").replace("SOUND_MANAGER_INTERNALS_H, 517,", "SOUND_MANAGER_INTERNALS_H, 527,")
    if name == "memory/static_arrays.h":
        text = text.replace("bool result = (m_flags >> (k_maximum_count - 1)) <= 1;\n\n\t\treturn result;", """if constexpr (k_maximum_count < 32)
		{
			return (m_flags & ~MASK(k_maximum_count)) == 0;
		}
		return (m_flags >> (k_maximum_count - 1)) <= 1;""")
    if name == "saved_games/game_state.h":
        text = text.replace("long unaligned_size", "size_t unaligned_size").replace("long in_size", "size_t in_size")
    elif name == "rasterizer/rasterizer_globals.h":
        text = text.replace("void rasterizer_get_screen_bounds(",
                            "void rasterizer_get_resolution(rectangle2d *resolution);\nvoid rasterizer_get_screen_bounds(")
        # The 40.0f clip scale is at 0xA0. The window fog members moved by 0x74.
        text = text.replace("\tbyte unknown90[0x5A]; /* 0x90 */\n", "")
        text = text.replace("\trender_projection projection;\n\ts_render_fog fog;",
                            "\tbyte unknown_before_projection[0x74];\n\trender_projection projection;\n\ts_render_fog fog;")
        # Two semaphore handles follow initialized. The target dimensions begin at +0x18.
        text = '#include "cseries/threads.h"\n' + text
        start = text.index("\tbool use_d3d9_ex;")
        end = text.index("\tlong width;", start)
        text = text[:start] + "\ts_semaphore_handle render_semaphore;\n\ts_semaphore_handle secondary_semaphore;\n" + text[end:]
    elif name == "bitmaps/bitmaps.h":
        # Size override used by both pixel size queries. Other new fields are unidentified.
        text = text.replace("\t_bitmap_unknown13_bit,", "\t_bitmap_unknown13_bit,\n\t_bitmap_explicit_pixel_data_size_bit,")
        text = text.replace("\tlong cache_block_index[k_texture_size_count];",
                            "\tlong explicit_pixel_data_size;\n\tbyte unknown2c[20];\n\tlong cache_block_index[k_texture_size_count];")
        text += '\nstatic_assert(sizeof(bitmap_data) == 0xa8, "bitmap_data");\n'
    elif name == "saved_games/game_variant.h":
        text = text.replace("k_ctf_variant_flag_count", "_ctf_variant_flag_emblem_bit,\n\tk_ctf_variant_flag_count")
        text = text.replace("k_last_usable_game_engine_type = _game_engine_type_assault",
                            "k_last_usable_game_engine_type = _game_engine_type_infection")
        text = text.replace("\tk_number_of_game_engine_types,",
                            "\t_game_engine_type_medic,\n\t_game_engine_type_vip,\n"
                            "\t_game_engine_type_infection,\n\tk_number_of_game_engine_types,")
        text = text.replace("\tk_game_variant_type_count",
                            "\t_game_variant_type_medic,\n\t_game_variant_type_vip,\n"
                            "\t_game_variant_type_infection,\n\t_game_variant_type_headhunter,\n"
                            "\tk_game_variant_type_count")
        text = text.replace("\tk_built_in_game_variant_count",
                            "\t_built_in_game_variant_medic,\n\t_built_in_game_variant_vip,\n"
                            "\t_built_in_game_variant_infection,\n\tk_built_in_game_variant_count")
    elif name == "tag_files/files.h":
        text = text.replace("FILE_REFERENCE_SIZE = 272,", "FILE_REFERENCE_SIZE = 280,")
        text = text.replace("FIND_FILE_DATA_SIZE = 1176", "FIND_FILE_DATA_SIZE = 1240")
    elif name == "saved_games/saved_game_files_async_windows.h":
        text = text.replace("\t\t_update_state_update_metadata_image,\n", "")
        text = text.replace("\tbool update_metadata_image();\n", "")
        text = text.replace("e_update_state m_state;", "e_update_state m_state;\n\tbool m_autosave;")
        text = text.replace("const *original_save_file);", "const *original_save_file, bool autosave);")
        text = text.replace("bool volatile *done);", "bool volatile *done, bool autosave);")
    elif name == "text/font_cache.h":
        # Font bitmap dimensions are now limited to 512 by 256 pixels.
        text = text.replace("c_static_array<unsigned short, 32768> *pixel_buffer",
                            "c_static_array<unsigned short, 131072> *pixel_buffer")
    elif name == "text/font_group.h":
        text = text.replace("k_font_character_maximum_bitmap_width = 256,", "k_font_character_maximum_bitmap_width = 512,")
        text = text.replace("k_font_character_maximum_bitmap_height = 128,", "k_font_character_maximum_bitmap_height = 256,")
    elif name == "text/draw_string.h":
        text = text.replace("short paragraph_indent;", "short paragraph_indent;\n\tshort ascending_height;\n\tshort descending_height;\n\treal scale;")
        text += '\nstatic_assert(sizeof(s_font_drawing_globals) == 0x78, "font drawing globals");\n'
    elif name == "memory/hashtable.h":
        text = text.replace("HASHTABLE_H, 148,", "HASHTABLE_H, 254,")
        text = text.replace("unsigned int user_data_size", "size_t user_data_size")
    elif name == "text/text_group.h":
        text = text.replace("s_string_reference *m_string_references;", "struct s_cache_pointer { long index; };\n\ts_cache_pointer m_string_references;")
        text = text.replace("utf8 *m_string_data;", "s_cache_pointer m_string_data;")
        text = text.replace("wchar_t *buffer, long buffer_count", "wchar_t *buffer, size_t buffer_count")
        text += '\nstatic_assert(sizeof(c_language_pack) == 0x1c, "language pack");\n'
    elif name == "text/unicode.h":
        text = text.replace("unsigned int ustrnlen(", "size_t ustrnlen(")
        text = text.replace("unsigned int ustrlen(", "size_t ustrlen(")
        text = text.replace("ugets(wchar_t *string, long size)", "ugets(wchar_t *string, size_t size)")
        text = text.replace("int utmpnam(wchar_t *string, long size)", "bool utmpnam(wchar_t *string, size_t size)")
    elif name == "input/input.h":
        text = text.replace("long dx;\n\tlong dy;\n\tlong dw;", "real dx;\n\treal dy;\n\treal dw;")
    elif name == "input/input_dx9_mouse_cursor.h":
        text = text.replace("\t\tIDirect3DTexture9 **textures;\n\t\tIDirect3DSurface9 **surfaces;\n", "")
        text += '\nstatic_assert(sizeof(c_dx9_mouse_cursor) == 0x50);\n'
    elif name == "input/input_windows.h":
        text = text.replace("unsigned int wParam, long lParam", "size_t wParam, __int64 lParam")
    elif name == "input/input_xbox.h":
        text = text.replace("word left_speed, word right_speed);", "word left_speed, word right_speed, real left_trigger, real right_trigger);")
    elif name == "input/controllers.h":
        text = text.replace("CONTROLLERS_H, 43,", "CONTROLLERS_H, 45,")
    elif name == "input/input_abstraction.h":
        # 0x17C4 bytes per controller. The mapping array begins at 0x1C.
        text = text.replace("\t_button_flip_vehicle,", "\t_button_roster,\n\t_button_ping_navpoints,\n\t_button_show_scoreboard,\n\t_button_flip_vehicle,")
        text = text.replace("_extended_button_scoreboard = _button_back", "_extended_button_scoreboard = _button_show_scoreboard")
        text = text.replace("bool invert_look;", "real unknown10;\n\tbool invert_look;")
        text = text.replace("bool invert_aircraft_control;",
                            "bool invert_aircraft_control;\n\tbool mouse_invert_aircraft_control;\n\tbool unknown18;")
        text = text.replace("bool invert_dual_wield;", "bool invert_dual_wield;\n\tbool gamepad_invert_dual_wield;")
        text = text.replace("real mouse_acceleration;", "real mouse_acceleration;\n\treal unknown17AC;\n\treal unknown17B0;")
        start = text.index("\tunion\n\t{\n\t\tword dead_zone_left_x;")
        end = text.index("\n};", start)
        text = text[:start] + """	// Axial X, axial Y and radial dead zones per stick.
	short dead_zone_left[3];
	short dead_zone_right[3];
	bool unknown17C0;
	bool unknown17C1;""" + text[end:]
        text += '\nstatic_assert(sizeof(gamepad_input_preferences) == 0x17c4, "gamepad_input_preferences");\n'
        text += 'static_assert(sizeof(game_input_state) == 0xc0, "game_input_state");\n'
    elif name == "saved_games/player_profile.h":
        # The 60 saved controls occupy 0xF00 bytes at controller offset 0x20.
        # Appearance and subtitle setting are at 0x121C and 0x124D.
        text = text.replace("struct s_controller_settings_control\n{",
                            "struct s_controller_settings_control\n{\n"
                            "\tbool add_button(long device, long button, long msec_held, bool return_value_handled);")
        text = text.replace("k_saved_control_count = 57", "k_saved_control_count = 60")
        text = text.replace("k_default_look_sensitivity = 3", "k_default_look_sensitivity = 5")
        text = text.replace("_player_profile_search_gametype_all", "_player_profile_search_gametype_all = 12")
        text = text.replace("_controller_settings_flag_invert_dual_wield,",
                            "_controller_settings_flag_invert_dual_wield = 7,\n"
                            "\t_controller_settings_flag_unknown10 = 10,\n"
                            "\t_controller_settings_flag_unknown11,\n"
                            "\t_controller_settings_flag_unknown12,\n"
                            "\t_controller_settings_flag_unknown13,\n"
                            "\t_controller_settings_flag_unknown14 = 14,")
        text = text.replace("byte unknown9[3];",
                            "byte unknown09[11];\n\treal unknown14;\n\treal unknown18;\n"
                            "\tbyte unknown1C;\n\tbyte unknown1D;\n\tbyte unknown1E[2];")
        text = text.replace("byte unknown2D8[4];", "short unknown2D8;\n\tshort unknown2DA;")
        text = text.replace("byte unknown1138[16];", "byte unknown120C[16];")
        text = text.replace("byte unknown117A[142];", "byte unknown124E[142];")
        text += '\nstatic_assert(sizeof(s_controller_settings) == 0xf20, "s_controller_settings");\n'
        text += '\nstatic_assert(sizeof(s_player_profile) == 0x12dc, "s_player_profile");\n'
    elif name == "saved_games/saved_game_files.h":
        text = text.replace("\tk_number_of_saved_game_file_types,",
                            "\t_saved_game_file_type_game_variant_medic,\n"
                            "\t_saved_game_file_type_game_variant_vip,\n"
                            "\t_saved_game_file_type_game_variant_infection,\n"
                            "\t_saved_game_file_type_saved_film,\n"
                            "\tk_number_of_saved_game_file_types,")
        text = text.replace("k_last_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_territories",
                            "k_last_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_infection")
    elif name == "geometry/geometry_definitions_new.h":
        text = text.replace("long hardware_index_buffer;", "long ib;\n\tlong unknown04;")
        text = text.replace("geometry_section_index_buffer *index_buffer;", "geometry_section_index_buffer *run_time_dx9_index_buffer;")
        text = text.replace("geometry_section_index_buffer_delete(geometry_section_index_buffer **index_buffer)", "geometry_section_index_buffer_delete(geometry_section *thesection)")
    elif name == "rasterizer/rasterizer_vertex_definitions.h":
        # DX11 input layouts store a semantic name and index.
        text = text.replace("long usage;", "char const *usage;")
        text = text.replace("inline long rasterizer_vertex_attribute_get_usage(",
                            "inline char const *rasterizer_vertex_attribute_get_usage(")
    elif name == "rasterizer/rasterizer_vertex_buffers.h":
        # The tag block stride is 0x20 bytes. Store both pointers as pairs
        # of 32-bit words, starting at offsets 0x0C and 0x14.
        start = text.index("\tvoid *base_address;")
        end = text.index("\n};", start)
        text = text[:start] + """	unsigned long base_address_low;
	unsigned long base_address_high;
	unsigned long hardware_format_low;
	unsigned long hardware_format_high;
	long unknown1c;

	byte *get_base_address(long offset, long index, long element_size) const;
	void *get_hardware_format() const;

	void set_base_address(void const *address);
	void set_hardware_format(void *format);
	void clear_runtime_data();""" + text[end:]
        text += '\nstatic_assert(sizeof(rasterizer_vertex_buffer) == 0x20, "rasterizer_vertex_buffer");\n'
        text = text.replace('#include "cseries/system_headers.h"', "")
    elif name == "objects/objects.h":
        # object_get_bounding_sphere reports its center assertion on line 797.
        text = text.replace("match_header_line_base(773);", "match_header_line_base(794);")
        # The MCC simulation attachment assertions use gamestate_index.
        # Unconverted Vista callers still use the old member name.
        text = text.replace("long simulation_entity_index;", "union { long gamestate_index; long simulation_entity_index; };")
        # The header block references begin at 0x110 in an object datum.
        text = text.replace("object_header_block_reference original_node_orientations;",
                            "byte unknown108[4];\n\tobject_header_block_reference original_node_orientations;")
        text += '\nstatic_assert(sizeof(object_datum) == 0x130, "object_datum");\n'
    elif name == "units/units.h":
        # unit_animation_render_debug and vehicle_process_animation_channels
        # read seat_acceleration at 0x290 in a unit datum.
        # unit_seat_acceleration_update uses six previous positions, a
        # tick count and a short index before predicted_vehicle_index.
        start = text.index("\treal_point3d seat_last_position;")
        end = text.index("\tlong predicted_vehicle_index;", start)
        text = text[:start] + """    real_point3d seat_last_position;
    real_vector3d seat_acceleration;
    real_point3d seat_acceleration_memory[6];
    long seat_history_reset_tick;
    short seat_acceleration_memory_index;
""" + text[end:]
        text = text.replace("\tbyte unknown2ac[4];\n", "")
        text += '\nstatic_assert(sizeof(unit_datum) == 0x390, "unit_datum");\n'
    elif name == "ai/props.h":
        # clump_new_prop_init and clump_new_prop_absorb establish the new
        # field order. The state block now starts at 0x54.
        text = text.replace("short lighting;", "char lighting;")
        start = text.index("struct prop_datum\n{")
        end = text.index("\n};", start)
        text = text[:start] + """struct prop_datum
{
	short identifier;
	short importance;
	short type;
	short status;
	long object_index;
	long forced_retention_time;
	long next_prop_index;
	long first_prop_ref_index;
	long team_index;
	long actor_index;
	bool swarm;
	bool enemy;
	bool ally;
	bool player;
	bool ignore;
	bool ally_status_changed;
	bool sighted;
	bool greeted;
	real damage_sustained;
	real damage_inflicted;
	bool vocalized_investigate;
	bool vocalized_pursuit;
	bool vocalized_pursuit_failure;
	bool vocalized_remind;
	bool resurrecting;
	char current_pursuit_index;
	char num_discarded_areas;
	long last_fight_vocalize_time;
	zone_area_ref discarded_pursuit_areas[k_maximum_discarded_pursuit_areas];
	zone_area_ref pursuit_area;
	prop_state state;""" + text[end:]
        text += '\nstatic_assert(sizeof(prop_datum) == 0xbc, "prop_datum");\n'
        text += 'static_assert(sizeof(tracking_datum) == 0x120, "tracking_datum");\n'
    elif name == "networking/network_configuration.h":
        # network_configuration_initialize_private writes 20 before the
        # matchmaker's 16 requested sessions. Other added values are
        # identified by position until their uses are recovered.
        text = text.replace("long sessions_requested_from_service;",
                            "long unknown00;\n\tlong sessions_requested_from_service;")
        # The simulation constants initializer writes two more 0.9f values
        # before the event table and validates 21 entity records of 0x4C bytes.
        text = text.replace("s_simulation_event_configuration events[",
                            "real unknown80[2];\n\ts_simulation_event_configuration events[")
        text = text.replace("long stream_initial_total_bps_reliable;",
                            "long stream_initial_total_bps_reliable;\n\tlong stream_initial_total_bps_dedicated;")
    elif name == "networking/logic/network_life_cycle.h":
        text = text.replace("bool network_life_cycle_create_system_link_squad();",
                            "bool network_life_cycle_create_system_link_squad(bool online);")
    elif name == "networking/network_game_definitions.h":
        text = '#include "shell/halo_guid.h"\n' + text
        # update_find_session constructs both game descriptions 0x7D0
        # bytes apart. Existing session accessors fix the offsets of
        # custom_map_id and variant. The remaining fields are unresolved.
        text = text.replace("struct s_network_game_description\n{",
                            "struct s_network_game_description\n{\n\ts_network_game_description();\n\ts_halo_guid mcc_map_id;")
        text = text.replace("s_game_variant variant;\n};",
                            "s_game_variant variant;\n\tbyte unknown1A4[0x62C];\n};")
        text += '\nstatic_assert(sizeof(s_network_game_description) == 0x7d0, "s_network_game_description");\n'
    elif name == "networking/panorama/xlive_interface.h":
        text = text.replace("unsigned long volatile *", "size_t volatile *")
        # The search initializer clears seven 64-bit words at +0x1260.
        # Locator stats independently confirms the same 0x38-byte record.
        for field in ("internal_low", "internal_high", "internal_context", "completion_context"):
            text = text.replace("unsigned long " + field + ";", "size_t " + field + ";")
        text += '\nstatic_assert(sizeof(s_xlive_overlapped) == 0x38, "s_xlive_overlapped");\n'
    elif name == "networking/locator/network_locator_search.h":
        # Matchmaking still has 0x330 bytes between its handler and
        # between-game. Keep the smaller search record separate.
        text = text.replace("struct s_network_search_criteria\n{",
                            "struct s_network_search_game_description\n{\n\te_map_id map_id;\n"
                            "\ts_map_id custom_map_id;\n\ts_game_variant variant;\n};\n\n"
                            "struct s_network_search_criteria\n{")
        text = text.replace("s_network_game_description game;", "s_network_search_game_description game;")
    elif name == "networking/session/network_session.h":
        text = text.replace("bool get_map(s_halo_guid *", "bool get_game_map(wchar_t const **scenario_path) const;\n\tbool get_map(e_campaign_id *campaign_id, e_map_id *map_id, wchar_t const **scenario_path) const;\n\tbool get_map(s_halo_guid *")
        text = re.sub(r"(NETWORK_SESSION_H, )(1271|1280|1288|1296|1304|1319|1339|1344|1424)(?=[,)])",
                      lambda m: m[1] + str(int(m[2]) + 108), text)
        text = text.replace("_network_session_mode_post_game,",
                            "_network_session_mode_between_game,\n\t_network_session_mode_post_game,")
        text = text.replace("bool host_parameters_clear_end_game();",
                            "bool host_parameters_clear_end_game();\n\tbool host_parameters_clear_restart_game();"
                            "\n\tbool host_parameters_clear_out_of_sync();")
    elif name == "game/players.h":
        # player_new, player_reset and player_set_unit_index place the
        # spawn counter and action latch in the first eight bytes.
        start = text.index("struct player_datum\n{")
        end = text.index("\n};", start)
        datum = text[start:end]
        datum = datum.replace("\tshort spawn_count;\n", "")
        datum = re.sub(r"\tword latched_action_flags;[^\n]*\n", "", datum)
        datum = datum.replace("word flags;", "short spawn_count;\n\tword latched_action_flags;\n\tword flags;")
        datum = datum[:datum.index("\tbyte illegal_position_timer;")] + datum[datum.index("\ts_player_configuration configuration;"):]
        datum = datum.replace("long aim_assist_object_index;", "long unknown154;\n\tlong aim_assist_object_index;")
        datum = datum.replace("\tshort vehicle_ban_timer;\n", "")
        datum = datum.replace("long cached_target_untargeted_ticks;", "short vehicle_ban_timer;\n\tlong cached_target_untargeted_ticks;")
        datum = datum.replace("multiplayer_player_info multiplayer;", "long unknown17C;\n\tbyte unknown180[16];\n\tmultiplayer_player_info multiplayer;")
        datum = datum.replace("byte unknown1BC[0x8];", "byte unknown1B0[0x14];")
        datum = datum.replace("long text_chat_destination;", "byte illegal_position_timer;\n\tchar sword_exploit_timer;\n\tshort melee_suppression_timer;\n\tlong text_chat_destination;")
        text = text[:start] + datum + text[end:]
        text += '\nstatic_assert(sizeof(player_datum) == 0x220, "player_datum");\n'
    elif name == "effects/decals.h":
        # decal_new_reference_data_create copies the collision point and
        # plane normal before the creation time at 0x24.
        text = text.replace("real_point3d position;\n\tlong creation_time;", "real_point3d position;\n\treal_vector3d normal;\n\tlong creation_time;")
        text += '\nstatic_assert(sizeof(decal_datum) == 0x50, "decal_datum");\n'
    elif name == "units/unit_control.h":
        text = text.replace("k_unit_control_flags_count\n", "k_unit_control_flags_count = 35\n")
    elif name == "simulation/game_interface/simulation_game_engine_player.h":
        text = text.replace("k_simulation_game_engine_player_update_flag_count\n", "_simulation_game_engine_player_update_changed_team_bit,\n"
                            "\t_simulation_game_engine_player_update_consecutive_heads_bit,\n\tk_simulation_game_engine_player_update_flag_count\n")
        # The last two updates store dwords at +0x28 and +0x2c, then netdebug at +0x30.
        text = text.replace("s_simulation_player_netdebug_data netdebug_data;",
                            "long changed_team;\n\tlong consecutive_heads;\n\ts_simulation_player_netdebug_data netdebug_data;")
        text += '\nstatic_assert(sizeof(s_simulation_game_engine_player_state_data) == 0x40, "player state");\n'
    elif name == "game/game_engine_juggernaut.h":
        text = text.replace("word juggernaut_team_flags;", "word juggernaut_team_flags;\n\tbyte unknown4[64];")
        text += '\nstatic_assert(sizeof(s_juggernaut_globals) == 0x44, "s_juggernaut_globals");\n'
    elif name == "simulation/game_interface/simulation_game_engine_ctf.h":
        text = text.replace("_simulation_ctf_update_player_that_placed_bombs_bit,",
                            "_simulation_ctf_update_player_emblem_for_flag_bit,\n\t_simulation_ctf_update_player_that_placed_bombs_bit,")
        text = text.replace("long absolute_player_that_placed_bomb[",
                            "long absolute_player_emblem_for_flag[k_multiplayer_team_designator_count];\n\tlong absolute_player_that_placed_bomb[")
        text = text.replace("bool unknown80;", "bool unknownA4;")
        text += '\nstatic_assert(sizeof(s_ctf_engine_state_data) == 0xA8, "s_ctf_engine_state_data");\n'
    elif name == "game/game_engine_territories.h":
        # The 16 player records occupy [0x90, 0x150), with a 12-byte stride.
        text = text.replace("byte progress;", "byte progress;\n\tbyte unknown7[5];")
        text += '\nstatic_assert(sizeof(s_territories_player_data) == 0xc, "s_territories_player_data");\n'
    elif name == "game/game_engine_ctf.h":
        text = text.replace("long defensive_team_index;", "byte unknown1F4[64];\n\tlong defensive_team_index;")
        text += '\nstatic_assert(sizeof(s_ctf_globals) == 0x248, "s_ctf_globals");\n'
    elif name == "game/game_engine_events.h":
        # The event initializer writes a byte at +0x20 and a short at +0x22.
        text = text.replace("short territory_index;", "byte damage_reporting_info;\n\tshort territory_index;")
        text = text.replace("_game_engine_event_type_headhunter,", "_game_engine_event_type_medal,")
    elif name == "game/game_engine_oddball.h":
        text = text.replace("ball_reset_timer;", "ball_reset_timer;\n\tbool first_pickup_awarded;")
        text += '\nstatic_assert(sizeof(s_oddball_globals) == 0x28, "s_oddball_globals");\n'
    elif name == "game/game_engine_king.h":
        text = text.replace("dynamic_quad_colors;", "dynamic_quad_colors;\n\tbyte unknown1DC[20];")
        text += '\nstatic_assert(sizeof(s_king_globals) == 0x1F0, "s_king_globals");\n'
    elif name == "game/game_engine_util.h":
        text = text.replace("k_maximum_teleporters = 16", "k_maximum_teleporters = 32")
    elif name == "game/game_statborg.h":
        text = text.replace("_statborg_entry_friendly_assists,", "_statborg_entry_friendly_assists = 11,")
        # Twelve per-team stats. Each player's full record has stride 0x48.
        text = text.replace("k_statborg_entry_total_stat_count\n", "k_statborg_entry_total_stat_count = 12\n")
        start = text.index("\tshort kills_in_a_row;")
        end = text.index("\n};", start)
        text = text[:start] + """\tbyte unknown18[4];
	short multiple_kills;
	long last_kill_time;
	byte unknown24[4];
	short kills_in_a_row;
	short energy_blade_kills_in_a_row;
	byte unknown2C[0x1C];""" + text[end:]
        text += '\nstatic_assert(sizeof(s_game_statborg_player_stats) == 0x48, "s_game_statborg_player_stats");\n'
    elif name == "game/game.h":
        # game_options_match compares each player's machine identifier with
        # the local one at 0xAB1 as a single 64-bit value.
        text = text.replace("byte identifier[6];", "byte identifier[8];")
    elif name == "items/weapons.h":
        text = text.replace("byte staggered_marker_offset;\n\tbyte pad;", "byte staggered_marker_offset;\n\tbyte unknown2f;")
        text = text.replace("void weapon_barrel_recover(long weapon_index, short barrel_index);",
                            "void weapon_barrel_recover(long weapon_index, short barrel_index, bool soft_recovery);")
        text = text.replace("bool fired;\n\treal barrel_spin;", "bool fired;\n\tbool infinite_ammo;\n\treal barrel_spin;")
        # weapon_build_weapon_interface_state clears 0x3C bytes and writes
        # the first 10-byte magazine record at +0x28 after the count at +0x24.
        text = text.replace("short magazine_count;\n\tweapon_interface_magazine_state",
                            "short magazine_count;\n\tbyte unknown26[2];\n\tweapon_interface_magazine_state")
        text += '\nstatic_assert(sizeof(weapon_interface_state) == 0x3C, "weapon_interface_state");\n'
    elif name == "game/game_options.h":
        text = '#include "shell/halo_guid.h"\n' + text
        # game_options_new, game_options_match and game_options_verify agree on
        # the offsets of the path (0xA8), variant (0x2C4) and players (0xABC).
        text = text.replace("e_campaign_id campaign_id;", "byte unknown7E[2];\n\ts_halo_guid campaign_guid;\n\ts_halo_guid map_guid;\n\te_campaign_id campaign_id;")
        text = text.replace("short campaign_difficulty;", "byte unknown2B9;\n\tshort game_playback;\n\tbool unknown2BC;\n\tshort campaign_difficulty;")
        text = text.replace("game_machine_options machines;", "byte unknown3F8[0x62C];\n\tgame_machine_options machines;")
        text += '\nstatic_assert(sizeof(game_player_options) == 0xD4, "game_player_options");\n'
        text += 'static_assert(sizeof(game_options) == 0x1800, "game_options");\n'
    elif name == "game/game_engine_internal.h":
        # Slots 36..38 in all seven engine vtables adjust a vector or scalar.
        # The CTF override of prepare_for_new_state now occupies slot 39.
        text = text.replace("virtual void prepare_for_new_state", """virtual void unknown120(long object_index, real_vector3d *value) const;
\tvirtual void unknown128(long unit_index, real *value) const;
\tvirtual void unknown130(real *value) const;
\tvirtual void prepare_for_new_state""")
        # All four engine initializers store the address of the same union at +0xfc.
        text = text.replace("struct s_game_engine_globals", """struct s_medic_globals
{
\tc_static_array<word, k_multiplayer_team_count> team_bitvectors;
};

struct s_vip_globals
{
\tc_static_array<word, k_multiplayer_team_count> team_bitvectors;
\tbyte unknown10[32];
};

struct s_infection_globals
{
\tbyte unknown0;
};

struct s_headhunter_globals
{
\tbyte unknown0;
};

struct s_game_engine_globals""", 1)
        text = text.replace("s_king_globals king_globals;", """s_king_globals king_globals;
\t\ts_medic_globals medic_globals;
\t\ts_vip_globals vip_globals;
\t\ts_infection_globals infection_globals;
\t\ts_headhunter_globals headhunter_globals;""")
        text = text.replace("c_game_statborg stats;", "c_game_statborg stats;\n\tbyte unknown888[8];")
        text += '\nstatic_assert(sizeof(s_game_engine_globals) == 0x10D4, "s_game_engine_globals");\n'
    elif name == "networking/transport/transport.h":
        text = text.replace("byte data[36];", "byte data[8];")
    elif name == "networking/session/network_session_membership.h":
        text = text.replace("long peer_map_progress_percentage;", "long peer_map_progress_percentage;\n\tsigned char peer_s3d_map_status;")
        text += '\nstatic_assert(sizeof(s_network_session_membership) == 0x22d8, "s_network_session_membership");\n'
    elif name == "networking/session/network_session_parameters.h":
        # The game stores both campaign characters for each player at
        # session+0x684C. Difficulty follows at 0x6BCC and the join flag at 0x6BD0.
        text = text.replace("s_network_session_game_parameters game;", "alignas(8) s_halo_guid mcc_campaign_id;\n\ts_network_session_game_parameters game;")
        text = text.replace("short campaign_difficulty;",
                            "s_persistent_campaign_player persistent_players[k_network_maximum_players_per_session][k_persistent_campaign_character_count];\n"
                            "\tshort campaign_difficulty;")
        text += '\nstatic_assert(sizeof(s_network_session_parameters) == 0x22c0, "s_network_session_parameters");\n'
    elif name == "networking/session/network_observer.h":
        text = text.replace("c_network_time_statistics received_bytes_statistics;",
                            "byte unknown98[8];\n\t\tc_network_time_statistics received_bytes_statistics;")
        text = text.replace("s_channel_observer m_channel_observers[",
                            'static_assert(sizeof(s_channel_observer) == 0x738, "s_channel_observer");\n\ts_channel_observer m_channel_observers[')
        for number in (602, 601, 598, 597, 585, 584, 581, 580):
            text = text.replace(f'network_observer.h", {number},', f'network_observer.h", {number + 5},')
    elif name == "networking/session/network_session_virtual_couch.h":
        text = text.replace("s_transport_secure_address host_address;", "s_transport_secure_address host_address;\n\tbyte unknown_host[28];")
    elif name == "units/bipeds.h":
        # biped_new stores the character definition index at 0x420 and uses physics at 0x428.
        text = text.replace("long character_definition_index;", "long character_definition_index;\n\tbyte unknown424[4];")
    elif name == "physics/havok_memory.h":
        text = text.replace("unsigned int havok_get_maximum_memory_allocated()", "size_t havok_get_maximum_memory_allocated()")
    elif name == "animations/animation_compute_orientations.h":
        text = text.replace("extern s_compute_node_orientation", "extern __declspec(thread) s_compute_node_orientation")
        text = text.replace("c_static_flags<k_max_nodes_per_animation> const *combine_node_flag_masks(", "void combine_node_flag_masks(")
        text = text.replace("*node_process_mask_1);", "*node_process_mask_1, c_static_flags<k_max_nodes_per_animation> *result);")
    elif name == "animations/codecs/compression_tools.h":
        # MCC's non-Xbox blend keeps the magnitude check but omits the
        # debug-only dot product check before applying the short arc.
        text = text.replace("\treal dot_result = quaternions_dot(q0, q1);\n\n"
                            "\tmatch_assert(COMPRESSION_TOOLS_H, 170, dot_result >= 0.0f);\n", "")
        # Raw codec payloads use a fixed-size copy directly, without
        # dispatching to the debug memory wrapper.
        text = text.replace("\t\tcsmemcpy(real_data, &base_class, sizeof(base_class));",
                            '#pragma push_macro("memcpy")\n#undef memcpy\n'
                            '\t\tmemcpy(real_data, &base_class, sizeof(base_class));\n'
                            '#pragma pop_macro("memcpy")')
    elif name == "animations/codecs/fullframe_codec_template.h":
        text = text.replace("static real_point3d p", "real_point3d p")
    elif name == "animations/animation_manager.h":
        # unit_animation_is_active calls the out-of-line copy at 0x1811b9210.
        text = text.replace("bool state_channel_paused() const", "__declspec(noinline) bool state_channel_paused() const")
    elif name == "animations/animation_channel.h":
        # In MCC the channel has separate current and initial playback speeds.
        text = text.replace("real m_frame_time;", "real m_initial_playback_speed;\n\treal m_frame_time;")
        text = text.replace("unsigned long playback_flags() const", """void set_initial_playback_speed(real speed)
	{
		match_assert(ANIMATION_CHANNEL_H, 381, valid());
		match_assert(ANIMATION_CHANNEL_H, 384, speed>=0.0f);

		m_initial_playback_speed = speed;
	}

	unsigned long playback_flags() const""")
        lines = {272: 275, 278: 281, 284: 287, 293: 296, 313: 316, 362: 370, 365: 373, 390: 409}
        text = re.sub(r"(ANIMATION_CHANNEL_H, )(\d+),", lambda m: f"{m[1]}{lines.get(int(m[2]), int(m[2]))},", text)
        text += '\nstatic_assert(sizeof(c_animation_channel) == 0x24, "c_animation_channel");\n'
    elif name == "game/materials.h":
        text = text.replace("MATERIALS_H, 282,", "MATERIALS_H, 281,")
    elif name == "simulation/simulation_world.h":
        text = text.replace("void process_pending_updates();", "void process_pending_updates();\n\tvoid send_synchronous_updates();")
        text = text.replace("void create_player(long player_index);", "void create_player(long player_index, long game_simulation);")
        # The playback world follows local in get_type_string. Both are
        # local, but only playback and synchronous clients skip simulation.
        text = text.replace("_simulation_world_type_synchronous_authority,",
                            "_simulation_world_type_playback,\n\t_simulation_world_type_synchronous_authority,")
        text = text.replace("bool is_local = m_world_type == _simulation_world_type_local;",
                            "bool is_local = m_world_type == _simulation_world_type_local || m_world_type == _simulation_world_type_playback;")
        text = text.replace("case _simulation_world_type_synchronous_client:",
                            "case _simulation_world_type_playback:\n\t\tcase _simulation_world_type_synchronous_client:")
        # attach_to_map writes the flag at +0x3C. The view and player arrays
        # begin at +0x58 and +0xD8, with each player occupying 0x90 bytes.
        text = text.replace("bool m_gamestate_flushed;", "byte unknown3A;\n\tbool m_gamestate_flushed;")
        text += '\nstatic_assert(sizeof(c_simulation_world) == 0x13D8, "c_simulation_world");\n'
        def world_line(m):
            old = int(m[2])
            if 432 <= old <= 535:
                return m[1] + str(old + 29)
            if old == 548:
                return m[1] + "592"
            if 556 <= old <= 573:
                return m[1] + str(old + 56)
            if 574 <= old <= 633:
                return m[1] + str(old + 64)
            return m[0]
        text = re.sub(r'(simulation_world\.h", )(\d+)', world_line, text)
        text = text.replace("return false;\n\t}\n\n\tbool is_connected()",
                            "return m_world_type == _simulation_world_type_playback;\n\t}\n\n\tbool is_connected()")
        text = text.replace("if (!is_authority())", "if (!is_authority() || is_playback())")
        text = text.replace("void iterator_begin(s_simulation_world_view_iterator *iterator, unsigned long view_type_mask) const;",
                            "static void iterator_begin(s_simulation_world_view_iterator *iterator, unsigned long view_type_mask);")
        text = text.replace('#include "simulation/simulation_players.h"',
                            '#include "simulation/simulation_players.h"\n#include "simulation/simulation_queue.h"')
        text = text.replace("s_simulation_queued_update *m_update_queue_tail;",
                            "s_simulation_queued_update *m_update_queue_tail;\n"
                            "\tc_simulation_queue m_bookkeeping_simulation_queue;\n\tc_simulation_queue m_game_simulation_queue;")
        text = text.replace("long get_world_type() const", """bool simulation_queues_empty() const;
	void simulation_queue_allocate(long type, long data_size, s_simulation_queue_element **element_out);
	void simulation_queue_enqueue(s_simulation_queue_element *element);
	void simulation_queue_deallocate(s_simulation_queue_element *element);
	void build_update_queues(struct simulation_update *update);
	static void dispose_update(struct simulation_update *update);
	static void apply_simulation_queue(c_simulation_queue const *simulation_queue);

	long get_world_type() const""")
        text = text.replace("bool is_distributed() const", r"""bool is_synchronous() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_world.h", 600, exists());
		return m_world_type == _simulation_world_type_synchronous_authority || m_world_type == _simulation_world_type_synchronous_client;
	}

	bool is_distributed() const""")
        text = text.replace("void send_player_acknowledgements(bool",
                            "friend void simulation_notify_reset_complete();\n\tvoid send_player_acknowledgements(bool")
        text = text.replace("void build_update(struct simulation_update *update);",
                            "void build_update(bool in_progress, struct simulation_update *update);")
    elif name == "simulation/simulation_update.h":
        # The bookkeeping and game queues are transferred by build_update_queues.
        text = text.replace('#include "simulation/simulation_actors.h"',
                            '#include "simulation/simulation_actors.h"\n#include "simulation/simulation_queue.h"\n#include "memory/static_arrays.h"\n#include "networking/replication/replication_encoding.h"')
        text = text.replace("struct simulation_player_update\n{",
                            "struct simulation_player_update\n{\n\tsimulation_player_update() {}")
        start = text.index("struct simulation_update\n{")
        end = text.index("\n};", start)
        text = text[:start] + """enum e_simulation_update_flag
{
	_simulation_update_simulation_in_progress_bit = 0,
	_simulation_update_flush_gamestate_bit = 1,
	_simulation_update_game_simulation_queue_requires_application_bit = 3
};

struct s_determinism_verification
{
	unsigned long data[26];
};

struct simulation_update
{
	long update_number;
	c_flags_no_init<e_simulation_update_flag, word, 4> flags;
	unsigned long valid_player_mask;
	byte unknown0C[0xD0 - 0xC];
	long verify_game_time;
	unsigned long verify_random_seed;
	s_determinism_verification determinism_verification;
	mutable c_simulation_queue game_simulation_queue;
	player_action player_actions[k_maximum_players];
	unsigned long valid_actor_mask;
	long actor_unit_indices[k_network_maximum_actors_per_simulation];
	unit_control_data actor_control[k_network_maximum_actors_per_simulation];
	bool machine_update_valid;
	simulation_machine_update machine_update;
	c_flags_no_init<long, unsigned long, k_maximum_players> valid_player_prediction_mask;
	s_player_prediction player_prediction[k_maximum_players];
	mutable c_simulation_queue bookkeeping_simulation_queue;""" + text[end:]
        text += '\nstatic_assert(sizeof(struct simulation_update) == 0x14B0, "simulation_update");\n'
    elif name == "simulation/simulation_view.h":
        text = text.replace("void send_message(long message_type, long message_size, void const *message_payload) const;",
                            "void send_message(long message_type, long message_size, void const *message_payload, bool out_of_band) const;")
        text = re.sub(r"(SIMULATION_VIEW_H, )(\d+)",
                      lambda m: m[1] + str(int(m[2]) + 12) if 379 <= int(m[2]) <= 619 else m[0], text)
    elif name == "ai/actors.h":
        # actor_datum grew from 0x898 to 0x8a0. The two added regions
        # have unknown contents. State starts at 0x88 and input at 0x234.
        text = text.replace("actor_state_data state;", "byte unknown84[4];\n\tactor_state_data state;")
        text = text.replace("bool arrived;", "byte unknown1A3[5];\n\tbool arrived;")
        text += '\nstatic_assert(sizeof(actor_datum) == 0x8a0, "actor_datum");\n'
    elif name == "interface/user_interface_memory.h":
        text = text.replace("unsigned int size", "size_t size")
    elif name == "architect/h2alang/h2alang.h":
        text = text.replace('load((long)utf8_string)', 'load((ptrdiff_t)utf8_string)').replace('void load(long id)', 'void load(ptrdiff_t id)')
    elif name == "physics/havok_utilities.h":
        text = text.replace('#include "physics/havok_math.h"', "")
    elif name == "effects/particle_states.h":
        text = '#include "math/integer_math.h"\n' + re.sub(
            r"__asm\s*\{\s*bsf ecx, states\s*mov state_index, ecx\s*\}", "_BitScanForward(&state_index, states);", text)
    elif name == "shaders/shader_postprocess_definitions.h":
        text = text.replace("SHADER_POSTPROCESS_DEFINITIONS_H, 1120,", "SHADER_POSTPROCESS_DEFINITIONS_H, 1128,")
        text = text.replace("/* ---------- inline code */", "extern long g_vertex_shader_platform;")
        text = text.replace("&shader_template->postprocess_definition, 0, s_shader_template_postprocess_definition_new",
                            "&shader_template->postprocess_definition, g_vertex_shader_platform, s_shader_template_postprocess_definition_new")
    elif name == "render/render_objects.h":
        text = text.replace("unsigned long region_section_indices_count", "size_t region_section_indices_count")
    elif name == "interface/first_person_weapons.h":
        text = text.replace("long first_person_object_index, long maximum_model_count, render_first_person_model *models);",
                            "long first_person_object_index, real_point3d const *position, real_vector3d const *forward, "
                            "real_vector3d const *up, long maximum_model_count, render_first_person_model *models, bool unknown);")
    elif name == "render/render_visible_geometry.h":
        # The three pointers precede the packed flags. Geometry and visibility are at +0x1C and +0x28.
        start = text.index("\tunsigned long flags : 21;")
        end = text.index("\n};", start)
        fields = text[start:end].splitlines()
        pointers = [line for line in fields if "*" in line.split("/*")[0]]
        text = text[:start] + "\n".join(pointers + [line for line in fields if line not in pointers]) + text[end:]

        # The MCC iterator calls lowest_bit_set for nonzero words.
        text = text.replace("RENDER_VISIBLE_GEOMETRY_H, 127,", "RENDER_VISIBLE_GEOMETRY_H, 131,")
        text = text.replace("least_significant_bit(m_current_long)", "lowest_bit_set(m_current_long)")
        text = text.replace("SET_BIT(m_current_long, bit_index, false);", "m_current_long &= ~(1UL << bit_index);")
        start = text.index("\t__forceinline long least_significant_bit(long value)")
        end = text.index("\tshort m_size_in_longs;", start)
        text = '#include "math/integer_math.h"\n' + text[:start] + text[end:]
    elif name == "cseries/debug_memory.h":
        text = text.replace("debug_malloc(unsigned int size", "debug_malloc(size_t size")
    elif name == "cseries/cseries.h":
        for ident in ("strlen_debug", "csstrnlen", "size", "buffer_size", "address", "align_address", "count"):
            text = text.replace("unsigned int " + ident, "size_t " + ident)
        text = text.replace("unsigned int mask = (1 << alignment_bits) - 1;",
                            "size_t mask = (long)((1ULL << alignment_bits) - 1);")
        text = text.replace("(unsigned int)pointer", "(size_t)pointer")
    elif name in ("cseries/allocation.h", "saved_games/game_state_allocation.h", "cache/physical_memory_map.h"):
        text = text.replace("ALLOCATE(unsigned int size", "ALLOCATE(size_t size")
    elif name == "memory/static_arrays.h":
        text = text.replace("cvsnzprintf(m_string + current_length, k_maximum_count - current_length",
                            "cvsnzprintf(m_string + current_length, (size_t)k_maximum_count - current_length")
        text = text.replace("unsigned long const *arguments", "size_t const *arguments")
        # The stack checks its own count before checking the requested index.
        text = text.replace("bool valid() const\n\t{\n\t\treturn m_count >= 0",
                            "bool valid(long index) const\n\t{\n"
                            "\t\tmatch_assert(STATIC_ARRAYS_H, 85, valid());\n"
                            "\t\treturn VALID_INDEX(index, m_count);\n\t}\n\n"
                            "\tbool valid() const\n\t{\n\t\treturn m_count >= 0")
        text = text.replace("index>=0 && index<m_count && m_count<=k_maximum_count", "valid(index)")
        start = text.index("template<long k_maximum_count>\nclass c_static_flags\n")
        end = text.index("template<long k_maximum_count>\nclass c_static_string", start)
        flags = text[start:end]
        flags = flags.replace("index>=0 && index<k_maximum_count", "VALID_INDEX(index, k_maximum_count)")
        flags = flags.replace("count>=0 && count<=k_maximum_count", "IN_RANGE_INCLUSIVE(count, 0, k_maximum_count)")
        begin = flags.index("\tvoid set_range(long count)")
        end_range = flags.index("\tvoid and_range(", begin)
        # Set the leading full words and preserve bits above count in the final word.
        flags = flags[:begin] + """#pragma push_macro("memset")
#undef memset
	void set_range(long count)
	{
		match_assert(STATIC_ARRAYS_H, 2013, IN_RANGE_INCLUSIVE(count, 0, k_maximum_count));

		if (count != 0)
		{
			long const total_flag_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
			long flag_containing_bit = BIT_VECTOR_SIZE_IN_LONGS(count) - 1;
			match_assert(STATIC_ARRAYS_H, 2027, VALID_INDEX(flag_containing_bit, total_flag_count));

			if (flag_containing_bit != 0)
			{
				byte *address = (byte *)m_flags;
				long byte_count = flag_containing_bit * sizeof(unsigned long);
				match_assert(STATIC_ARRAYS_H, 2034, (address + byte_count) <= (byte*)&m_flags[total_flag_count]);
				memset(address, -1, byte_count);
			}

			m_flags[flag_containing_bit] |= (unsigned long)((1ui64 << (count - LONG_BITS * flag_containing_bit)) - 1);
		}
	}
#pragma pop_macro("memset")

""" + flags[end_range:]
        text = text[:start] + flags.replace("k_maximum_count", "t_type_maximum_count") + text[end:]
        lines = {19: 31, 20: 32, 38: 63, 57: 86, 58: 87, 59: 89, 61: 91, 62: 92, 64: 96, 65: 97, 89: 127, 91: 129,
                 354: 845, 381: 872, 382: 873, 555: 1306, 556: 1307, 592: 1343, 623: 1454,
                 634: 1465, 646: 1477, 731: 1588, 770: 1879, 781: 1890, 782: 1891, 789: 1900,
                 791: 1902, 898: 2090, 909: 2101}
        text = re.sub(r"(STATIC_ARRAYS_H, )(\d+),", lambda m: f"{m[1]}{lines.get(int(m[2]), int(m[2]))},", text)
    elif name == "scenario/scenario.h":
        text = text.replace("void *address;\n\tunsigned long unused[1];", "void *__ptr32 address;\n\tunsigned long unused[1];")
        text += '\nstatic_assert(sizeof(scenario_structure_bsp_reference) == 0x44, "bsp reference");\n'
    elif name == "memory/data.h":
        text = text.replace("\tvoid *data;\n\tvoid *in_use_bit_vector;\n};",
                            "\tshort isolated_next_identifier;\n\t__int64 data_ofs;\n"
                            "\t__int64 in_use_bit_vector_ofs;\n};\n"
                            'static_assert(sizeof(s_data_array) == 0x58, "s_data_array");')
    elif name == "rasterizer/rasterizer.h":
        # Text uses offset at +0, map at +0x10 and the shader flag at +0xC7.
        text = text.replace("\trasterizer_meter_parameters const *meter_parameters;\n", "")
        text = text.replace("\treal_argb_color plasma_fade;\n\tbool doing_plasma_effect;\n", "")
        text = text.replace("\tbool use_shader;", "\tbool use_shader;\n\tbyte unknownC8[8];")
        text += '\nstatic_assert(sizeof(rasterizer_dynamic_screen_geometry_parameters) == 0xD0, "screen geometry");\n'
    elif name == "rasterizer/rasterizer_text.h":
        text = text.replace("rasterizer_text_draw_character(dynamic_screen_vertex const *vertices);",
                            "rasterizer_text_draw_character(dynamic_screen_vertex const *vertices, long font_texture_index);")
    elif name == "rasterizer/rasterizer_transparent_geometry.h":
        text = text.replace("k_rasterizer_transparent_node_data_size = 64", "k_rasterizer_transparent_node_data_size = 88")
        text = text.replace("byte context_data[36];", "byte context_data[48];")
        text += '\nstatic_assert(sizeof(s_rasterizer_transparent_node) == 0x190, "transparent node");\n'
        text += 'static_assert(sizeof(s_rasterizer_transparent_dynamic_node_func_data) == 88, "dynamic node data");\n'
    elif name == "render/shader_extern_info.h":
        # add_object_geometry_sections_to_be_rendered compares the full context values.
        text = text.replace("long context;", "ptrdiff_t context;")
    elif name == "visibility/visibility_collection.h":
        # Flags are at +0x2A80, the sphere center at +0x2A88 and collection type at +0x2A98.
        text = text.replace("s_visible_items m_items;", "s_visible_items m_items;\n\tlong unknown2A7C;")
    elif name == "render/render_cameras.h":
        # Visibility and lighting callers request the normalized sphere diameter.
        text = text.replace(
            "render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius);",
            "render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius, bool adjust_for_viewport = true);")
    elif name == "math/integer_math.h":
        start = text.index("inline int least_significant_bit(int value)\n{")
        end = text.index("\n}", start) + 2
        text = text[:start] + """extern "C" unsigned char _BitScanForward(unsigned long *, unsigned long);
inline int least_significant_bit(int value)
{
    unsigned long bit;
    _BitScanForward(&bit, value);
    return bit;
}""" + text[end:]
    elif name == "math/random_math.h":
        text = re.sub(r"(_random_direction3d\([^;\n]+real_vector3d \*)direction\);", r"\1__restrict direction);", text)
        text = re.sub(r"match_header_line_base\((\d+)\)", lambda m: f"match_header_line_base({int(m[1]) + 3})", text)
    elif name == "math/color_math.h":
        text = text.replace("REAL_MATH_H, 2179,", "REAL_MATH_H, 2180,")
    elif name == "tag_files/tag_groups.h":
        # MCC stores a 32-bit offset in tag blocks and tag data.
        text = text.replace("void *address; // of 2004, for code that is not converted yet", "void *__ptr32 address;")
    elif name == "tag_files/tag_group_access.h":
        access = Path("versions/1.3248.0.0/source/tag_files/tag_group_access.h")
        text = access.read_text().replace('#include "tag_files/tag_groups.h"\n', '')
    elif name == "math/real_math.h":
        # After the 2D vector routines the MCC header lines advance by one.
        text = re.sub(r"(match_header_line_base\(|REAL_MATH_H, )(\d{4})",
                      lambda m: m[1] + str(int(m[2]) + 1), text)
        start = text.index("inline long real_to_long_round(real x)\n{")
        end = text.index("\n}", start) + 2
        text = text[:start] + """inline long real_to_long_round(real x)
{
    return x >= 0.0f ? (long)(x + 0.5f) : (long)(x - 0.5f);
}""" + text[end:]
    elif name == "cseries/profile.h":
        start = text.index("#ifdef _XBOX\ninline __int64 RDTSC")
        end = text.index("\n}", start) + 2
        text = text[:start] + """extern "C" unsigned __int64 __rdtsc();
inline __int64 RDTSC(void) { return __rdtsc(); }""" + text[end:]
    return text


def write_header(root, name, text):
    path = root / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="latin1", newline="\n")


def include_options(source, build, version):
    """Return additional compiler arguments for an explicitly opted-in unit."""
    text = Path(source).read_text(encoding="latin1")
    if not text.startswith(MARKER):
        return []
    include = version / "include"
    generated = build / "vista"
    ids = set(ID.findall(text))
    todo = INCLUDES.findall(text)
    visited = set()
    while todo:
        name = todo.pop()
        if name in visited or ".." in Path(name).parts or Path(name).is_absolute():
            continue
        visited.add(name)
        path = include / name
        if not path.is_file():
            path = VISTA / name
        if not path.is_file() or name == ID_FILE:
            continue
        original = path.read_text(encoding="latin1")
        header = adapt_header(name, original) if path == VISTA / name else original
        if original != header:
            write_header(generated, name, header)
        ids.update(ID.findall(header))
        todo.extend(INCLUDES.findall(header))

    # The MSVC frontend throws BufferOverflow on large symbol tables. Wibo
    # cannot handle that C++ exception. All the string IDs have explicit
    # initializers, so omitting unused names leaves the remaining values intact.
    if ID_FILE in visited:
        ids.update(("_string_id_invalid", "_string_id_empty_string"))
        header = (VISTA / ID_FILE).read_text(encoding="latin1")
        header = re.sub(r'^\s*(_string_id_\w+)\s*=.*$', lambda m: m[0] if m[1] in ids else "",
                        header, flags=re.MULTILINE)
        # Only adjust static IDs supported by MCC instructions or named data tables.
        # The high byte is the string length. Insertions shift the low 24-bit index.
        def remap_static_id(match):
            value = int(match[2], 16)
            index = value & 0xffffff
            if index in (0x12A, 0x12D, 0x12E, 0x135, 0x136, 0x137, 0x138, 0x13C, 0x13D, 0x13E, 0x13F, 0x146, 0x147):
                return f"{match[1]}0x{value + 4:08x}"
            if (
                0x182 <= index <= 0x185
                or 0x1A5 <= index <= 0x1B0
                or 0x1BE <= index <= 0x1C7
                or index in (
                    0x196, 0x19A, 0x19B, 0x19D, 0x19E, 0x1B4, 0x1B5, 0x1B6, 0x1B8, 0x1BA, 0x1BB, 0x1BC,
                )
            ):
                return f"{match[1]}0x{value + 7:08x}"
            if (
                index in (
                    0x1DC, 0x1E0, 0x202, 0x203, 0x204, 0x20A, 0x224, 0x225, 0x22A, 0x22B, 0x22D, 0x22E, 0x22F, 0x234,
                )
            ):
                return f"{match[1]}0x{value + 13:08x}"
            if (
                0x30A <= index <= 0x36D
                or 0x36F <= index <= 0x3CE
                or 0x447 <= index <= 0x450
                or 0x455 <= index <= 0x458
                or 0x461 <= index <= 0x51D
                or 0x53A <= index <= 0x53F
                or 0x543 <= index <= 0x548
                or 0x599 <= index <= 0x5A1
                or 0x5AB <= index <= 0x5B7
                or 0x5C7 <= index <= 0x5D2
                or 0x5F8 <= index <= 0x5FE
                or 0x605 <= index <= 0x614
                or 0x618 <= index <= 0x61C
                or 0x677 <= index <= 0x67E
                or 0x69E <= index <= 0x6A3
                or 0x6A8 <= index <= 0x6AB
                or 0x6BD <= index <= 0x6CA
                or 0x6E7 <= index <= 0x6F0
                or index in (
                    0x282, 0x286, 0x28E, 0x28F, 0x290, 0x2FF, 0x300, 0x41F, 0x420, 0x421, 0x428, 0x524, 0x525,
                    0x528, 0x529, 0x52A, 0x52D, 0x52E, 0x530, 0x531, 0x532, 0x534, 0x535, 0x536, 0x537, 0x540, 0x541,
                    0x549, 0x54A, 0x54C, 0x54D, 0x54E, 0x54F, 0x553, 0x567, 0x57F, 0x5A6, 0x5A7, 0x5B9, 0x5BA, 0x5BC, 0x5BE,
                    0x5BF, 0x5C1, 0x5C2, 0x5C4, 0x5C6, 0x5D6, 0x5DA, 0x5DB, 0x69B, 0x6B0, 0x6B1, 0x6CB,
                )
                or index in (
                    0x2EF, 0x2F0, 0x2F1, 0x2F5, 0x2F6, 0x2F7, 0x2F8, 0x2F9, 0x2FA, 0x2FB,
                    0x2FC, 0x2FD, 0x2FE, 0x308, 0x309, 0x3D9, 0x3DA, 0x3DB, 0x3DC, 0x3DF,
                    0x3E0, 0x3E1, 0x3E4, 0x3E5, 0x3E6, 0x423, 0x424, 0x425, 0x42C, 0x42E,
                    0x431, 0x432, 0x433, 0x434, 0x441,
                )
            ):
                return f"{match[1]}0x{value + 14:08x}"
            if 0x6F4 <= index <= 0x701 or index == 0x713:
                return f"{match[1]}0x{value + 17:08x}"
            if (
                0x761 <= index <= 0x76D
                or index in (0x77B, 0x77C)
            ):
                return f"{match[1]}0x{value + 19:08x}"
            if (
                0x789 <= index <= 0x795
                or 0x7CE <= index <= 0x7DF
                or 0x7E1 <= index <= 0x804
                or 0x80F <= index <= 0x817
                or 0x819 <= index <= 0x81D
                or 0x87B <= index <= 0x889
                or 0x8CD <= index <= 0x8D5
                or 0x8D7 <= index <= 0x8DB
                or 0x8E2 <= index <= 0x8EA
                or 0x922 <= index <= 0x925
                or 0x927 <= index <= 0x92A
                or index in (0x80A, 0x91C, 0x983)
                or index in (
                    0x784, 0x785, 0x799, 0x7B9, 0x7C3, 0x7C4, 0x7C5, 0x806, 0x82D, 0x83F, 0x840, 0x841,
                    0x843, 0x844, 0x8AA, 0x8AB, 0x901, 0x902, 0x936, 0x957, 0x95D, 0x977,
                )
                or index in (
                    0x79B, 0x79C, 0x79D, 0x79E, 0x79F, 0x7A0, 0x7A1, 0x7C2, 0x7C7, 0x81F,
                    0x820, 0x82E, 0x82F, 0x830, 0x831, 0x832, 0x833, 0x834, 0x835, 0x836,
                    0x837, 0x838, 0x83B, 0x83C, 0x83D, 0x83E, 0x846, 0x847, 0x848, 0x853,
                    0x855, 0x856, 0x857, 0x858, 0x859, 0x85A, 0x85C, 0x85E, 0x85F, 0x861,
                    0x862, 0x864, 0x865, 0x866, 0x867, 0x868, 0x869, 0x86B, 0x86C, 0x86D,
                    0x86E, 0x86F, 0x876, 0x88A, 0x895, 0x896, 0x897, 0x899, 0x89A, 0x89C,
                    0x89D, 0x89F, 0x8A0, 0x8A1, 0x8AC, 0x8AD, 0x8AE, 0x8AF, 0x8B0, 0x8B1,
                    0x8B2, 0x8B3, 0x8B4, 0x8B5, 0x8B6, 0x8B7, 0x8B8, 0x8B9, 0x8BA, 0x8BB,
                    0x8BC, 0x8BD, 0x8BE, 0x8BF, 0x8C0, 0x8DC, 0x907, 0x92B, 0x92C, 0x92D,
                    0x956, 0x95F, 0x960, 0x961, 0x962, 0x963, 0x978, 0x979, 0x97A, 0x97E,
                    0x97F,
                )
            ):
                return f"{match[1]}0x{value + 23:08x}"
            if index in (
                0x279,
            ):
                return f"{match[1]}0x{value + 13:08x}"
            if index in (
                0x721, 0x722, 0x723, 0x724, 0x726, 0x727, 0x728, 0x729, 0x72B, 0x72C,
                0x72D, 0x72E,
            ):
                return f"{match[1]}0x{value + 17:08x}"
            if index in (
                0x72F, 0x730, 0x731, 0x732, 0x733, 0x734, 0x735, 0x736, 0x737, 0x738,
                0x739, 0x73A, 0x73D, 0x73E, 0x757, 0x758, 0x759, 0x75A, 0x75B,
            ):
                return f"{match[1]}0x{value + 19:08x}"
            if index in (0x233, 0x238):
                return f"{match[1]}0x{value + 13:08x}"
            if index == 0x437:
                return f"{match[1]}0x{value + 14:08x}"
            if index == 0x717:
                return f"{match[1]}0x{value + 17:08x}"
            if 0x777 <= index <= 0x77A:
                return f"{match[1]}0x{value + 19:08x}"
            if index == 0x906:
                return f"{match[1]}0x{value + 23:08x}"
            return match[0]

        header = re.sub(r"(_string_id_\w+\s*=\s*)(0x[0-9a-fA-F]+)", remap_static_id, header)
        write_header(generated, ID_FILE, header)
    return [f"/I{root}" for root in (include, generated, VISTA)]
