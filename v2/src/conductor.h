/* conductor.h —— 档位编排：协议校验 → 遍历 → 断点续跑
 *
 * 设计要点：
 *   ① 执行体由调用者提供（函数指针），conductor 不关心"具体怎么跑一个档位"——
 *      这样 M3c 的子进程实现可以直接插进来，不必改本模块。
 *   ② 完成状态写在状态文件里，一行一条；进程中断后重跑会自动跳过已完成项。
 *   ③ 开跑前强制做协议校验（M3a）：不一致直接拒绝，不产生任何结果。
 */
#ifndef V2_CONDUCTOR_H
#define V2_CONDUCTOR_H

#include "protocol.h"

/* 单个档位的执行体。成功返回 0，失败返回非 0。 */
typedef int (*conductor_task_fn)(const ProtocolSpec *spec, void *user);

/* 运行统计 */
typedef struct {
    long total;      /* 配置中的档位总数 */
    long executed;   /* 本次真正执行的数量 */
    long skipped;    /* 因已完成而跳过的数量 */
    long failed;     /* 执行失败的数量 */
} conductor_stats;

/* 读配置（JSONL → ProtocolSpec 数组）。返回条数；文件打不开返回 -1。 */
long conductor_load_specs(const char *path, ProtocolSpec *specs, long cap);

/* 遍历执行。
 * 返回：0 全部完成；-1 参数或文件错误；-2 协议校验未通过（未执行任何档位）。
 * stats 可为 NULL。
 */
int conductor_run(const char *config_path, const char *state_path,
                  conductor_task_fn fn, void *user, conductor_stats *stats);

#endif /* V2_CONDUCTOR_H */
