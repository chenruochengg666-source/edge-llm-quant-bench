/* protocol.c —— 协议一致性校验（骨架：TODO 由你填） */
#include "protocol.h"

#include <stdio.h>
#include <string.h>

/* 追加一条差异到报告（内部工具） */
static void append_diff(ProtocolReport *rep, const char *field,
                        const char *base_desc, const char *cur_desc,
                        const char *base_val, const char *cur_val)
{
    int used = (int)strlen(rep->msg);
    int room = (int)sizeof(rep->msg) - used;

    if (room <= 1)
    {
        return;   /* 报告满了，静默丢弃后续（不崩溃） */
    }
    rep->n_diff++;
    (void)snprintf(rep->msg + used, (size_t)room,
                   "  - 字段 %s：基准 %s（%s），实际 %s（%s）\n",
                   field, base_val, base_desc, cur_val, cur_desc);
}

/* 把各字段转成字符串，便于统一追加（避免为每种类型写一遍格式） */
static void fmt_int(char *buf, int sz, int v)         { (void)snprintf(buf, (size_t)sz, "%d", v); }
static void fmt_ll(char *buf, int sz, long long v)    { (void)snprintf(buf, (size_t)sz, "%lld", v); }
static void fmt_db(char *buf, int sz, double v)       { (void)snprintf(buf, (size_t)sz, "%.4f", v); }

int protocol_validate(const ProtocolSpec *list, long n, ProtocolReport *rep)
{
    long i = 0;
    char base_desc[64];
    char cur_desc[64];

    if (list == NULL || rep == NULL || n <= 0) return -1;

    rep->n_diff = 0;
    rep->msg[0] = '\0';

    if (n == 1) return 0; 

    (void)snprintf(base_desc, sizeof(base_desc), "%s/%s", list[0].model_id, list[0].quant_level);

    for (i = 1; i < n; i++)
    {
        const ProtocolSpec *cur = &list[i];
        (void)snprintf(cur_desc, sizeof(cur_desc), "%s/%s", cur->model_id, cur->quant_level);
        
        char v_base[32], v_cur[32];  /* 用于把数值转成字符串传参 */

        /* 1. 字符串比较：protocol_version */
        if (strcmp(list[0].protocol_version, cur->protocol_version) != 0) {
            append_diff(rep, "protocol_version", base_desc, cur_desc, 
                        list[0].protocol_version, cur->protocol_version);
        }

        /* 2. 数值比较：max_tokens */
        if (list[0].max_tokens != cur->max_tokens) {
            fmt_int(v_base, sizeof(v_base), list[0].max_tokens);
            fmt_int(v_cur, sizeof(v_cur), cur->max_tokens);
            append_diff(rep, "max_tokens", base_desc, cur_desc, v_base, v_cur);
        }

        /* 3. 数值比较：temperature */
        if (list[0].temperature != cur->temperature) {
            fmt_db(v_base, sizeof(v_base), list[0].temperature);
            fmt_db(v_cur, sizeof(v_cur), cur->temperature);
            append_diff(rep, "temperature", base_desc, cur_desc, v_base, v_cur);
        }

        /* 4. 数值比较：seed */
        if (list[0].seed != cur->seed) {
            fmt_ll(v_base, sizeof(v_base), list[0].seed);
            fmt_ll(v_cur, sizeof(v_cur), cur->seed);
            append_diff(rep, "seed", base_desc, cur_desc, v_base, v_cur);
        }

        /* 5. 数值比较：ctx_len */
        if (list[0].ctx_len != cur->ctx_len) {
            fmt_int(v_base, sizeof(v_base), list[0].ctx_len);
            fmt_int(v_cur, sizeof(v_cur), cur->ctx_len);
            append_diff(rep, "ctx_len", base_desc, cur_desc, v_base, v_cur);
        }

        /* 6. 字符串比较：prompt_template */
        if (strcmp(list[0].prompt_template, cur->prompt_template) != 0) {
            append_diff(rep, "prompt_template", base_desc, cur_desc, 
                        list[0].prompt_template, cur->prompt_template);
        }

        /* 7. 数值比较：few_shot */
        if (list[0].few_shot != cur->few_shot) {
            fmt_int(v_base, sizeof(v_base), list[0].few_shot);
            fmt_int(v_cur, sizeof(v_cur), cur->few_shot);
            append_diff(rep, "few_shot", base_desc, cur_desc, v_base, v_cur);
        }

        /* 8. 数值比较：threads（可影响吞吐数十倍） */
        if (list[0].threads != cur->threads) {
            fmt_int(v_base, sizeof(v_base), list[0].threads);
            fmt_int(v_cur, sizeof(v_cur), cur->threads);
            append_diff(rep, "threads", base_desc, cur_desc, v_base, v_cur);
        }

        /* 9. 字符串比较：lang */
        if (strcmp(list[0].lang, cur->lang) != 0) {
            append_diff(rep, "lang", base_desc, cur_desc, 
                        list[0].lang, cur->lang);
        }

        /* ---- 10~14：2026-12-17 新增（补全"影响结论的协议细节"）---- */

        /* 10. 数值比较：top_p */
        if (list[0].top_p != cur->top_p) {
            fmt_db(v_base, sizeof(v_base), list[0].top_p);
            fmt_db(v_cur, sizeof(v_cur), cur->top_p);
            append_diff(rep, "top_p", base_desc, cur_desc, v_base, v_cur);
        }

        /* 11. 数值比较：repetition_penalty */
        if (list[0].repetition_penalty != cur->repetition_penalty) {
            fmt_db(v_base, sizeof(v_base), list[0].repetition_penalty);
            fmt_db(v_cur, sizeof(v_cur), cur->repetition_penalty);
            append_diff(rep, "repetition_penalty", base_desc, cur_desc, v_base, v_cur);
        }

        /* 12. 字符串比较：instruction（输出约束指令）——实测可改 10.65 pp */
        if (strcmp(list[0].instruction, cur->instruction) != 0) {
            append_diff(rep, "instruction", base_desc, cur_desc,
                        list[0].instruction, cur->instruction);
        }

        /* 13. 字符串比较：task（评测任务/题库） */
        if (strcmp(list[0].task, cur->task) != 0) {
            append_diff(rep, "task", base_desc, cur_desc,
                        list[0].task, cur->task);
        }

        /* 14. 字符串比较：backend（接口端点/后端）——论文三因子之一 */
        if (strcmp(list[0].backend, cur->backend) != 0) {
            append_diff(rep, "backend", base_desc, cur_desc,
                        list[0].backend, cur->backend);
        }
    }

    return rep->n_diff; 
}
