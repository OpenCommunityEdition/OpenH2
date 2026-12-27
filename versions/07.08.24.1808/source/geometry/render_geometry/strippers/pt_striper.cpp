/*
PT_STRIPER.CPP

Pierre Terdiman's triangle stripper, with what it is built on: the adjacencies of a list of triangles, an array that
grows and a radix sort.

The program has no symbols. The names of classes and members are those that this public code is known under, as far as the
code allows it; those of the locals are only sure where the program keeps them (/RTC1): TmpBuffer, Core, fp, File, Text, ac,
RS, Refs0, Refs1, FirstLength, Length, Faces, Strip. The original was probably four files: the assertion of the last
function is on line 394 of PT_Striper.cpp, which fits the length of the class Striper alone.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/render_geometry/strippers/pt_striper.h"
#include <exception>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\strippers\\PT_Striper.cpp"

/* ---------- macros */

#define DELETESINGLE(x) { if (x) delete x; x = NULL; }
#define DELETEARRAY(x) { if (x) delete[] x; x = NULL; }

/* ---------- code */

/* ---------- adjacencies */

Adjacencies::Adjacencies()
{
	mNbEdges = 0;
	mCurrentNbFaces = 0;
	mEdges = NULL;
	mNbFaces = 0;
	mFaces = NULL;
}

Adjacencies::~Adjacencies()
{
	DELETEARRAY(mEdges);
	DELETEARRAY(mFaces);
}

bool Adjacencies::Init(ADJACENCIESCREATE &create)
{
	mNbFaces = create.NbFaces;
	mFaces = new AdjTriangle[mNbFaces];
	if (!mFaces)
	{
		return false;
	}

	mEdges = new AdjEdge[mNbFaces*3];
	if (!mEdges)
	{
		return false;
	}

	for (long i = 0; i<mNbFaces; i++)
	{
		long Ref0 = create.DFaces ? create.DFaces[i*3+0] : create.WFaces ? create.WFaces[i*3+0] : 0;
		long Ref1 = create.DFaces ? create.DFaces[i*3+1] : create.WFaces ? create.WFaces[i*3+1] : 1;
		long Ref2 = create.DFaces ? create.DFaces[i*3+2] : create.WFaces ? create.WFaces[i*3+2] : 2;
		AddTriangle(Ref0, Ref1, Ref2);
	}

	return true;
}

bool Adjacencies::AddTriangle(long ref0, long ref1, long ref2)
{
	mFaces[mCurrentNbFaces].VRef[0] = ref0;
	mFaces[mCurrentNbFaces].VRef[1] = ref1;
	mFaces[mCurrentNbFaces].VRef[2] = ref2;
	mFaces[mCurrentNbFaces].ATri[0] = NONE;
	mFaces[mCurrentNbFaces].ATri[1] = NONE;
	mFaces[mCurrentNbFaces].ATri[2] = NONE;

	if (ref0<ref1)
	{
		AddEdge(ref0, ref1, mCurrentNbFaces);
	}
	else
	{
		AddEdge(ref1, ref0, mCurrentNbFaces);
	}
	if (ref0<ref2)
	{
		AddEdge(ref0, ref2, mCurrentNbFaces);
	}
	else
	{
		AddEdge(ref2, ref0, mCurrentNbFaces);
	}
	if (ref1<ref2)
	{
		AddEdge(ref1, ref2, mCurrentNbFaces);
	}
	else
	{
		AddEdge(ref2, ref1, mCurrentNbFaces);
	}

	mCurrentNbFaces++;

	return true;
}

bool Adjacencies::AddEdge(long ref0, long ref1, long face)
{
	mEdges[mNbEdges].Ref0 = ref0;
	mEdges[mNbEdges].Ref1 = ref1;
	mEdges[mNbEdges].FaceNb = face;
	mNbEdges++;

	return true;
}

bool Adjacencies::CreateDatabase()
{
	RadixSorter Core;
	long i = 0;
	bool Status = true;
	long *FaceNb = NULL;
	long *VRefs0 = NULL;
	long *VRefs1 = NULL;

	try
	{
		FaceNb = new long[mNbEdges];
		VRefs0 = new long[mNbEdges];
		VRefs1 = new long[mNbEdges];
		if (!FaceNb)
		{
			throw std::exception();
		}
		if (!VRefs0)
		{
			throw std::exception();
		}
		if (!VRefs1)
		{
			throw std::exception();
		}

		for (i = 0; i<mNbEdges; i++)
		{
			FaceNb[i] = mEdges[i].FaceNb;
			VRefs0[i] = mEdges[i].Ref0;
			VRefs1[i] = mEdges[i].Ref1;
		}

		// sorting by the face, then by both vertices puts the edges that two faces share next to each other
		long *Sorted = Core.Sort(FaceNb, mNbEdges).Sort(VRefs0, mNbEdges).Sort(VRefs1, mNbEdges).GetIndices();
		long LastRef0 = VRefs0[Sorted[0]];
		long LastRef1 = VRefs1[Sorted[0]];
		long Count = 0;
		long TmpBuffer[3];

		for (i = 0; i<mNbEdges; i++)
		{
			long Face = FaceNb[Sorted[i]];
			long Ref0 = VRefs0[Sorted[i]];
			long Ref1 = VRefs1[Sorted[i]];

			if (Ref0==LastRef0 && Ref1==LastRef1)
			{
				TmpBuffer[Count++] = Face;
				// an edge of three faces: not a manifold
				if (Count==3)
				{
					DELETEARRAY(VRefs1);
					DELETEARRAY(VRefs0);
					DELETEARRAY(FaceNb);
					return false;
				}
			}
			else
			{
				if (Count==2)
				{
					bool LinkStatus = UpdateLink(TmpBuffer[0], TmpBuffer[1], LastRef0, LastRef1);
					if (!LinkStatus)
					{
						DELETEARRAY(VRefs1);
						DELETEARRAY(VRefs0);
						DELETEARRAY(FaceNb);
						return LinkStatus;
					}
				}
				Count = 0;
				TmpBuffer[Count++] = Face;
				LastRef0 = Ref0;
				LastRef1 = Ref1;
			}
		}

		if (Count==2)
		{
			Status = UpdateLink(TmpBuffer[0], TmpBuffer[1], LastRef0, LastRef1);
		}

		DELETEARRAY(VRefs1);
		DELETEARRAY(VRefs0);
		DELETEARRAY(FaceNb);
		DELETEARRAY(mEdges);
	}
	catch (...)
	{
		if (FaceNb)
		{
			delete[] FaceNb;
		}
		delete[] VRefs0;
		delete[] VRefs1;
		throw;
	}

	delete[] FaceNb;
	delete[] VRefs0;
	delete[] VRefs1;

	return Status;
}

bool Adjacencies::UpdateLink(long firsttri, long secondtri, long ref0, long ref1)
{
	AdjTriangle *Tri0 = &mFaces[firsttri];
	AdjTriangle *Tri1 = &mFaces[secondtri];

	unsigned char EdgeNb0 = Tri0->FindEdge(ref0, ref1);
	if (EdgeNb0==0xff)
	{
		return false;
	}
	unsigned char EdgeNb1 = Tri1->FindEdge(ref0, ref1);
	if (EdgeNb1==0xff)
	{
		return false;
	}

	Tri0->ATri[EdgeNb0] = secondtri | (EdgeNb1<<30);
	Tri1->ATri[EdgeNb1] = firsttri | (EdgeNb0<<30);

	return true;
}

unsigned char AdjTriangle::FindEdge(long vref0, long vref1)
{
	unsigned char EdgeNb = 0xff;

	if (VRef[0]==vref0 && VRef[1]==vref1)
	{
		EdgeNb = 0;
	}
	else if (VRef[0]==vref1 && VRef[1]==vref0)
	{
		EdgeNb = 0;
	}
	else if (VRef[0]==vref0 && VRef[2]==vref1)
	{
		EdgeNb = 1;
	}
	else if (VRef[0]==vref1 && VRef[2]==vref0)
	{
		EdgeNb = 1;
	}
	else if (VRef[1]==vref0 && VRef[2]==vref1)
	{
		EdgeNb = 2;
	}
	else if (VRef[1]==vref1 && VRef[2]==vref0)
	{
		EdgeNb = 2;
	}

	return EdgeNb;
}

long AdjTriangle::OppositeVertex(long vref0, long vref1)
{
	long Ref = NONE;

	if (VRef[0]==vref0 && VRef[1]==vref1)
	{
		Ref = VRef[2];
	}
	else if (VRef[0]==vref1 && VRef[1]==vref0)
	{
		Ref = VRef[2];
	}
	else if (VRef[0]==vref0 && VRef[2]==vref1)
	{
		Ref = VRef[1];
	}
	else if (VRef[0]==vref1 && VRef[2]==vref0)
	{
		Ref = VRef[1];
	}
	else if (VRef[1]==vref0 && VRef[2]==vref1)
	{
		Ref = VRef[0];
	}
	else if (VRef[1]==vref1 && VRef[2]==vref0)
	{
		Ref = VRef[0];
	}

	return Ref;
}

/* ---------- custom array */

CustomArray::CustomArray(unsigned long startsize, void *inputbuffer)
{
	mCollapsed = NULL;
	mAddresses = NULL;
	mNbPushedAddies = 0;
	mNbAllocatedAddies = 0;
	mBitCount = 0;
	mBitMask = 0;

	NewBlock(NULL, startsize);
	mInitCell = mCurrentCell;

	if (inputbuffer)
	{
		csmemcpy(mCurrentCell->Item.Addy, inputbuffer, startsize);
	}
	mLastAddress = mCurrentCell->Item.Addy;
}

CustomArray::CustomArray(char const *filename)
{
	mCollapsed = NULL;
	mAddresses = NULL;
	mNbPushedAddies = 0;
	mNbAllocatedAddies = 0;
	mBitCount = 0;
	mBitMask = 0;

	unsigned long StartSize = FileSize(filename);
	if (!StartSize)
	{
		StartSize = CUSTOMARRAY_BLOCKSIZE;
	}
	NewBlock(NULL, StartSize);
	mInitCell = mCurrentCell;

	FILE *fp = NULL;
	if (!fopen_s(&fp, filename, "rb"))
	{
		if (fread(mCurrentCell->Item.Addy, StartSize, 1, fp)!=1)
		{
			mCurrentCell->Item.Addy = NULL;
		}
		fclose(fp);
	}
	mLastAddress = mCurrentCell->Item.Addy;
}

CustomArray::~CustomArray()
{
	DELETEARRAY(mCollapsed);
	DELETEARRAY(mAddresses);

	CustomCell *CurrentCell = mInitCell;
	while (CurrentCell)
	{
		CustomCell *Cell = CurrentCell;
		CurrentCell = CurrentCell->NextCustomCell;
		DELETESINGLE(Cell);
	}
}

CustomArray &CustomArray::NewBlock(CustomCell *previouscell, unsigned long size)
{
	CustomCell *NewCell = new CustomCell;

	try
	{
		NewCell->Item.Max = previouscell ? previouscell->Item.Max<<1 : size;
		NewCell->Item.Addy = new char[NewCell->Item.Max];
		NewCell->Item.Size = 0;
		mCurrentCell = NewCell;
		if (previouscell)
		{
			previouscell->NextCustomCell = mCurrentCell;
		}
	}
	catch (...)
	{
		delete NewCell;
		throw;
	}

	// the original does this, although the array goes on using the cell
	delete NewCell;

	return *this;
}

CustomArray &CustomArray::CheckArray(unsigned long bytesneeded)
{
	unsigned long ExpectedSize = mCurrentCell->Item.Size + bytesneeded;
	if (ExpectedSize>mCurrentCell->Item.Max)
	{
		NewBlock(mCurrentCell, 0);
	}

	return *this;
}

bool CustomArray::ExportToDisk(char const *filename)
{
	FILE *fp = NULL;
	if (fopen_s(&fp, filename, "wb"))
	{
		return false;
	}
	ExportToDisk(fp);
	fclose(fp);

	return true;
}

bool CustomArray::ExportToDisk(FILE *fp)
{
	EndBits();

	CustomCell *p = mInitCell;
	while (p->NextCustomCell)
	{
		if (!SaveCell(p, fp))
		{
			return false;
		}
		p = p->NextCustomCell;
	}
	if (!SaveCell(p, fp))
	{
		return false;
	}

	return true;
}

bool CustomArray::SaveCell(CustomCell *p, FILE *fp)
{
	unsigned long Length = p->Item.Size;
	if (!Length)
	{
		return true;
	}
	if (fwrite(p->Item.Addy, 1, Length, fp)!=Length)
	{
		return false;
	}

	return true;
}

unsigned long CustomArray::GetOffset()
{
	unsigned long CurrentOffset = 0;
	CustomCell *p = mInitCell;
	while (p->NextCustomCell)
	{
		CurrentOffset += p->Item.Size;
		p = p->NextCustomCell;
	}
	CurrentOffset += p->Item.Size;

	return CurrentOffset;
}

// the count of bytes is the original's: it is not the one that would be missing to a multiple of 8
CustomArray &CustomArray::Padding()
{
	EndBits();

	unsigned long Offset = GetOffset();
	unsigned long NbPaddingBytes = Offset - (Offset & 7);
	for (unsigned long i = 0; i<NbPaddingBytes; i++)
	{
		Store((char)0);
	}

	return *this;
}

// the name is a guess: the function does nothing and is not called
CustomArray &CustomArray::Reserve(unsigned long size)
{
	return *this;
}

void *CustomArray::Collapse(void *userbuffer)
{
	EndBits();

	char *Addy;
	CustomCell *p = mInitCell;

	if (!userbuffer)
	{
		DELETEARRAY(mCollapsed);
		unsigned long FullSize = GetOffset();
		mCollapsed = FullSize ? new char[FullSize] : NULL;
		Addy = mCollapsed;
	}
	else
	{
		Addy = (char *)userbuffer;
	}

	void *BaseAddy = Addy;

	if (Addy)
	{
		while (p->NextCustomCell)
		{
			csmemcpy(Addy, p->Item.Addy, p->Item.Size);
			Addy += p->Item.Size;
			p = p->NextCustomCell;
		}
		csmemcpy(Addy, p->Item.Addy, p->Item.Size);
		Addy += p->Item.Size;
		mNbPushedAddies = 0;
	}

	return BaseAddy;
}

CustomArray &CustomArray::Store(int d)
{
	EndBits();

	int Value = d;
	CheckArray(sizeof(int));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	int *Current = (int *)CurrentAddy;
	*Current = Value;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(int);

	return *this;
}

CustomArray &CustomArray::Store(bool d)
{
	EndBits();

	unsigned char Value = d ? 1 : 0;
	CheckArray(sizeof(unsigned char));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned char *Current = (unsigned char *)CurrentAddy;
	*Current = Value;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned char);

	return *this;
}

CustomArray &CustomArray::Store(char d)
{
	EndBits();

	CheckArray(sizeof(char));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	char *Current = (char *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(char);

	return *this;
}

CustomArray &CustomArray::Store(unsigned char d)
{
	EndBits();

	CheckArray(sizeof(unsigned char));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned char *Current = (unsigned char *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned char);

	return *this;
}

CustomArray &CustomArray::Store(short d)
{
	EndBits();

	CheckArray(sizeof(short));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	short *Current = (short *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(short);

	return *this;
}

CustomArray &CustomArray::Store(unsigned short d)
{
	EndBits();

	CheckArray(sizeof(unsigned short));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned short *Current = (unsigned short *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned short);

	return *this;
}

CustomArray &CustomArray::Store(long d)
{
	EndBits();

	CheckArray(sizeof(long));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	long *Current = (long *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(long);

	return *this;
}

CustomArray &CustomArray::Store(unsigned int d)
{
	EndBits();

	CheckArray(sizeof(unsigned int));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned int *Current = (unsigned int *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned int);

	return *this;
}

CustomArray &CustomArray::Store(unsigned long d)
{
	EndBits();

	CheckArray(sizeof(unsigned long));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned long *Current = (unsigned long *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned long);

	return *this;
}

CustomArray &CustomArray::Store(float d)
{
	EndBits();

	CheckArray(sizeof(float));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	float *Current = (float *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(float);

	return *this;
}

CustomArray &CustomArray::Store(double d)
{
	EndBits();

	CheckArray(sizeof(double));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	double *Current = (double *)CurrentAddy;
	*Current = d;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(double);

	return *this;
}

CustomArray &CustomArray::Store(char const *text)
{
	EndBits();

	for (unsigned long i = 0; i<strlen(text); i++)
	{
		Store(text[i]);
	}

	return *this;
}

CustomArray &CustomArray::StoreASCIICode(char code)
{
	EndBits();

	CheckArray(sizeof(char));
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	char *Current = CurrentAddy;
	*Current = code;
	mCurrentCell->Item.Size += sizeof(char);

	return *this;
}

CustomArray &CustomArray::StoreASCII(int d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%d", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(bool d)
{
	if (d)
	{
		StoreASCII("true");
	}
	else
	{
		StoreASCII("false");
	}

	return *this;
}

CustomArray &CustomArray::StoreASCII(char d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%d", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(unsigned char d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%u", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(short d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%d", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(unsigned short d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%u", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(long d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%d", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(unsigned int d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%u", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(unsigned long d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%u", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(float d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%f", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(double d)
{
	char Text[256];
	sprintf_s(Text, sizeof(Text), "%f", d);
	StoreASCII(Text);

	return *this;
}

CustomArray &CustomArray::StoreASCII(char const *text)
{
	EndBits();

	for (unsigned long i = 0; i<strlen(text); i++)
	{
		if (text[i]=='\n')
		{
			StoreASCIICode(0x0d);
			StoreASCIICode(0x0a);
		}
		else
		{
			StoreASCIICode(text[i]);
		}
	}

	return *this;
}

bool CustomArray::PushAddress()
{
	if (mNbPushedAddies+1>mNbAllocatedAddies)
	{
		unsigned long NewSize = mNbAllocatedAddies ? mNbAllocatedAddies<<1 : 1;
		void **Addresses = new void *[NewSize];
		if (!Addresses)
		{
			return false;
		}
		if (mNbAllocatedAddies)
		{
			csmemcpy(Addresses, mAddresses, mNbAllocatedAddies*sizeof(void *));
			DELETEARRAY(mAddresses);
		}
		mAddresses = Addresses;
		mNbAllocatedAddies = (unsigned short)NewSize;
	}
	mAddresses[mNbPushedAddies] = mLastAddress;
	mNbPushedAddies++;

	return true;
}

CustomArray &CustomArray::PopAddressAndStore(int d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		int *Current = (int *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(bool d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		bool *Current = (bool *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(char d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		char *Current = (char *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(unsigned char d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		unsigned char *Current = (unsigned char *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(short d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		short *Current = (short *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(unsigned short d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		unsigned short *Current = (unsigned short *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(long d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		long *Current = (long *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(unsigned int d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		unsigned int *Current = (unsigned int *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(unsigned long d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		unsigned long *Current = (unsigned long *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(float d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		float *Current = (float *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::PopAddressAndStore(double d)
{
	if (mNbPushedAddies)
	{
		mNbPushedAddies--;
		double *Current = (double *)mAddresses[mNbPushedAddies];
		*Current = d;
	}

	return *this;
}

CustomArray &CustomArray::StoreBit(bool bit)
{
	mBitMask <<= 1;
	if (bit)
	{
		mBitMask |= 1;
	}
	mBitCount++;
	if (mBitCount==8)
	{
		mBitCount = 0;
		Store(mBitMask);
		mBitMask = 0;
	}

	return *this;
}

CustomArray &CustomArray::EndBits()
{
	while (mBitCount)
	{
		StoreBit(false);
	}

	return *this;
}

unsigned char CustomArray::GetByte()
{
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned char *Current = (unsigned char *)CurrentAddy;
	unsigned char Result = *Current;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned char);

	return Result;
}

unsigned short CustomArray::GetWord()
{
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned short *Current = (unsigned short *)CurrentAddy;
	unsigned short Result = *Current;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned short);

	return Result;
}

unsigned long CustomArray::GetDword()
{
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	unsigned long *Current = (unsigned long *)CurrentAddy;
	unsigned long Result = *Current;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(unsigned long);

	return Result;
}

float CustomArray::GetFloat()
{
	char *CurrentAddy = mCurrentCell->Item.Addy;
	CurrentAddy += mCurrentCell->Item.Size;
	float *Current = (float *)CurrentAddy;
	float Result = *Current;
	mLastAddress = Current;
	mCurrentCell->Item.Size += sizeof(float);

	return Result;
}

unsigned long CustomArray::FileSize(char const *name)
{
	FILE *File = NULL;
	if (fopen_s(&File, name, "rb"))
	{
		return 0;
	}
	if (fseek(File, 0, SEEK_END))
	{
		fclose(File);
		return 0;
	}
	unsigned long Result = ftell(File);
	fclose(File);

	return Result;
}

/* ---------- radix sorter */

RadixSorter::RadixSorter()
{
	mIndices = NULL;
	mIndices2 = NULL;
	mCurrentSize = 0;
	mHistogram = new long[256*4];
	mOffset = new long[256];
	ResetIndices();
}

RadixSorter::~RadixSorter()
{
	DELETEARRAY(mOffset);
	DELETEARRAY(mHistogram);
	DELETEARRAY(mIndices2);
	DELETEARRAY(mIndices);
}

RadixSorter &RadixSorter::Sort(long *input, long nb, bool signedvalues)
{
	if (nb>mCurrentSize)
	{
		DELETEARRAY(mIndices2);
		DELETEARRAY(mIndices);
		mIndices = new long[nb];
		mIndices2 = new long[nb];
		mCurrentSize = nb;
		ResetIndices();
	}

	csmemset(mHistogram, 0, 256*4*sizeof(long));

	// the histograms of the four passes are made at once; values that are sorted already need no pass
	bool AlreadySorted = true;
	long *Indices = mIndices;
	unsigned char *p = (unsigned char *)input;
	unsigned char *pe = &p[nb*4];
	long *h0 = &mHistogram[0];
	long *h1 = &mHistogram[256];
	long *h2 = &mHistogram[512];
	long *h3 = &mHistogram[768];

	if (!signedvalues)
	{
		long PrevVal = input[mIndices[0]];
		while (p!=pe)
		{
			long Val = input[*Indices++];
			if (Val<PrevVal)
			{
				AlreadySorted = false;
			}
			PrevVal = Val;
			h0[*p++]++;
			h1[*p++]++;
			h2[*p++]++;
			h3[*p++]++;
		}
	}
	else
	{
		long PrevVal = input[mIndices[0]];
		while (p!=pe)
		{
			long Val = input[*Indices++];
			if (Val<PrevVal)
			{
				AlreadySorted = false;
			}
			PrevVal = Val;
			h0[*p++]++;
			h1[*p++]++;
			h2[*p++]++;
			h3[*p++]++;
		}
	}

	if (AlreadySorted)
	{
		return *this;
	}

	long NbNegativeValues = 0;
	if (signedvalues)
	{
		long *Histogram3 = &mHistogram[768];
		for (long i = 128; i<256; i++)
		{
			NbNegativeValues += Histogram3[i];
		}
	}

	for (long Pass = 0; Pass<4; Pass++)
	{
		long *CurCount = &mHistogram[Pass<<8];
		bool PerformPass = true;

		// a byte that all the values have in common needs no pass
		for (long i = 0; i<256; i++)
		{
			if (CurCount[i]==nb)
			{
				PerformPass = false;
				break;
			}
			if (CurCount[i])
			{
				break;
			}
		}

		if (PerformPass)
		{
			if (Pass!=3 || !signedvalues)
			{
				mOffset[0] = 0;
				for (long i = 1; i<256; i++)
				{
					mOffset[i] = mOffset[i-1] + CurCount[i-1];
				}
			}
			else
			{
				long i;

				// the negative values come before the others
				mOffset[0] = NbNegativeValues;
				for (i = 1; i<128; i++)
				{
					mOffset[i] = mOffset[i-1] + CurCount[i-1];
				}
				mOffset[128] = 0;
				for (i = 129; i<256; i++)
				{
					mOffset[i] = mOffset[i-1] + CurCount[i-1];
				}
			}

			unsigned char *InputBytes = (unsigned char *)input;
			long *Indices = mIndices;
			long *IndicesEnd = &mIndices[nb];
			InputBytes += Pass;
			while (Indices!=IndicesEnd)
			{
				long id = *Indices++;
				mIndices2[mOffset[InputBytes[id<<2]]++] = id;
			}

			long *Tmp = mIndices;
			mIndices = mIndices2;
			mIndices2 = Tmp;
		}
	}

	return *this;
}

RadixSorter &RadixSorter::Sort(float *input2, long nb)
{
	long *input = (long *)input2;
	long i = 0;

	if (nb>mCurrentSize)
	{
		DELETEARRAY(mIndices2);
		DELETEARRAY(mIndices);
		mIndices = new long[nb];
		mIndices2 = new long[nb];
		mCurrentSize = nb;
		ResetIndices();
	}

	csmemset(mHistogram, 0, 256*4*sizeof(long));

	{
		float PrevVal = input2[mIndices[0]];
		bool AlreadySorted = true;
		long *Indices = mIndices;
		unsigned char *p = (unsigned char *)input;
		unsigned char *pe = &p[nb*4];
		long *h0 = &mHistogram[0];
		long *h1 = &mHistogram[256];
		long *h2 = &mHistogram[512];
		long *h3 = &mHistogram[768];

		while (p!=pe)
		{
			float Val = input2[*Indices++];
			if (Val<PrevVal)
			{
				AlreadySorted = false;
			}
			PrevVal = Val;
			h0[*p++]++;
			h1[*p++]++;
			h2[*p++]++;
			h3[*p++]++;
		}

		if (AlreadySorted)
		{
			return *this;
		}
	}

	long NbNegativeValues = 0;
	long *Histogram3 = &mHistogram[768];
	for (i = 128; i<256; i++)
	{
		NbNegativeValues += Histogram3[i];
	}

	for (long Pass = 0; Pass<4; Pass++)
	{
		long *CurCount = &mHistogram[Pass<<8];
		bool PerformPass = true;

		for (i = 0; i<256; i++)
		{
			if (CurCount[i]==nb)
			{
				PerformPass = false;
				break;
			}
			if (CurCount[i])
			{
				break;
			}
		}

		if (PerformPass)
		{
			if (Pass!=3)
			{
				mOffset[0] = 0;
				for (i = 1; i<256; i++)
				{
					mOffset[i] = mOffset[i-1] + CurCount[i-1];
				}

				unsigned char *InputBytes = (unsigned char *)input;
				long *Indices = mIndices;
				long *IndicesEnd = &mIndices[nb];
				InputBytes += Pass;
				while (Indices!=IndicesEnd)
				{
					long id = *Indices++;
					mIndices2[mOffset[InputBytes[id<<2]]++] = id;
				}
			}
			else
			{
				mOffset[0] = NbNegativeValues;
				for (i = 1; i<128; i++)
				{
					mOffset[i] = mOffset[i-1] + CurCount[i-1];
				}

				// the order of the negative values is reversed
				mOffset[255] = 0;
				for (i = 0; i<127; i++)
				{
					mOffset[254-i] = mOffset[255-i] + CurCount[255-i];
				}
				for (i = 128; i<256; i++)
				{
					mOffset[i] += CurCount[i];
				}

				for (i = 0; i<nb; i++)
				{
					long Radix = input[mIndices[i]]>>24;
					if (Radix<128)
					{
						mIndices2[mOffset[Radix]++] = mIndices[i];
					}
					else
					{
						mIndices2[--mOffset[Radix]] = mIndices[i];
					}
				}
			}

			long *Tmp = mIndices;
			mIndices = mIndices2;
			mIndices2 = Tmp;
		}
	}

	return *this;
}

RadixSorter &RadixSorter::ResetIndices()
{
	for (long i = 0; i<mCurrentSize; i++)
	{
		mIndices[i] = i;
	}

	return *this;
}

long RadixSorter::GetUsedRam()
{
	long UsedRam = 0;
	UsedRam += 256*4*sizeof(long);
	UsedRam += 256*sizeof(long);
	UsedRam += 2*mCurrentSize*sizeof(long);

	return UsedRam;
}

/* ---------- striper */

Striper::Striper()
{
	mAdj = NULL;
	mTags = NULL;
	mStripLengths = NULL;
	mStripRuns = NULL;
	mSingleStrip = NULL;
}

Striper::~Striper()
{
	FreeUsedRam();
}

Striper &Striper::FreeUsedRam()
{
	DELETESINGLE(mSingleStrip);
	DELETESINGLE(mStripRuns);
	DELETESINGLE(mStripLengths);
	DELETEARRAY(mTags);
	DELETESINGLE(mAdj);

	return *this;
}

bool Striper::Init(STRIPERCREATE &create)
{
	FreeUsedRam();

	mAdj = new Adjacencies;
	if (!mAdj)
	{
		return false;
	}

	ADJACENCIESCREATE ac;
	ac.NbFaces = create.NbFaces;
	ac.DFaces = create.DFaces;
	ac.WFaces = create.WFaces;
	bool Status = mAdj->Init(ac);
	if (!Status)
	{
		DELETESINGLE(mAdj);
		return false;
	}

	Status = mAdj->CreateDatabase();
	if (!Status)
	{
		DELETESINGLE(mAdj);
		return false;
	}

	mAskForWords = create.AskForWords;
	mOneSided = create.OneSided;
	mSGIAlgorithm = create.SGIAlgorithm;
	mConnectAllStrips = create.ConnectAllStrips;

	return true;
}

bool Striper::Compute(STRIPERRESULT &result)
{
	if (!mAdj)
	{
		return false;
	}

	mStripLengths = new CustomArray;
	if (!mStripLengths)
	{
		return false;
	}
	mStripRuns = new CustomArray;
	if (!mStripRuns)
	{
		return false;
	}
	mTags = new bool[mAdj->mNbFaces];
	if (!mTags)
	{
		return false;
	}
	long *Connectivity = new long[mAdj->mNbFaces];
	if (!Connectivity)
	{
		return false;
	}

	csmemset(mTags, 0, mAdj->mNbFaces*sizeof(bool));
	csmemset(Connectivity, 0, mAdj->mNbFaces*sizeof(long));

	// the SGI algorithm starts at the faces with the fewest neighbors
	if (mSGIAlgorithm)
	{
		for (long i = 0; i<mAdj->mNbFaces; i++)
		{
			AdjTriangle *Tri = &mAdj->mFaces[i];
			if (!IS_BOUNDARY(Tri->ATri[0]))
			{
				Connectivity[i]++;
			}
			if (!IS_BOUNDARY(Tri->ATri[1]))
			{
				Connectivity[i]++;
			}
			if (!IS_BOUNDARY(Tri->ATri[2]))
			{
				Connectivity[i]++;
			}
		}

		RadixSorter RS;
		long *Sorted = RS.Sort(Connectivity, mAdj->mNbFaces).GetIndices();
		csmemcpy(Connectivity, Sorted, mAdj->mNbFaces*sizeof(long));
	}
	else
	{
		for (long i = 0; i<mAdj->mNbFaces; i++)
		{
			Connectivity[i] = i;
		}
	}

	mNbStrips = 0;
	long TotalNbFaces = 0;
	long Index = 0;

	while (TotalNbFaces!=mAdj->mNbFaces)
	{
		while (mTags[Connectivity[Index]])
		{
			Index++;
		}
		long FirstFace = Connectivity[Index];

		TotalNbFaces += ComputeBestStrip(FirstFace);
		mNbStrips++;
	}

	DELETEARRAY(Connectivity);
	DELETEARRAY(mTags);

	result.NbStrips = mNbStrips;
	result.StripLengths = (long *)mStripLengths->Collapse();
	result.StripRuns = mStripRuns->Collapse();

	if (mConnectAllStrips)
	{
		ConnectAllStrips(result);
	}

	return true;
}

long Striper::ComputeBestStrip(long face)
{
	long *Strip[3];
	long *Faces[3];
	long Length[3];
	long FirstLength[3];
	long Refs0[3];
	long Refs1[3];

	Refs0[0] = mAdj->mFaces[face].VRef[0];
	Refs1[0] = mAdj->mFaces[face].VRef[1];
	Refs0[1] = mAdj->mFaces[face].VRef[2];
	Refs1[1] = mAdj->mFaces[face].VRef[0];
	Refs0[2] = mAdj->mFaces[face].VRef[1];
	Refs1[2] = mAdj->mFaces[face].VRef[2];

	long j;
	for (j = 0; j<3; j++)
	{
		Strip[j] = NULL;
		Faces[j] = NULL;
		bool *Tags = NULL;

		try
		{
			Strip[j] = new long[mAdj->mNbFaces+2+1+2];
			Faces[j] = new long[mAdj->mNbFaces+2];
			Tags = new bool[mAdj->mNbFaces];

			// the original reads both before the strip exists: they are what happened to be in memory
			long Ref0 = Strip[j][Length[j]-3];
			long Ref1 = Strip[j][Length[j]-2];

			csmemset(Strip[j], 0xff, (mAdj->mNbFaces+2+1+2)*sizeof(long));
			csmemset(Faces[j], 0xff, (mAdj->mNbFaces+2)*sizeof(long));
			csmemcpy(Tags, mTags, mAdj->mNbFaces*sizeof(bool));

			Length[j] = TrackStrip(face, Refs0[j], Refs1[j], Strip[j], Faces[j], Tags);
			FirstLength[j] = Length[j];

			for (long i = 0; i<Length[j]/2; i++)
			{
				Strip[j][i] ^= Strip[j][Length[j]-i-1];
				Strip[j][Length[j]-i-1] ^= Strip[j][i];
				Strip[j][i] ^= Strip[j][Length[j]-i-1];
			}
			for (long k = 0; k<(Length[j]-2)/2; k++)
			{
				Faces[j][k] ^= Faces[j][Length[j]-k-3];
				Faces[j][Length[j]-k-3] ^= Faces[j][k];
				Faces[j][k] ^= Faces[j][Length[j]-k-3];
			}

			long ExtraLength = TrackStrip(face, Ref0, Ref1, &Strip[j][Length[j]-3], &Faces[j][Length[j]-3], Tags);
			Length[j] += ExtraLength-3;
		}
		catch (...)
		{
			if (Strip[j])
			{
				delete[] Strip[j];
				Strip[j] = NULL;
			}
			if (Faces[j])
			{
				delete[] Faces[j];
				Faces[j] = NULL;
			}
			DELETEARRAY(Tags);
			throw;
		}

		// the original frees both here, although they are used and freed again below
		if (Strip[j])
		{
			delete[] Strip[j];
		}
		if (Faces[j])
		{
			delete[] Faces[j];
		}
		DELETEARRAY(Tags);
	}

	long Longest = Length[0];
	long Best = 0;
	if (Length[1]>Longest)
	{
		Longest = Length[1];
		Best = 1;
	}
	if (Length[2]>Longest)
	{
		Longest = Length[2];
		Best = 2;
	}

	long NbFaces = Longest-2;

	for (j = 0; j<Longest-2; j++)
	{
		mTags[Faces[Best][j]] = true;
	}

	// a strip that begins with the wrong side is reversed, or gets its first vertex twice
	if (mOneSided)
	{
		if (FirstLength[Best] & 1)
		{
			if (Longest==3 || Longest==4)
			{
				Strip[Best][1] ^= Strip[Best][2];
				Strip[Best][2] ^= Strip[Best][1];
				Strip[Best][1] ^= Strip[Best][2];
			}
			else
			{
				for (j = 0; j<Longest/2; j++)
				{
					Strip[Best][j] ^= Strip[Best][Longest-j-1];
					Strip[Best][Longest-j-1] ^= Strip[Best][j];
					Strip[Best][j] ^= Strip[Best][Longest-j-1];
				}

				long NewPos = Longest-FirstLength[Best];
				if (NewPos & 1)
				{
					for (j = 0; j<Longest; j++)
					{
						Strip[Best][Longest-j] = Strip[Best][Longest-j-1];
					}
					Longest++;
				}
			}
		}
	}

	for (j = 0; j<Longest; j++)
	{
		long Ref = Strip[Best][j];
		if (mAskForWords)
		{
			mStripRuns->Store((unsigned short)Ref);
		}
		else
		{
			mStripRuns->Store(Ref);
		}
	}
	mStripLengths->Store(Longest);

	for (j = 0; j<3; j++)
	{
		DELETEARRAY(Faces[j]);
		DELETEARRAY(Strip[j]);
	}

	return NbFaces;
}

long Striper::TrackStrip(long face, long oldest, long middle, long *strip, long *faces, bool *tags)
{
	long Length = 2;
	strip[0] = oldest;
	strip[1] = middle;

	bool DoTheStrip = true;
	while (DoTheStrip)
	{
		long Newest = mAdj->mFaces[face].OppositeVertex(oldest, middle);
		strip[Length++] = Newest;
		*faces++ = face;
		tags[face] = true;

		unsigned char CurEdge = mAdj->mFaces[face].FindEdge(middle, Newest);
		long Link = mAdj->mFaces[face].ATri[CurEdge];
		if (IS_BOUNDARY(Link))
		{
			DoTheStrip = false;
		}
		else
		{
			face = MAKE_ADJ_TRI(Link);
			if (tags[face])
			{
				DoTheStrip = false;
			}
		}

		oldest = middle;
		middle = Newest;
	}

	return Length;
}

bool Striper::ConnectAllStrips(STRIPERRESULT &result)
{
	mSingleStrip = new CustomArray;
	if (!mSingleStrip)
	{
		return false;
	}

	mTotalLength = 0;
	unsigned short *wrefs = mAskForWords ? (unsigned short *)result.StripRuns : NULL;
	long *drefs = mAskForWords ? NULL : (long *)result.StripRuns;
	match_assert(THIS_FILE, 394, wrefs);

	for (long k = 0; k<result.NbStrips; k++)
	{
		if (k)
		{
			// two strips are joined with triangles without area
			long LastRef = drefs ? drefs[-1] : (long)wrefs[-1];
			long FirstRef = drefs ? drefs[0] : (long)wrefs[0];
			if (mAskForWords)
			{
				mSingleStrip->Store((unsigned short)LastRef).Store((unsigned short)FirstRef);
			}
			else
			{
				mSingleStrip->Store(LastRef).Store(FirstRef);
			}
			mTotalLength += 2;

			if (mOneSided)
			{
				if (mTotalLength & 1)
				{
					long SecondRef = drefs ? drefs[1] : (long)wrefs[1];
					if (FirstRef!=SecondRef)
					{
						if (mAskForWords)
						{
							mSingleStrip->Store((unsigned short)FirstRef);
						}
						else
						{
							mSingleStrip->Store(FirstRef);
						}
						mTotalLength++;
					}
					else
					{
						result.StripLengths[k]--;
						if (wrefs)
						{
							wrefs++;
						}
						if (drefs)
						{
							drefs++;
						}
					}
				}
			}
		}

		for (long j = 0; j<result.StripLengths[k]; j++)
		{
			long Ref = drefs ? drefs[j] : (long)wrefs[j];
			if (mAskForWords)
			{
				mSingleStrip->Store((unsigned short)Ref);
			}
			else
			{
				mSingleStrip->Store(Ref);
			}
		}
		if (wrefs)
		{
			wrefs += result.StripLengths[k];
		}
		if (drefs)
		{
			drefs += result.StripLengths[k];
		}
		mTotalLength += result.StripLengths[k];
	}

	result.NbStrips = 1;
	result.StripRuns = mSingleStrip->Collapse();
	result.StripLengths = &mTotalLength;

	return true;
}
