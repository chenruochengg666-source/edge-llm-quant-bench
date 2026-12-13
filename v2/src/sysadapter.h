/* sysadapter.h —— 跨平台封装的 5 个函数
 *
 * 设计原则：业务代码只用这里的接口，平台差异全部收敛在本模块。
 * 目标三平台：Linux / WSL2 / Windows。
 *
 * 为什么只有 5 个：够用即止。每多一个平台相关函数，就多一处要维护的分支。
 */
#ifndef V2_SYSADAPTER_H
#define V2_SYSADAPTER_H

#include <stddef.h>

/* 1. 单调时钟（微秒）。不受系统时间调整影响，用于计时。 */
long long sa_now_us(void);

/* 2. 读指定进程的常驻内存（MiB）。pid == 0 表示当前进程。失败返回 -1。 */
double sa_rss_mib(long pid);

/* 3. 当前进程的缺页计数（次）。用于观察内存 churn。失败返回 -1。 */
long long sa_page_faults(void);

/* 4. 逻辑 CPU 核数。失败返回 1（至少一个）。 */
int sa_cpu_count(void);

/* 5. 睡眠指定毫秒（可被信号打断时提前返回）。 */
void sa_sleep_ms(long ms);

/* 6. 进程内存三元组（MiB）：虚拟大小 / 常驻 / 换出。
 *
 * 为什么必须三个一起给：V1.0 只报 RSS，导致"分配了但没碰"与"真驻留"分不清；
 * mmap 加载的模型页是否计入也不清楚。三者并列才能判断。
 * 成功返回 0；失败返回 -1（任一字段读不到即失败）。
 */
typedef struct {
    double vmsize_mib;   /* VmSize：虚拟地址空间总量 */
    double rss_mib;      /* VmRSS ：已驻留物理页 */
    double swap_mib;     /* VmSwap：已被换出到 swap 的量（>0 说明测量已不可信） */
} sa_meminfo_t;

int sa_meminfo(long pid, sa_meminfo_t *out);

/* 平台标识，用于日志与结果文件命名（如 "linux-amd64"）。 */
const char *sa_platform(void);

#endif /* V2_SYSADAPTER_H */
