/* probe.c —— RSS 时序采样
 *
 * 核心思想：绝对时序，避免误差累积。
 *
 *   错误写法：每次都 sleep(period)
 *     → 每次多睡的那 0.6 ms 会一直累加，采 200 次就偏了 120 ms
 *
 *   正确写法：先算出"下一次该采的时刻" next，然后只睡 (next - now)
 *     → 单次误差不累积，长期均值贴住目标
 */
#define _POSIX_C_SOURCE 200809L

#include "probe.h"
#include "sysadapter.h"
#include "util.h"

#include <stdio.h>
#include <math.h>

int probe_sample(double target_ms, long count, void *out, probe_stats *stats)
{
    FILE *fp = (FILE *)out;
    long long period_us = (long long)(target_ms * 1000.0 + 0.5);
    long long next_us = 0;
    long i = 0;

    /* 用于统计实际间隔 */
    double sum = 0.0;
    double sum_sq = 0.0;
    double mn = 0.0;
    double mx = 0.0;
    long n_intervals = 0;

    long long prev_us = 0;
    long long t0_us = 0;      /* 时间原点：整个采样过程的起点 */

    if (count <= 0 || period_us <= 0)
    {
        LOGW("probe_sample: 参数不合法（count=%ld, period=%.3f ms）", count, target_ms);
        return -1;
    }

    if (fp != NULL)
    {
        (void)fprintf(fp, "t_ms,rss_mib\n");
    }

    /* 骨架阶段：下面这些变量在 TODO 填完前不会被用到，
       这里先显式"消费"掉，避免 -Wunused 报警干扰你判断哪里还没写。 */
    (void)sum; (void)sum_sq; (void)mn; (void)mx; (void)n_intervals; (void)prev_us; (void)next_us;

    t0_us = sa_now_us();
    next_us = t0_us;

    for (i = 0; i < count; i++)
    {
        long long now_us = 0;
        double rss = 0.0;
        for (;;) {
            long long diff = next_us - sa_now_us();
            if (diff <= 0) break;                       /* 已经到点或过点，直接采 */
            long long ms = diff / 1000 + (diff % 1000 ? 1 : 0);  /* 微秒→毫秒，向上取整 */
            sa_sleep_ms((long)ms);
        }
        now_us = sa_now_us(); 
        rss = sa_rss_mib(0);
        if (rss < 0)
        {
            LOGW("probe_sample: 读取 RSS 失败(i=%ld)", i);
            return -1;
        }
        if (fp != NULL) {
            (void)fprintf(fp, "%.1f,%.1f\n", (double)(now_us - t0_us) / 1000.0, rss);
        }
        if (i > 0) {                                    /* 第 2 个点起才有间隔 */
            double dt_ms = (double)(now_us - prev_us) / 1000.0;

            if (n_intervals == 0) {                     /* 第一个间隔：直接赋值 */
                mn = dt_ms;
                mx = dt_ms;
            } else {
            if (dt_ms < mn) mn = dt_ms;
            if (dt_ms > mx) mx = dt_ms;
            }

            sum    += dt_ms;
            sum_sq += dt_ms * dt_ms;
            n_intervals++;
        }
        prev_us = now_us;            /* 真实轴：记下这次采样的时刻 */
        next_us += period_us;        /* 理想轴：推进一个周期，不是 now + period */
        
    }

    if (stats != NULL)
    {
        stats->count = count;
        stats->target_ms = target_ms;
        if (n_intervals > 0) {
            double mean = sum / (double)n_intervals;
            double var  = sum_sq / (double)n_intervals - mean * mean;
            if (var < 0.0) var = 0.0;                   /* 浮点误差可能让方差微负 */
            stats->mean_ms   = mean;
            stats->stddev_ms = sqrt(var);
        } else {
            stats->mean_ms   = 0.0;
            stats->stddev_ms = 0.0;
            }
        stats->min_ms = mn;
        stats->max_ms = mx;
    }

    return 0;
}
