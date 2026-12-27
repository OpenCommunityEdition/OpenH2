#ifndef __EDIT_GRID_DRAG_STATE_H__
#define __EDIT_GRID_DRAG_STATE_H__
#pragma once

/* ---------- headers */

#include <boost/scoped_ptr.hpp>
#include <boost/utility.hpp>

/* ---------- types */

class CGridCtrl;

/* Nothing uses this class, and no text names it: its name, that of the file and the type of the argument are guesses. The original has it
between edit_grid_cell_renderer and edit_grid_edit_state. */
class edit_grid_drag_state : public boost::noncopyable
{
public:
	edit_grid_drag_state(CGridCtrl* grid);
	~edit_grid_drag_state();

private:
	class impl;

	boost::scoped_ptr<impl> m_impl;
};

#endif // __EDIT_GRID_DRAG_STATE_H__
