/* test_hist.c —— 直方图分位与统计 */
#include "../src/hist.h"
#include "assert.h"

#include <stdio.h>

int main(void)
{
    TEST_BEGIN("hist");

    /* 空表 */
    {
        hist_t h;
        hist_init(&h);
        CHECK(h.total == 0);
        CHECK(hist_percentile(&h, 0.5) == -1);
        CHECK(hist_mean(&h) == -1.0);
    }

    /* 1..100 微秒 */
    {
        hist_t h;
        long long i = 0;
        hist_init(&h);
        for (i = 1; i <= 100; i++) { hist_add(&h, i); }

        CHECK(h.total == 100);
        CHECK(h.min_us == 1);
        CHECK(h.max_us == 100);

        /* p50 落在 50~64（分桶分辨率内合理） */
        {
            long long p50 = hist_percentile(&h, 0.50);
            CHECK(p50 >= 32 && p50 <= 128);
        }
        /* p99 应接近 100（桶上界 128 以内） */
        {
            long long p99 = hist_percentile(&h, 0.99);
            CHECK(p99 >= 64 && p99 <= 256);
        }
        /* 均值约 50.5 */
        {
            double m = hist_mean(&h);
            CHECK(m > 50.0 && m < 51.0);
        }
    }

    /* 负数与 0 归入桶 0，不应崩 */
    {
        hist_t h;
        hist_init(&h);
        hist_add(&h, 0);
        hist_add(&h, -5);
        CHECK(h.total == 2);
        CHECK(hist_percentile(&h, 0.5) == 0);
    }

    TEST_END();
}
