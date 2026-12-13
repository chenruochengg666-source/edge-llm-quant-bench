/* hist.h —— 延迟直方图（M5）
 *
 * 为什么不存原始样本：64 并发 × 数千请求 = 几十万个样本，
 * 存全部既占内存又难读。直方图只保留 64 个桶，就能给出 p50/p95/p99。
 *
 * 分桶规则：按 2 的幂分桶（log2），空桶 0，之后每桶覆盖 [2^(k-1), 2^k)。
 * 优点：几十微秒到几十秒的范围都能覆盖，误差不超过一档（<2x）。
 */
#ifndef V2_HIST_H
#define V2_HIST_H

#define HIST_BUCKETS 64

typedef struct {
    long      counts[HIST_BUCKETS];
    long      total;
    long long sum_us;
    long long min_us;
    long long max_us;
} hist_t;

void hist_init(hist_t *h);

/* 记录一个样本（微秒） */
void hist_add(hist_t *h, long long us);

/* 取分位值（微秒），p 取值 0.5 / 0.95 / 0.99。
 * 返回该分位所在桶的上界；h 为空时返回 -1。
 */
long long hist_percentile(const hist_t *h, double p);

/* 均值（微秒）；为空返回 -1 */
double hist_mean(const hist_t *h);

#endif /* V2_HIST_H */
