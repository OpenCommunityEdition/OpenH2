#ifndef __CONNECTED_GEOMETRY_SEAM_SEALER_REMOVER_H__
#define __CONNECTED_GEOMETRY_SEAM_SEALER_REMOVER_H__
#pragma once

/* ---------- types */

class connected_geometry;
class error_report_state;

class connected_seam_sealer_remover
{
public:
	connected_seam_sealer_remover(connected_geometry *geometry, error_report_state *error_state);
	~connected_seam_sealer_remover(void);
	bool remove(void);

private:
	void begin(void);
	void end(void);
	void print_diagnostics(void);

	struct
	{
		long removed_seam_sealer_count;
	} diagnostics;
	connected_geometry *geometry;
	error_report_state *error_state;
	bool verbose;
};

#endif // __CONNECTED_GEOMETRY_SEAM_SEALER_REMOVER_H__
