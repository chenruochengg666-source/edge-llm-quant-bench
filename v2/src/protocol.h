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

    /* ---- 2026-12-17 新增 5 字段：把"影响结论的协议细节"补全 ---- */
    double    top_p;                 /* 核采样阈值；属解码参数，必须显式声明 */
    double    repetition_penalty;     /* 重复惩罚 */
    char      instruction[32];         /* 输出约束指令标识（如 "letter_only" / "none"）——实测可改 10.65pp */
    char      task[32];                /* 评测任务/题库（如 "arc-easy" / "arc-challenge"） */
    char      backend[24];             /* 接口端点/后端（如 "completions" / "chat"）——论文三因子之一 */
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
