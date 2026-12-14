#pragma once

#include <stddef.h>

// The fields of an 'ssnc/stat' payload, in the order they are sent.
typedef enum {
  SYNC_STAT_SYNC_ERROR_MS = 0,
  SYNC_STAT_NET_SYNC_PPM,
  SYNC_STAT_ALL_SYNC_PPM,
  SYNC_STAT_SYNC_WINDOW_MS,
  SYNC_STAT_MIN_DAC_QUEUE,
  SYNC_STAT_MIN_BUFFERS,
  SYNC_STAT_MAX_BUFFERS,
  SYNC_STAT_MIN_BUFFER_SIZE,
  SYNC_STAT_OUTPUT_FPS_RAW,
  SYNC_STAT_OUTPUT_FPS_CORRECTED,
  SYNC_STAT_COUNT
} sync_stat_field;

// Writes the fields to buffer, separated by slashes. A field that is not a finite number is
// written as "na". Returns the length of the string, or -1 if the buffer is too small.
int sync_stats_format(char *buffer, size_t size, const double values[SYNC_STAT_COUNT]);
