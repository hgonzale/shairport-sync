/* Keep checks active with release build flags. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../metadata/sync_stats.h"

int main(void) {
  char buffer[256];
  double values[SYNC_STAT_COUNT] = {-0.126, 12.34, 56.78, 0.5, 6500, -1, 250, 98304,
                                    44099.987, 44100.0};
  const char *expected = "-0.13/12.3/56.8/0.50/6500/-1/250/98304/44099.99/44100.00";
  int length = sync_stats_format(buffer, sizeof(buffer), values);
  assert(length == (int)strlen(expected) && strcmp(buffer, expected) == 0);

  /* Fields that don't apply keep their place. */
  for (int i = 0; i < SYNC_STAT_COUNT; i++)
    values[i] = NAN;
  assert(sync_stats_format(buffer, sizeof(buffer), values) > 0);
  assert(strcmp(buffer, "na/na/na/na/na/na/na/na/na/na") == 0);
  values[SYNC_STAT_MIN_BUFFER_SIZE] = 0;
  values[SYNC_STAT_OUTPUT_FPS_RAW] = INFINITY;
  assert(sync_stats_format(buffer, sizeof(buffer), values) > 0);
  assert(strcmp(buffer, "na/na/na/na/na/na/na/0/na/na") == 0);

  /* Truncation is reported, not sent. */
  assert(sync_stats_format(buffer, 28, values) == -1);
  assert(sync_stats_format(buffer, 1, values) == -1);
  puts("Sync statistics formatting passed.");
}
