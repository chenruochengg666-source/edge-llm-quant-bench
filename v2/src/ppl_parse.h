/* ppl_parse.h —— 解析 llama.cpp 的困惑度输出（M6a）
 *
 * 为什么要解析文本而不是改 llama.cpp：V2.0 的定位是"测量引擎"，
 * 不改上游源码；llama-perplexity 的输出格式稳定，解析成本远低于嵌入改造。
 *
 * 实测输出样例（llama-perplexity）：
 *   [1]15.258,[2]14.771,...,[N]4.8701,  ... 若干行
 *   ===== Perplexity statistics =====
 *   ...
 *   Final estimate: PPL = 4.8701 +/- 0.02431
 */
#ifndef V2_PPL_PARSE_H
#define V2_PPL_PARSE_H

typedef struct {
    double ppl;        /* 最终 PPL */
    double ppl_err;    /* 误差项；缺失时置 0 */
    int    found;      /* 是否解析到 Final estimate */
} ppl_result;

/* 从文件解析。成功返回 0 并填 *out；文件打不开返回 -1；
 * 文件可读但没有 Final estimate 行，返回 -1 且 out->found = 0。
 */
int ppl_parse_file(const char *path, ppl_result *out);

/* 从单行字符串解析（便于测试）。找到返回 1，否则 0。 */
int ppl_parse_line(const char *line, ppl_result *out);

#endif /* V2_PPL_PARSE_H */
