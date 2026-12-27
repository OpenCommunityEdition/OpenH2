#pragma once

// A zero handle denotes an empty saved-game reference. Only the offset at
// the start of the reference is accessed here.
struct s_game_state_reference
{
	void *get() const;
	void set(void const *pointer);

	__int64 handle;
};
