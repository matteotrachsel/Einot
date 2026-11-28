#pragma once
// PC-Simulation: libhelix-Schnittstelle, umgesetzt mit minimp3 (sim/src/mp3_minimp3.cpp)
#define MAX_NCHAN 2
#define MAX_NGRAN 2
#define MAX_NSAMP 576
enum { ERR_MP3_NONE = 0, ERR_MP3_INDATA_UNDERFLOW = -1, ERR_MP3_MAINDATA_UNDERFLOW = -2, ERR_MP3_INVALID_FRAMEHEADER = -6 };
typedef void* HMP3Decoder;
typedef struct { int bitrate, nChans, samprate, bitsPerSample, outputSamps, layer, version; } MP3FrameInfo;
HMP3Decoder MP3InitDecoder(void);
int MP3FindSyncWord(unsigned char* buf, int nBytes);
int MP3Decode(HMP3Decoder dec, unsigned char** inbuf, int* bytesLeft, short* outbuf, int useSize);
void MP3GetLastFrameInfo(HMP3Decoder dec, MP3FrameInfo* info);
