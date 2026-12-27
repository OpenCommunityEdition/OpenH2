"""Local-only TU Debug squad status and join decisions with synthetic sessions."""

import struct

from unicorn import x86_const as x86

from test_tu_network import BUILD_CASES, JOIN_CASES, STATUS
from tu_replay import STACK, TUReplay, require


def replay():
    tu = TUReplay()
    cpu = tu.cpu
    squad = STACK + 0x1000
    joining = STACK + 0x2000

    # Start after csmemset and stop before the first session query. EBX
    # holds game_status. The original instructions call network_get_build_identifiers.
    writer = "network_squad_session_build_status"
    cpu.mem_write(squad, b"\xff" * 16)
    cpu.reg_write(x86.UC_X86_REG_EBX, squad)
    tu.run(writer, offset=0x15F, stop=tu.target(writer) + 0x17B)
    status = struct.unpack("<hhiii", cpu.mem_read(squad, 16))
    require(status == STATUS, f"unexpected TU squad status {status}")
    for remote, expected in BUILD_CASES.items():
        require(tu.run("network_build_is_compatible", *remote) == expected,
                f"TU build compatibility mismatch for {remote}")
    print("TU squad status", status, "verified", len(BUILD_CASES), "remote builds")

    # Supply connection state and suppress only the diagnostic event output.
    tu.service("online_connection_established", lambda *_: online)
    tu.service("query@c_network_event", lambda *_: 0, pop=4)
    for case, expected in JOIN_CASES.items():
        online = case.online
        tu.write(squad + 4, case.kind)
        cpu.mem_write(squad + 0x10, struct.pack("<hhh", case.session_class, 0, case.privacy))
        cpu.mem_write(squad + 0x94, struct.pack("<hh", case.public, case.private))
        cpu.mem_write(squad + 0x9E, struct.pack("<h", case.state))
        # Pinned handler offsets for m_joining_via_invite and m_join_result.
        cpu.mem_write(joining + 0x11, bytes([case.invited]))
        tu.write(joining + 0x104, 0)
        cpu.reg_write(x86.UC_X86_REG_ECX, joining)
        tu.run("check_remote_pre_conditions@c_life_cycle_state_handler_joining", case.players, squad)
        result, = tu.words(joining + 0x104)
        require(result == expected, f"{case} returned {result}, expected {expected}")
    print("TU verified", len(JOIN_CASES), "remote join preconditions")


if __name__ == "__main__":
    replay()
