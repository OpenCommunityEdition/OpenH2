#ifndef __S3TC_H__
#define __S3TC_H__
#pragma once

/* ---------- types */

namespace HaloS3TC
{
	struct S3TC_COLOR
	{
		unsigned char rgba[4];
	};

	struct S3TCBlockRGB
	{
		unsigned short rgb0;
		unsigned short rgb1;
		unsigned long pixbm;
	};

	struct S3TCBlockAlpha4
	{
		unsigned short alphabm[4];
		S3TCBlockRGB rgb;
	};

	struct S3TCBlockAlpha3
	{
		unsigned char alpha0;
		unsigned char alpha1;
		unsigned char alphabm[6];
		S3TCBlockRGB rgb;
	};
}

/* ---------- prototypes */

namespace HaloS3TC
{
	void EncodeBlockRGB(S3TC_COLOR colorSrc[16], S3TCBlockRGB *pblockDst);
	void EncodeBlockRGBColorKey(S3TC_COLOR colorSrc[16], S3TCBlockRGB *pblockDst, unsigned char alphaKey);
	void DecodeBlockRGB(S3TCBlockRGB *pblockSrc, S3TC_COLOR colorDst[16]);
	void DecodeBlockRGB__single_pixel(S3TCBlockRGB const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);
	void EncodeBlockAlpha4(S3TC_COLOR colorSrc[16], S3TCBlockAlpha4 *pblockDst);
	void DecodeBlockAlpha4(S3TCBlockAlpha4 *pblockSrc, S3TC_COLOR colorDst[16]);
	void DecodeBlockAlpha4__single_pixel(S3TCBlockAlpha4 const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);
	void EncodeBlockAlpha3(S3TC_COLOR colorSrc[16], S3TCBlockAlpha3 *pblockDst);
	void DecodeBlockAlpha3(S3TCBlockAlpha3 *pblockSrc, S3TC_COLOR colorDst[16]);
	void DecodeBlockAlpha3__single_pixel(S3TCBlockAlpha3 const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);
}

#endif // __S3TC_H__
