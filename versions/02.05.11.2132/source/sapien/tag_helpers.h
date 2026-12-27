#ifndef __SAPIEN_TAG_HELPERS_H__
#define __SAPIEN_TAG_HELPERS_H__
#pragma once

/* ---------- forward declarations */

struct tag_reference;
struct tag_reference_definition;

/* ---------- prototypes */

bool browse_for_tag_reference(tag_reference_definition const &definition, tag_reference *reference);

#endif // __SAPIEN_TAG_HELPERS_H__
