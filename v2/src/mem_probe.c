/* mem_probe.c —— 内存三元组采样 */
#define _POSIX_C_SOURCE 200809L

#include "mem_probe.h"
#include "sysadapter.h"
#include "util.h"

#include <math.h>
#include <string.h>

int mem_probe_sample(long pid, double target_ms, long count, FILE *out, mem_probe_stats *st)
{
    long long period_us = (long long)(target_ms * 1000.0 + 0.5);
    long long next_us = 0;
    long long t0_us = 0;
    long long prev_us = 0;
    long i = 0;

    double sum = 0.0;
    double sum_sq = 0.0;
    long n_intervals = 0;
    int saw_swap = 0;
    double peak_rss = 0.0;
    double peak_vm = 0.0;

    if (count <= 0 || period_us <= 0) {
        LOGW("mem_probe_sample: 参数不合法（count=%ld, period=%.3f ms）", count, target_ms);
        return -1;
    }

    if (out != NULL) {
        (void)fprintf(out, "t_ms,vmsize_mib,rss_mib,swap_mib\n");
    }

    t0_us = sa_now_us();
    next_us = t0_us;
    prev_us = t0_us;

    for (i = 0; i < count; i++)
    {
        long long now_us = 0;
        sa_meminfo_t m;

        /*等待绝对时序 */
        for (;;) {
            long long diff = next_us - sa_now_us();
            if (diff <= 0) break;
            sa_sleep_ms((long)(diff / 1000 + (diff % 1000 ? 1 : 0)));
        }

        /*取时刻并采集内存 */
        now_us = sa_now_us();
        if (sa_meminfo(pid, &m) != 0) {
            LOGW("mem_probe_sample: 读取内存失败（pid=%ld）", pid);
            return -1;
        }

        /*写 CSV */
        if (out != NULL) {
            (void)fprintf(out, "%.1f,%.1f,%.1f,%.1f\n",
                          (double)(now_us - t0_us) / 1000.0,
                          m.vmsize_mib, m.rss_mib, m.swap_mib);
        }

        /*统计 */
        if (i > 0) {
            double dt_ms = (double)(now_us - prev_us) / 1000.0;
            sum += dt_ms;
            sum_sq += dt_ms * dt_ms;
            n_intervals++;
        }
        
        if (m.rss_mib > peak_rss) peak_rss = m.rss_mib;
        if (m.vmsize_mib > peak_vm) peak_vm = m.vmsize_mib;
        if (m.swap_mib > 0.0) saw_swap = 1;

        /*推进两条时间轴 */
        prev_us = now_us;
        next_us += period_us;
    }

    /*填 st */
    if (st != NULL) {
        st->count = count;
        st->target_ms = target_ms;
        
        if (n_intervals > 0) {
            double mean = sum / (double)n_intervals;
            double var = sum_sq / (double)n_intervals - mean * mean;
            if (var < 0.0) var = 0.0;  /* 兜底负方差 */
            st->mean_ms = mean;
            st->stddev_ms = sqrt(var);
        } else {
            st->mean_ms = 0.0;
            st->stddev_ms = 0.0;
        }

        st->saw_swap = saw_swap;
        st->peak_rss_mib = peak_rss;
        st->peak_vmsize_mib = peak_vm;
    }
    
    return 0;
}
