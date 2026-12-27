#ifndef __SHADER_TRANSPARENT_CHICAGO_PREPROCESSOR_H__
#define __SHADER_TRANSPARENT_CHICAGO_PREPROCESSOR_H__
#pragma once

/* ---------- types */

struct pixel_shader;
struct shader;

/* ---------- prototypes */

bool shader_transparent_chicago_create(shader const *base_shader, struct pixel_shader *pixel_shader);

#endif // __SHADER_TRANSPARENT_CHICAGO_PREPROCESSOR_H__
