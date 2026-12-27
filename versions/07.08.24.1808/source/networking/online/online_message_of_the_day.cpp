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

#define THIS_FILE "..\\networking\\online\\online_message_of_the_day.cpp"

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
bool write_message_of_the_day_to_utility_drive(s_message_of_the_day *message_of_the_day);
void build_motd_file_reference(s_file_reference *file_reference);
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

bool message_of_the_day_set_default_callback(
	c_network_storage_item_interface *interface_item)
{
	match_assert(THIS_FILE, 48, interface_item);
	return true;
}

bool message_of_the_day_build_local_file(
	c_network_storage_item_interface *interface_item)
{
	bool success = false;

	if (interface_item->ready() && interface_item->get_last_result() == _network_storage_queue_task_result_success)
	{
		byte const *compressed_buffer = interface_item->get_readonly_payload();
		unsigned long compressed_size = interface_item->get_payload_size();

		match_assert(THIS_FILE, 64, compressed_buffer);

		if (compressed_size > 0 && compressed_size <= k_motd_download_buffer_max_size)
		{
			unsigned long decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

			if (decompressed_size == sizeof(s_message_of_the_day))
			{
				s_network_storage_file_header *temp_buffer;
				unsigned long temp_buffer_size;

				if (interface_item->get_temp_buffer(&temp_buffer, &temp_buffer_size))
				{
					unsigned long const scratch_size = k_motd_scratch_buffer_size;

					match_assert(THIS_FILE, 89, temp_buffer_size>=k_motd_download_buffer_max_size+scratch_size+decompressed_size);

					void *scratch_buffer = offset_pointer(temp_buffer, k_motd_download_buffer_max_size);
					s_message_of_the_day *decompressed_buffer = (s_message_of_the_day *)offset_pointer(temp_buffer, k_motd_download_buffer_max_size + scratch_size);

					match_assert(THIS_FILE, 94, offset_pointer(compressed_buffer, compressed_size)<=scratch_buffer);
					match_assert(THIS_FILE, 95, offset_pointer(scratch_buffer, scratch_size)<=decompressed_buffer);

					unsigned long actual_size = 0;

					if (runtime_data_decompress(
						compressed_buffer,
						compressed_size,
						decompressed_buffer,
						&actual_size,
						decompressed_size,
						scratch_size,
						scratch_buffer))
					{
						match_assert(THIS_FILE, 101, actual_size >= sizeof(s_message_of_the_day));

						if (write_message_of_the_day_to_utility_drive(decompressed_buffer))
						{
							success = true;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("logic:storage:motd: motd failed to write file to disk"));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("logic:storage:motd: motd failed to decompress after download"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:storage:motd: motd failed to retrieve temp buffer for decompression"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"logic:storage:motd: error decompressing message of the day (compressed size %d, invalid decompressed size %d != expected %d",
					compressed_size,
					decompressed_size,
					sizeof(s_message_of_the_day)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"logic:storage:motd: error decompressing message of the day (invalid compressed size %d outside (0, %d))",
				compressed_size,
				k_motd_download_buffer_max_size));
		}
	}

	return success;
}

bool write_message_of_the_day_to_utility_drive(
	s_message_of_the_day *message_of_the_day)
{
#ifdef _XBOX
	s_file_reference file_reference;
	{
		bool success = false;

		build_motd_file_reference(&file_reference);

		if (file_create(&file_reference))
		{
			unsigned long error = 0;

			if (file_open(&file_reference, FLAG(_permission_write_bit), &error))
			{
				e_language current_language = get_current_language();
				s_single_message_of_the_day *motd_buffer = &message_of_the_day->motd[current_language];

				if (file_write(&file_reference, sizeof(s_single_message_of_the_day), motd_buffer))
				{
					s_match_faq_messages *faq_buffer = &message_of_the_day->faq[current_language];

					if (file_write(&file_reference, sizeof(s_match_faq_messages), faq_buffer))
					{
						success = true;
					}
				}

				file_close(&file_reference);
			}

			if (!success)
			{
				file_delete(&file_reference);
			}
		}

		return success;
	}
#else // _XBOX
	return false;
#endif // _XBOX
}

void build_motd_file_reference(
	s_file_reference *file_reference)
{
#ifdef _XBOX
	match_assert(THIS_FILE, 156, file_reference);
	file_reference_create_from_path(file_reference, "n:\\", true);
	file_reference_set_name(file_reference, k_message_of_the_day_file_name);
#endif // _XBOX
}

bool message_of_the_day_begin_download(
	e_controller_index controller_index)
{
	bool success = false;

	if (disable_message_of_the_day_download)
	{
		g_message_of_the_day_interface.fake_successful_download_using_default_proc();
		success = true;
	}
	else
	{
		s_xuid xuid;
		csmemset(&xuid, 0, sizeof(s_xuid));
		success = g_message_of_the_day_interface.begin_download(controller_index, &xuid, 0);
	}

	return success;
}

bool message_of_the_day_ready(
	void)
{
	bool ready = g_message_of_the_day_interface.valid() && g_message_of_the_day_interface.ready();
	return ready;
}

void message_of_the_day_clear_ready_flag(
	void)
{
	g_message_of_the_day_interface.clear_ready_flag();
}

void message_of_the_day_set_simulation_type(e_network_storage_item_simulation_type simulation_type)
{
	g_message_of_the_day_interface.set_simulation_type(simulation_type);
}

bool load_motd_from_disk(
	s_single_message_of_the_day *return_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 241, return_buffer);

	success = load_message_from_disk(_message_type_motd, return_buffer);

	return success;
}

bool load_faq_from_disk(
	s_single_match_faq_message *return_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 253, return_buffer);

	success = load_message_from_disk(_message_type_faq, return_buffer);

	return success;
}

bool load_message_from_disk(
	e_message_type message_type,
	c_static_wchar_string<256> *wchar_string_out)
{
	bool success = false;

	match_assert(THIS_FILE, 268, message_type==_message_type_faq || message_type==_message_type_motd);
	match_assert(THIS_FILE, 270, wchar_string_out);

	s_file_reference file_reference;
	build_motd_file_reference(&file_reference);

	if (file_exists(&file_reference) && message_of_the_day_ready())
	{
		unsigned long error = 0;

		if (file_open(&file_reference, FLAG(_permission_read_bit), &error))
		{
			if (file_set_position(&file_reference, 0, true))
			{
				if (message_type == _message_type_faq)
				{
					unsigned long file_offset = sizeof(s_single_message_of_the_day);
					s_match_faq_messages faq_messages;

					file_set_position(&file_reference, file_offset, true);

					if (file_read(&file_reference, sizeof(s_match_faq_messages), true, &faq_messages) &&
						faq_messages.count <= k_maximum_match_faq_messages)
					{
						long index = _random_range(
							get_local_random_seed_address(),
							NULL,
							THIS_FILE,
							293,
							0,
							(short)faq_messages.count);
						wchar_string_out->set(faq_messages.messages[index]);
						success = true;
					}
				}
				else
				{
					wchar_t buffer[256] = { 0 };

					if (file_read(&file_reference, sizeof(buffer), true, buffer))
					{
						wchar_string_out->set(buffer);
						success = true;
					}
				}
			}

			file_close(&file_reference);
		}
	}

	return success;
}

#ifdef DEBUG
void build_default_message_of_the_day(
	s_message_of_the_day *message_of_the_day)
{
	match_assert(THIS_FILE, 332, message_of_the_day);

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
