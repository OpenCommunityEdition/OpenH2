/*
PT_STRIPER.H

Pierre Terdiman's triangle stripper, with what it is built on: the adjacencies of a list of triangles, an array that
grows and a radix sort.
*/

#ifndef __PT_STRIPER_H__
#define __PT_STRIPER_H__
#pragma once

/* ---------- headers */

#include <stdio.h>
#include <new>

/* ---------- constants */

#define CUSTOMARRAY_BLOCKSIZE 4096

/* ---------- macros */

// an adjacent triangle: its index, with the number of the edge that is shared in the highest two bits. NONE: no neighbor.
#define MAKE_ADJ_TRI(x) ((x) & 0x3fffffff)
#define IS_BOUNDARY(x) ((x) == NONE)

/* ---------- types */

struct AdjTriangle
{
	long VRef[3];
	long ATri[3];

	unsigned char FindEdge(long vref0, long vref1);
	long OppositeVertex(long vref0, long vref1);
};

struct AdjEdge
{
	long Ref0;
	long Ref1;
	long FaceNb;
};

struct ADJACENCIESCREATE
{
	ADJACENCIESCREATE()
	{
		DFaces = NULL;
		WFaces = NULL;
		NbFaces = 0;
	}

	long NbFaces;
	long *DFaces;
	unsigned short *WFaces;
};

class Adjacencies
{
private:
	long mNbEdges;
	long mCurrentNbFaces;
	AdjEdge *mEdges;

	bool AddTriangle(long ref0, long ref1, long ref2);
	bool AddEdge(long ref0, long ref1, long face);
	bool UpdateLink(long firsttri, long secondtri, long ref0, long ref1);

public:
	long mNbFaces;
	AdjTriangle *mFaces;

	Adjacencies();
	~Adjacencies();

	bool Init(ADJACENCIESCREATE &create);
	bool CreateDatabase();
};

class CustomBlock
{
public:
	CustomBlock()
	{
		Addy = NULL;
	}

	~CustomBlock()
	{
		if (Addy)
		{
			delete[] Addy;
		}
		Addy = NULL;
	}

	char *Addy;
	unsigned long Size;
	unsigned long Max;
};

class CustomCell
{
public:
	CustomCell()
	{
		NextCustomCell = NULL;
	}

	~CustomCell()
	{
	}

	CustomCell *NextCustomCell;
	CustomBlock Item;
};

class CustomArray
{
private:
	CustomCell *mCurrentCell;
	CustomCell *mInitCell;
	char *mCollapsed;
	void **mAddresses;
	void *mLastAddress;
	unsigned short mNbPushedAddies;
	unsigned short mNbAllocatedAddies;
	unsigned char mBitCount;
	unsigned char mBitMask;

	CustomArray &NewBlock(CustomCell *previouscell, unsigned long size);
	CustomArray &CheckArray(unsigned long bytesneeded);
	bool SaveCell(CustomCell *p, FILE *fp);
	CustomArray &StoreASCIICode(char code);
	unsigned long FileSize(char const *name);

public:
	CustomArray(unsigned long startsize = CUSTOMARRAY_BLOCKSIZE, void *inputbuffer = NULL);
	CustomArray(char const *filename);
	~CustomArray();

	bool ExportToDisk(char const *filename);
	bool ExportToDisk(FILE *fp);
	unsigned long GetOffset();
	CustomArray &Padding();
	CustomArray &Reserve(unsigned long size);
	void *Collapse(void *userbuffer = NULL);

	CustomArray &Store(int d);
	CustomArray &Store(bool d);
	CustomArray &Store(char d);
	CustomArray &Store(unsigned char d);
	CustomArray &Store(short d);
	CustomArray &Store(unsigned short d);
	CustomArray &Store(long d);
	CustomArray &Store(unsigned int d);
	CustomArray &Store(unsigned long d);
	CustomArray &Store(float d);
	CustomArray &Store(double d);
	CustomArray &Store(char const *text);

	CustomArray &StoreASCII(int d);
	CustomArray &StoreASCII(bool d);
	CustomArray &StoreASCII(char d);
	CustomArray &StoreASCII(unsigned char d);
	CustomArray &StoreASCII(short d);
	CustomArray &StoreASCII(unsigned short d);
	CustomArray &StoreASCII(long d);
	CustomArray &StoreASCII(unsigned int d);
	CustomArray &StoreASCII(unsigned long d);
	CustomArray &StoreASCII(float d);
	CustomArray &StoreASCII(double d);
	CustomArray &StoreASCII(char const *text);

	bool PushAddress();
	CustomArray &PopAddressAndStore(int d);
	CustomArray &PopAddressAndStore(bool d);
	CustomArray &PopAddressAndStore(char d);
	CustomArray &PopAddressAndStore(unsigned char d);
	CustomArray &PopAddressAndStore(short d);
	CustomArray &PopAddressAndStore(unsigned short d);
	CustomArray &PopAddressAndStore(long d);
	CustomArray &PopAddressAndStore(unsigned int d);
	CustomArray &PopAddressAndStore(unsigned long d);
	CustomArray &PopAddressAndStore(float d);
	CustomArray &PopAddressAndStore(double d);

	CustomArray &StoreBit(bool bit);
	CustomArray &EndBits();

	unsigned char GetByte();
	unsigned short GetWord();
	unsigned long GetDword();
	float GetFloat();
};

class RadixSorter
{
private:
	long *mHistogram;
	long *mOffset;
	long mCurrentSize;
	long *mIndices;
	long *mIndices2;

public:
	RadixSorter();
	~RadixSorter();

	RadixSorter &Sort(long *input, long nb, bool signedvalues = true);
	RadixSorter &Sort(float *input, long nb);

	long *GetIndices()
	{
		return mIndices;
	}

	RadixSorter &ResetIndices();
	long GetUsedRam();
};

struct STRIPERCREATE
{
	STRIPERCREATE()
	{
		DFaces = NULL;
		WFaces = NULL;
		NbFaces = 0;
		AskForWords = true;
		OneSided = true;
		SGIAlgorithm = true;
		ConnectAllStrips = false;
	}

	long NbFaces;
	long *DFaces;
	unsigned short *WFaces;
	bool AskForWords;
	bool OneSided;
	bool SGIAlgorithm;
	bool ConnectAllStrips;
};

struct STRIPERRESULT
{
	long NbStrips;
	long *StripLengths;
	void *StripRuns;
	bool AskForWords; // never written; only the size of the structure shows that something is here
};

class Striper
{
private:
	Adjacencies *mAdj;
	bool *mTags;
	long mNbStrips;
	CustomArray *mStripLengths;
	CustomArray *mStripRuns;
	long mTotalLength;
	CustomArray *mSingleStrip;
	bool mAskForWords;
	bool mOneSided;
	bool mSGIAlgorithm;
	bool mConnectAllStrips;

	Striper &FreeUsedRam();
	long ComputeBestStrip(long face);
	long TrackStrip(long face, long oldest, long middle, long *strip, long *faces, bool *tags);
	bool ConnectAllStrips(STRIPERRESULT &result);

public:
	Striper();
	~Striper();

	bool Init(STRIPERCREATE &create);
	bool Compute(STRIPERRESULT &result);
};

#endif // __PT_STRIPER_H__
