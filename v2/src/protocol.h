/* protocol.h —— 协议一致性校验（M3a）
 *
 * 目的：在开跑之前就拦住"档位间协议不一致"这种能凭空造出 30pp 假差异的情形。
 * 论文一用血的教训换来的规则：除 model_id / quant_level 外，其余运行参数必须完全一致。
 */
#ifndef V2_PROTOCOL_H
#define V2_PROTOCOL_H

/* 一个档位的完整运行参数 */
typedef struct {
    char      model_id[32];
    char      quant_level[16];
    char      protocol_version[16];
    int       max_tokens;
    double    temperature;
    long long seed;
    int       ctx_len;
    char      prompt_template[32];   /* "bare" / "chat" */
    int       few_shot;              /* 0 / 1 */
    char      lang[8];               /* "en" / "zh" */
    int       threads;             /* 线程数：可把吞吐改变数十倍，必须纳入协议校验 */
} ProtocolSpec;

/* 校验报告 */
typedef struct {
    int  n_diff;          /* 不一致处数 */
    char msg[2048];       /* 可读报告（可被多次追加） */
} ProtocolReport;

/* 校验一组档位是否协议一致。
 * 以第 0 条为基准逐字段比较；n_diff == 0 表示通过。
 * 返回 n_diff（>=0）；参数非法返回 -1。
 */
int protocol_validate(const ProtocolSpec *list, long n, ProtocolReport *rep);

#endif /* V2_PROTOCOL_H */
