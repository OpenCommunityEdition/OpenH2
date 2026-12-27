/*
NETWORK_STUBS.CPP

What the script functions of the matchmaking hoppers and the leaderboards still call in the game for the PC.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_automation.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/network_globals.h"
#include "networking/network_stubs.h"

/* ---------- macros */

#define THIS_FILE "..\\networking\\network_stubs.cpp"

/* ---------- code */

void hopper_verify_force_failures_enable()
{
	match_assert(THIS_FILE, 9, 0 && "code removal in progress");
}

void hopper_verify_ignore_failures_enable()
{
	match_assert(THIS_FILE, 13, 0 && "code removal in progress");
}

void hopper_verify_force_failures_disable()
{
	match_assert(THIS_FILE, 17, 0 && "code removal in progress");
}

void hopper_verify_ignore_failures_disable()
{
	match_assert(THIS_FILE, 21, 0 && "code removal in progress");
}

void user_interface_set_automation_hopper_type(short hopper_type)
{
	match_assert(THIS_FILE, 25, 0 && "code removal in progress");
}

void network_test_hopper_list()
{
	match_assert(THIS_FILE, 29, 0 && "code removal in progress");
}

void network_test_hopper_print(long hopper_index)
{
	match_assert(THIS_FILE, 33, 0 && "code removal in progress");
}

void network_test_hopper_set_game(long hopper_index, long game_index)
{
	match_assert(THIS_FILE, 37, 0 && "code removal in progress");
}

void network_test_leaderboard_clear(long hopper_index, long user_index)
{
	match_assert(THIS_FILE, 42, 0 && "code removal in progress");
}

void network_test_leaderboard_set(long hopper_index, long user_index, long statistic, long value)
{
	match_assert(THIS_FILE, 46, 0 && "code removal in progress");
}

/* Nothing calls the last two functions of the file, which return false: which ones they were is a guess. */
bool network_leaderboard_set(e_network_game_hopper hopper, long user_index, e_leaderboard_statistic statistic, long value)
{
	return false;
}

bool network_leaderboard_clear(e_network_game_hopper hopper, long user_index)
{
	return false;
}
