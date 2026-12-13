/* probe.h —— RSS 时序采样（M1 雏形，M4 在此基础上扩展）
 *
 * 为什么单独一个文件：M4 要把这里升级成 200 Hz、
 * 支持长上下文增量分配与并发 churn 观测。雏形阶段先把
 * "绝对时序 + 误差统计"这套骨架立住，M4 只改参数不改结构。
 */
#ifndef V2_PROBE_H
#define V2_PROBE_H

#include <stddef.h>

/* 采样结果统计 */
typedef struct {
    long   count;        /* 实际采样点数 */
    double mean_ms;      /* 实际间隔均值（毫秒） */
    double stddev_ms;    /* 实际间隔标准差（毫秒） */
    double min_ms;       /* 最小间隔 */
    double max_ms;       /* 最大间隔 */
    double target_ms;    /* 目标间隔 */
} probe_stats;

/* 采样 count 次，间隔 target_ms 毫秒，CSV 写到 out（可为 NULL 则不输出）。
 * stats 可为 NULL。成功返回 0，失败返回 -1。
 *
 * CSV 格式：t_ms,rss_mib
 */
int probe_sample(double target_ms, long count, void *out, probe_stats *stats);

#endif /* V2_PROBE_H */
