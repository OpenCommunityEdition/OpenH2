#ifndef __CONNECTED_GEOMETRY_BREAKABLE_SURFACE_BUILDER_H__
#define __CONNECTED_GEOMETRY_BREAKABLE_SURFACE_BUILDER_H__
#pragma once

/* ---------- types */

class connected_geometry;
class error_report_state;

class connected_breakable_surface_builder
{
public:
	connected_breakable_surface_builder(connected_geometry *geometry, error_report_state *error_state);
	~connected_breakable_surface_builder(void);
	bool build(void);

private:
	void begin(void);
	void end(void);
	void print_diagnostics(void);

	struct
	{
		long breakable_surface_count;
	} diagnostics;
	connected_geometry *geometry;
	error_report_state *error_state;
	bool verbose;
};

#endif // __CONNECTED_GEOMETRY_BREAKABLE_SURFACE_BUILDER_H__
