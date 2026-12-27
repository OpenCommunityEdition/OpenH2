"""Replay TU default ranking, hopper construction and candidate ordering locally."""

import hashlib
import struct

import unicorn as uc
from unicorn import x86_const as x86

from test_tu_matchmaking import CANDIDATES, COUNTS, HOPPERS, LEADERBOARD, PLAYLISTS, deltas, levels, order
from tu_replay import STACK, TUReplay, require


def replay():
    tu = TUReplay()
    cpu = tu.cpu
    # Construct the network configuration storage interface. Stop before
    # the initializer registers its destructor with the Xbox runtime.
    initializer = "network_configuration.obj:_$E21"
    tu.run(initializer, stop=tu.target(initializer) + 0x1B)
    tu.run("network_configuration_initialize")
    require(tu.run("network_configuration_ready"), "TU configuration unavailable")
    # g_network_configuration.logic.leaderboard in the pinned executable.
    board = cpu.mem_read(0xB9987C, 2316)
    require(hashlib.sha256(board).hexdigest() == LEADERBOARD, "TU leaderboard defaults")
    for args, expected in levels():
        tu.run("network_leaderboard_calculate_skill_level", *args, instruction_limit=10000)
        result = cpu.reg_read(x86.UC_X86_REG_EAX)
        require(result == expected, f"skill {args} returned {result}, expected {expected}")
    for args, expected in deltas():
        standing, skill, opponent_standing, opponent = args
        # The static TU helper takes only opponent_skill_level on the stack.
        cpu.reg_write(x86.UC_X86_REG_ECX, standing)
        cpu.reg_write(x86.UC_X86_REG_EDI, skill)
        cpu.reg_write(x86.UC_X86_REG_EDX, opponent_standing)
        tu.run("network_leaderboard_calculate_experience_delta", opponent, instruction_limit=10000)
        result = cpu.reg_read(x86.UC_X86_REG_EAX)
        if result >= 2**31:
            result -= 2**32
        require(result == expected, f"XP {args} returned {result}, expected {expected}")
    print("TU verified 50 skill entries, 49 demotion midpoints and 7500 pairwise XP deltas")

    check_playlists(tu)

    # Only the five fields read by the comparator, at their TU offsets.
    sessions = []
    for desirability, completed, ping, gap, needed in CANDIDATES:
        session = STACK + 0x4000 + len(sessions) * 0x20C
        tu.write(session + 0x200, desirability)
        cpu.mem_write(session + 0x74, bytes([completed]))
        tu.write(session + 0x90, ping)
        tu.write(session + 0x204, gap)
        tu.write(session + 0x10C, needed)
        sessions.append(session)
    for (i, j), expected in order():
        result = tu.run("compare_available_matchmaking_sessions", sessions[i], sessions[j], 0)
        require(result == expected, f"TU candidate comparison {i}, {j}")
    print("TU verified", len(sessions)**2, "ordered candidate comparisons")


def check_playlists(tu):
    # Observe each original variant request without replacing the builder.
    variants = {}

    def record(cpu, address, size, _):
        variant, dest = tu.words(cpu.reg_read(x86.UC_X86_REG_ESP) + 4, 2)
        require(dest not in variants, "duplicate TU variant destination")
        variants[dest] = variant

    target = tu.target("build_built_in_game_variant_OLD_AND_BUSTED")
    tu.cpu.hook_add(uc.UC_HOOK_CODE, record, begin=target, end=target)
    tu.service("user_interface_tag_globals_try_and_get", lambda *_: 0)
    config = STACK + 0x200000
    tu.cpu.mem_map(config, 0x163000)
    tu.run("multiplayer_game_hopper_file_build_default", config)
    # s_multiplayer_game_config starts with 16 hoppers, then 16 playlists.
    hoppers = tu.cpu.mem_read(config, 16 * 0x614)
    require(hashlib.sha256(hoppers).hexdigest() == HOPPERS, "TU hopper defaults")
    playlists = hashlib.sha256()
    for slot, expected in enumerate(COUNTS):
        playlist = config + len(hoppers) + slot * 0x15CB8
        count, = tu.words(playlist + 68)
        require(count == expected, f"TU playlist {slot} has {count} entries")
        for i in range(count):
            entry = playlist + 72 + i * 892
            map_id, = tu.words(entry + 4)
            preference, = tu.words(entry + 584)
            variant = variants.pop(entry + 588)
            playlists.update(struct.pack("<4I", slot, map_id, preference, variant))
    require(not variants and playlists.hexdigest() == PLAYLISTS, "TU playlist selections")
    print("TU verified 16 hopper slots and", sum(COUNTS), "playlist entries")


if __name__ == "__main__":
    replay()
