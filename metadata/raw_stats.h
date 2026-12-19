#pragma once

// Raw playback statistics: counters and gauges as JSON, sent as 'ssnc/stat' and published by MQTT
// at <topic>/stats. No ratios: the receiver derives them. Session formats are sent separately as
// 'sesr' and 'seso'. Data model: MQTT-RECEIVER.md.

#include <stddef.h>
#include <stdint.h>

#define RAW_STATS_VERSION 1

// Numbers are integers with |n| <= 2^53 - 1, which an IEEE double holds exactly.
#define RAW_STATS_MAX_INTEGER ((int64_t)((UINT64_C(1) << 53) - 1))

// Marks a field that is not available; it is sent as null.
#define RAW_STATS_NULL INT64_MIN

typedef struct {
  // envelope
  const char *session; // 16 hex digits, random, new for each session; NULL if unknown
  int64_t seq;         // increases by one with each message from this process
  int64_t t_us;        // monotonic time of the snapshot, in microseconds

  // input
  int64_t rx_frames;
  int64_t rx_bytes;
  int64_t missing_packets;
  int64_t late_packets;
  int64_t too_late_packets;
  int64_t resend_requests;
  int64_t buffer_packets;   // gauge
  int64_t ap2_buffer_bytes; // gauge

  // processing
  int64_t sync_samples;
  int64_t sync_error_sum; // frames, signed
  int64_t sync_window_sum_us;
  int64_t frames_inserted;
  int64_t frames_deleted;
  int64_t resyncs;
  int64_t late_frame_drops;
  int64_t silence_frames;
  int64_t sync_error_frames; // gauge, signed

  // output
  int64_t frames_sent;
  int64_t dac_frames;
  int64_t dac_raw_us;
  int64_t dac_corrected_us;
  int64_t output_breaks;
  int64_t dac_queue_frames; // gauge
} raw_stats_t;

// Sets every number to RAW_STATS_NULL and every string to NULL.
void raw_stats_clear(raw_stats_t *s);

// An unsigned counter, wrapped to stay within RAW_STATS_MAX_INTEGER. Receivers treat a wrap as a
// reset.
int64_t raw_stats_counter(uint64_t value);

// A signed value, kept within +/- RAW_STATS_MAX_INTEGER.
int64_t raw_stats_signed(int64_t value);

// Writes s as a JSON object. Returns the length, or -1 if the buffer is too small.
int raw_stats_format_json(char *buffer, size_t size, const raw_stats_t *s);

// Writes a new random identifier, 16 hex digits, into id.
void raw_stats_new_id(char id[17]);

// A random identifier for this process, 16 hex digits, made on first use.
const char *raw_stats_instance(void);
