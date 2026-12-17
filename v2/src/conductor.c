/* conductor.c —— 编排实现（骨架：TODO 由你填） */
#include "conductor.h"
#include "jsonl.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_SPECS 64
#define KEY_LEN   64

/* 由 model_id 与 quant_level 拼出状态键，如 "llama-3.2-1b|Q4_K_M" */
static void make_key(const ProtocolSpec *s, char *buf, int bufsize)
{
    (void)snprintf(buf, (size_t)bufsize, "%.31s|%.15s", s->model_id, s->quant_level);
}

/* ---------- 状态文件：读取 ----------
 * 返回已记录的键数；文件不存在视为 0（首次运行）；其他错误返回 -1。
 */
static long state_load(const char *path, char keys[][KEY_LEN], long cap)
{
    FILE *fp = NULL;
    char line[KEY_LEN];
    long n = 0;

    fp = fopen(path, "r");
    if (fp == NULL)
    {
        return 0;    /* 首次运行：没有状态文件是正常的 */
    }
    while (fgets(line, (int)sizeof line, fp) != NULL)
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0')
        {
            continue;
        }
        if (n >= cap)
        {
            LOGW("state_load: 状态文件条目超过 %ld，忽略后续", cap);
            break;
        }
        (void)snprintf(keys[n], KEY_LEN, "%s", line);
        n++;
    }
    (void)fclose(fp);
    return n;
}

/* 该键是否已在已完成列表中（线性查找；档位数很小，够用） */
static int state_has(const char keys[][KEY_LEN], long n, const char *key)
{
    long i = 0;
    for (i = 0; i < n; i++)
    {
        if (strcmp(keys[i], key) == 0)
        {
            return 1;
        }
    }
    return 0;
}

/* ---------- 状态文件：追加一条 ----------
 * 必须写一行、flush，否则进程被中断时这条会丢——断点续跑就失效了。
 */
static int state_append(const char *path, const char *key)
{
    FILE *fp = fopen(path, "a");                     /* 追加模式 */
    if (fp == NULL) {
        LOGW("state_append: 打不开 %s", path);
        return -1;
    }

    if (fprintf(fp, "%s\n", key) < 0) {              /* 写一行 */
        LOGW("state_append: 写入失败");
        fclose(fp);
        return -1;
    }

    if (fflush(fp) != 0) {                           /* 立即落盘 */
        LOGW("state_append: fflush 失败");
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}

long conductor_load_specs(const char *path, ProtocolSpec *specs, long cap)
{
    FILE *fp = fopen(path, "r");
    char line[1024];
    long n = 0;

    if (fp == NULL)
    {
        return -1;
    }

    while (fgets(line, (int)sizeof line, fp) != NULL)
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0')
        {
            continue;
        }
        if (n >= cap)
        {
            LOGW("conductor_load_specs: 达容量上限 %ld，停止", cap);
            break;
        }

        /* ===== 下面这段你已写过（M3a），保留原实现 ===== */
        {
            ProtocolSpec *s = &specs[n];
            double v = 0.0;

            memset(s, 0, sizeof(*s));

            if (!jsonl_get_str(line, "model_id", s->model_id, (int)sizeof s->model_id))            { LOGW("缺 model_id，跳过该行"); continue; }
            if (!jsonl_get_str(line, "quant_level", s->quant_level, (int)sizeof s->quant_level))    { LOGW("缺 quant_level，跳过该行"); continue; }
            if (!jsonl_get_str(line, "protocol_version", s->protocol_version, (int)sizeof s->protocol_version)) { LOGW("缺 protocol_version，跳过该行"); continue; }

            if (jsonl_get_num(line, "max_tokens", &v))  s->max_tokens  = (int)v;
            else { LOGW("缺 max_tokens，跳过该行"); continue; }

            if (jsonl_get_num(line, "temperature", &v)) s->temperature = v;
            else { LOGW("缺 temperature，跳过该行"); continue; }

            if (jsonl_get_num(line, "seed", &v))        s->seed        = (long long)v;
            else { LOGW("缺 seed，跳过该行"); continue; }

            if (jsonl_get_num(line, "ctx_len", &v))     s->ctx_len     = (int)v;
            else { LOGW("缺 ctx_len，跳过该行"); continue; }

            if (!jsonl_get_str(line, "prompt_template", s->prompt_template, (int)sizeof s->prompt_template)) { LOGW("缺 prompt_template，跳过该行"); continue; }

            if (jsonl_get_num(line, "few_shot", &v))    s->few_shot    = (int)v;
            else { LOGW("缺 few_shot，跳过该行"); continue; }

            if (!jsonl_get_str(line, "lang", s->lang, (int)sizeof s->lang)) { LOGW("缺 lang，跳过该行"); continue; }

            /* threads 必需：实测同一模型仅改线程数即可使吞吐相差数十倍（14 线程 vs 6 线程，tg 相差 65 倍），
               不记录线程数的测量结果无法比较。 */
            if (jsonl_get_num(line, "threads", &v))  s->threads = (int)v;
            else { LOGW("缺 threads，跳过该行（线程数是必需协议字段）"); continue; }

            /* ---- 2026-12-17 新增 5 字段（同样必需：缺失即跳过并告警）----
               top_p / repetition_penalty：解码参数，属协议；
               instruction：输出约束指令——实测可把准确率从 31.02% 改到 41.67%（+10.65 pp）；
               task：评测任务/题库；
               backend：接口端点/后端（论文三因子之一）。 */
            if (jsonl_get_num(line, "top_p", &v))              s->top_p = v;
            else { LOGW("缺 top_p，跳过该行（解码参数属协议字段）"); continue; }

            if (jsonl_get_num(line, "repetition_penalty", &v)) s->repetition_penalty = v;
            else { LOGW("缺 repetition_penalty，跳过该行（解码参数属协议字段）"); continue; }

            if (!jsonl_get_str(line, "instruction", s->instruction, (int)sizeof s->instruction)) { LOGW("缺 instruction，跳过该行（输出约束指令影响可达 10pp）"); continue; }

            if (!jsonl_get_str(line, "task", s->task, (int)sizeof s->task)) { LOGW("缺 task，跳过该行（评测任务/题库属协议字段）"); continue; }

            if (!jsonl_get_str(line, "backend", s->backend, (int)sizeof s->backend)) { LOGW("缺 backend，跳过该行（接口端点属协议字段）"); continue; }

            n++;
        }
    }

    (void)fclose(fp);
    return n;
}

int conductor_run(const char *config_path, const char *state_path,
                  conductor_task_fn fn, void *user, conductor_stats *stats)
{
    ProtocolSpec specs[MAX_SPECS];
    char keys[MAX_SPECS][KEY_LEN];
    long n_specs = 0;
    long n_keys = 0;
    long i = 0;
    ProtocolReport rep;

    /* 骨架占位：TODO 填完前这些参数用不到 */
    (void)state_append; (void)user; (void)fn;

    if (config_path == NULL || state_path == NULL || fn == NULL)
    {
        return -1;
    }
    if (stats != NULL)
    {
        stats->total = 0; stats->executed = 0; stats->skipped = 0; stats->failed = 0;
    }

    /* ① 读配置 */
    n_specs = conductor_load_specs(config_path, specs, MAX_SPECS);
    if (n_specs < 0)
    {
        LOGW("conductor_run: 打不开配置 %s", config_path);
        return -1;
    }
    if (stats != NULL)
    {
        stats->total = n_specs;
    }

    /* ② 协议校验：不一致就不开跑（M3a） */
    {
        int d = protocol_validate(specs, n_specs, &rep);
        if (d < 0)
        {
            return -1;
        }
        if (d > 0)
        {
            LOGW("conductor_run: 协议不一致（%d 处），拒绝开跑：", rep.n_diff);
            (void)fputs(rep.msg, stderr);
            return -2;
        }
    }

    /* ③ 读状态 */
    n_keys = state_load(state_path, keys, MAX_SPECS);
    if (n_keys < 0)
    {
        return -1;
    }

    /* ④ 遍历 */
    for (i = 0; i < n_specs; i++)
    {
        char key[KEY_LEN];
        int rc = 0;

        make_key(&specs[i], key, (int)sizeof key);

        if (state_has(keys, n_keys, key))
        {
            if (stats != NULL) { stats->skipped++; }
            LOGI("[skip] %s（已完成）", key);
            continue;
        }

        rc = fn(&specs[i], user);
        if (rc != 0)
        {
            /* 失败：只计数，不写状态——下次重跑还会再试 */
            if (stats != NULL) { stats->failed++; }
            LOGW("[fail] %s（rc=%d），不写状态，下次重试", key, rc);
            continue;
        }

        if (state_append(state_path, key) != 0)
        {
            /* 状态写不进去，断点续跑就失效了，属严重错误 */
            LOGW("[fatal] 状态写不进 %s，断点续跑已失效", state_path);
            return -1;
        }

        if (stats != NULL) { stats->executed++; }
        LOGI("[done] %s", key);
    }


    return (stats != NULL && stats->failed > 0) ? 1 : 0;
}
