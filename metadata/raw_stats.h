#pragma once

// Raw playback statistics: cumulative counters and instantaneous gauges, sent as JSON in
// 'ssnc/stat' metadata and published by MQTT at <topic>/stats. No ratios are computed here:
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
  char instance[17];   // 16 hex digits, the same as in <topic>/instance
  int64_t connection;  // the connection number
  int64_t session;     // a new value each time playback starts; counters restart from zero
  int64_t seq;         // increases by one with each message from this instance
  int64_t t_us;        // monotonic time of the snapshot, in microseconds

  // connection context
  int64_t sample_rate;       // output frames per second
  int64_t nominal_fps;       // the source's nominal frames per second
  int64_t stats_interval_ms; // the configured interval between messages
  const char *stream_type;   // "Classic", "Realtime" or "Buffered"
  const char *output_format; // e.g. "44100/S32_LE/2"
  const char *backend;       // e.g. "alsa"

  // input
  int64_t rx_frames;
  int64_t missing_packets;
  int64_t late_packets;
  int64_t too_late_packets;
  int64_t resend_requests;
  int64_t buffer_packets;   // gauge
  int64_t ap2_buffer_bytes; // gauge
  const char *clock_status; // gauge, AirPlay 2 only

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
  const char *device_state; // gauge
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

// A random identifier for this process, 16 hex digits, made on first use.
const char *raw_stats_instance(void);
