#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "math/random_math.h"
#include "memory/data_compress.h"
#include "memory/static_arrays.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_message_of_the_day.h"
#include "networking/online/online_message_of_the_day_file.h"
#include "tag_files/files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\online_message_of_the_day.cpp"

enum
{
	k_motd_scratch_buffer_size = 0x10000
};

enum e_message_type
{
	_message_type_motd = 0,
	_message_type_faq
};

/* ---------- prototypes */

bool message_of_the_day_set_default_callback(c_network_storage_item_interface *interface_item);
bool message_of_the_day_build_local_file(c_network_storage_item_interface *interface_item);
bool load_message_from_disk(e_message_type message_type, c_static_wchar_string<256> *wchar_string_out);

/* ---------- globals */

char const *k_message_of_the_day_file_name = "message_of_the_day.dat";
bool disable_message_of_the_day_download = false;

static s_network_storage_item_definition g_message_of_the_day_definition =
{
	_online_storage_location_title,
	L"message_of_the_day.dat",
	1,
	NULL,
	message_of_the_day_set_default_callback,
	NULL,
	message_of_the_day_build_local_file,
};

static c_network_storage_item_interface g_message_of_the_day_interface(
	&g_message_of_the_day_definition,
	k_motd_download_buffer_max_size,
	k_motd_scratch_buffer_size + sizeof(s_message_of_the_day));

/* ---------- code */

bool load_motd_from_disk(
	s_single_message_of_the_day *return_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 242, return_buffer);

	success = load_message_from_disk(_message_type_motd, return_buffer);

	return success;
}

bool load_faq_from_disk(
	s_single_match_faq_message *return_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 254, return_buffer);

	success = load_message_from_disk(_message_type_faq, return_buffer);

	return success;
}

bool load_message_from_disk(
	e_message_type message_type,
	c_static_wchar_string<256> *wchar_string_out);

#ifdef DEBUG
void build_default_message_of_the_day(
	s_message_of_the_day *message_of_the_day)
{
	match_assert(THIS_FILE, 333, message_of_the_day);

	message_of_the_day->motd[_language_english].set(L"This was downloaded from Live!!!");
	message_of_the_day->motd[_language_japanese].set(L"_language_japanese");
	message_of_the_day->motd[_language_german].set(L"_language_german");
	message_of_the_day->motd[_language_french].set(L"_language_french");
	message_of_the_day->motd[_language_spanish].set(L"_language_spanish");
	message_of_the_day->motd[_language_italian].set(L"_language_italian");
	message_of_the_day->motd[_language_korean].set(L"_language_korean");
	message_of_the_day->motd[_language_traditional_chinese].set(L"_language_chinese");
	message_of_the_day->motd[_language_portuguese].set(L"_language_portuguese");

	for (long language = 0; language < k_language_count; language++)
	{
		message_of_the_day->faq[language].count = k_maximum_match_faq_messages;
		for (long message_index = 0; message_index < k_maximum_match_faq_messages; message_index++)
		{
			switch (message_index)
			{
			case 0:
				message_of_the_day->faq[language].messages[message_index].set(L"Don't like the default gametypes?  Make your own! From the main menu, go to \"Settings\" and \"Game Variants\" to customize every aspect of your game. You can play your custom games online with your friends by forming a party and launching an arranged game.");
				break;

			case 1:
				message_of_the_day->faq[language].messages[message_index].set(L"Stop playing with yourself.  From the main menu, select 'Create Party' and invite your friends to join the fun.  Your party will stay together as you move from game to game, just like if they were sitting right next to you.");
				break;

			case 2:
				message_of_the_day->faq[language].messages[message_index].set(L"Don't forget to try out the most devastating weapon in the Covenant arsenal \x2013 the almighty energy sword.  Press B to perform standard melee attacks or get within range, watch the reticule turn red, and pull the R trigger to lunge in for a one-hit kill.");
				break;

			case 3:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 4:
				message_of_the_day->faq[language].messages[message_index].set(L"Say what? To talk to your teammates during a game, press the white button and speak. It will automatically cut off after you stop speaking.");
				break;

			case 5:
				message_of_the_day->faq[language].messages[message_index].set(L"Take your Halo 2 online experience to the next level by taking advantage of post game stats and worldwide leaderboards at www.bungie.net.");
				break;

			case 6:
				message_of_the_day->faq[language].messages[message_index].set(L"Having problems playing on Live?  Check out the detailed troubleshooting FAQ located at www.bungie.net/support. ");
				break;

			case 7:
				message_of_the_day->faq[language].messages[message_index].set(L"Take advantage of the new waypoint system to easily identify friend from foe and keep tabs on what's happening on the battlefield. Consult your manual for additional details.");
				break;

			case 8:
				message_of_the_day->faq[language].messages[message_index].set(L"Utilize secondary colors and customizable emblems to coordinate your appearance with your friends and party members.");
				break;

			case 9:
				message_of_the_day->faq[language].messages[message_index].set(L"You've got mail! You can use text and voice messages to keep in touch with your friends and round up partners for your party.");
				break;

			case 10:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 11:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 12:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 13:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 14:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			case 15:
				message_of_the_day->faq[language].messages[message_index].set(L"Clans are groups of up to 100 players that all work together as one online entity. Take advantage of cool features on Bungie.net like private forums, a news system and stats to improve your strategies and dominate your opponents.");
				break;

			default:
				message_of_the_day->faq[language].messages[message_index].set(L"\"I'm Goin Ribs!\"  During the Halo 2 Alpha, Bungie testers would use this phrase to indicate they were traveling beneath the metal wreckage that resembles the ribs of a decayed dinosaur.");
				break;
			}
		}
	}
}
#endif // DEBUG
