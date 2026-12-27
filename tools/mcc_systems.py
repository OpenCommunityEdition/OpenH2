#!/usr/bin/env python3
"""Read the original game's s_game_system registry from the July 2023 image."""
import struct

import mcc
from mcc_inventory import text_range
from mcc_vtables import method_bounds
from pe64_survey import functions_of

# game/game.cpp, g_game_systems. The MCC table adds determinism_debug_manager,
# game_incidents and ice_cream_flavor to the Vista list.
TABLE = 0x18179ad30
# Five entries end in tail jumps to the unaligned CRT memset thunk.
MEMSET = 0x1812efb7d
ROW = struct.Struct("<10Q")
SLOTS = ("initialize", "dispose", "initialize_for_new_map", "dispose_from_old_map",
         "initialize_for_new_structure_bsp", "dispose_from_old_structure_bsp",
         "prepare_to_switch_structure_bsp", "change_pvs", "activation")
SYSTEMS = """
determinism_debug_manager transport network_remote_reporting runtime_state random_math network
xbox_connection remote_command telnet_console console saved_game_files input_abstraction
bink_playback collision_log levels visibility_collection game_grief fog game_state game_time
game_allegiance players player_control player_training game_engine simulation scenario
physics_constants collision_debug objects object_early_movers object_scripting
scenario_kill_trigger_volumes rasterizer render structures breakable_surfaces director observer
decals c_beam contrails effects c_decorator_placement_definition point_physics sound_classes sound
game_sound_deterministic game_sound game_sound_player_effects vibration player_effect
user_interface interface cheats cinematic game_incidents hs recorded_animations debug_menu
object_placement ai havok player_positions precomputed_lighting predicted_resources
portal_activation scenario_interpolators data_mine game_save achievement_manager ice_cream_flavor
editor
""".split()


def callbacks(image, table=TABLE, systems=SYSTEMS):
    low, high, _ = text_range(image)
    for i, system in enumerate(systems):
        address = table + ROW.size * i
        offset = image.offset(address - image.base)
        if offset is None or offset + ROW.size > len(image.data):
            raise ValueError(f"Invalid game system row at {address:x}")
        pointer, *entries = ROW.unpack_from(image.data, offset)
        name = image.offset(pointer - image.base)
        if name is None or not image.data.startswith(system.encode("ascii") + b"\0", name):
            raise ValueError(f"Expected game system {system} at {address:x}")
        for slot, target in zip(SLOTS, entries, strict=True):
            if target:
                if not low <= target < high:
                    raise ValueError(f"Invalid callback for {system}.{slot} at {target:x}")
                yield address, system, slot, target


def system_sizes(image):
    targets = {target for _, _, _, target in callbacks(image)}
    pdata = {a: parts[-1][1] for a, parts in functions_of(image).items()}
    sizes = {a: end - a for a, (end, _) in method_bounds(image, pdata, targets | {MEMSET})
             if a in targets}
    if missing := targets - sizes.keys():
        raise ValueError(f"Unresolved game system callback at {min(missing):x}")
    return sizes


if __name__ == "__main__":
    image = mcc.Image(mcc.DLL)
    sizes = system_sizes(image)
    for address, system, slot, target in callbacks(image):
        print(f"{address:x}", system, slot, f"{target:x}", sizes[target], sep="\t")
