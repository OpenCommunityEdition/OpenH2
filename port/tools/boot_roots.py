"""Link-only probes at sep27 call sites that an unavailable caller can hide."""

import re

from check_x86 import sep27_section as section


# Group by use, not by the object that owns the callee. These are address
# references, not an executable replacement for main or an ordered trace.
CALLS = {
    "boot": """
        rasterizer_preinitialize physical_memory_initialize physical_memory_stage_push
        shell_initialize cseries_initialize runtime_state_shell_initialize shell_platform_initialize
        errors_initialize real_math_initialize async_initialize global_preferences_initialize
        font_initialize tag_files_open animation_cache_new game_state_initialize rasterizer_initialize
        rasterizer_is_initialized input_initialize sound_initialize shell_platform_verify
        main_loop main_loading_initialize main_game_initialize main_time_initialize console_initialize
        game_initialize console_execute_initial_commands game_state_malloc real_math_reset_precision
    """,
    "frame": """
        main_game_launch_default main_game_change_update main_menu_launch input_update
        input_abstraction_update saved_game_files_update global_preferences_update font_idle
        async_idle shell_idle errors_idle tag_files_sync_idle cache_files_copy_do_work main_loading_idle
        main_time_update user_interface_update bink_playback_update simulation_update main_render sound_render
    """,
    "map": "main_game_load_map game_initialize_for_new_map game_dispose_from_old_map",
    "network": """
        transport_initialize network_initialize online_initialize network_receive network_update
        network_life_cycle_update network_send online_logout online_dispose network_dispose transport_dispose
    """,
    "shutdown": """
        main_game_unload game_dispose console_dispose main_loading_dispose shell_dispose
        game_state_dispose sound_dispose input_dispose rasterizer_dispose animation_cache_delete
        real_math_dispose tag_files_close errors_dispose font_dispose async_dispose shell_platform_dispose
        runtime_state_shell_dispose cseries_dispose physical_memory_stage_pop physical_memory_dispose system_exit
    """,
}


def rows(path, marker, columns):
    table = section(path, marker + " =\n{\n", "\n};")
    result = []
    for line in table.splitlines()[2:-1]:
        row = re.fullmatch(r"\s*\{\s*(.*?)\s*\},?", line)
        fields = [s.strip() for s in row[1].split(",")] if row else []
        if len(fields) != columns:
            raise ValueError(f"Review callback table in {path}: {line}")
        result.append(fields)
    return result


def roots():
    phases = {phase: names.split() for phase, names in CALLS.items()}
    systems = rows("game/game.cpp", "g_game_systems[]", 10)
    memory = rows("main/main_game.cpp", "map_memory_configuration_procs[]", 2)
    for name, start, stop, *callbacks in systems:
        if "NULL" in (start, stop):
            raise ValueError(f"Missing startup or disposal callback for {name}")
        phases["boot"].append(start)
        phases["shutdown"].append(stop)
        phases["map"].extend(f for f in callbacks if f != "NULL")
    for dispose, initialize in memory:
        phases["map"].extend([dispose, initialize])
    return {key: list(dict.fromkeys(value)) for key, value in phases.items()}, systems, memory


def declarations(source):
    # Require an actual free-function declaration for each requested address.
    header = re.compile(r"^(?:void|bool|int|real) \*?(\w+)\([^();\n]*\);", re.M)
    result = {}
    for path in sorted(source.rglob("*.h")):
        for match in header.finditer(path.read_text(encoding="utf-8")):
            result.setdefault(match[1], set()).add(match[0])
    return result


def probe(names, prototypes):
    lines = ["static_assert(sizeof(void *) == 4 && sizeof(long) == 4);",
             "static_assert(sizeof(long double) == 8 && alignof(double) == 8 && sizeof(wchar_t) == 2);",
             "enum memory_stage;",
             "typedef float real;", "struct game_options;",
             section("cache/physical_memory_map.h", "enum memory_stage\n", "\n};"),
             section("cache/physical_memory_map.h", "enum e_map_memory_configuration\n", "\n};")]
    # Only these two systems register static members. Preserve the original
    # inline empty decorator callbacks, which need no external definition.
    for owner, path in (("c_beam", "effects/beam.h"),
                        ("c_decorator_placement_definition", "decorators/decorators.h")):
        lines.append(f"class {owner} {{ public:")
        for name in names:
            if name.startswith(owner + "::"):
                method = name.split("::")[1]
                lines.append(section(path, f"static void {method}(", "\n"))
        lines.append("};")
    for name in names:
        if "::" not in name:
            options = prototypes.get(name, set())
            if len(options) != 1:
                raise ValueError(f"Check sep27 declaration for {name}: {options}")
            lines.append(next(iter(options)))
    lines.append('extern "C" void inventory_entry(void) {')
    lines.extend(f"auto volatile address_{i} = &{name};" for i, name in enumerate(names))
    return "\n".join([*lines, "}"])
