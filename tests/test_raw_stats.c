/* Keep checks active with release build flags. */
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../metadata/raw_stats.h"

int main(void) {
  char buffer[2048];
  raw_stats_t s;

  /* Everything unavailable: every field is present, as null. */
  raw_stats_clear(&s);
  int length = raw_stats_format_json(buffer, sizeof(buffer), &s);
  assert(length > 0 && (size_t)length == strlen(buffer));
  assert(strstr(buffer, "{\"v\":1,\"instance\":\"\",\"connection\":null,") == buffer);
  assert(strstr(buffer, "\"input\":{\"rx_frames\":null,") != NULL);
  assert(strstr(buffer, "\"clock_status\":null}") != NULL);
  assert(strstr(buffer, "\"device_state\":null}}") != NULL);
  assert(buffer[length - 1] == '}');

  /* Values, strings and the order of the objects. */
  strcpy(s.instance, "0123456789abcdef");
  s.connection = 3;
  s.session = 7;
  s.seq = 42;
  s.t_us = 123456789;
  s.sample_rate = 44100;
  s.stream_type = "Classic";
  s.output_format = "a\"b\\c\n";
  s.sync_error_sum = -1234;
  s.sync_error_frames = -5;
  s.device_state = "playing";
  length = raw_stats_format_json(buffer, sizeof(buffer), &s);
  assert(length > 0);
  assert(strstr(buffer, "\"instance\":\"0123456789abcdef\",\"connection\":3,\"session\":7,"
                        "\"seq\":42,\"t_us\":123456789,\"context\":{\"sample_rate\":44100,") ==
         buffer + strlen("{\"v\":1,"));
  assert(strstr(buffer, "\"output_format\":\"a\\\"b\\\\c\\u000a\"") != NULL);
  assert(strstr(buffer, "\"sync_error_sum\":-1234,") != NULL);
  assert(strstr(buffer, "\"sync_error_frames\":-5}") != NULL);
  assert(strstr(buffer, "\"device_state\":\"playing\"}}") != NULL);
  const char *context = strstr(buffer, "\"context\":");
  const char *input = strstr(buffer, "\"input\":");
  const char *processing = strstr(buffer, "\"processing\":");
  const char *output = strstr(buffer, "\"output\":");
  assert(context < input && input < processing && processing < output);

  /* Integers stay within what a JSON number (an IEEE double) holds exactly. */
  assert(raw_stats_counter(0) == 0);
  assert(raw_stats_counter((uint64_t)RAW_STATS_MAX_INTEGER) == RAW_STATS_MAX_INTEGER);
  assert(raw_stats_counter((uint64_t)RAW_STATS_MAX_INTEGER + 1) == 0); /* a wrap, i.e. a reset */
  assert(raw_stats_counter(UINT64_MAX) == RAW_STATS_MAX_INTEGER);
  assert(raw_stats_signed(-7) == -7);
  assert(raw_stats_signed(INT64_MAX) <= RAW_STATS_MAX_INTEGER);
  assert(raw_stats_signed(INT64_MIN + 1) >= -RAW_STATS_MAX_INTEGER);
  assert(raw_stats_signed(RAW_STATS_NULL) == RAW_STATS_NULL);

  /* Truncation is reported, never sent. */
  assert(raw_stats_format_json(buffer, (size_t)length, &s) == -1);
  assert(raw_stats_format_json(buffer, 1, &s) == -1);

  /* The instance is 16 hex digits, and the same each time. */
  const char *instance = raw_stats_instance();
  assert(strlen(instance) == 16 && strspn(instance, "0123456789abcdef") == 16);
  assert(raw_stats_instance() == instance);

  puts("Raw statistics formatting passed.");
  return 0;
}
