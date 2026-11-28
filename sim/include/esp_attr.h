#pragma once
// PC-Simulation: RTC-Speicher liegt in einer eigenen Sektion, die vor dem simulierten
// Tiefschlaf in eine Datei geschrieben und nach dem Neustart zurueckgeladen wird.
#if defined(__APPLE__)
#define RTC_DATA_ATTR __attribute__((section("__DATA,__rtcsim"), used))
#else
#define RTC_DATA_ATTR __attribute__((section("rtcsim"), used))
#endif
