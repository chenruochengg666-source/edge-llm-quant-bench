/* hist.c —— 延迟直方图实现 */
#include "hist.h"

#include <string.h>

static int bucket_of(long long us)
{
    int k = 1;
    long long v = us;

    if (us <= 0)
    {
        return 0;
    }
    while (v > 1 && k < HIST_BUCKETS)
    {
        v >>= 1;
        k++;
    }
    return k - 1;
}

void hist_init(hist_t *h)
{
    if (h == NULL)
    {
        return;
    }
    (void)memset(h, 0, sizeof(*h));
    h->min_us = 0;
    h->max_us = 0;
}

void hist_add(hist_t *h, long long us)
{
    int b = 0;

    if (h == NULL)
    {
        return;
    }
    b = bucket_of(us);
    h->counts[b]++;
    h->total++;
    h->sum_us += us;
    if (h->total == 1 || us < h->min_us) { h->min_us = us; }
    if (h->total == 1 || us > h->max_us) { h->max_us = us; }
}

long long hist_percentile(const hist_t *h, double p)
{
    long want = 0;
    long acc = 0;
    int b = 0;

    if (h == NULL || h->total <= 0)
    {
        return -1;
    }
    if (p <= 0.0) { p = 0.0; }
    if (p >= 1.0) { p = 1.0; }

    want = (long)(p * (double)h->total);
    if (want < 1) { want = 1; }
    if (want > h->total) { want = h->total; }

    for (b = 0; b < HIST_BUCKETS; b++)
    {
        acc += h->counts[b];
        if (acc >= want)
        {
            /* 桶上界：桶 0 只含 0；桶 k 覆盖 [2^(k-1), 2^k) */
            if (b == 0) { return 0; }
            return (long long)1 << b;
        }
    }
    return h->max_us;
}

double hist_mean(const hist_t *h)
{
    if (h == NULL || h->total <= 0)
    {
        return -1.0;
    }
    return (double)h->sum_us / (double)h->total;
}
