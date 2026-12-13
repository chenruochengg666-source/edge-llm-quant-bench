/* record.h —— 统一记录 schema
 *
 * 为什么要有这个：V1.0 的日志字段零散（每批实验字段名还不一样），
 * 做 McNemar / CA / Kappa 时全靠人工对齐。V2.0 起所有测量结果
 * 一律落到这一个结构 + 一种序列化格式（JSONL），下游统计脚本
 * 不再猜字段名。
 */
#ifndef V2_RECORD_H
#define V2_RECORD_H

/* 一条逐题测量记录。字段来源见 PROJECT_STATUS「四、V2.0 定义」的 reporter 模块。
 * 长度都留了余量，写入时用 snprintf 截断，不越界。 */
typedef struct {
    char      model_id[32];          /* 如 "llama-3.2-1b-instruct" */
    char      quant_level[16];       /* 如 "Q4_K_M" */
    int       item_id;               /* 题目编号 */
    char      prediction[64];        /* 模型给出的答案（已提取） */
    char      ground_truth[8];       /* 标准答案，如 "B" */
    double    score;                 /* 该题得分（0/1 或 0~1） */
    char      protocol_version[16];  /* 协议版本，如 "p2-20261201" */
    long long seed;                  /* 随机种子 */
    long long timestamp;             /* 采样时刻（秒） */
} Record;

/* 记录是否合法（用于读取后的校验） */
int record_is_valid(const Record *r);

#endif /* V2_RECORD_H */
