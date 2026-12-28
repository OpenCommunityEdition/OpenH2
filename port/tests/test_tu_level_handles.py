"""Check TU map handle initialization with isolated campaign and UI tables."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TULevels(unittest.TestCase):
    def test_levels(self):
        levels = "main/levels.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
enum { _campaign_id_default = 0, _map_id_none = -1 };
typedef long e_campaign_id;
typedef long e_map_id;
struct s_data_array {};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(levels, "enum\n{\n\tk_maximum_campaign_levels", "\n};"),
            section("main/level_definitions.h", "struct s_ui_levels_definition\n", "tag_block campaign_levels;\n};"),
            r"""
struct s_game_globals { tag_block runtime_levels, ui_levels; };
struct s_campaign_runtime_level_definition { long campaign_id, map_id; };
struct s_multiplayer_ui_level_definition { long map_id; };
struct scenario {};
static struct
{
	s_game_globals globals;
	s_runtime_levels_definition runtime;
	s_ui_levels_definition ui;
	s_campaign_runtime_level_definition campaign[k_maximum_campaign_levels + 1];
	s_multiplayer_ui_level_definition multiplayer[k_maximum_multiplayer_levels + 1];
} map;
static auto *scenario_get_game_globals() { return &map.globals; }
static scenario *global_scenario_try_and_get() { static scenario level; return &level; }
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
""",
            section(levels, "static s_ui_levels_definition *ui_get_level_definitions(void)\n{"),
            section(levels, "static s_runtime_levels_definition const *runtime_get_level_definitions(void)\n{"),
            r"""
static long valid, patches, campaign_count, multiplayer_count;
static s_data_array single, multi;
static s_data_array *g_single_player_map_handles = &single, *g_multiplayer_map_handles = &multi;
static void data_make_valid(s_data_array *) { valid++; }
static void handle_downloaded_maps() { patches++; }
static void sort_and_build_level_handles(s_data_array *handles, e_map_id *ids, long count, bool multiplayer)
{
	assert(handles == &single && !multiplayer);
	campaign_count = count;
	if (count)
		assert(ids[count - 1] == 37);
}
""",
            section(levels, "static s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index)\n{"),
            section(levels, "static void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id)\n{"),
            r"""
static void build_multiplayer_map_handles(s_data_array *)
{
	auto *ui = ui_get_level_definitions();
	multiplayer_count = ui ? ui->multiplayer_levels.count : 0;
}
""",
            section(levels, "void levels_initialize_for_new_map("),
            r"""
int main()
{
	auto load = [] {
		try { levels_initialize_for_new_map(); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	assert(load() && !campaign_count && !multiplayer_count);
	map.globals.runtime_levels = {1, &map.runtime};
	map.campaign[k_maximum_campaign_levels - 1].map_id = 37;
	map.runtime.campaign_levels = {k_maximum_campaign_levels, map.campaign};
	assert(load() && campaign_count == k_maximum_campaign_levels && !multiplayer_count);
	map.globals.ui_levels = {1, &map.ui};
	map.ui.multiplayer_levels = {k_maximum_multiplayer_levels, map.multiplayer};
	assert(load() && multiplayer_count == k_maximum_multiplayer_levels);
	map.ui.multiplayer_levels.count++;
	assert(!load());
	map.ui.multiplayer_levels.count--;
	map.runtime.campaign_levels.count++;
	assert(!load());
	map.runtime.campaign_levels.count--;
	map.globals.ui_levels.address = NULL;
	assert(!load() && valid == 6 && patches == 3);
	map.globals.ui_levels.address = &map.ui;
	assert(load() && valid == 8 && patches == 4);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
