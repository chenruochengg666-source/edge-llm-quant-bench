#include "jsonl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- 取字符串字段 ----------
 * 目标形态："model_id": "llama-3.2-1b"
 *
 * 步骤提示：
 *   ① 造一个模式串 pat = "\"key\""（两边带引号，避免 key 是别的 key 的子串）
 *   ② p = strstr(line, pat)；找不到返回 0
 *   ③ p 移到 pat 之后；跳过空白；要求遇到 ':'；再跳过空白；要求遇到 '"'
 *   ④ 从下一个字符开始，找到下一个 '"' 作为结尾
 *   ⑤ 长度 = 结尾 - 起点；用 snprintf 拷进 buf（自动截断并补 '\0'）
 */
int jsonl_get_str(const char *line, const char *key, char *buf, int bufsize)
{
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);    /* 造带引号的模式串 */

    const char *p = strstr(line, pat);            /* ① 找 key */
    if (p == NULL) return 0;

    p += strlen(pat);                             /* ② 移到 pat 之后 */
    while (*p == ' ' || *p == '\t') p++;          /* 跳过空白 */
    if (*p != ':') return 0;                      /* ③ 要求冒号 */
    p++;
    while (*p == ' ' || *p == '\t') p++;          /* 跳过空白 */
    if (*p != '"') return 0;                      /* 要求开引号 */
    p++;                                          /* ④ 跳过开引号 */

    const char *end = strchr(p, '"');             /* 找闭引号 */
    if (end == NULL) return 0;

    int len = (int)(end - p);                     /* ⑤ 长度 */
    snprintf(buf, (size_t)bufsize, "%.*s", len, p); /* 自动截断 + 补 '\0' */
    return 1;
}

/* ---------- 取数值字段 ----------
 * 目标形态："score": 1 或 "seed": 42
 * 提示：用 strtod（它也能读整数），并检查是否真的读到了东西。
 */
int jsonl_get_num(const char *line, const char *key, double *out)
{
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);

    const char *p = strstr(line, pat);
    if (p == NULL) return 0;

    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != ':') return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;

    char *endptr;
    double val = strtod(p, &endptr);
    if (endptr == p) return 0;                    /* 没读到数字 */

    *out = val;
    return 1;
}

/* ---------- 解析一整行 ----------
 * 必需字段：model_id, quant_level, item_id, prediction, ground_truth, score
 * 可选字段：protocol_version, seed, timestamp（缺失时填默认值：""、0、0）
 *
 * 返回 1 表示成功；任一必需字段缺失返回 0。
 */
int jsonl_parse_line(const char *line, Record *out)
{
    /* 先清零 + 填默认值 */
    memset(out, 0, sizeof(*out));
    out->timestamp = 0;
    out->seed = 0;
    out->protocol_version[0] = '\0';

    /* 必需字段 */
    if (!jsonl_get_str(line, "model_id", out->model_id, sizeof(out->model_id))) return 0;
    if (!jsonl_get_str(line, "quant_level", out->quant_level, sizeof(out->quant_level))) return 0;
    {
        double v = -1.0;
        if (!jsonl_get_num(line, "item_id", &v) || v < 0.0) return 0;
        out->item_id = (int)v;                 /* 题号是整数，从 double 显式转 */
    }
    if (!jsonl_get_str(line, "prediction", out->prediction, sizeof(out->prediction))) return 0;
    if (!jsonl_get_str(line, "ground_truth", out->ground_truth, sizeof(out->ground_truth))) return 0;
    if (!jsonl_get_num(line, "score", &out->score)) return 0;

    /* 可选字段（失败就保留默认值，不报错） */
    {
        double v = 0.0;
        (void)jsonl_get_str(line, "protocol_version", out->protocol_version, sizeof(out->protocol_version));
        if (jsonl_get_num(line, "seed", &v)) out->seed = (long long)v;
        if (jsonl_get_num(line, "timestamp", &v)) out->timestamp = (long long)v;
    }

    return record_is_valid(out);
}
