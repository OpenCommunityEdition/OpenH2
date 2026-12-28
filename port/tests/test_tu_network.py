"""Check TU network services and build compatibility without a session."""

import sys
import unittest
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


# Protocol, platform, executable type, version and minimum compatible version.
STATUS = (2, 0, 2, 9809, 9809)
# Keep the expected decisions independent of the two compatibility implementations.
BUILD_CASES = {(kind, version, minimum): kind == 2 and accepted
         for kind in range(5)
         for version, minimum, accepted in (
             (9808, 9808, False), (9809, 9808, True), (9809, 9809, True),
             (9810, 9808, True), (9810, 9809, True), (9810, 9810, False))}


class Join(NamedTuple):
    online: int = 0
    invited: int = 0
    players: int = 2
    kind: int = 2
    session_class: int = 1
    privacy: int = 0
    public: int = 2
    private: int = 0
    state: int = 1


# A zero result leaves the join in progress. Later life cycle checks can
# replace an earlier rejection, even for a different executable type.
JOIN_CASES = {
    Join(): 0,
    Join(players=4, public=4): 0,
    Join(players=1, public=0, private=1): 7,
    Join(public=1, private=2, invited=1): 7,
    Join(privacy=1, private=2): 8,
    Join(privacy=1, invited=1, public=0, private=2): 0,
    Join(privacy=1, invited=1, private=1): 7,
    Join(privacy=2, invited=1, private=2): 8,
    Join(session_class=2): 10,
    Join(online=1): 10,
    Join(online=1, session_class=2): 0,
    Join(online=1, session_class=2, invited=1, privacy=1, private=2): 0,
    Join(kind=3, session_class=2): 9,
    Join(kind=4): 9,
    Join(state=5, kind=4): 13,
    Join(state=6, public=0): 12,
    Join(state=7, privacy=2): 12,
    Join(state=8, session_class=2): 12,
    Join(state=9): 0,
}


def probe_source():
    utility = "networking/network_utilities.cpp"
    writer = "networking/logic/network_session_interface.cpp"
    game = "networking/network_game_definitions.h"
    joining = "networking/logic/life_cycle/life_cycle_handler_joining.cpp"
    # Linux wchar_t is 32 bits. Only the storage for this unused name is needed.
    squad = section(game, "struct s_network_squad_status_data\n", "short life_cycle_state;")
    return "\n".join((
        r"""
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#define match_assert(file, line, test) assert(test)
#define NONE (-1)
#define NETWORK_EVENT(level, message) ((void)0)
typedef unsigned char byte;
static_assert(sizeof(long) == 4 && sizeof(void *) == 4);
""",
        section("shell/shell.h", "#define BUILD_NUMBER", "\n"),
        section("networking/network_globals.h", "struct s_network_globals\n", "\n};"),
        section("networking/network_globals.cpp", "s_network_globals network_globals =", ";"),
        section("networking/network_utilities.h", "enum e_network_executable_type\n", "\n};"),
        section("networking/transport/transport.h", "enum e_transport_platform\n", "\n};"),
        section("networking/messages/network_messages.h", "enum\n{\n\tk_network_protocol_version", "\n};"),
        section(utility, "enum\n{\n\tk_bandwidth_profiler_period_msec", "\n};"),
        section(utility, "void network_get_build_identifiers("),
        section(utility, "bool network_build_is_compatible("),
        section(game, "enum e_life_cycle_state\n", "\n};"),
        section(game, "enum e_network_game_privacy\n", "\n};"),
        section("networking/network_external.h", "enum e_network_session_class\n", "\n};"),
        section("networking/logic/network_logic.h", "enum e_life_cycle_join_result\n", "\n};"),
        section("networking/transport/transport.h", "struct s_transport_secure_key\n", "\n};"),
        section("networking/transport/transport.h", "struct s_transport_secure_address\n", "\n};"),
        section("networking/transport/transport_security.h", "struct s_transport_secure_identifier\n", "\n};"),
        squad.replace("wchar_t session_name", "unsigned short session_name") + "\n};",
        r"""
static_assert(offsetof(s_network_globals, ignore_version_checking) == 0x30);
static_assert(offsetof(s_network_globals, ignore_join_checking) == 0x31);
static_assert(offsetof(s_network_squad_status_data, session_class) == 0x10);
static_assert(offsetof(s_network_squad_status_data, session_privacy_mode) == 0x14);
static_assert(offsetof(s_network_squad_status_data, open_public_slot_count) == 0x94);
static_assert(offsetof(s_network_squad_status_data, open_private_slot_count) == 0x96);
static_assert(offsetof(s_network_squad_status_data, life_cycle_state) == 0x9E);

static bool connected;
static bool online_connection_established() { return connected; }

struct c_life_cycle_state_handler_joining
{
	bool m_joining_via_invite;
	e_life_cycle_join_result m_join_result;
	void check_remote_pre_conditions(long, s_network_squad_status_data const *);
};
""",
        section(joining, "void c_life_cycle_state_handler_joining::check_remote_pre_conditions("),
        r"""
static void check_join(s_network_squad_status_data status, bool online, bool invited, long players,
	long kind, short session_class, short privacy, short public_slots, short private_slots, short state)
{
	connected = online;
	status.executable_type = kind;
	status.session_class = session_class;
	status.session_privacy_mode = privacy;
	status.open_public_slot_count = public_slots;
	status.open_private_slot_count = private_slots;
	status.life_cycle_state = state;
	c_life_cycle_state_handler_joining joining = { invited, _life_cycle_join_result_in_progress };
	joining.check_remote_pre_conditions(players, &status);
	printf("%d\n", joining.m_join_result);
}

int main(void)
{
	s_network_squad_status_data status = {};
	s_network_squad_status_data *game_status = &status;
	assert(!network_globals.ignore_version_checking && !network_globals.ignore_join_checking);
""",
        section(writer, "game_status->protocol = k_network_protocol_version;",
                "&game_status->compatible_version);"),
        r"""
	printf("%d %d %ld %ld %ld\n", status.protocol, status.platform, status.executable_type,
		status.executable_version, status.compatible_version);
""",
        *(f"\tprintf(\"%d\\n\", network_build_is_compatible({kind}, {version}, {minimum}));"
          for kind, version, minimum in BUILD_CASES),
        *(f"\tcheck_join(status, {', '.join(map(str, case))});" for case in JOIN_CASES),
        "\treturn 0;\n}",
    ))


class TUNetwork(unittest.TestCase):
    def test_native_service_lifetime(self):
        # The original game table still calls these functions. They must link and
        # restart without a transport, command interpreter or active session.
        callbacks = [
            section(f"networking/tools/{service}.cpp", f"void {service}_{action}(")
            for service in ("remote_command", "telnet_console")
            for action in ("initialize", "process", "dispose")
        ]
        code = "\n".join((
            "#define OPENH2_NATIVE",
            *callbacks,
            section("networking/tools/telnet_console.cpp", "void telnet_console_print("),
            section("networking/tools/remote_command.cpp", "static bool remote_command_send_encoded(\n"),
            section("hs/remote/hs_remote.cpp", "bool hs_process_remote_command("),
            r"""
int main()
{
	char message[] = "test";
	for (int startup = 0; startup < 2; ++startup)
	{
		remote_command_initialize();
		telnet_console_initialize();
		telnet_console_process();
		remote_command_process();
		telnet_console_print(message);
		if (hs_process_remote_command(message) || remote_command_send_encoded(sizeof(message), message, 0, nullptr))
			return 1;
		telnet_console_dispose();
		remote_command_dispose();
	}
	return 0;
}
""",
        ))
        for defines in ("#define DEBUG\n#define ASSERTS_ENABLED\n", ""):
            with self.subTest(assertions=bool(defines)):
                run_probe(defines + code)

    def test_local_reporting(self):
        report = "networking/tools/network_debug_dump.cpp"
        code = "\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define csmemset memset
#define NUMBEROF(x) (sizeof(x) / sizeof((x)[0]))
#ifdef ASSERTS_ENABLED
#define match_assert(file, line, condition) assert(condition)
#else
#define match_assert(file, line, condition) do {} while (0)
#endif
static struct
{
	char title[32], build[32], system_name[160], sessionid[128];
	struct { bool active; } current_task;
} g_netdebug_globals;
static void csstrnzcpy(char *dest, char const *source, long size)
{
	assert(strlen(source) < size);
	memcpy(dest, source, strlen(source) + 1);
}
static void fix_system_name_if_needed() {}
static void create_sessionid() { g_netdebug_globals.sessionid[0] = 'A'; }
static void main_status(char const *, char const *, char const *) {}
static void complete(void *args) { ++*(long *)args; }
static void progress(long, long) { assert(false); }
""",
            section(report, "bool netdebug_initialize("),
            section(report, "void netdebug_upload_file("),
            section(report, "void netdebug_dispose("),
            section("hs/hs_function.cpp", "inline void network_webstats_test_submit("),
            r"""
int main()
{
	long completions = 0;
	for (long pass = 1; pass <= 2; pass++)
	{
		assert(!netdebug_initialize("title", "build", "system"));
		assert(!strcmp(g_netdebug_globals.title, "title"));
		assert(!strcmp(g_netdebug_globals.build, "build"));
		assert(!strcmp(g_netdebug_globals.system_name, "system"));
		assert(!strcmp(g_netdebug_globals.sessionid, "A"));
		netdebug_upload_file(nullptr, "test", progress, complete, &completions);
		netdebug_upload_file(nullptr, "test", nullptr, nullptr, nullptr);
		assert(completions == pass && !g_netdebug_globals.current_task.active);
		network_webstats_test_submit("test");
		netdebug_dispose();
		assert(!g_netdebug_globals.title[0] && !g_netdebug_globals.sessionid[0]);
	}
}
""",
        ))
        for defines in ("#define DEBUG\n#define ASSERTS_ENABLED\n", ""):
            with self.subTest(assertions=bool(defines)):
                run_probe(defines + code)

    def test_squad_status_and_join_checks(self):
        status, *results = run_probe(probe_source()).splitlines()
        self.assertEqual(tuple(map(int, status.split())), STATUS)
        expected = [*BUILD_CASES.items(), *JOIN_CASES.items()]
        self.assertEqual(len(results), len(expected))
        for (case, decision), result in zip(expected, results):
            with self.subTest(remote=case):
                self.assertEqual(int(result), decision)
