/* mem_probe.h —— 内存三元组时序采样（M4）
 *
 * 与 probe（只采 RSS）的区别：
 *   probe     —— 轻量，5 个函数就够，用于验证采样频率可行性；
 *   mem_probe —— 完整，同时给 VmSize / VmRSS / VmSwap，并支持指定 pid，
 *                用于真正观测"模型加载后到底驻留了多少"与"是否被换出"。
 */
#ifndef V2_MEM_PROBE_H
#define V2_MEM_PROBE_H

#include <stdio.h>

typedef struct {
    long   count;
    double target_ms;
    double mean_ms;
    double stddev_ms;
    int    saw_swap;      /* 1 表示采样期间出现过 VmSwap > 0（测量已不可信） */
    double peak_rss_mib;
    double peak_vmsize_mib;
} mem_probe_stats;

/* 采样：每 target_ms 采一次，共 count 次，CSV 写入 out（可为 NULL）。
 *   pid 为 0 表示本进程。
 * CSV 表头：t_ms,vmsize_mib,rss_mib,swap_mib
 * 成功返回 0；参数错误或读取失败返回 -1。
 */
int mem_probe_sample(long pid, double target_ms, long count, FILE *out, mem_probe_stats *st);

#endif /* V2_MEM_PROBE_H */
