/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_error_dialog.h"
#include "main/levels.h"
#include "main/multiplayer_map_names.h"

/* The names of this file and of what is in it are ours: the program has no assertion here. The object stands between those of
main/map_repository.cpp and achievements/achievement_base.cpp. */

/* ---------- structures */

struct s_multiplayer_map_name
{
	long map_id;
	wchar_t name[32];
	char const *scenario_path;
};

/* ---------- constants */

/* the multiplayer maps that the game came with on the Xbox */
static s_multiplayer_map_name const original_multiplayer_maps[] =
{
	{ 50, L"Lockout", "scenarios\\multi\\lockout\\lockout" },
	{ 20, L"Midship", "scenarios\\multi\\midship\\midship" },
	{ 10, L"Cyclotron", "scenarios\\multi\\cyclotron\\cyclotron" },
	{ 30, L"Zanzibar", "scenarios\\multi\\zanzibar\\zanzibar" },
	{ 40, L"Waterworks", "scenarios\\multi\\waterworks\\waterworks" },
	{ 80, L"Ascension", "scenarios\\multi\\ascension\\ascension" },
	{ 70, L"Colossus", "scenarios\\multi\\colossus\\colossus" },
	{ 60, L"Burial Mounds", "scenarios\\multi\\burial_mounds\\burial_mounds" },
	{ 110, L"Coagulation", "scenarios\\multi\\halo\\coagulation\\coagulation" },
	{ 100, L"Battle Creek", "scenarios\\multi\\halo\\beavercreek\\beavercreek" },
	{ 800, L"Headlong", "scenarios\\multi\\headlong\\headlong" },
	{ 120, L"Foundation", "scenarios\\multi\\marathon\\foundation\\foundation" }
};

/* ---------- globals */

/* The mistakes in the Japanese and Korean texts are the original's. */

static wchar_t const *local_player_missing_map_text[k_language_count] =
{
	L"You are missing a map required by this playlist. It may be available for download.",
	L"\x3053\x3063\x30d7\x30ec\x30a4\x30ea\x30b9\x30c8\x306b\x5fc5\x8981\x306a\x30de\x30c3\x30d7\x304c\x898b\x3064\x304b\x308a\x307e\x305b\x3093\x3002\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9\x3067\x5165\x624b\x53ef\x80fd\x304b\x3069\x3046\x304b\x3054\x78ba\x8a8d\x304f\x3060\x3055\x3044",
	L"Ihnen fehlt eine Karte, die f\xfcr diese Spielliste erforderlich ist. Sie k\xf6nnte zum Herunterladen verf\xfcgbar sein.",
	L"Cette liste de cartes comprend une carte que vous ne poss\xe9" L"dez pas. Celle-ci est peut-\xeatre disponible en t\xe9l\xe9" L"chargement.",
	L"No tienes un mapa necesario para esta lista de juego. Puede estar disponible para ser descargado.",
	L"Non possiedi una mappa richiesta da questo elenco partite. Se disponibile, scarica la mappa.",
	L"\xc774 \xacc8\xc784\xc5d0 \xd544\xc694\xd55c \xc9c0\xb3c4\xac00 \xc5c6\xc2b5\xb2c8\xb2e4. \xc9c0\xb3c4\xb97c \xb2e4\xc6b4\xb85c\xb4dc \xd558\xc2ed\xc2dc\xc624.",
	L"\x6b64\x904a\x6232\x6e05\x55ae\x7f3a\x5c11\x4e00\x500b\x5fc5\x8981\x7684\x5730\x5716\xff0c\x5730\x5716\x53ef\x4e0b\x8f09\x53d6\x5f97\x3002",
	L""
};

static wchar_t const *party_member_missing_map_text[k_language_count] =
{
	L"A player in your party is missing a map required by this playlist. Please choose a different playlist.",
	L"\x30d1\x30fc\x30c6\x30a3\x30fc\x4e2d\x306b\x306f\x3001\x3053\x306e\x30d7\x30ec\x30a4\x30ea\x30b9\x30c8\x306b\x5fc5\x8981\x306a\x30de\x30c3\x30d7\x3092\x6301\x3063\x3066\x3044\x306a\x3044\x30e1\x30f3\x30d0\x30fc\x304c\x3044\x307e\x3059\x3002\x4ed6\x306e\x30d7\x30ec\x30a4\x30ea\x30b9\x30c8\x3092\x9078\x629e\x3057\x3066\x304f\x3060\x3055\x3044",
	L"Einem Spieler in Ihrer Gruppe fehlt eine Karte, die f\xfcr diese Spielliste erforderlich ist. Bitte w\xe4hlen Sie eine andere Spielliste.",
	L"Cette liste comprend une carte qu'un joueur de votre groupe ne poss\xe8" L"de pas. Veuillez choisir une liste de cartes diff\xe9rente.",
	L"Un jugador de tu grupo no tiene un mapa necesario para esta lista de juego. Por favor, elige una lista de juego diferente.",
	L"Uno dei giocatori del tuo gruppo non possiede una mappa richiesta da questo elenco partite. Scegli un altro elenco partite.",
	L"\xd3c0\xd2f0 \xad6c\xc131\xc6d0 \xc911 \xb204\xad70\xac00 \xc774 \xac8c\xc784\xc5d0 \xd544\xc694\xd55c \xc9c0\xb3c4\xac \xc5c6\xc2b5\xb2c8\xb2e4. \xb2e4\xb978 \xac8c\xc784\xc744 \xc120\xd0dd\xd558\xc2ed\xc2dc\xc624.",
	L"\x5718\x968a\x4e2d\x7684\x67d0\x4f4d\x73a9\x5bb6\x7f3a\x5c11\x4e00\x500b\x5fc5\x8981\x7684\x5730\x5716\xff0c\x8acb\x9078\x64c7\x4e0d\x540c\x7684\x904a\x6232\x6e05\x55ae\x3002",
	L""
};

/* ---------- code */

bool multiplayer_map_is_original(e_map_id map_id)
{
	bool original = false;

	for (long map_index = 0; map_index < NUMBEROF(original_multiplayer_maps); map_index++)
	{
		if (map_id == original_multiplayer_maps[map_index].map_id)
		{
			original = true;
			break;
		}
	}

	return original;
}

bool multiplayer_map_is_new(e_map_id map_id)
{
	return !multiplayer_map_is_original(map_id);
}

wchar_t const *multiplayer_map_get_missing_map_text(bool local_player, bool new_map)
{
	long language = get_current_language();

	language = PIN(language, 0, k_language_count - 1);

	if (local_player)
	{
		if (new_map)
		{
			return local_player_missing_map_text[language][0] ? local_player_missing_map_text[language] : local_player_missing_map_text[_language_english];
		}

		return user_interface_get_precaching_failed_text();
	}

	return party_member_missing_map_text[language][0] ? party_member_missing_map_text[language] : party_member_missing_map_text[_language_english];
}
