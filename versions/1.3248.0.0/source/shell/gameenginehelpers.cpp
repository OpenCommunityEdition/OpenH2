#include "cseries/cseries.h"
#include "shell/halo_guid.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\gameenginehelpers.cpp"

// The map ID and GUID helper names are inferred from callers and assertions.
enum e_campaign_id
{
	_campaign_id_none = NONE,
	_campaign_id_default = 1
};

enum e_mcc_map_id : int
{
	_map_id_custom = -3,
	_map_id_special = -2,
	_map_id_none = NONE,
	k_last_halo2_map_id = 68
};

enum
{
	k_legacy_map_use_scenario_path = -2,
	k_legacy_map_none = NONE,
	k_legacy_map_special = 0x10231971
};

struct c_string_builder
{
	char text[256];

	c_string_builder(char const *format, ...);
	operator char const *() const
	{
		return text;
	}
};

s_halo_guid::s_halo_guid(e_mcc_map_id map_id)
{
	csmemset(data4, 0, sizeof(data4));
	data1 = map_id;
	data2 = 0;
	data3 = 0x8888;
}

struct s_map_and_insertion_point
{
	short map_id;
	short insertion_point;
};

void get_builtin_map_and_insertion_point(s_halo_guid const *map, s_map_and_insertion_point *pair);

// MCC indices 29 through 43 identify campaign levels. The remaining entries
// through 68 identify multiplayer maps.
e_mcc_map_id legacy_map_id_to_mcc(long map_id, bool assert_on_unknown)
{
	switch (map_id)
	{
	case 1: return (e_mcc_map_id)29;
	case 101: return (e_mcc_map_id)30;
	case 105: return (e_mcc_map_id)31;
	case 301: return (e_mcc_map_id)32;
	case 305: return (e_mcc_map_id)33;
	case 401: return (e_mcc_map_id)34;
	case 405: return (e_mcc_map_id)35;
	case 501: return (e_mcc_map_id)36;
	case 505: return (e_mcc_map_id)37;
	case 601: return (e_mcc_map_id)38;
	case 605: return (e_mcc_map_id)39;
	case 701: return (e_mcc_map_id)40;
	case 705: return (e_mcc_map_id)41;
	case 801: return (e_mcc_map_id)42;
	case 805: return (e_mcc_map_id)43;
	case 50: return (e_mcc_map_id)44;
	case 80: return (e_mcc_map_id)45;
	case 20: return (e_mcc_map_id)46;
	case 10: return (e_mcc_map_id)47;
	case 100: return (e_mcc_map_id)48;
	case 60: return (e_mcc_map_id)49;
	case 70: return (e_mcc_map_id)50;
	case 30: return (e_mcc_map_id)51;
	case 110: return (e_mcc_map_id)52;
	case 800: return (e_mcc_map_id)53;
	case 40: return (e_mcc_map_id)54;
	case 120: return (e_mcc_map_id)55;
	case 1300: return (e_mcc_map_id)56;
	case 1109: return (e_mcc_map_id)57;
	case 1302: return (e_mcc_map_id)58;
	case 1000: return (e_mcc_map_id)59;
	case 1201: return (e_mcc_map_id)60;
	case 1001: return (e_mcc_map_id)61;
	case 1002: return (e_mcc_map_id)62;
	case 1200: return (e_mcc_map_id)63;
	case 1101: return (e_mcc_map_id)64;
	case 1240: return (e_mcc_map_id)65;
	case 1239: return (e_mcc_map_id)66;
	case 91101: return (e_mcc_map_id)67;
	case 444678: return (e_mcc_map_id)68;
	case k_legacy_map_special:
		return _map_id_special;
	default:
		if (assert_on_unknown)
		{
			match_vassert(THIS_FILE, 426, false, c_string_builder("unknown legacy map_id 0x%08X", map_id));
		}
		return _map_id_none;
	}
}

long mcc_map_id_to_legacy(e_mcc_map_id map_id)
{
	switch (map_id)
	{
	case 29: return 1;
	case 30: return 101;
	case 31: return 105;
	case 32: return 301;
	case 33: return 305;
	case 34: return 401;
	case 35: return 405;
	case 36: return 501;
	case 37: return 505;
	case 38: return 601;
	case 39: return 605;
	case 40: return 701;
	case 41: return 705;
	case 42: return 801;
	case 43: return 805;
	case 44: return 50;
	case 45: return 80;
	case 46: return 20;
	case 47: return 10;
	case 48: return 100;
	case 49: return 60;
	case 50: return 70;
	case 51: return 30;
	case 52: return 110;
	case 53: return 800;
	case 54: return 40;
	case 55: return 120;
	case 56: return 1300;
	case 57: return 1109;
	case 58: return 1302;
	case 59: return 1000;
	case 60: return 1201;
	case 61: return 1001;
	case 62: return 1002;
	case 63: return 1200;
	case 64: return 1101;
	case 65: return 1240;
	case 66: return 1239;
	case 67: return 91101;
	case 68: return 444678;
	case _map_id_custom:
		match_vassert(THIS_FILE, 324, false, "_map_id_custom should not be used");
		return k_legacy_map_use_scenario_path;
	case _map_id_none:
		return k_legacy_map_none;
	default:
		return k_legacy_map_none;
	}
}

e_campaign_id campaign_id_from_guid(s_halo_guid const &campaign)
{
	if (campaign.data3 == 0x1111 && !campaign.tail() && campaign.data2 == 1 && campaign.data1 <= 6)
	{
		return _campaign_id_default;
	}
	return _campaign_id_none;
}

__declspec(noinline) bool s_halo_guid::is_valid() const
{
	return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
}

long legacy_map_id_from_guid(s_halo_guid const &map)
{
	long map_id = k_legacy_map_none;
	if (map.is_valid())
	{
		if (!map.is_custom_map())
		{
			s_map_and_insertion_point pair;
			get_builtin_map_and_insertion_point(&map, &pair);
			map_id = mcc_map_id_to_legacy((e_mcc_map_id)pair.map_id);
		}
		else
		{
			map_id = k_legacy_map_use_scenario_path;
		}
	}
	return map_id;
}

s_halo_guid const &campaign_id_to_guid(e_campaign_id campaign_id)
{
	match_assert(THIS_FILE, 476, campaign_id == _campaign_id_none || campaign_id == _campaign_id_default);
	return campaign_id == _campaign_id_default ? g_default_campaign_id : k_empty_campaign_id;
}

s_halo_guid legacy_map_id_to_guid(long map_id)
{
	e_mcc_map_id mcc_map_id = map_id > k_legacy_map_none ? legacy_map_id_to_mcc(map_id, false) : _map_id_none;
	return mcc_map_id != _map_id_none ? s_halo_guid(mcc_map_id) : k_empty_map_id;
}
