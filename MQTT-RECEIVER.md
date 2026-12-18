# MQTT Status and Statistics: Data Model and Receiver Specification

This document is for anyone writing a program -- a "receiver" -- that watches a Shairport Sync player over MQTT: whether it is running, whether it is playing, and how well. It defines what Shairport Sync publishes, what each value means and how far it can be trusted, and how a receiver turns the values into status and statistics.

Shairport Sync publishes facts only: states it is sure of, counters and instantaneous values. It never publishes a rate or an average. The receiver computes those, over whatever window it chooses, from the differences between messages.

What Shairport Sync publishes falls into two kinds:

* **Periodic data**: `<topic>/stats`, one JSON snapshot of counters and gauges every `stats_interval` seconds of audio output.
* **Descriptions and states**: plain-text topics that change only now and then -- the status, the process, the format of each session, the clock and the output device. Each is published when it changes and again on every connection to the broker.

The two are joined by the **session** identifier (section 4.2).

Setting up MQTT itself is described in [MQTT.md](MQTT.md).

## 1. Configuration

A receiver needs these settings on the Shairport Sync side:

```
metadata =
{
	enabled = "yes";
	stats_interval = 1.0; // seconds between statistics messages; 0.0 (the default) turns them off
};

mqtt =
{
	enabled = "yes";
	hostname = "...";
	topic = "shairport";     // <topic> below
	publish_parsed = "yes";  // needed for every topic below except status and instance
	publish_status = "yes";  // needed for <topic>/status and <topic>/instance
	publish_retain = "yes";  // recommended: see section 6
//	keepalive = 60;          // seconds; sets how quickly a silent failure is noticed (section 3.3)
};
```

`stats_interval` can be from 0.5 to 60.0 seconds. It doesn't affect the statistics written to the log, which keep their own fixed window. The receiver needs to know the value, for section 5.2: it is part of the receiver's own configuration.

## 2. Topics

| Topic | Payload | Retained | QoS | Published |
|---|---|---|---|---|
| `<topic>/status` | `online`, `offline` or `lost` | always | 1 | see section 3 |
| `<topic>/instance` | JSON, section 4.1 | always | 1 | on every connection to the broker |
| `<topic>/active` | `1` or `0` | if `publish_retain` | 0 | on every change, and on every connection to the broker |
| `<topic>/playing` | `1` or `0` | if `publish_retain` | 0 | on every change, and on every connection to the broker |
| `<topic>/session_source` | text, section 4.2 | if `publish_retain` | 0 | when a session starts, and on every connection to the broker |
| `<topic>/session_output` | text, section 4.2 | if `publish_retain` | 0 | when a session starts, and on every connection to the broker |
| `<topic>/clock_status` | text, section 4.3 | if `publish_retain` | 0 | on every change, and on every connection to the broker |
| `<topic>/device_state` | text, section 4.3 | if `publish_retain` | 0 | on every change, and on every connection to the broker |
| `<topic>/stats` | JSON, section 4.4 | if `publish_retain` | 0 | every `stats_interval` seconds of audio output, and at the end of each session |

`active` is the AirPlay session state (see [MQTT.md](MQTT.md#overall-active-states)); `playing` is whether audio is being played.

All the topics after `playing` are sent through the metadata system first, with these `ssnc` codes, so they are also available on the metadata pipe and the other metadata outputs, and, with `publish_raw`, at `<topic>/ssnc/<code>`:

| Topic | Code |
|---|---|
| `session_source` | `sesr` |
| `session_output` | `seso` |
| `clock_status` | `clks` |
| `device_state` | `dvst` |
| `stats` | `stat` |

## 3. Status

### 3.1 Values

| Value | Published by | Meaning |
|---|---|---|
| `online` | Shairport Sync, each time it connects to the broker | It is running and connected. |
| `offline` | Shairport Sync, only when asked to stop by `SIGTERM` or `SIGINT` (e.g. `systemctl stop`) | It stopped as requested. |
| `lost` | the broker, as the MQTT "last will" | The connection ended without a goodbye: a crash, a fatal error, a kill, a power failure or a network failure. |

### 3.2 Why the values can be trusted

A failing program can't be relied on to report its own failure, so Shairport Sync never tries to. It publishes only what a healthy, connected process knows to be true: that it is connected (`online`), and that it has been asked to stop (`offline`, followed by a clean disconnect). Every other way of ending -- including a fatal error that Shairport Sync detects itself -- deliberately ends without a goodbye, so the broker publishes `lost`. The broker needs nothing from Shairport Sync to do that.

The failure modes all err in the same direction. If the goodbye is interrupted -- the stop hangs, or the connection drops between the `offline` message and the disconnect -- the result is `lost`: a false alarm, never a missed failure. If the program is killed while stopping, after `offline` was sent, `offline` stays: the stop was intended anyway.

### 3.3 Timing

* A crash, a fatal error or a kill: the operating system closes the connection and the broker publishes `lost` at once.
* A power failure or a network failure: nothing closes the connection, so the broker notices only when the keepalive expires: at most 1.5 × `mqtt.keepalive` after the last message it received from Shairport Sync, so within 90 seconds with the default of 60. (In a test with a keepalive of 5 seconds, a cut connection was declared `lost` after about 3.5 seconds.) Lower the keepalive (minimum 5) to notice sooner, at the cost of a little more traffic.
* After a network failure, Shairport Sync reconnects by itself and publishes `online` again, with the same instance (section 5.3).

### 3.4 Limits

* A process that is running but stuck is not detected while it is idle: its MQTT connection is kept alive by a separate thread. While playing, a stuck player is detected from the missing statistics (section 5.2).
* `status` says whether Shairport Sync is connected to the broker, nothing about the audio. Use `playing`, `device_state` and the statistics for that.
* If `publish_status` is turned off, the last retained `status` and `instance` stay on the broker until deleted, e.g. `mosquitto_pub -t shairport/status -r -n`.

## 4. Data model

### 4.1 `<topic>/instance`

```json
{"v":1,"instance":"9f1c2a7be04d5531","pid":1234,"start_time":1766059200,"version":"5.8.3-dev-...","backend":"alsa"}
```

| Field | Type | Meaning |
|---|---|---|
| `v` | uint | Data model version, `1`. |
| `instance` | string | 16 hexadecimal digits, random, new for each process. This is the identity of the process: a different value means Shairport Sync has restarted. |
| `pid` | uint | Process ID. Informational: it can repeat. |
| `start_time` | uint | When the process started, in seconds since 1970, by the player's clock. Informational: the clock may be wrong, e.g. on a Raspberry Pi without a real-time clock before NTP synchronisation. |
| `version` | string | The Shairport Sync version string. |
| `backend` | string | The output backend, e.g. `alsa`. |

### 4.2 Sessions: `<topic>/session_source` and `<topic>/session_output`

A **session** is a stretch of playback with one source format and one output format. It has an identifier of 16 hexadecimal digits, random, so it is never repeated, not even by another process. Every `stats` message carries the identifier of its session, and so do these two descriptions, so a receiver can always tell which format a statistics message was measured in, whatever order the messages arrive in.

A new session starts:

* when playback starts, and
* whenever the format of the audio being played changes. This happens in AirPlay 2 buffered streams, which can switch between encodings, e.g. from ALAC at 44,100 frames per second to AAC at 48,000. The session changes when the new audio reaches the output, not when it arrives: the buffered audio of the old format is played out in the old session.

Both descriptions are sent when the output is set up for the session, before its first `stats` message.

`session_source`: `<session>/<stream type>/<codec>/<rate>/<format>/<channels>`, e.g.

```
9f1c2a7be04d5531/Classic/ALAC/44100/S16_LE/2
3b8e01d4c2a97f60/Buffered/AAC/48000/F24/5.1
```

| Field | Meaning |
|---|---|
| session | The session identifier. |
| stream type | `Classic` (AirPlay 1), `Realtime` or `Buffered` (AirPlay 2). |
| codec | `ALAC` or `AAC`. |
| rate | The source's frames per second: the nominal rate to compare received frames per second with. |
| format | The source's sample format, e.g. `S16_LE`, `S24_LE`, `F24`. |
| channels | `2`, `5.1` or `7.1`. |

`session_output`: `<session>/<rate>/<format>/<channels>`, e.g.

```
9f1c2a7be04d5531/44100/S32_LE/2
```

| Field | Meaning |
|---|---|
| session | The session identifier. |
| rate | The output's frames per second. This converts the frame counts in `stats` to time. |
| format | The output sample format, e.g. `S16_LE`, `S24_3LE`, `S32_LE`. |
| channels | The number of output channels. |

Split each payload at `/`. Each topic holds the latest session's description only; a receiver keeps the ones it has seen (section 5.1).

### 4.3 States: `<topic>/clock_status` and `<topic>/device_state`

`clock_status`: the AirPlay 2 timing clock (NQPTP), while an AirPlay 2 session is playing: `ok`, `not_ready`, `not_valid`, `no_anchor_info`, `no_master`, `not_synchronised`, `service_unavailable` (NQPTP not running), `access_error`, `data_unavailable`, `version_mismatch` (NQPTP needs updating), `unknown`. Audio can be played only when it is `ok`. The payload is empty -- a retained value is deleted -- when the AirPlay 2 session stops, and before any AirPlay 2 session in this process. It is never set for Classic AirPlay.

`device_state`: the output device: `playing`, `connected` (open, idle), `disconnected` (closed, e.g. when not needed), `busy` (another program has it, so it can't be opened). Published from when Shairport Sync starts. Only the `alsa` backend reports it; with any other backend, the topic isn't published.

### 4.4 `<topic>/stats`

A snapshot of the player, taken every `stats_interval` seconds of audio output, and once more at the end of each session with what was counted since the last snapshot, so nothing is lost. Output includes the silence Shairport Sync inserts itself, so messages normally continue through short gaps in the source; but nothing is sent while the player isn't outputting audio, e.g. between play sessions.

```json
{"v":1,"session":"9f1c2a7be04d5531","seq":1530,"t_us":81234567890,
 "input":{"rx_frames":3087000,"rx_bytes":12348000,"missing_packets":2,"late_packets":0,"too_late_packets":0,"resend_requests":3,"buffer_packets":220,"ap2_buffer_bytes":null},
 "processing":{"sync_samples":8771,"sync_error_sum":-2311,"sync_window_sum_us":3508400,"frames_inserted":12,"frames_deleted":31,"resyncs":0,"late_frame_drops":0,"silence_frames":3520,"sync_error_frames":-1},
 "output":{"frames_sent":3090520,"dac_frames":3084960,"dac_raw_us":81234560012,"dac_corrected_us":81234571034,"output_breaks":0,"dac_queue_frames":5560}}
```

The members are grouped by where in the audio path they are measured: `input` (from the network into the buffer), `processing` (what Shairport Sync does: synchronisation and correction), `output` (what the output backend, e.g. ALSA, gets).

#### Types

Every field has exactly one of these types. Any field can be `null` -- "not available" -- unless its row says "never null". Fields are never omitted.

| Type | JSON | Range |
|---|---|---|
| uint | integer, no decimal point or exponent | 0 to 2^53 − 1 |
| int | integer, no decimal point or exponent | −(2^53 − 1) to 2^53 − 1 |
| string | string | |

The range is what an IEEE double -- the JSON number of JavaScript and many other parsers -- holds exactly, so no value loses precision in any receiver. A machine-readable [JSON Schema](documents/mqtt-stats.schema.json) is provided.

#### Kinds

* **counter** -- cumulative, starting from 0 at the start of the session (or of the process, where noted). It never decreases. In the impossible case of a counter reaching 2^53, it wraps to 0, which a receiver treats as a reset (section 5.1).
* **gauge** -- the value at the moment of the snapshot.
* **constant** -- fixed for the session.

#### Envelope

| Field | Type | Kind | Meaning |
|---|---|---|---|
| `v` | uint | constant | Data model version, `1`. Never null. A receiver must reject a version it doesn't know. |
| `session` | string | constant | The session identifier, 16 hexadecimal digits (section 4.2). Session counters restart from 0 when it changes. Never null. |
| `seq` | uint | counter (process) | Increases by 1 with each message from this process. A gap means messages were lost. Never null. |
| `t_us` | uint | gauge | When the snapshot was taken: the player's monotonic clock (`CLOCK_MONOTONIC_RAW`), in microseconds. Only differences are meaningful. Never null. |

#### `input` -- from the network into the buffer

| Field | Type | Kind | Meaning |
|---|---|---|---|
| `rx_frames` | uint | counter | Frames received and decoded, in source frames. |
| `rx_bytes` | uint | counter | Audio bytes received, as sent: compressed and encrypted. For Classic and Realtime streams, every audio packet that arrives counts, including packets that arrive too late and packets sent again. For Buffered streams, the audio arrives over TCP into a buffer, and it counts as it is taken from the buffer, whether it is played or skipped. |
| `missing_packets` | uint | counter | Packets that weren't there when needed, so a packet's worth of silence was played instead. Each one is an audible dropout. A packet that is lost but recovered in time by a resend is not counted. |
| `late_packets` | uint | counter | Packets that arrived out of order but in time to be used. Harmless. |
| `too_late_packets` | uint | counter | Packets that arrived after their slot and were discarded. Each is also counted in `missing_packets` unless a resend arrived first. |
| `resend_requests` | uint | counter | Packets asked to be sent again. |
| `buffer_packets` | int | gauge | Packets in the buffer, waiting to be played. |
| `ap2_buffer_bytes` | uint | gauge | Bytes in the AirPlay 2 buffered-audio buffer. `null` except for `Buffered` streams. |

For `Buffered` streams, the audio comes over TCP, so `late_packets`, `too_late_packets` and `resend_requests` stay near 0; the input health signal is `ap2_buffer_bytes`.

The input counters are counted as audio arrives, the session as audio is played. When a Buffered stream changes format, the input counters of the old session include some audio of the new format, received before the old format finished playing.

#### `processing` -- synchronisation and correction

| Field | Type | Kind | Meaning |
|---|---|---|---|
| `sync_samples` | uint | counter | Synchronisation measurements, one per block of audio played. The denominator for the averages. |
| `sync_error_sum` | int | counter (signed sum) | Sum of the measured sync errors, in output frames: when each frame will be played less when it should be. Positive means late. Not monotonic, so it isn't used to detect resets. |
| `sync_window_sum_us` | int | counter | Sum of the sync windows (the spread of recent sync errors), in microseconds. |
| `frames_inserted` | uint | counter | Frames added to stay in sync, when playback is early. |
| `frames_deleted` | uint | counter | Frames removed to stay in sync, when playback is late. |
| `resyncs` | uint | counter | Times the sync error was too large to correct gradually, with playback ahead (early), so a resync was requested. Audible. |
| `late_frame_drops` | uint | counter | Blocks of audio dropped, not played, because the sync error was too large to correct gradually with playback behind (late). Audible. |
| `silence_frames` | uint | counter | Frames of silence inserted into the stream by Shairport Sync, for missing packets and for gaps in the source's timestamps. Included in `frames_sent`. |
| `sync_error_frames` | int | gauge | The latest sync error, in output frames. |

#### `output` -- what the backend gets

| Field | Type | Kind | Meaning |
|---|---|---|---|
| `frames_sent` | uint | counter | Frames of the stream sent to the backend, including the silence in `silence_frames`. This is the denominator of the log's PPM figures. |
| `dac_frames` | uint | counter | Frames played by the output device: all the frames written to it this session -- the stream, plus any silence used to fill the device before playback or when it runs dry -- less `dac_queue_frames`, at the moment `dac_raw_us` and `dac_corrected_us`. `null` if the backend can't report its delay, in the first message after a flush, and in the first message of a session that started because the format changed (section 5.1). |
| `dac_raw_us` | uint | gauge | When `dac_frames` was measured, on the same clock as `t_us`. |
| `dac_corrected_us` | uint | gauge | The same moment, on the NTP-disciplined clock (`CLOCK_MONOTONIC`). |
| `output_breaks` | uint | counter (process) | Underruns and write errors in the output device since Shairport Sync started. Opening and flushing the device don't count. Audible. `null` if the backend doesn't report it (only `alsa` does). |
| `dac_queue_frames` | uint | gauge | Frames in the output device's buffer, not yet played. Near 0 means close to an underrun. `null` if the backend can't report its delay. |

## 5. Receiver rules

### 5.1 Deriving statistics

**Formats.** Keep the `session_source` and `session_output` descriptions by session identifier, e.g. the last few sessions. To use a `stats` message, look up its session's descriptions. A `stats` message can arrive before its session's descriptions -- e.g. when the receiver connects in the middle of a session and gets the retained `stats` first -- so hold it, or skip it, until they arrive. Below, `output_rate` is the rate in `session_output` and `source_rate` is the rate in `session_source`.

**Comparable messages.** Take two messages, A (older) and B (newer). They are **comparable** if all of these hold:

1. the same `session`;
2. B's `seq` is greater than A's;
3. no counter in B is smaller than in A (`sync_error_sum`, being signed, is exempt).

If they aren't comparable, start again: B becomes the new baseline. Never compute across a reset. A gap in `seq` is harmless: the difference just covers a longer window. Since a session has one format, a window never mixes two rates.

Write Δx for B.x − A.x. Over the window from A to B, the figures in the statistics log are:

| Figure | Formula |
|---|---|
| Average sync error (ms) | Δ`sync_error_sum` ÷ Δ`sync_samples` ÷ `output_rate` × 1000 |
| Net sync PPM | (Δ`frames_inserted` − Δ`frames_deleted`) ÷ Δ`frames_sent` × 1,000,000 |
| All sync PPM | (Δ`frames_inserted` + Δ`frames_deleted`) ÷ Δ`frames_sent` × 1,000,000 |
| Average sync window (ms) | Δ`sync_window_sum_us` ÷ Δ`sync_samples` ÷ 1000 |
| Received FPS | Δ`rx_frames` ÷ Δ`t_us` × 1,000,000; compare with `source_rate` |
| Output FPS (raw) | Δ`dac_frames` ÷ Δ`dac_raw_us` × 1,000,000; compare with `output_rate` |
| Output FPS (corrected) | Δ`dac_frames` ÷ Δ`dac_corrected_us` × 1,000,000 |
| Missing, late, too late, resend requests | Δ of each counter |
| Minimum DAC queue, minimum and maximum buffers | the minimum or maximum of the gauges `dac_queue_frames` and `buffer_packets` over the messages in the window |

Skip a figure if its denominator is 0 or any input is `null`. Three more rules:

* **Output FPS**: use only if `dac_frames` is non-null in both A and B, and Δ`output_breaks` is 0. A flush or an output break makes a jump in the output timeline; the `null` in the first message after a flush marks it, and B becomes the new baseline for the output figures.
* **Minimums and maximums** come from snapshots, so a dip shorter than the interval can be missed. A shorter `stats_interval` catches more.
* **Received FPS** uses arrival times, so it has some jitter over short windows; it settles over longer ones. It is meaningful only for `Classic` and `Realtime` streams: `Buffered` audio arrives over TCP in bursts, ahead of time.

Figures that aren't in the log:

| Figure | Formula |
|---|---|
| Input bitrate (bits per second) | Δ`rx_bytes` × 8 ÷ Δ`t_us` × 1,000,000 |
| Silence fraction | Δ`silence_frames` ÷ Δ`frames_sent` |
| Audible faults in the window | Δ`missing_packets`, Δ`resyncs`, Δ`late_frame_drops`, Δ`output_breaks` |

Because every figure comes from differences, precision depends on the receiver's window, not on `stats_interval`: one inserted frame in a 10-second window at 44,100 frames per second is about 2.3 PPM, however many messages the window holds.

The last message of a session usually covers less than `stats_interval`. That needs no special handling: the formulas use differences, whatever the window.

### 5.2 Decoding the state

Keep, for each player: whether the receiver itself is connected to the broker, the latest `status`, `instance`, `active`, `playing`, `clock_status` and `device_state`, and the time the latest `stats` message **arrived**, by the receiver's own clock. Never use the player's clock to judge age: `t_us` is only for differences between messages.

| State | Condition, in order |
|---|---|
| UNKNOWN | The receiver isn't connected to the broker, or has never received a `status`. Show "can't see the player", not "player down". |
| DOWN | `status` is `lost`. |
| STOPPED | `status` is `offline`. |
| STALLED | `status` is `online`, `playing` is `1`, and no `stats` message has arrived for 3 × `stats_interval` (only if statistics are enabled). The player says it is playing but isn't producing audio. |
| PLAYING | `status` is `online` and `playing` is `1`. |
| IDLE | `status` is `online`. |

When `status` isn't `online`, ignore the other topics: retained values from before a failure can still be on the broker. After a restart, Shairport Sync republishes `active` and `playing` as `0`, `device_state`, and an empty `clock_status` on connecting.

Audio is **audible and clean** in a window if the state is PLAYING, `clock_status` is `ok` (AirPlay 2 only), `device_state` is `playing` (if published), the volume isn't muted (see `volume` in [MQTT.md](MQTT.md)), and the audible-fault differences in section 5.1 are 0.

### 5.3 Restarts and crashes

* A new `instance` means a new process. If the last `status` the receiver saw before it was `offline`, the process was stopped and started again. Otherwise -- `lost`, or a new instance with no status change seen in between -- the previous process ended without a goodbye: count it as a crash.
* The same `instance` going `lost` and then `online` is a lost connection (network or broker), not a restart.
* A service manager can restart a crashed process in a few seconds, which overwrites the retained `lost`. A receiver that is only connected some of the time would miss it, but it still sees the new `instance`, so it can still count the crash.
* Session identifiers are random, so a session of a new process can't be mistaken for one of the old process.

### 5.4 Subscribing

* Subscribe to `<topic>/#`, or to each topic in section 2.
* Use QoS 1 and a persistent session (clean session off, a fixed client ID), so that the broker keeps `status` and `instance` messages for the receiver while it is disconnected, and it sees every transition.
* Enable persistence on the broker (`persistence true` in Mosquitto), so retained messages survive a broker restart.

## 6. Retained messages

`status` and `instance` are always retained, so a receiver that connects later learns the state at once. The other topics follow `publish_retain`:

* With `publish_retain = "yes"` (recommended), a receiver that connects later gets them at once -- including the latest session's descriptions, which it needs to use the retained `stats`. The rules in section 5.2 keep stale values from being taken as current.
* With `publish_retain = "no"`, a receiver that connects later doesn't know the states and descriptions until they next change or Shairport Sync reconnects to the broker; it can't use `stats` until the next session starts.

The descriptions and states are sent with QoS 0, as are the `stats` messages. A lost `stats` message costs nothing but a longer window (section 5.1). A lost description is restored when Shairport Sync next reconnects; until then, the receiver can't use that session's `stats`.
