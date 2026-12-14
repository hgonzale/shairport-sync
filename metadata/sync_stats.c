/*
 * Sync statistics payload formatting.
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

#include "sync_stats.h"
#include <math.h>
#include <stdio.h>

int sync_stats_format(char *buffer, size_t size, const double values[SYNC_STAT_COUNT]) {
  // decimal places, matching the statistics printed in the log
  static const int decimals[SYNC_STAT_COUNT] = {2, 1, 1, 2, 0, 0, 0, 0, 2, 2};
  size_t used = 0;
  for (int i = 0; i < SYNC_STAT_COUNT; i++) {
    const char *separator = i == 0 ? "" : "/";
    int length;
    if (isfinite(values[i]))
      length = snprintf(buffer + used, size - used, "%s%.*f", separator, decimals[i], values[i]);
    else
      length = snprintf(buffer + used, size - used, "%sna", separator);
    if (length < 0 || (size_t)length >= size - used)
      return -1;
    used += (size_t)length;
  }
  return (int)used;
}
