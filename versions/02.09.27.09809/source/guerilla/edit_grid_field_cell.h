#ifndef __EDIT_GRID_FIELD_CELL_H__
#define __EDIT_GRID_FIELD_CELL_H__
#pragma once

/* ---------- types */

class CGridCtrl;
class CGridDefaultCell;
class field_information;

/* ---------- prototypes */

long edit_grid_get_cell_height(CGridCtrl& grid, field_information* field, const void* data, CGridDefaultCell& default_cell);

#endif // __EDIT_GRID_FIELD_CELL_H__
