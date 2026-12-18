/*
 * Raw playback statistics, formatted as JSON.
 * This file is part of Shairport Sync.
 * Copyright (c) Mike Brady 2026
 * All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person
 * obtaining a copy of this software and associated documentation
 * files (the "Software"), to deal in the Software without
 * restriction, including without limitation the rights to use,
 * copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 */

#include "raw_stats.h"
#include <inttypes.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

void raw_stats_clear(raw_stats_t *s) {
  memset(s, 0, sizeof(*s));
  int64_t *numbers[] = {
      &s->connection,       &s->session,         &s->seq,
      &s->t_us,             &s->sample_rate,     &s->nominal_fps,
      &s->stats_interval_ms, &s->rx_frames,       &s->missing_packets,
      &s->late_packets,     &s->too_late_packets, &s->resend_requests,
      &s->buffer_packets,   &s->ap2_buffer_bytes, &s->sync_samples,
      &s->sync_error_sum,   &s->sync_window_sum_us, &s->frames_inserted,
      &s->frames_deleted,   &s->resyncs,         &s->late_frame_drops,
      &s->silence_frames,   &s->sync_error_frames, &s->frames_sent,
      &s->dac_frames,       &s->dac_raw_us,      &s->dac_corrected_us,
      &s->output_breaks,    &s->dac_queue_frames};
  for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++)
    *numbers[i] = RAW_STATS_NULL;
}

int64_t raw_stats_counter(uint64_t value) {
  return (int64_t)(value & (uint64_t)RAW_STATS_MAX_INTEGER);
}

int64_t raw_stats_signed(int64_t value) {
  if (value == RAW_STATS_NULL)
    return RAW_STATS_NULL;
  return value % (RAW_STATS_MAX_INTEGER + 1); // keeps the sign
}

typedef struct {
  char *buffer;
  size_t size;
  size_t used;
  int overflowed;
  int first; // no comma needed before the next member
} json_writer;

static void put(json_writer *w, const char *format, ...) {
  if (w->overflowed)
    return;
  va_list args;
  va_start(args, format);
  int length = vsnprintf(w->buffer + w->used, w->size - w->used, format, args);
  va_end(args);
  if ((length < 0) || ((size_t)length >= w->size - w->used))
    w->overflowed = 1;
  else
    w->used += (size_t)length;
}

static void separator(json_writer *w) {
  if (!w->first)
    put(w, ",");
  w->first = 0;
}

static void member_number(json_writer *w, const char *name, int64_t value) {
  separator(w);
  if (value == RAW_STATS_NULL)
    put(w, "\"%s\":null", name);
  else
    put(w, "\"%s\":%" PRId64, name, value);
}

static void member_string(json_writer *w, const char *name, const char *value) {
  separator(w);
  if (value == NULL) {
    put(w, "\"%s\":null", name);
    return;
  }
  put(w, "\"%s\":\"", name);
  for (const unsigned char *c = (const unsigned char *)value; *c != '\0'; c++) {
    if ((*c == '"') || (*c == '\\'))
      put(w, "\\%c", *c);
    else if (*c < 0x20)
      put(w, "\\u%04x", *c);
    else
      put(w, "%c", *c);
  }
  put(w, "\"");
}

static void object_start(json_writer *w, const char *name) {
  separator(w);
  put(w, "\"%s\":{", name);
  w->first = 1;
}

static void object_end(json_writer *w) {
  put(w, "}");
  w->first = 0;
}

int raw_stats_format_json(char *buffer, size_t size, const raw_stats_t *s) {
  if ((buffer == NULL) || (size == 0))
    return -1;
  json_writer w = {buffer, size, 0, 0, 1};
  put(&w, "{");
  member_number(&w, "v", RAW_STATS_VERSION);
  member_string(&w, "instance", s->instance);
  member_number(&w, "connection", s->connection);
  member_number(&w, "session", s->session);
  member_number(&w, "seq", s->seq);
  member_number(&w, "t_us", s->t_us);

  object_start(&w, "context");
  member_number(&w, "sample_rate", s->sample_rate);
  member_number(&w, "nominal_fps", s->nominal_fps);
  member_number(&w, "stats_interval_ms", s->stats_interval_ms);
  member_string(&w, "stream_type", s->stream_type);
  member_string(&w, "output_format", s->output_format);
  member_string(&w, "backend", s->backend);
  object_end(&w);

  object_start(&w, "input");
  member_number(&w, "rx_frames", s->rx_frames);
  member_number(&w, "missing_packets", s->missing_packets);
  member_number(&w, "late_packets", s->late_packets);
  member_number(&w, "too_late_packets", s->too_late_packets);
  member_number(&w, "resend_requests", s->resend_requests);
  member_number(&w, "buffer_packets", s->buffer_packets);
  member_number(&w, "ap2_buffer_bytes", s->ap2_buffer_bytes);
  member_string(&w, "clock_status", s->clock_status);
  object_end(&w);

  object_start(&w, "processing");
  member_number(&w, "sync_samples", s->sync_samples);
  member_number(&w, "sync_error_sum", s->sync_error_sum);
  member_number(&w, "sync_window_sum_us", s->sync_window_sum_us);
  member_number(&w, "frames_inserted", s->frames_inserted);
  member_number(&w, "frames_deleted", s->frames_deleted);
  member_number(&w, "resyncs", s->resyncs);
  member_number(&w, "late_frame_drops", s->late_frame_drops);
  member_number(&w, "silence_frames", s->silence_frames);
  member_number(&w, "sync_error_frames", s->sync_error_frames);
  object_end(&w);

  object_start(&w, "output");
  member_number(&w, "frames_sent", s->frames_sent);
  member_number(&w, "dac_frames", s->dac_frames);
  member_number(&w, "dac_raw_us", s->dac_raw_us);
  member_number(&w, "dac_corrected_us", s->dac_corrected_us);
  member_number(&w, "output_breaks", s->output_breaks);
  member_number(&w, "dac_queue_frames", s->dac_queue_frames);
  member_string(&w, "device_state", s->device_state);
  object_end(&w);

  put(&w, "}");
  if (w.overflowed)
    return -1;
  return (int)w.used;
}

static pthread_once_t instance_once = PTHREAD_ONCE_INIT;
static char instance_string[17];

static void make_instance(void) {
  uint64_t id = 0;
  FILE *f = fopen("/dev/urandom", "rb");
  if (f != NULL) {
    if (fread(&id, sizeof(id), 1, f) != 1)
      id = 0;
    fclose(f);
  }
  if (id == 0) { // fall back to something that is at least unlikely to repeat
    struct timespec real, mono;
    clock_gettime(CLOCK_REALTIME, &real);
    clock_gettime(CLOCK_MONOTONIC, &mono);
    id = ((uint64_t)real.tv_sec << 32) ^ (uint64_t)real.tv_nsec ^ ((uint64_t)getpid() << 16) ^
         ((uint64_t)mono.tv_sec << 20) ^ (uint64_t)mono.tv_nsec;
  }
  snprintf(instance_string, sizeof(instance_string), "%016" PRIx64, id);
}

const char *raw_stats_instance(void) {
  pthread_once(&instance_once, make_instance);
  return instance_string;
}
