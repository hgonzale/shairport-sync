#pragma once

// Raw playback statistics: cumulative counters and instantaneous gauges, sent as JSON in
// 'ssnc/stat' metadata and published by MQTT at <topic>/stats.
// Descriptions that don't change during a session are sent separately: see 'sesr' and 'seso'. No ratios are computed here:
// a receiver derives rates and averages from the differences between two messages.
// The data model and the rules for using it are in MQTT-RECEIVER.md.

#include <stddef.h>
#include <stdint.h>

#define RAW_STATS_VERSION 1

// Every number in a message is an integer in the range a JSON number (an IEEE double) holds
// exactly: |n| <= 2^53 - 1.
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

// An unsigned counter, wrapped to stay within RAW_STATS_MAX_INTEGER. A receiver sees a wrap as
// a decrease, i.e. as a reset.
int64_t raw_stats_counter(uint64_t value);

// A signed value, kept within +/- RAW_STATS_MAX_INTEGER.
int64_t raw_stats_signed(int64_t value);

// Writes s as a JSON object. Returns the length, or -1 if the buffer is too small.
int raw_stats_format_json(char *buffer, size_t size, const raw_stats_t *s);

// Writes a new random identifier, 16 hex digits, into id.
void raw_stats_new_id(char id[17]);

// A random identifier for this process, 16 hex digits, made on first use.
const char *raw_stats_instance(void);
