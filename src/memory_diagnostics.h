#ifndef MEMORY_DIAGNOSTICS_H
#define MEMORY_DIAGNOSTICS_H

#include <Arduino.h>
#include <cstdio>

#ifndef CYD_MEMORY_DIAGNOSTICS
#define CYD_MEMORY_DIAGNOSTICS 0
#endif

#if CYD_MEMORY_DIAGNOSTICS
#include <esp_heap_caps.h>
#endif

inline void logMemoryDiagnostic(const char *context, const char *stage,
                                uint32_t startedAt, size_t bytes = 0)
{
#if CYD_MEMORY_DIAGNOSTICS
    const uint32_t now = millis();
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const size_t freeBytes = heap_caps_get_free_size(caps);
    const size_t minimumBytes = heap_caps_get_minimum_free_size(caps);
    const size_t largestBytes = heap_caps_get_largest_free_block(caps);
    char line[256];
    std::snprintf(
        line, sizeof(line),
        "[MEM] t=%lu context=%.48s stage=%.32s elapsed_ms=%lu bytes=%lu "
        "free=%lu min=%lu largest=%lu\n",
        static_cast<unsigned long>(now), context, stage,
        static_cast<unsigned long>(now - startedAt),
        static_cast<unsigned long>(bytes),
        static_cast<unsigned long>(freeBytes),
        static_cast<unsigned long>(minimumBytes),
        static_cast<unsigned long>(largestBytes));
    // ESP32 Serial.printf allocates on the heap for lines longer than 63 bytes.
    Serial.print(line);
#else
    (void)context;
    (void)stage;
    (void)startedAt;
    (void)bytes;
#endif
}

#endif
