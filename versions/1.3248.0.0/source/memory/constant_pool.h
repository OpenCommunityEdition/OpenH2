#pragma once

/* ---------- forward declarations */

class c_allocation_base;
struct s_constant_pool;

/* ---------- types */

typedef long (*constant_pool_size_function)(void const *constant);
typedef unsigned long (*constant_pool_hash_function)(void const *constant);
typedef void (*constant_pool_simplify_function)(void *constant);
typedef bool (*constant_pool_compare_function)(void const *constant1, void const *constant2);
typedef void (*constant_pool_copy_function)(void const *source, void *destination);

/* ---------- prototypes */

s_constant_pool *constant_pool_new(char const *name, long max_items, long max_size, constant_pool_size_function size_function, constant_pool_hash_function hash_function, constant_pool_simplify_function simplify_function, constant_pool_compare_function compare_function, constant_pool_copy_function copy_function, c_allocation_base *allocation);
long constant_pool_size(s_constant_pool *pool, void const *data);
void constant_pool_simplify(s_constant_pool *pool, void *data);
unsigned long constant_pool_hash(s_constant_pool *pool, void *data);
bool constant_pool_compare(s_constant_pool *pool, void const *data1, void const *data2);
void constant_pool_copy(s_constant_pool *pool, void const *src, void *dst);
long constant_pool_item_count(s_constant_pool *pool);
size_t constant_pool_used_size(s_constant_pool *pool);
void constant_pool_dispose(s_constant_pool *pool);
void constant_pool_reset(s_constant_pool *pool);
void const *constant_pool_find(s_constant_pool *pool, void const *key);
void const *constant_pool_add(s_constant_pool *pool, void const *data);
long constant_pool_string_size_function(void const *data);
