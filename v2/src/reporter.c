#include "reporter.h"
#include "jsonl.h"
#include "util.h"

#include <string.h>
#include <stdlib.h>

static const char *const CSV_HEADER =
    "model_id,quant_level,item_id,prediction,ground_truth,score,protocol_version,seed,timestamp\n";

/* CSV 字段转义：若字段含逗号或引号，用双引号包起来，内部引号写成两个。
 * 例：回答 "A, because..." → "\"A, because...\""
 */
static void csv_field(FILE *fp, const char *s)
{
    int need_quote = 0;
    const char *p;

    for (p = s; *p != '\0'; p++) {
        if (*p == ',' || *p == '"' || *p == '\n') {
            need_quote = 1;
            break;
        }
    }

    if (!need_quote) {
        (void)fputs(s, fp);
        return;
    }

    (void)fputc('"', fp);
    for (p = s; *p != '\0'; p++) {
        if (*p == '"') (void)fputc('"', fp);  /* 引号翻倍 */
        (void)fputc(*p, fp);
    }
    (void)fputc('"', fp);
}

int reporter_write(FILE *fp, reporter_format fmt, const Record *recs, long n)
{
    long i = 0;

    if (fp == NULL || recs == NULL || n < 0) return -1;

    if (fmt == REPORTER_CSV) {
        (void)fputs(CSV_HEADER, fp);
        for (i = 0; i < n; i++) {
            const Record *r = &recs[i];
            (void)fprintf(fp, "%s,%s,%d,", r->model_id, r->quant_level, r->item_id);
            csv_field(fp, r->prediction);     /* prediction 可能含逗号 */
            (void)fprintf(fp, ",%s,%.2f,%s,%lld,%lld\n",
                          r->ground_truth, r->score, r->protocol_version, r->seed, r->timestamp);
        }
    } else {
        /* Markdown 表格 */
        (void)fputs("| model_id | quant_level | item_id | prediction | ground_truth | score |\n", fp);
        (void)fputs("|---|---|---|---|---|---|\n", fp);
        for (i = 0; i < n; i++) {
            const Record *r = &recs[i];
            /* Markdown 里对竖线也要转义，这里简化处理，只转 prediction */
            (void)fprintf(fp, "| %s | %s | %d | %s | %s | %.2f |\n",
                          r->model_id, r->quant_level, r->item_id,
                          r->prediction, r->ground_truth, r->score);
        }
    }

    return 0;
}

long reporter_read_jsonl(const char *path, Record *recs, long cap)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) return -1;

    char line[1024];
    long n = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';     /* 去换行 */
        if (line[0] == '\0') continue;          /* 跳过空行 */

        if (n >= cap) {
            LOGW("reporter_read_jsonl: 达到容量上限 %ld，停止读取", cap);
            break;
        }

        if (jsonl_parse_line(line, &recs[n])) {
            n++;
        } else {
            LOGW("reporter_read_jsonl: 第 %ld 行解析失败，跳过", n + 1);
        }
    }

    fclose(fp);
    return n;
}
