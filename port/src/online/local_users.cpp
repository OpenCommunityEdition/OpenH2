/* ---------- headers */

#include "local_users.h"

/* ---------- constants */

enum : Uint32
{
	k_online_xuid_guest_mask = 0x3,
	k_online_xuid_fake_user_flags = 0xBAD00000
};

/* ---------- public code */

c_local_users::c_local_users(Uint8 const (&unique_id)[6]) : m_machine_identifier(0), m_users{}
{
	for (long i = 0; i < 6; i++)
		m_machine_identifier |= Uint64(unique_id[i]) << (16 + i * 8);
	for (s_local_user &user : m_users)
		user.controller_index = -1;
}

long c_local_users::set_player_profile(long controller_index, long profile_index)
{
	if (controller_index < 0 || controller_index >= k_number_of_controllers || profile_index < 0)
		return -1;
	long available = -1;
	for (long i = 0; i < k_number_of_users; i++)
	{
		if (m_users[i].controller_index == controller_index)
		{
			m_users[i].profile_index = profile_index;
			return i;
		}
		if (available == -1 && !get(i))
			available = i;
	}
	if (available != -1)
	{
		s_xuid identifier = { m_machine_identifier | Uint64(controller_index), k_online_xuid_fake_user_flags };
		m_users[available] = { controller_index, profile_index, identifier, {} };
	}
	return available;
}

s_local_user const *c_local_users::get(long user_index) const
{
	if (user_index < 0 || user_index >= k_number_of_users || m_users[user_index].controller_index == -1)
		return NULL;
	return &m_users[user_index];
}

bool c_local_users::set_online_user(long user_index, s_xuid account)
{
	if (!get(user_index) || m_users[user_index].online_user.userid || !account.userid ||
		(account.user_flags & k_online_xuid_guest_mask) || account.user_flags == k_online_xuid_fake_user_flags)
		return false;
	for (s_local_user const &user : m_users)
		if (user.online_user.userid == account.userid)
			return false;

	m_users[user_index].online_user = m_users[user_index].user_identifier = account;
	return true;
}

bool c_local_users::sign_in_guest(long user_index, long sponsor_index)
{
	s_local_user const *sponsor = get(sponsor_index);
	if (!get(user_index) || m_users[user_index].online_user.userid || !sponsor ||
		!sponsor->online_user.userid || (sponsor->online_user.user_flags & k_online_xuid_guest_mask))
		return false;

	s_xuid guest = sponsor->online_user;
	Uint32 used = 0;
	for (s_local_user const &user : m_users)
		if (user.online_user.userid == guest.userid)
			used |= 1u << (user.online_user.user_flags & k_online_xuid_guest_mask);

	for (Uint32 number = 1; number <= k_online_xuid_guest_mask; number++)
	{
		if (!(used & (1u << number)))
		{
			guest.user_flags |= number;
			m_users[user_index].online_user = m_users[user_index].user_identifier = guest;
			return true;
		}
	}
	return false;
}

void c_local_users::sign_out(long user_index)
{
	if (!get(user_index))
		return;
	s_xuid account = m_users[user_index].online_user;
	if (account.userid && !(account.user_flags & k_online_xuid_guest_mask))
	{
		for (s_local_user &user : m_users)
			if (user.online_user.userid == account.userid)
				user = { -1, -1, {}, {} };
	}
	else
		m_users[user_index] = { -1, -1, {}, {} };
}

void c_local_users::switch_to_offline(void)
{
	/* sep27 keeps user_identifier and the selected profile on service loss. */
	for (s_local_user &user : m_users)
		user.online_user = {};
}
