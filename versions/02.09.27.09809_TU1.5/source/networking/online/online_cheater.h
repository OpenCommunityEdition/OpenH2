#ifndef __ONLINE_CHEATER_H__
#define __ONLINE_CHEATER_H__
#pragma once

/* ---------- forward declarations */

struct s_xuid;

/* ---------- prototypes */

void online_cheater_record_local_detection(void const *context, long context_length);
bool online_cheater_detected(void);
void online_cheater_record_remote_detection(s_xuid const *xuid, wchar_t const *display_name, unsigned __int64 machine_id);
void test_cheating_detect(void);
void test_cheater_show_bnet_logo_enable(void);
void test_cheater_show_bnet_logo_disable(void);
void online_cheater_update(void);

/* ---------- globals */

extern bool test_cheater_show_bnet_logo;

#endif // __ONLINE_CHEATER_H__
