#pragma once

// Raw playback statistics for MQTT, kept by the player. Sessions, the 'ssnc/stat' snapshots and
// the 'ssnc/clks' clock status. Data model: MQTT-RECEIVER.md.

#include "player.h"

// Starts a new session: a new identifier, and the counters restart from zero.
void raw_stats_start_session(rtsp_conn_info *conn, int ab_mutex_held);

// Ends a session: sends a final snapshot with what was counted since the last one.
void raw_stats_end_session(rtsp_conn_info *conn, int ab_mutex_held);

// Call when the output is set up for an encoding. Starts a new session if the source or output
// format changed, then sends 'sesr' and 'seso'.
void raw_stats_output_configured(rtsp_conn_info *conn, ssrc_t ssrc, int ab_mutex_held);

// Sends 'clks' when the AirPlay 2 clock status changes, and empty when playback ends.
void raw_stats_clock_status(rtsp_conn_info *conn, int playback_ending);

// Call after frames are played; sends a snapshot every stats_interval seconds of output.
void raw_stats_frames_played(rtsp_conn_info *conn, int64_t frames_played);
