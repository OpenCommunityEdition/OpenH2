"""Replay TU default ranking, hopper construction and candidate ordering locally."""

import hashlib
import struct

import unicorn as uc
from unicorn import x86_const as x86

from test_tu_matchmaking import (CANDIDATES, COUNTS, DRAWS, ENTRIES, HOPPERS, LEADERBOARD, LIMITS,
                                 PLAYLISTS, WEIGHTS, deltas, levels, order, picks, scores)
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

    results = STACK + 0x8000
    for kind, case, record, expected in scores():
        cpu.mem_write(results, record)
        tu.run(f"network_leaderboard_calculate_{kind}_experience_delta", results, 0)
        value = cpu.reg_read(x86.UC_X86_REG_EAX)
        require(value == (expected & 0xFFFFFFFF), f"{kind} XP {case}: {value:#x}")
    print("TU verified player and clan XP totals")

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
    entries = hashlib.sha256()
    settings = hashlib.sha256()
    for slot, expected in enumerate(COUNTS):
        playlist = config + len(hoppers) + slot * 0x15CB8
        count, = tu.words(playlist + 68)
        require(count == expected, f"TU playlist {slot} has {count} entries")
        for i in range(count):
            entry = playlist + 72 + i * 892
            map_id, = tu.words(entry + 4)
            preference, = tu.words(entry + 584)
            entries.update(tu.cpu.mem_read(entry, 892))
            settings.update(tu.cpu.mem_read(entry + 588, 304))
            variant = variants.pop(entry + 588)
            playlists.update(struct.pack("<4I", slot, map_id, preference, variant))
    require(not variants and playlists.hexdigest() == PLAYLISTS, "TU playlist selections")
    require(entries.hexdigest() == ENTRIES, "TU playlist entry contents")
    require(settings.hexdigest() == "08f1c571b071be550dbf6ad769ea3807943f63428dcb0aec5dce9b3ece64d70e",
            "TU built-in variant settings")
    print("TU verified 16 hopper slots and", sum(COUNTS), "playlist entries")
    check_picks(tu, config + len(hoppers))

    # Pinned TU squad count, player count, skill levels and squad indices.
    composition = STACK + 0xA000
    tu.service("multiplayer_game_hoppers_get_hopper_configuration", lambda hopper, *_: config + hopper * 0x614)
    tu.write(composition, 2)
    tu.write(composition + 0x184, 4)
    tu.cpu.mem_write(composition + 0x248, struct.pack("<4i", 0, 20, 49, -1))
    tu.cpu.mem_write(composition + 0x2C8, struct.pack("<4i", 0, 0, 1, 0))
    for slot in range(7):
        for player, expected in enumerate((14 if slot else 0, 20, 49, 0xFFFFFFFF)):
            tu.cpu.reg_write(x86.UC_X86_REG_ECX, composition)
            tu.run("get_player_adjusted_skill_level@c_network_matchmaking_composition", player, slot)
            require(tu.cpu.reg_read(x86.UC_X86_REG_EAX) == expected, f"party skill {slot} player {player}")
    print("TU verified 28 party skill adjustments")


def check_picks(tu, lists):
    # The pinned executable reads the test index from this global.
    test_index = 0x9A0178
    seed = STACK + 0x5000
    output = STACK + 0x6000
    untouched = b"\xA5" * (4 + 304)

    def read(hopper, destination, *_):
        require(hopper == slot, "wrong hopper read")
        tu.cpu.mem_write(destination, bytes(playlist))
        return 1

    tu.service("multiplayer_game_hopper_get_status", lambda *_: 1)
    tu.service("multiplayer_game_hopper_file_read_variant_playlist", read)
    tu.service("multiplayer_game_hopper_file_map_exists", lambda map_id, *_: int(missing != 0 and map_id != missing))
    tu.service("get_local_random_seed_address", lambda *_: seed)
    tu.service("query@c_network_event", lambda *_: 0)
    require(tu.words(test_index) == (0xFFFFFFFF,), "unexpected test index")
    for slot, count in enumerate(COUNTS):
        if not count:
            continue
        playlist = tu.cpu.mem_read(lists + slot * 0x15CB8, 0x15CB8)
        for cases in (DRAWS, LIMITS) if slot == 0 else (DRAWS,):
            if cases is LIMITS:
                count = len(WEIGHTS)
                struct.pack_into("<I", playlist, 68, count)
                for i, weight in enumerate(WEIGHTS):
                    struct.pack_into("<I", playlist, 72 + i * 892 + 584, weight)
            entries = []
            for i in range(count):
                offset = 72 + i * 892
                entries.append(struct.unpack_from("<I576xI", playlist, offset + 4))
            for (initial, override, missing), (index, final) in zip(cases, picks(entries, cases), strict=True):
                tu.write(test_index, override & 0xFFFFFFFF)
                tu.write(seed, initial)
                tu.cpu.mem_write(output, untouched)
                success = tu.run("multiplayer_game_hopper_pick_game", slot, output, output + 4, instruction_limit=100000)
                expected = untouched
                if index != -1:
                    offset = 72 + index * 892
                    expected = playlist[offset + 4:offset + 8] + playlist[offset + 588:offset + 892]
                require(success == (index != -1) and tu.words(seed) == (final,) and
                        tu.cpu.mem_read(output, len(expected)) == expected,
                        f"TU draw {slot} seed {initial} override {override} missing {missing}")
    tu.write(test_index, 0xFFFFFFFF)
    print("TU verified", len(DRAWS) * sum(bool(n) for n in COUNTS) + len(LIMITS), "playlist draws")


if __name__ == "__main__":
    replay()
