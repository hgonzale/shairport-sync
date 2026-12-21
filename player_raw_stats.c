/*
 * Raw playback statistics: sessions, snapshots and the AirPlay 2 clock status.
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

#include "player_raw_stats.h"
#include "common.h"
#include "utilities/rtsp_message_utilities.h"
#include <string.h>

#ifdef CONFIG_METADATA
#include "metadata/core.h"
#include "metadata/raw_stats.h"
#endif

#ifdef CONFIG_METADATA
#ifdef CONFIG_AIRPLAY_2
static const char *clock_status_name(clock_status_t status) {
  switch (status) {
  case clock_no_anchor_info:
    return "no_anchor_info";
  case clock_ok:
    return "ok";
  case clock_service_unavailable:
    return "service_unavailable";
  case clock_access_error:
    return "access_error";
  case clock_data_unavailable:
    return "data_unavailable";
  case clock_no_master:
    return "no_master";
  case clock_version_mismatch:
    return "version_mismatch";
  case clock_not_synchronised:
    return "not_synchronised";
  case clock_not_valid:
    return "not_valid";
  case clock_not_ready:
    return "not_ready";
  default:
    return "unknown";
  }
}
#endif

// Sends a snapshot of the raw statistics as 'ssnc/stat'. Non-blocking, so audio is never held up.
static void send_raw_stats(rtsp_conn_info *conn, int ab_mutex_held) {
  static int64_t seq = 0; // only player threads send, and only the principal one plays
  raw_stats_counters_t *r = &conn->raw_stats;
  raw_stats_t s;
  raw_stats_clear(&s);

  s.session = r->session_valid ? r->session : NULL;
  s.seq = (int64_t)(++seq);
  s.t_us = (int64_t)(get_absolute_time_in_ns() / 1000);

  // input: the receiver updates these under ab_mutex
  if (!ab_mutex_held)
    pthread_mutex_lock(&conn->ab_mutex);
  s.rx_frames = (int64_t)(r->rx_frames);
  s.rx_bytes = (int64_t)(r->rx_bytes);
  s.missing_packets = (int64_t)(conn->missing_packets - r->missing_packets_base);
  s.late_packets = (int64_t)(conn->late_packets - r->late_packets_base);
  s.too_late_packets = (int64_t)(conn->too_late_packets - r->too_late_packets_base);
  s.resend_requests = (int64_t)(conn->resend_requests - r->resend_requests_base);
  if (!ab_mutex_held)
    pthread_mutex_unlock(&conn->ab_mutex);
  s.buffer_packets = conn->buffer_occupancy;
#ifdef CONFIG_AIRPLAY_2
  if ((conn->airplay_type == ap_2) && (conn->airplay_stream_type == buffered_stream) &&
      (r->ap2_buffer_bytes >= 0))
    s.ap2_buffer_bytes = r->ap2_buffer_bytes;
#endif

  // processing
  s.sync_samples = (int64_t)(r->sync_samples);
  s.sync_error_sum = r->sync_error_sum;
  s.sync_window_sum_us = r->sync_window_sum_ns / 1000;
  s.frames_inserted = (int64_t)(r->frames_inserted);
  s.frames_deleted = (int64_t)(r->frames_deleted);
  s.resyncs = (int64_t)(r->resyncs);
  s.late_frame_drops = (int64_t)(r->late_frame_drops);
  s.silence_frames = (int64_t)(r->silence_frames);
  if (r->sync_error_valid)
    s.sync_error_frames = r->sync_error_frames;

  // output
  s.frames_sent = (int64_t)(r->frames_sent);
  if (r->dac_valid) {
    s.dac_queue_frames = (int64_t)(r->dac_queue_frames);
    if (r->dac_rebaseline == 0) { // after a flush, leave the timeline out of one message
      s.dac_frames = (int64_t)(r->dac_frames);
      s.dac_raw_us = (int64_t)(r->dac_raw_ns / 1000);
      s.dac_corrected_us = (int64_t)(r->dac_corrected_ns / 1000);
    }
  }
  r->dac_rebaseline = 0;
  if (config.output->raw_stats) {
    output_raw_stats_t o = {0};
    config.output->raw_stats(&o);
    s.output_breaks = (int64_t)(o.output_breaks);
  }

  char text[2048];
  int length = raw_stats_format_json(text, sizeof(text), &s);
  if (length > 0)
    send_ssnc_metadata('stat', text, length, 0);
  else
    debug_conn(1, conn, "raw statistics did not fit the buffer.");
}
#endif

// Raw statistics sessions. A session has one source and one output format, so its frame counters
// never mix two rates. Its random identifier is sent in 'stat', 'sesr' and 'seso'. A session
// starts with the player and whenever the format of the audio being played changes.

#ifdef CONFIG_METADATA
static const char *raw_stats_stream_type(rtsp_conn_info *conn) {
#ifdef CONFIG_AIRPLAY_2
  if (conn->airplay_type == ap_2)
    return conn->airplay_stream_type == realtime_stream ? "Realtime" : "Buffered";
#else
  (void)conn;
#endif
  return "Classic";
}
#endif

// Starts a new session: a new identifier, and the counters restart from zero.
void raw_stats_start_session(rtsp_conn_info *conn, int ab_mutex_held) {
  char session[17] = "";
#ifdef CONFIG_METADATA
  raw_stats_new_id(session);
#endif
  if (!ab_mutex_held)
    pthread_mutex_lock(&conn->ab_mutex); // rx_frames and the packet counters are under it
  memset(&conn->raw_stats, 0, sizeof(conn->raw_stats));
  memcpy(conn->raw_stats.session, session, sizeof(session));
  conn->raw_stats.session_valid = session[0] != '\0';
  conn->raw_stats.frames_sent_base = conn->total_frames_sent_to_play;
  conn->raw_stats.missing_packets_base = conn->missing_packets;
  conn->raw_stats.late_packets_base = conn->late_packets;
  conn->raw_stats.too_late_packets_base = conn->too_late_packets;
  conn->raw_stats.resend_requests_base = conn->resend_requests;
  conn->raw_stats.ap2_buffer_bytes = -1;
  conn->raw_stats.clock_status_sent = -1;
  if (!ab_mutex_held)
    pthread_mutex_unlock(&conn->ab_mutex);
  conn->raw_stats_described = 0;
}

// Ends a session: sends a final message with what was counted since the last one.
void raw_stats_end_session(rtsp_conn_info *conn, int ab_mutex_held) {
#ifdef CONFIG_METADATA
  if ((config.stats_interval > 0.0) && (conn->raw_stats.session_valid) &&
      (conn->raw_stats.frames_since_last_message != 0)) {
    send_raw_stats(conn, ab_mutex_held);
    conn->raw_stats.frames_since_last_message = 0;
  }
#else
  (void)conn;
  (void)ab_mutex_held;
#endif
}

// Called when the output is set up for the given encoding. Starts a new session if the format
// changed, then sends 'sesr' and 'seso'.
void raw_stats_output_configured(rtsp_conn_info *conn, ssrc_t ssrc, int ab_mutex_held) {
  if (conn->raw_stats_described) {
    if ((conn->raw_stats_ssrc == ssrc) &&
        (conn->raw_stats_output_configuration == config.current_output_configuration))
      return; // set up again, e.g. after a flush, but nothing has changed
    raw_stats_end_session(conn, ab_mutex_held);
    raw_stats_start_session(conn, ab_mutex_held);
    conn->raw_stats.dac_rebaseline = 1; // the device may still hold the old session's frames
  }
  conn->raw_stats_described = 1;
  conn->raw_stats_ssrc = ssrc;
  conn->raw_stats_output_configuration = config.current_output_configuration;
#ifdef CONFIG_METADATA
  if (conn->raw_stats.session_valid) {
    char description[128];
    int length = snprintf(description, sizeof(description), "%s/%s/%s", conn->raw_stats.session,
                          raw_stats_stream_type(conn), get_ssrc_name(ssrc));
    if ((length > 0) && ((size_t)length < sizeof(description)))
      send_ssnc_metadata('sesr', description, length, 0);
    length = snprintf(description, sizeof(description), "%s/%u/%s/%u", conn->raw_stats.session,
                      RATE_FROM_ENCODED_FORMAT(config.current_output_configuration),
                      sps_format_description_string(
                          FORMAT_FROM_ENCODED_FORMAT(config.current_output_configuration)),
                      CHANNELS_FROM_ENCODED_FORMAT(config.current_output_configuration));
    if ((length > 0) && ((size_t)length < sizeof(description)))
      send_ssnc_metadata('seso', description, length, 0);
  }
#endif
}

// Sends the AirPlay 2 clock status as 'ssnc/clks' when it changes, and empty when playback ends.
void raw_stats_clock_status(rtsp_conn_info *conn, int playback_ending) {
#if defined(CONFIG_METADATA) && defined(CONFIG_AIRPLAY_2)
  if (conn->airplay_type != ap_2)
    return;
  if (playback_ending) {
    if (conn->raw_stats.clock_status_sent != -1)
      send_ssnc_metadata('clks', "", 0, 0);
    conn->raw_stats.clock_status_sent = -1;
  } else if ((int)conn->clock_status != conn->raw_stats.clock_status_sent) {
    const char *name = clock_status_name(conn->clock_status);
    send_ssnc_metadata('clks', name, strlen(name), 0);
    conn->raw_stats.clock_status_sent = (int)conn->clock_status;
  }
#else
  (void)conn;
  (void)playback_ending;
#endif
}

void raw_stats_frames_played(rtsp_conn_info *conn, int64_t frames_played) {
#ifdef CONFIG_METADATA
  if ((config.stats_interval > 0.0) && (frames_played != 0)) {
    conn->raw_stats.frames_since_last_message += frames_played;
    if (conn->raw_stats.frames_since_last_message >=
        config.stats_interval * RATE_FROM_ENCODED_FORMAT(config.current_output_configuration)) {
      send_raw_stats(conn, 0);
      conn->raw_stats.frames_since_last_message = 0;
    }
  }
#else
  (void)conn;
  (void)frames_played;
#endif
}
