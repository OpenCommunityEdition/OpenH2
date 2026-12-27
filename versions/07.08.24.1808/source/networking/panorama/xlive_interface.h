#ifndef __XLIVE_INTERFACE_H__
#define __XLIVE_INTERFACE_H__
#pragma once

/* What the game calls in xlive.dll. halo2.exe imports it by ordinal, and the public documentation of Games for Windows - LIVE has the names. Only what our files need is declared. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_xlive_error_no_more_files = 18,
	k_xlive_error_io_incomplete = 996,
	k_xlive_error_io_pending = 997
};

/* what XGetOverlappedExtendedError returns */
#define k_xlive_result_no_more_files 0x80070012
#define k_xlive_result_insufficient_buffer 0x8007007a
#define k_xlive_result_storage_file_not_found 0x8015c004

enum
{
	k_xlive_maximum_friends = 100,
	k_xlive_gamertag_size = 16,
	k_xlive_maximum_rich_presence_length = 64,
	k_xlive_maximum_storage_path_length = 260
};

enum e_xlive_signin_state
{
	_xlive_signin_state_not_signed_in = 0,
	_xlive_signin_state_signed_in_locally,
	_xlive_signin_state_signed_in_to_live
};

/* the numbers of XUserCheckPrivilege */
enum e_xlive_privilege
{
	_xlive_privilege_user_created_content = 247,
	_xlive_privilege_communications_friends_only = 251,
	_xlive_privilege_communications = 252,
	_xlive_privilege_multiplayer_sessions = 254
};

enum e_xlive_storage_facility
{
	_xlive_storage_facility_game_clip = 1,
	_xlive_storage_facility_per_title,
	_xlive_storage_facility_per_user_title
};

/* s_xlive_achievement_details::flags */
enum
{
	_xlive_achievement_details_achieved_online = 0x00010000,
	_xlive_achievement_details_achieved = 0x00020000
};

enum
{
	/* the details without their texts */
	_xlive_achievement_enumeration_no_texts = 0x00000020
};

/* ---------- macros */

#define xlive_overlapped_is_pending(overlapped) (*(unsigned long volatile *)&(overlapped)->internal_low == k_xlive_error_io_pending)

/* ---------- types */

typedef unsigned __int64 t_xuid;

struct s_xlive_overlapped
{
	unsigned long internal_low;
	unsigned long internal_high;
	unsigned long internal_context;
	void *event;
	void *completion_routine;
	unsigned long completion_context;
	unsigned long extended_error;
};

struct s_xlive_user_achievement
{
	unsigned long user_index;
	unsigned long achievement_id;
};

struct s_xlive_achievement_details
{
	unsigned long id;
	wchar_t *label;
	wchar_t *description;
	wchar_t *unachieved_description;
	unsigned long image_id;
	unsigned long credit;
	unsigned long time_achieved_low;
	unsigned long time_achieved_high;
	unsigned long flags;
};

#pragma pack(push, 4)

struct s_xlive_friend
{
	t_xuid xuid;
	char gamertag[k_xlive_gamertag_size];
	unsigned long state;
	byte session_id[8];
	unsigned long title_id;
	unsigned __int64 user_time;
	byte invite_session_id[8];
	unsigned __int64 invite_time;
	unsigned long rich_presence_length;
	wchar_t rich_presence[k_xlive_maximum_rich_presence_length];
};

struct s_xlive_storage_download_results
{
	unsigned long bytes_total;
	t_xuid owner_xuid;
	unsigned __int64 time_created;
};

#pragma pack(pop)

/* an XSESSION_INFO, whose members have no alignment (s_xsession_info) */
struct s_xlive_session_info
{
	byte data[60];
};

/* an XINVITE_INFO */
#pragma pack(push, 4)
struct s_xlive_invite_info
{
	t_xuid invitee_xuid;
	t_xuid inviter_xuid;
	unsigned long title_id;
	s_xlive_session_info session_info;
	int from_game_invite;
};
#pragma pack(pop)

/* an XLIVEUPDATE_INFORMATION */
struct s_xlive_update_information
{
	unsigned long size;
	int system_update;
	unsigned long from_version;
	unsigned long to_version;
	wchar_t update_path[260];
};

struct s_xlive_player_list_user
{
	t_xuid xuid;
	wchar_t custom_text[32];
};

struct s_xlive_player_list_button
{
	unsigned long type;
	wchar_t custom_text[23];
};

struct s_xlive_player_list_result
{
	t_xuid selected_xuid;
	unsigned long key_code;
	unsigned long unused;
};

/* ---------- prototypes */

extern "C"
{
	int __stdcall XCloseHandle(void *handle);
	unsigned long __stdcall XCustomGetLastActionPress(unsigned long *user_index, unsigned long *action_index, t_xuid *xuid);
	unsigned long __stdcall XCustomSetAction(unsigned long action_index, wchar_t const *text, unsigned long flags);
	unsigned long __stdcall XInviteGetAcceptedInfo(unsigned long user_index, s_xlive_invite_info *info);
	long __stdcall XLiveGetUpdateInformation(s_xlive_update_information *information);
	long __stdcall XLiveUpdateSystem(wchar_t const *relaunch_command_line);
	void *__stdcall XNotifyCreateListener(unsigned __int64 areas);
	int __stdcall XNotifyGetNext(void *listener, unsigned long notification_filter, unsigned long *notification, unsigned long *param);
	unsigned long __stdcall XShowSigninUI(unsigned long pane_count, unsigned long flags);
	unsigned long __stdcall XUserGetName(unsigned long user_index, char *name, unsigned long name_size);
	e_xlive_signin_state __stdcall XUserGetSigninState(unsigned long user_index);
	unsigned long __stdcall XUserCheckPrivilege(unsigned long user_index, unsigned long privilege, int *result);
	unsigned long __stdcall XShowCustomPlayerListUI(unsigned long user_index, unsigned long flags, wchar_t const *title, wchar_t const *description, byte const *image, unsigned long image_size, s_xlive_player_list_user const *players, unsigned long player_count, s_xlive_player_list_button const *x_button, s_xlive_player_list_button const *y_button, s_xlive_player_list_result *result, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XCancelOverlapped(s_xlive_overlapped *overlapped);
	unsigned long __stdcall XGetOverlappedExtendedError(s_xlive_overlapped *overlapped);
	unsigned long __stdcall XGetOverlappedResult(s_xlive_overlapped *overlapped, unsigned long *result, int wait);
	unsigned long __stdcall XOnlineGetNatType(void);
	unsigned long __stdcall XEnumerate(void *enumerator, void *buffer, unsigned long buffer_size, unsigned long *items_returned, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XFriendsCreateEnumerator(unsigned long user_index, unsigned long starting_index, unsigned long friends_to_return, unsigned long *buffer_size, void **enumerator);
	unsigned long __stdcall XUserCreateAchievementEnumerator(unsigned long title_id, unsigned long user_index, t_xuid xuid, unsigned long detail_flags, unsigned long starting_index, unsigned long achievement_count, unsigned long *buffer_size, void **enumerator);
	unsigned long __stdcall XUserMuteListQuery(unsigned long user_index, t_xuid xuid, int *muted);
	unsigned long __stdcall XUserGetXUID(unsigned long user_index, t_xuid *xuid);
	unsigned long __stdcall XShowGamerCardUI(unsigned long user_index, t_xuid xuid);
	unsigned long __stdcall XUserWriteAchievements(unsigned long achievement_count, s_xlive_user_achievement const *achievements, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XStorageBuildServerPath(unsigned long user_index, e_xlive_storage_facility facility, void const *facility_info, unsigned long facility_info_size, wchar_t const *item_name, wchar_t *server_path, unsigned long *server_path_length);
	unsigned long __stdcall XStorageDownloadToMemory(unsigned long user_index, wchar_t const *server_path, unsigned long buffer_size, void *buffer, unsigned long results_size, s_xlive_storage_download_results *results, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XStorageUploadFromMemory(unsigned long user_index, wchar_t const *server_path, unsigned long buffer_size, void const *buffer, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XStorageDelete(unsigned long user_index, wchar_t const *server_path, s_xlive_overlapped *overlapped);
}

#endif // __XLIVE_INTERFACE_H__
