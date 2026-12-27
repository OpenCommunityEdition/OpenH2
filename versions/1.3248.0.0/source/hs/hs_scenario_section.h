#pragma once

// The script block is at 0x1b8 in the MCC scenario tag.
struct s_hs_scenario_section
{
	byte preceding_fields[0x1b0];
	tag_data hs_string_data;
	tag_block hs_scripts;
};
