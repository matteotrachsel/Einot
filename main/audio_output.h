#pragma once
// Gemeinsame Audioausgabe (I2S) fuer lokale Wiedergabe und Spotify.
// Nur die aktuelle "Quelle" darf schreiben; alles andere wird verworfen.
// Lautstaerke wird in Software geregelt (21 Stufen, logarithmisch).
#include <cstddef>
#include <cstdint>

#include "esp_err.h"

enum class AudioSource : uint8_t { None, Local, Spotify };

namespace audio_out {
constexpr int VOLUME_STEPS = 20;  // 0..20

esp_err_t init();
void set_owner(AudioSource src);     // None schaltet Verstaerker und I2S ab
AudioSource owner();

// PCM 16 Bit (Mono oder Stereo, verschraenkt). Blockiert, bis die Daten im
// DMA-Puffer liegen. Rueckgabe: verarbeitete Frames.
size_t write(AudioSource src, const int16_t* pcm, size_t frames, uint8_t channels, uint32_t sample_rate);

void set_volume(int level);          // wird auf das aktuelle Maximum begrenzt
int volume();
int max_volume();
void set_limits(int max_speaker, int max_headphone);
// Kopfhoerer = Bluetooth-Kopfhoerer verbunden oder Stecker in der 3,5-mm-Buchse (PCM5102A am selben
// I2S-Bus): Verstaerker aus, Stereo, eigenes Lautstaerke-Maximum. Beide koennen gleichzeitig spielen.
void set_headphones(bool bluetooth, bool jack);
bool headphone();            // irgendein Kopfhoerer
bool headphone_bluetooth();
bool headphone_jack();

// Wird bei jedem Wechsel der Abtastrate aufgerufen (Bluetooth-Modul rechnet auf 44,1 kHz um)
void set_rate_listener(void (*fn)(uint32_t hz));
}  // namespace audio_out
