/* gguf.h —— GGUF 张量构成扫描（M6b）
 *
 * 为什么要它：量化档位的**名字**不一定等于其**实际构成**。
 * 论文一实测发现：Qwen2.5-0.5B 的两个档位命名与实际张量类型不符
 * （标称 Q4_K_M，实际混有 Q5_0/Q8_0/Q6_K/Q4_K）。这件事当时靠临时脚本发现，
 * 说明"命名—构成核查"应作为工具的常驻能力，而不是一次性排查。
 *
 * 本模块只读 **头部与张量信息区**，不读权重数据区，因此对 4 GB 的大文件也是秒级。
 */
#ifndef V2_GGUF_H
#define V2_GGUF_H

#define GGUF_MAX_TYPES 64

typedef struct {
    int    type_id;          /* GGML 类型编号 */
    long   n_tensors;        /* 该类型的张量个数 */
    double n_elements;       /* 该类型的元素总数 */
    double bytes;            /* 该类型的估算字节数（按 bits/weight 折算） */
} gguf_type_stat;

typedef struct {
    unsigned int   version;
    long long      n_tensors;      /* 头部声明 */
    long long      n_kv;           /* 头部声明 */
    long           n_type_kinds;   /* 实际出现的不同类型数 */
    gguf_type_stat kinds[GGUF_MAX_TYPES];
    double         total_elements;
    double         total_bytes;
} gguf_report;

/* 扫描文件。成功返回 0；文件打不开/魔数不符/版本不支持返回 -1。 */
int gguf_scan(const char *path, gguf_report *rep);

/* 类型编号 → 可读名字（"Q4_K" 等）；未知返回 "UNKNOWN"。 */
const char *gguf_type_name(int type_id);

/* 类型编号 → 每权重比特数；未知返回 0。 */
double gguf_bits_per_weight(int type_id);

#endif /* V2_GGUF_H */
