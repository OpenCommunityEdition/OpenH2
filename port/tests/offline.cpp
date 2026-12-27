/* ---------- headers */

#include "offline.h"
#include "files/dvd.h"
#include "online/local_users.h"
#include <stdio.h>

/* ---------- public code */

bool test_local_users(c_local_users &users)
{
	for (long i = 0; i < k_number_of_users; i++)
		if (users.get(i))
			return SDL_SetError("Offline startup retained a local user");

	if (users.set_player_profile(-1, 0) != -1 || users.set_player_profile(4, 0) != -1 ||
		users.set_player_profile(3, 10) != 0 || users.set_player_profile(0, 12) != 1 ||
		users.set_player_profile(3, 11) != 0 || users.get(0)->profile_index != 11 ||
		users.get(0)->user_identifier.userid != 0xFEDCBA9876540003ULL ||
		users.get(1)->user_identifier.userid != 0xFEDCBA9876540000ULL ||
		users.get(0)->user_identifier.user_flags != 0xBAD00000 || users.get(0)->online_user.userid)
		return SDL_SetError("Incorrect offline player identifier or local slot");

	s_xuid owner = { 101, 0x104 };
	if (users.sign_in_guest(1, 0) || users.set_online_user(1, users.get(1)->user_identifier) ||
		users.set_online_user(4, owner) || !users.set_online_user(0, owner) ||
		users.set_online_user(1, owner) || users.set_online_user(1, { 102, 1 }) ||
		users.set_player_profile(1, 13) != 2 || users.set_player_profile(2, 14) != 3 ||
		!users.sign_in_guest(1, 0) || users.sign_in_guest(2, 1) ||
		!users.sign_in_guest(2, 0) || !users.sign_in_guest(3, 0))
		return SDL_SetError("Invalid sponsor or guest admission");

	for (long i = 1; i <= 3; i++)
		if (users.get(i)->user_identifier.userid != owner.userid ||
			users.get(i)->user_identifier.user_flags != owner.user_flags + i)
			return SDL_SetError("Incorrect guest number or account flags");
	users.sign_out(2);
	if (users.get(2) || users.set_player_profile(1, 15) != 2 || !users.sign_in_guest(2, 0) ||
		users.get(2)->online_user.user_flags != 0x106 || !users.get(3))
		return SDL_SetError("Freed guest number was not reused");
	users.sign_out(0);
	if (users.get(0) || users.get(1) || users.get(2) || users.get(3))
		return SDL_SetError("Sponsor sign-out retained a guest");

	if (users.set_player_profile(2, 5) != 0 || users.set_player_profile(0, 6) != 1 ||
		users.set_player_profile(1, 7) != 2 || users.set_player_profile(3, 8) != 3 ||
		!users.set_online_user(0, owner) || !users.set_online_user(1, { 102, 0 }) ||
		!users.sign_in_guest(2, 0) || !users.sign_in_guest(3, 1))
		return SDL_SetError("Two local accounts could not each sponsor a guest");
	users.sign_out(0);
	if (users.get(0) || users.get(2) || !users.get(1) || !users.get(3) ||
		users.set_player_profile(2, 9) != 0)
		return SDL_SetError("Sign-out affected another account");

	users.switch_to_offline();
	if (users.get(1)->online_user.userid || users.get(3)->online_user.userid ||
		users.get(3)->online_user.user_flags || users.get(3)->user_identifier.userid != 102 ||
		users.get(3)->user_identifier.user_flags != 1 || users.get(3)->profile_index != 8 ||
		users.get(0)->user_identifier.userid != 0xFEDCBA9876540002ULL || users.sign_in_guest(0, 1))
		return SDL_SetError("Service loss retained access or changed local identity");
	puts("Verified offline profiles, guests, sign-out and service loss");
	return true;
}

bool test_dvd(void)
{
	char signature[4];
	s_dvd_file const *file = dvd_find_file("d:/MAPS/MainMenu.map");
	if (!file || !dvd_read(file->path, 2044, signature, 4) || SDL_memcmp(signature, "toof", 4) ||
		!dvd_read(file->path, file->size - 4, signature, 4))
		return SDL_SetError("Failed case-insensitive DVD read");
	if (dvd_read(file->path, file->size - 3, signature, 4) ||
		dvd_read(file->path, 0xFFFFFFFF, signature, 1) || dvd_read(file->path, 1, signature, 0xFFFFFFFF) ||
		dvd_find_file("default.xbe") || dvd_find_file("D:/maps/../default.xbe") ||
		dvd_find_file("T:/maps/mainmenu.map") || dvd_find_file("W:/maps/mainmenu.map") ||
		dvd_find_file("C:/default.xbe") || dvd_find_file("D:/maps/") || dvd_find_file("D://default.xbe"))
		return SDL_SetError("DVD accepted an invalid path or read range");
	SDL_ClearError();
	return true;
}
