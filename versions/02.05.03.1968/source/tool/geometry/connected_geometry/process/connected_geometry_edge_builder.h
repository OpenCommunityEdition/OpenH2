#ifndef __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
#define __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- types */

struct connected_edge_builder_diagnostics
{
	long unused;
};

class connected_edge_builder
{
public:
	connected_edge_builder(connected_geometry *geometry, error_report_state *errors);
	~connected_edge_builder(void);

	bool build(void);

private:
	void begin(void);
	void end(void);
	void print_diagnostics(void);

	connected_edge_builder_diagnostics diagnostics;
	connected_geometry *geometry;
	error_report_state *errors;
	bool verbose;
};

#endif // __CONNECTED_GEOMETRY_EDGE_BUILDER_H__
