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
  assert(strstr(buffer, "{\"v\":1,\"session\":null,\"seq\":null,\"t_us\":null,\"input\":{") ==
         buffer);
  assert(strstr(buffer, "\"input\":{\"rx_frames\":null,\"rx_bytes\":null,") != NULL);
  assert(strstr(buffer, "\"ap2_buffer_bytes\":null}") != NULL);
  assert(strstr(buffer, "\"dac_queue_frames\":null}}") != NULL);
  assert(strstr(buffer, "instance") == NULL && strstr(buffer, "context") == NULL);
  assert(strstr(buffer, "clock_status") == NULL && strstr(buffer, "device_state") == NULL);
  assert(buffer[length - 1] == '}');

  /* Values, strings and the order of the objects. */
  s.session = "a\"b\\c\n";
  s.seq = 42;
  s.t_us = 123456789;
  s.rx_bytes = 1000;
  s.sync_error_sum = -1234;
  s.sync_error_frames = -5;
  s.dac_queue_frames = 5560;
  length = raw_stats_format_json(buffer, sizeof(buffer), &s);
  assert(length > 0);
  assert(strstr(buffer, "{\"v\":1,\"session\":\"a\\\"b\\\\c\\u000a\",\"seq\":42,"
                        "\"t_us\":123456789,\"input\":{") == buffer);
  assert(strstr(buffer, "\"rx_bytes\":1000,") != NULL);
  assert(strstr(buffer, "\"sync_error_sum\":-1234,") != NULL);
  assert(strstr(buffer, "\"sync_error_frames\":-5}") != NULL);
  assert(strstr(buffer, "\"dac_queue_frames\":5560}}") != NULL);
  const char *input = strstr(buffer, "\"input\":");
  const char *processing = strstr(buffer, "\"processing\":");
  const char *output = strstr(buffer, "\"output\":");
  assert(input < processing && processing < output);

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

  /* Session identifiers are 16 hex digits, and different each time. */
  char id1[17], id2[17];
  raw_stats_new_id(id1);
  raw_stats_new_id(id2);
  assert(strlen(id1) == 16 && strspn(id1, "0123456789abcdef") == 16);
  assert(strlen(id2) == 16 && strcmp(id1, id2) != 0);

  puts("Raw statistics formatting passed.");
  return 0;
}
