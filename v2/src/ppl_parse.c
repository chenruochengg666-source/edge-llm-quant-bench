/* ppl_parse.c —— 困惑度输出解析（骨架：TODO 由你填） */
#include "ppl_parse.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

int ppl_parse_line(const char *line, ppl_result *out)
{
    const char *p = NULL;
    double ppl = 0.0;
    double err = 0.0;
    int n = 0;

    if (line == NULL || out == NULL) return 0;

    /* 判断这一行是不是包含目标文本 */
    p = strstr(line, "Final estimate");
    if (p == NULL) return 0;

    /* 从该行解析出 PPL 和 误差 */
    /* 注意：从 p 开始往后匹配，跳过了前面的废话 */
    n = sscanf(p, "Final estimate: PPL = %lf +/- %lf", &ppl, &err);
    
    if (n == 2) {
        out->ppl = ppl;
        out->ppl_err = err;
    } else if (n == 1) {
        out->ppl = ppl;
        out->ppl_err = 0.0;
    } else {
        return 0;  /* 找到了文字但没解析出数字 */
    }

    /* 填 out */
    out->found = 1;
    return 1;
}

int ppl_parse_file(const char *path, ppl_result *out)
{
    FILE *fp = NULL;
    char line[1024];
    int hit = 0;

    if (path == NULL || out == NULL)
    {
        return -1;
    }
    out->ppl = 0.0;
    out->ppl_err = 0.0;
    out->found = 0;

    fp = fopen(path, "r");
    if (fp == NULL)
    {
        return -1;
    }

    while (fgets(line, (int)sizeof line, fp) != NULL)
    {
        if (ppl_parse_line(line, out))
        {
            hit = 1;      /* 保留最后一次（多模型时取最后一段） */
        }
    }
    (void)fclose(fp);

    return hit ? 0 : -1;
}
