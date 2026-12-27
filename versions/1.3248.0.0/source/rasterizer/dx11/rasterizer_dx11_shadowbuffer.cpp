#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"

void multiply_vectors(real_vector4d const *a, real_vector4d const *b, real_vector4d *result)
{
	result->i = a->i * b->i;
	result->j = a->j * b->j;
	result->k = a->k * b->k;
	result->l = a->l * b->l;
}
