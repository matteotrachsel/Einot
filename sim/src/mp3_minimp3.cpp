// libhelix-MP3-Schnittstelle (wie auf dem ESP32), umgesetzt mit minimp3 fuer den PC.
// So laeuft der Player der Firmware (mp3_player.cpp) unveraendert.
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "mp3dec.h"

namespace {
struct Decoder {
    mp3dec_t dec;
    mp3dec_frame_info_t info;
    int samples = 0;
};
}  // namespace

HMP3Decoder MP3InitDecoder(void) {
    auto* d = new Decoder;
    mp3dec_init(&d->dec);
    return d;
}

int MP3FindSyncWord(unsigned char* buf, int n) {
    for (int i = 0; i + 1 < n; ++i) {
        if (buf[i] == 0xFF && (buf[i + 1] & 0xE0) == 0xE0) return i;
    }
    return -1;
}

int MP3Decode(HMP3Decoder h, unsigned char** inbuf, int* bytes_left, short* out, int) {
    auto* d = static_cast<Decoder*>(h);
    if (*bytes_left < 4) return ERR_MP3_INDATA_UNDERFLOW;
    d->samples = mp3dec_decode_frame(&d->dec, *inbuf, *bytes_left, out, &d->info);
    if (d->info.frame_bytes <= 0) return ERR_MP3_INDATA_UNDERFLOW;  // mehr Daten noetig
    *inbuf += d->info.frame_bytes;
    *bytes_left -= d->info.frame_bytes;
    // samples == 0: uebersprungene Daten (z. B. Tag) -> kein Ton, aber kein Fehler
    return ERR_MP3_NONE;
}

void MP3GetLastFrameInfo(HMP3Decoder h, MP3FrameInfo* info) {
    auto* d = static_cast<Decoder*>(h);
    info->nChans = d->info.channels;
    info->samprate = d->info.hz;
    info->bitrate = d->info.bitrate_kbps * 1000;
    info->bitsPerSample = 16;
    info->outputSamps = d->samples * d->info.channels;
    info->layer = d->info.layer;
    info->version = 0;
}
