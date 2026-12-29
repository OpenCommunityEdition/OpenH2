"""Check one turn of the TU main loop with deterministic subsystem responses."""

import struct
import subprocess
import sys


CASES = ("paused", "menu", "game", "game-halted")


def expected(mode, debug):
    calls = []
    for name in ("main_loading_initialize", "main_game_initialize", "main_time_initialize",
                 "console_initialize", "game_initialize", "console_execute_initial_commands"):
        calls.append(name)
        if debug:
            calls.append("system_debug_memory_internal")
    if debug:
        calls.append("system_debug_memory_internal")
    calls.extend("""
        game_in_editor main_game_launch_default main_game_change_update profile_frame_start
        profile_attribute_enter_private collision_log_begin_frame input_update input_abstraction_update
        saved_game_files_update global_preferences_update font_idle async_idle shell_idle errors_idle
        tag_files_sync_idle cache_files_copy_do_work main_loading_idle async_statistics_display
        shell_application_is_paused
    """.split())
    if mode != "paused":
        calls.extend(["main_time_update", "shell_application_is_paused", "console_is_active"])
        if mode == "game-halted":
            calls.extend(["game_in_progress", "game_is_networked"])
        calls.extend("""
            main_time_frame_rate_debug terminal_update console_update telnet_console_process
            xbox_connection_update remote_command_process debug_menu_update user_interface_update
            bink_playback_update network_receive network_update simulation_update
            network_life_cycle_update simulation_in_progress
        """.split())
        if mode == "menu":
            calls.extend(["simulation_update_pregame", "network_send", "rumble_clear_all_now"])
        else:
            calls.extend("""
                game_time_update player_control_update game_update network_send game_frame
                director_update observer_update rumble_update
            """.split())
        calls.extend(["main_render", "sound_render"])
    calls.extend("""
        exceptions_update collision_log_end_frame profile_attribute_exit_private profile_frame_end
        main_game_unload game_dispose console_dispose main_loading_dispose
    """.split())
    return calls


def original():
    from tu_replay import TUReplay, require, uc, x86

    tu = TUReplay()
    cpu = tu.cpu
    # Observe the original exit request and repeat its flag change at frame end.
    writes = []

    def record_exit(cpu, access, address, size, value, data):
        writes.append((address, size, value))

    hook = cpu.hook_add(uc.UC_HOOK_MEM_WRITE, record_exit)
    tu.run("main_exit_game", instruction_limit=200)
    cpu.hook_del(hook)
    (flag, size, value), = writes
    require(size == 1 and value == 1 and cpu.mem_read(flag, 1) == b"\x01", "TU exit request")

    def bits(value):
        return struct.unpack("<I", struct.pack("<f", value))[0]

    def observe(name, *args):
        calls.append(name)
        if name == "shell_application_is_paused":
            return int(mode == "paused")
        if name in ("simulation_in_progress", "game_in_progress"):
            return int(mode.startswith("game"))
        if name == "console_is_active":
            return int(mode == "game-halted")
        if name == "profile_frame_end":
            cpu.mem_write(flag, b"\x01")
        if name == "main_time_update":
            # Supply 0.125 seconds as the x87 ST(0) return value.
            status = cpu.reg_read(x86.UC_X86_REG_FPSW)
            top = ((status >> 11) - 1) & 7
            cpu.reg_write(x86.UC_X86_REG_FPSW, (status & ~0x3800) | (top << 11))
            cpu.reg_write(x86.UC_X86_REG_FP0 + top, (1 << 63, 16380))
            tag = cpu.reg_read(x86.UC_X86_REG_FPTAG)
            cpu.reg_write(x86.UC_X86_REG_FPTAG, tag & ~(3 << (top * 2)))
        if name in ("terminal_update", "console_update", "director_update", "observer_update",
                    "rumble_update", "game_time_update", "player_control_update"):
            require(args[0] == bits(0 if mode == "game-halted" else 0.125), name)
        if name == "user_interface_update":
            require(args[0] == bits(0.125), name)
        if name == "game_time_update":
            tu.write(args[1], bits(game_seconds))
            tu.write(args[2], ticks)
        if name == "player_control_update":
            require(args[1] == bits(game_seconds), name)
        if name == "game_update":
            require(args[0] == ticks and tu.words(args[1])[0] == bits(game_seconds), name)
        if name == "game_frame":
            require(args[0] == bits(game_seconds), name)
        return 0

    for name in sorted({name for mode in CASES for name in expected(mode, True)}):
        tu.service(name, lambda *args, name=name: observe(name, *args))
    state = cpu.context_save()
    for mode in CASES:
        cpu.context_restore(state)
        cpu.mem_write(flag, b"\0")
        game_seconds, ticks = (0, 0) if mode == "game-halted" else (0.0625, 2)
        calls = []
        tu.run("main_loop", instruction_limit=20000)
        require(calls == expected(mode, True), f"TU loop mismatch in {mode}: {calls}")


def native(exe):
    for mode in CASES:
        lines = subprocess.check_output([exe, mode], text=True, timeout=5).splitlines()
        if not lines or lines[0] not in ("Debug", "Release") or lines[1:] != expected(mode, lines[0] == "Debug"):
            raise ValueError(f"Desktop loop mismatch in {mode}: {lines}")


if __name__ == "__main__":
    if len(sys.argv) == 1:
        original()
    else:
        native(sys.argv[1])
    print("Verified TU frame order and clock inputs for pause, pregame, active and halted play")
