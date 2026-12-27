/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/s3tc/s3tc.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\s3tc\\s3tc.cpp"

/* ---------- types */

/* The bits a single pixel is taken from. The release build shifts them as a signed number, the debug build as an unsigned one: the machine code
   shows it, how the original source did it is not known. */
#ifdef DEBUG
typedef unsigned long s3tc_pixel_bits;
#else
typedef long s3tc_pixel_bits;
#endif

namespace HaloS3TC
{
	struct FCOLOR
	{
		float rgba[4];
	};
}

/* ---------- prototypes */

namespace HaloS3TC
{
	static void ColorToFcolor(S3TC_COLOR *pcolor, FCOLOR *pfcolor);
	static void Square3x3(float m[3][3], float m2[3][3]);
	static void Quantize(FCOLOR *pfcolor0, FCOLOR *pfcolor1, S3TCBlockRGB *pblock, int cOpaque);
	static void FcolorToColor(FCOLOR *pfcolor, S3TC_COLOR *pcolor);
	static void ColorToRGB(S3TC_COLOR *pcolor, unsigned short *prgb);
	static void RGBToColor(unsigned short const *prgb, S3TC_COLOR *pcolor);
	static void ClipExtrema(FCOLOR *plower, FCOLOR *pupper);
	static void AllSame(S3TC_COLOR *pcolor, S3TCBlockRGB *pblock, unsigned short wAlpha);
}

/* ---------- globals */

// blue, green, red
static float wtPrimary[3] = { 0.082f, 0.6094f, 0.3086f };

// position along the axis to index in the block
static int mapRGB4[4] = { 0, 2, 3, 1 };
static int mapRGB3[4] = { 0, 2, 1, 3 };

/* ---------- code */

void HaloS3TC::EncodeBlockRGB(S3TC_COLOR colorSrc[16], S3TCBlockRGB *pblockDst)
{
	EncodeBlockRGBColorKey(colorSrc, pblockDst, 0);
}

void HaloS3TC::EncodeBlockRGBColorKey(S3TC_COLOR colorSrc[16], S3TCBlockRGB *pblockDst, unsigned char alphaKey)
{
	float eigenvalue;
	int j;
	int k;
	int primary;
	int pixel;
	int pow;
	int allsame;
	float w;
	float wMin;
	float wMax;
	float axis2;
	unsigned short wAlpha;
	unsigned short wMask;
	int cOpaque;
	FCOLOR axis;
	FCOLOR mean;
	FCOLOR fcolor0;
	FCOLOR fcolor1;
	FCOLOR c[16];
	float t[3][3];

	wAlpha = 0;

	if (pblockDst == NULL)
	{
		return;
	}

	cOpaque = 0;

	for (pixel = 15; pixel >= 0; pixel--)
	{
		wAlpha <<= 1;

		if (colorSrc[pixel].rgba[3] < alphaKey)
		{
			wAlpha &= ~1;
		}
		else
		{
			wAlpha |= 1;
			cOpaque++;
		}
	}

	if (cOpaque == 0)
	{
		pblockDst->rgb0 = 0;
		pblockDst->rgb1 = 0xFFFF;
		pblockDst->pixbm = 0xFFFFFFFF;
		return;
	}

	allsame = 1;

	for (pixel = 0; pixel < 16; pixel++)
	{
		if (allsame && pixel > 0 &&
			(colorSrc[pixel].rgba[2] != colorSrc[pixel - 1].rgba[2] ||
			colorSrc[pixel].rgba[1] != colorSrc[pixel - 1].rgba[1] ||
			colorSrc[pixel].rgba[0] != colorSrc[pixel - 1].rgba[0]))
		{
			allsame = 0;
		}
	}

	if (allsame)
	{
		AllSame(colorSrc, pblockDst, wAlpha);
		return;
	}

	for (pixel = 0; pixel < 16; pixel++)
	{
		ColorToFcolor(&colorSrc[pixel], &c[pixel]);
	}

	// move the mean to the origin

	for (primary = 0; primary < 3; primary++)
	{
		mean.rgba[primary] = 0.0f;
		wMask = 1;

		for (pixel = 0; pixel < 16; pixel++)
		{
			if (wAlpha & wMask)
			{
				mean.rgba[primary] += c[pixel].rgba[primary];
			}

			wMask <<= 1;
		}

		mean.rgba[primary] /= cOpaque;
	}

	for (primary = 0; primary < 3; primary++)
	{
		for (pixel = 0; pixel < 16; pixel++)
		{
			c[pixel].rgba[primary] -= mean.rgba[primary];
		}
	}

	// find the principal axis from the powers of the covariance matrix

	for (primary = 0; primary < 3; primary++)
	{
		for (k = primary; k < 3; k++)
		{
			t[primary][k] = 0.0f;
			wMask = 1;

			for (pixel = 0; pixel < 16; pixel++)
			{
				if (wAlpha & wMask)
				{
					t[primary][k] += c[pixel].rgba[primary] * c[pixel].rgba[k];
				}

				wMask <<= 1;
			}
		}
	}

	for (pow = 0; pow < 9; pow++)
	{
		float scale;
		float tt[3][3];

		Square3x3(t, tt);
		Square3x3(tt, t);

		scale = t[0][0] + t[1][1] + t[2][2];

		if (scale == 0.0f)
		{
			AllSame(colorSrc, pblockDst, wAlpha);
			return;
		}
		else
		{
			scale = 3.0f / scale;

			for (primary = 0; primary < 3; primary++)
			{
				for (k = primary; k < 3; k++)
				{
					t[primary][k] *= scale;
				}
			}
		}
	}

	t[1][0] = t[0][1];
	t[2][0] = t[0][2];
	t[2][1] = t[1][2];

	eigenvalue = 0.0f;

	for (primary = 0; primary < 3; primary++)
	{
		if (t[primary][primary] > eigenvalue)
		{
			eigenvalue = t[primary][primary];
			j = primary;
		}
	}

	eigenvalue = sqrt(eigenvalue);
	eigenvalue = 1.0f / eigenvalue;

	for (primary = 0; primary < 3; primary++)
	{
		axis.rgba[primary] = t[primary][j] * eigenvalue;
	}

	axis2 = 0.0f;

	for (primary = 0; primary < 3; primary++)
	{
		axis2 += axis.rgba[primary] * axis.rgba[primary];
	}

	if (axis2 == 0.0f)
	{
		AllSame(colorSrc, pblockDst, wAlpha);
		return;
	}

	// find the extremes along the axis

	wMask = 1;
	wMax = -99999.0f;
	wMin = 99999.0f;

	for (pixel = 0; pixel < 16; pixel++)
	{
		if (wAlpha & wMask)
		{
			w = 0.0f;

			for (primary = 0; primary < 3; primary++)
			{
				w += c[pixel].rgba[primary] * axis.rgba[primary];
			}

			w /= axis2;

			if (w < wMin)
			{
				wMin = w;
			}

			if (w > wMax)
			{
				wMax = w;
			}
		}

		wMask <<= 1;
	}

	for (primary = 0; primary < 3; primary++)
	{
		fcolor0.rgba[primary] = wMin * axis.rgba[primary] + mean.rgba[primary];
		fcolor1.rgba[primary] = wMax * axis.rgba[primary] + mean.rgba[primary];
	}

	ClipExtrema(&fcolor0, &fcolor1);
	Quantize(&fcolor0, &fcolor1, pblockDst, cOpaque);

	// project the pixels on the line between the quantized colors

	axis2 = 0.0f;

	for (primary = 0; primary < 3; primary++)
	{
		axis2 += (fcolor1.rgba[primary] - fcolor0.rgba[primary]) * (fcolor1.rgba[primary] - fcolor0.rgba[primary]);
	}

	if (axis2 == 0.0f && cOpaque == 16)
	{
		AllSame(colorSrc, pblockDst, wAlpha);
		return;
	}

	wMask = 0x8000;

	for (pixel = 15; pixel >= 0; pixel--)
	{
		if (wAlpha & wMask)
		{
			w = 0.0f;

			for (primary = 0; primary < 3; primary++)
			{
				c[pixel].rgba[primary] += mean.rgba[primary];
				w += (c[pixel].rgba[primary] - fcolor0.rgba[primary]) * (fcolor1.rgba[primary] - fcolor0.rgba[primary]);
			}

			match_vassert(THIS_FILE, 616, axis2 != 0.0f, "divide-by-zero");
			w /= axis2;

			if (cOpaque == 16)
			{
				w *= 4.0f;

				if (w < 0.0f)
				{
					w = 0.0f;
				}
				else if (w >= 4.0f)
				{
					w = 3.0f;
				}

				pblockDst->pixbm <<= 2;
				pblockDst->pixbm |= mapRGB4[(int)w];
			}
			else
			{
				w *= 3.0f;

				if (w < 0.0f)
				{
					w = 0.0f;
				}
				else if (w >= 3.0f)
				{
					w = 2.0f;
				}

				pblockDst->pixbm <<= 2;
				pblockDst->pixbm |= mapRGB3[(int)w];
			}
		}
		else
		{
			pblockDst->pixbm <<= 2;
			pblockDst->pixbm |= 3;
		}

		wMask >>= 1;
	}
}

static void HaloS3TC::ColorToFcolor(S3TC_COLOR *pcolor, FCOLOR *pfcolor)
{
	for (int primary = 0; primary < 3; primary++)
	{
		pfcolor->rgba[primary] = ((float)pcolor->rgba[primary]) * wtPrimary[primary] / 255.0f;
	}
}

static void HaloS3TC::Square3x3(float m[3][3], float m2[3][3])
{
	m2[0][0] = m[0][0] * m[0][0] + m[0][1] * m[0][1] + m[0][2] * m[0][2];
	m2[0][1] = m[0][0] * m[0][1] + m[0][1] * m[1][1] + m[0][2] * m[1][2];
	m2[0][2] = m[0][0] * m[0][2] + m[0][1] * m[1][2] + m[0][2] * m[2][2];
	m2[1][1] = m[0][1] * m[0][1] + m[1][1] * m[1][1] + m[1][2] * m[1][2];
	m2[1][2] = m[0][1] * m[0][2] + m[1][1] * m[1][2] + m[1][2] * m[2][2];
	m2[2][2] = m[0][2] * m[0][2] + m[1][2] * m[1][2] + m[2][2] * m[2][2];
}

static void HaloS3TC::Quantize(FCOLOR *pfcolor0, FCOLOR *pfcolor1, S3TCBlockRGB *pblock, int cOpaque)
{
	S3TC_COLOR color;

	FcolorToColor(pfcolor0, &color);
	ColorToRGB(&color, &pblock->rgb0);

	FcolorToColor(pfcolor1, &color);
	ColorToRGB(&color, &pblock->rgb1);

	if ((cOpaque == 16) ^ (pblock->rgb0 > pblock->rgb1))
	{
		unsigned short rgbSwap = pblock->rgb0;
		pblock->rgb0 = pblock->rgb1;
		pblock->rgb1 = rgbSwap;
	}

	RGBToColor(&pblock->rgb0, &color);
	ColorToFcolor(&color, pfcolor0);

	RGBToColor(&pblock->rgb1, &color);
	ColorToFcolor(&color, pfcolor1);
}

static void HaloS3TC::FcolorToColor(FCOLOR *pfcolor, S3TC_COLOR *pcolor)
{
	for (int primary = 0; primary < 3; primary++)
	{
		pcolor->rgba[primary] = (unsigned char)(int)(pfcolor->rgba[primary] * 255.0f / wtPrimary[primary]);
	}
}

static void HaloS3TC::ColorToRGB(S3TC_COLOR *pcolor, unsigned short *prgb)
{
	unsigned short rgb;
	unsigned short pri;

	pri = pcolor->rgba[2];
	pri >>= 3;
	rgb = (unsigned char)pri;

	pri = pcolor->rgba[1];
	pri >>= 2;
	rgb <<= 6;
	rgb |= (unsigned char)pri;

	pri = pcolor->rgba[0];
	pri >>= 3;
	rgb <<= 5;
	rgb |= (unsigned char)pri;

	*prgb = rgb;
}

static void HaloS3TC::RGBToColor(unsigned short const *prgb, S3TC_COLOR *pcolor)
{
	unsigned short rgb = *prgb;
	S3TC_COLOR color;

	color.rgba[0] = (unsigned char)rgb;
	rgb >>= 5;
	color.rgba[1] = (unsigned char)rgb;
	rgb >>= 6;
	color.rgba[2] = (unsigned char)rgb;

	color.rgba[0] <<= 3;
	color.rgba[1] <<= 2;
	color.rgba[2] <<= 3;

	// the high bits fill the low ones

	color.rgba[0] |= color.rgba[0] >> 5;
	color.rgba[1] |= color.rgba[1] >> 6;
	color.rgba[2] |= color.rgba[2] >> 5;

	*pcolor = color;
}

static void HaloS3TC::ClipExtrema(FCOLOR *plower, FCOLOR *pupper)
{
	float w;
	FCOLOR *pfcolorOut;
	int primary;

	for (primary = 0; primary < 3; primary++)
	{
		if ((plower->rgba[primary] < 0.0f) ^ (pupper->rgba[primary] < 0.0f))
		{
			w = -plower->rgba[primary] / (pupper->rgba[primary] - plower->rgba[primary]);

			if (plower->rgba[primary] < 0.0f)
			{
				pfcolorOut = plower;
			}
			else
			{
				w -= 1.0f;
				pfcolorOut = pupper;
			}

			pfcolorOut->rgba[2] += (pupper->rgba[2] - plower->rgba[2]) * w;
			pfcolorOut->rgba[1] += (pupper->rgba[1] - plower->rgba[1]) * w;
			pfcolorOut->rgba[0] += (pupper->rgba[0] - plower->rgba[0]) * w;
		}

		if ((plower->rgba[primary] > wtPrimary[primary]) ^ (pupper->rgba[primary] > wtPrimary[primary]))
		{
			w = (wtPrimary[primary] - plower->rgba[primary]) / (pupper->rgba[primary] - plower->rgba[primary]);

			if (plower->rgba[primary] > wtPrimary[primary])
			{
				pfcolorOut = plower;
			}
			else
			{
				w -= 1.0f;
				pfcolorOut = pupper;
			}

			pfcolorOut->rgba[2] += (pupper->rgba[2] - plower->rgba[2]) * w;
			pfcolorOut->rgba[1] += (pupper->rgba[1] - plower->rgba[1]) * w;
			pfcolorOut->rgba[0] += (pupper->rgba[0] - plower->rgba[0]) * w;
		}
	}
}

static void HaloS3TC::AllSame(S3TC_COLOR *pcolor, S3TCBlockRGB *pblock, unsigned short wAlpha)
{
	int i;
	unsigned short wMask;
	unsigned long dwMask;
	S3TC_COLOR color = *pcolor;

	ColorToRGB(pcolor, &pblock->rgb0);
	pblock->rgb1 = pblock->rgb0;
	pblock->pixbm = 0;

	if (wAlpha == 0xFFFF)
	{
		return;
	}

	for (i = 0, wMask = 1, dwMask = 3; i < 16; i++, wMask <<= 1, dwMask <<= 2)
	{
		if (!(wAlpha & wMask))
		{
			pblock->pixbm |= dwMask;
		}
		else
		{
			color = pcolor[i];
		}
	}

	ColorToRGB(&color, &pblock->rgb0);
	pblock->rgb1 = pblock->rgb0;
}

void HaloS3TC::DecodeBlockRGB(S3TCBlockRGB *pblockSrc, S3TC_COLOR colorDst[16])
{
	int divisor;
	S3TC_COLOR clut[4];
	unsigned long pixbm;
	int pixel;
	int primary;

	if (pblockSrc == NULL)
	{
		csmemset(colorDst, 0, 16 * sizeof(S3TC_COLOR));
		return;
	}

	divisor = pblockSrc->rgb0 > pblockSrc->rgb1 ? 3 : 2;

	RGBToColor(&pblockSrc->rgb0, &clut[0]);
	RGBToColor(&pblockSrc->rgb1, &clut[1]);

	clut[0].rgba[3] = clut[1].rgba[3] = clut[2].rgba[3] = 255;

	if (divisor == 3)
	{
		for (primary = 0; primary < 3; primary++)
		{
			unsigned short temp0 = clut[0].rgba[primary];
			unsigned short temp1 = clut[1].rgba[primary];

			clut[2].rgba[primary] = (unsigned char)((2 * temp0 + temp1 + 1) / 3);
			clut[3].rgba[primary] = (unsigned char)((temp0 + 2 * temp1 + 1) / 3);
		}

		clut[3].rgba[3] = 255;
	}
	else
	{
		for (primary = 0; primary < 3; primary++)
		{
			unsigned short temp0 = clut[0].rgba[primary];
			unsigned short temp1 = clut[1].rgba[primary];

			clut[2].rgba[primary] = (unsigned char)((temp0 + temp1) / 2);
			clut[3].rgba[primary] = 0;
		}

		clut[3].rgba[3] = 0;
	}

	pixbm = pblockSrc->pixbm;

	for (pixel = 0; pixel < 16; pixel++)
	{
		for (primary = 0; primary < 3; primary++)
		{
			colorDst[pixel].rgba[primary] = clut[pixbm & 3].rgba[primary];
		}

		colorDst[pixel].rgba[3] = clut[pixbm & 3].rgba[3];
		pixbm >>= 2;
	}
}

void HaloS3TC::DecodeBlockRGB__single_pixel(S3TCBlockRGB const *pblockSrc, S3TC_COLOR *colorDst, short u, short v)
{
	S3TC_COLOR clut[4];

	if (pblockSrc == NULL)
	{
		/* an original bug: colorDst is a single pixel here, so this clears 60 bytes behind it as well */
		csmemset(colorDst, 0, 16 * sizeof(S3TC_COLOR));
	}
	else
	{
		int primary;
		int divisor;

		divisor = pblockSrc->rgb0 > pblockSrc->rgb1 ? 3 : 2;

		RGBToColor(&pblockSrc->rgb0, &clut[0]);
		RGBToColor(&pblockSrc->rgb1, &clut[1]);

		clut[0].rgba[3] = clut[1].rgba[3] = clut[2].rgba[3] = 255;

		if (divisor == 3)
		{
			for (primary = 0; primary < 3; primary++)
			{
				unsigned short temp0 = clut[0].rgba[primary];
				unsigned short temp1 = clut[1].rgba[primary];

				clut[2].rgba[primary] = (unsigned char)((2 * temp0 + temp1 + 1) / 3);
				clut[3].rgba[primary] = (unsigned char)((temp0 + 2 * temp1 + 1) / 3);
			}

			clut[3].rgba[3] = 255;
		}
		else
		{
			for (primary = 0; primary < 3; primary++)
			{
				unsigned short temp0 = clut[0].rgba[primary];
				unsigned short temp1 = clut[1].rgba[primary];

				clut[2].rgba[primary] = (unsigned char)((temp0 + temp1) / 2);
				clut[3].rgba[primary] = 0;
			}

			clut[3].rgba[3] = 0;
		}

		match_assert(THIS_FILE, 777, u>=0 && u<=4);
		match_assert(THIS_FILE, 778, v>=0 && v<=4);

		*colorDst = clut[((s3tc_pixel_bits)pblockSrc->pixbm >> (2 * u + 8 * v)) & 3];
	}
}

void HaloS3TC::EncodeBlockAlpha4(S3TC_COLOR colorSrc[16], S3TCBlockAlpha4 *pblockDst)
{
	int row;
	int col;

	for (row = 0; row < 4; row++)
	{
		unsigned short *palpha = &pblockDst->alphabm[row];

		for (col = 3; col >= 0; col--)
		{
			*palpha <<= 4;
			*palpha |= (colorSrc[4 * row + col].rgba[3] >> 4) & 0xF;
		}
	}

	EncodeBlockRGB(colorSrc, &pblockDst->rgb);
}

void HaloS3TC::DecodeBlockAlpha4(S3TCBlockAlpha4 *pblockSrc, S3TC_COLOR colorDst[16])
{
	int row;
	int col;
	unsigned short alpha;

	DecodeBlockRGB(&pblockSrc->rgb, colorDst);

	for (row = 0; row < 4; row++)
	{
		alpha = pblockSrc->alphabm[row];

		for (col = 0; col < 4; col++)
		{
			colorDst[4 * row + col].rgba[3] = ((alpha & 0xF) << 4) | (alpha & 0xF);
			alpha >>= 4;
		}
	}
}

void HaloS3TC::DecodeBlockAlpha4__single_pixel(S3TCBlockAlpha4 const *pblockSrc, S3TC_COLOR *colorDst, short u, short v)
{
	unsigned short alpha;

	DecodeBlockRGB__single_pixel(&pblockSrc->rgb, colorDst, u, v);

	alpha = (pblockSrc->alphabm[v] >> (4 * u)) & 0xF;
	colorDst->rgba[3] = (alpha << 4) | alpha;
}

void HaloS3TC::EncodeBlockAlpha3(S3TC_COLOR colorSrc[16], S3TCBlockAlpha3 *pblockDst)
{
	int pixel;
	unsigned char alpha0;
	unsigned char alpha1;
	unsigned long dwBM = 0;
	int b6Alpha;

	alpha0 = alpha1 = colorSrc[0].rgba[3];

	for (pixel = 1; pixel < 16; pixel++)
	{
		if (colorSrc[pixel].rgba[3] > alpha0)
		{
			alpha0 = colorSrc[pixel].rgba[3];
		}

		if (colorSrc[pixel].rgba[3] < alpha1)
		{
			alpha1 = colorSrc[pixel].rgba[3];
		}
	}

	if (alpha0 == 255 && alpha1 == 0)
	{
		// see whether the block can do with the six alpha mode, which has its own 0 and 255

		for (pixel = 0; pixel < 16; pixel++)
		{
			if (colorSrc[pixel].rgba[3] < alpha0 && colorSrc[pixel].rgba[3] != 0)
			{
				alpha0 = colorSrc[pixel].rgba[3];
			}

			if (colorSrc[pixel].rgba[3] > alpha1 && colorSrc[pixel].rgba[3] != 255)
			{
				alpha1 = colorSrc[pixel].rgba[3];
			}
		}

		if (alpha0 < alpha1)
		{
			b6Alpha = 1;
		}
		else
		{
			b6Alpha = 0;
			alpha0 = 255;
			alpha1 = 0;
		}
	}
	else
	{
		b6Alpha = 0;
	}

	pblockDst->alpha0 = alpha0;
	pblockDst->alpha1 = alpha1;

	if (alpha0 != alpha1)
	{
		int dist = alpha0 - alpha1;
		int dist2 = dist >> 1;
		int scale = b6Alpha ? 5 : 7;

		for (pixel = 15; pixel >= 0; pixel--)
		{
			dwBM <<= 3;

			if (b6Alpha && colorSrc[pixel].rgba[3] == 0)
			{
				dwBM |= 6;
			}
			else if (b6Alpha && colorSrc[pixel].rgba[3] == 255)
			{
				dwBM |= 7;
			}
			else
			{
				int w = alpha0 - colorSrc[pixel].rgba[3];
				w = (w * scale + dist2) / dist;

				if (w >= scale)
				{
					dwBM |= 1;
				}
				else if (w > 0)
				{
					dwBM |= w + 1;
				}
			}

			if ((pixel & 7) == 0)
			{
				if (pixel == 8)
				{
					pblockDst->alphabm[3] = (unsigned char)dwBM;
					dwBM >>= 8;
					pblockDst->alphabm[4] = (unsigned char)dwBM;
					dwBM >>= 8;
					pblockDst->alphabm[5] = (unsigned char)dwBM;
				}
				else
				{
					pblockDst->alphabm[0] = (unsigned char)dwBM;
					dwBM >>= 8;
					pblockDst->alphabm[1] = (unsigned char)dwBM;
					dwBM >>= 8;
					pblockDst->alphabm[2] = (unsigned char)dwBM;
				}
			}
		}
	}
	else
	{
		pblockDst->alphabm[0] = pblockDst->alphabm[1] = pblockDst->alphabm[2] =
			pblockDst->alphabm[3] = pblockDst->alphabm[4] = pblockDst->alphabm[5] = 0;
	}

	EncodeBlockRGB(colorSrc, &pblockDst->rgb);
}

void HaloS3TC::DecodeBlockAlpha3(S3TCBlockAlpha3 *pblockSrc, S3TC_COLOR colorDst[16])
{
	int pixel;
	int alpha[8];
	unsigned long dwBM = 0;

	DecodeBlockRGB(&pblockSrc->rgb, colorDst);

	alpha[0] = pblockSrc->alpha0;
	alpha[1] = pblockSrc->alpha1;

	if (alpha[0] > alpha[1])
	{
		alpha[2] = (6 * alpha[0] + alpha[1]) / 7;
		alpha[3] = (5 * alpha[0] + 2 * alpha[1]) / 7;
		alpha[4] = (4 * alpha[0] + 3 * alpha[1]) / 7;
		alpha[5] = (3 * alpha[0] + 4 * alpha[1]) / 7;
		alpha[6] = (2 * alpha[0] + 5 * alpha[1]) / 7;
		alpha[7] = (alpha[0] + 6 * alpha[1]) / 7;
	}
	else
	{
		alpha[2] = (4 * alpha[0] + alpha[1]) / 5;
		alpha[3] = (3 * alpha[0] + 2 * alpha[1]) / 5;
		alpha[4] = (2 * alpha[0] + 3 * alpha[1]) / 5;
		alpha[5] = (alpha[0] + 4 * alpha[1]) / 5;
		alpha[6] = 0;
		alpha[7] = 255;
	}

	for (pixel = 0; pixel < 16; pixel++)
	{
		if ((pixel & 7) == 0)
		{
			if (pixel == 0)
			{
				dwBM = pblockSrc->alphabm[2];
				dwBM <<= 8;
				dwBM |= pblockSrc->alphabm[1];
				dwBM <<= 8;
				dwBM |= pblockSrc->alphabm[0];
			}
			else
			{
				dwBM = pblockSrc->alphabm[5];
				dwBM <<= 8;
				dwBM |= pblockSrc->alphabm[4];
				dwBM <<= 8;
				dwBM |= pblockSrc->alphabm[3];
			}
		}

		colorDst[pixel].rgba[3] = (unsigned char)alpha[dwBM & 7];
		dwBM >>= 3;
	}
}

void HaloS3TC::DecodeBlockAlpha3__single_pixel(S3TCBlockAlpha3 const *pblockSrc_raw, S3TC_COLOR *colorDst, short u, short v)
{
	unsigned short alut[8];

	DecodeBlockRGB__single_pixel(&pblockSrc_raw->rgb, colorDst, u, v);

	alut[0] = pblockSrc_raw->alpha0;
	alut[1] = pblockSrc_raw->alpha1;

	if (alut[0] > alut[1])
	{
		alut[2] = (6 * alut[0] + alut[1]) / 7;
		alut[3] = (5 * alut[0] + 2 * alut[1]) / 7;
		alut[4] = (4 * alut[0] + 3 * alut[1]) / 7;
		alut[5] = (3 * alut[0] + 4 * alut[1]) / 7;
		alut[6] = (2 * alut[0] + 5 * alut[1]) / 7;
		alut[7] = (alut[0] + 6 * alut[1]) / 7;
	}
	else
	{
		alut[2] = (4 * alut[0] + alut[1]) / 5;
		alut[3] = (3 * alut[0] + 2 * alut[1]) / 5;
		alut[4] = (2 * alut[0] + 3 * alut[1]) / 5;
		alut[5] = (alut[0] + 4 * alut[1]) / 5;
		alut[6] = 0;
		alut[7] = 255;
	}

	if (v < 2)
	{
		s3tc_pixel_bits dwBM = pblockSrc_raw->alphabm[0] | (pblockSrc_raw->alphabm[1] << 8) | (pblockSrc_raw->alphabm[2] << 16);
		colorDst->rgba[3] = (unsigned char)alut[(dwBM >> (3 * (u + 4 * v))) & 7];
	}
	else
	{
		s3tc_pixel_bits dwBM = pblockSrc_raw->alphabm[3] | (pblockSrc_raw->alphabm[4] << 8) | (pblockSrc_raw->alphabm[5] << 16);
		colorDst->rgba[3] = (unsigned char)alut[(dwBM >> (3 * (u + 4 * (v - 2)))) & 7];
	}
}
