#ifndef OPENH2_TU_PROBE_ASSERT_H
#define OPENH2_TU_PROBE_ASSERT_H
#pragma once

#ifdef NDEBUG
#error TU probes need active test assertions.
#endif

/* Keep the test's own assert calls active in both runs. */
#if defined(OPENH2_TEST_NO_ASSERTS) && !defined(DEBUG) && !defined(ASSERTS_ENABLED)
#define match_assert(file, line, condition) ((void)0)
#else
#define match_assert(file, line, condition) assert(condition)
#endif

#endif
