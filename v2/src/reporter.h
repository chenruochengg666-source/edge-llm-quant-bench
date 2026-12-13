/* reporter.h —— 结果聚合：Record 数组 → CSV / Markdown */
#ifndef V2_REPORTER_H
#define V2_REPORTER_H

#include <stdio.h>
#include "record.h"

/* 输出格式 */
typedef enum { REPORTER_CSV = 0, REPORTER_MD = 1 } reporter_format;

/* 把 n 条记录写到 fp。成功返回 0。
 *
 * CSV：表头 model_id,quant_level,item_id,prediction,ground_truth,score,protocol_version,seed,timestamp
 *      （prediction 可能含逗号，需加引号转义——见下方说明）
 * MD ：Markdown 表格，同字段，score 保留 2 位小数
 */
int reporter_write(FILE *fp, reporter_format fmt, const Record *recs, long n);

/* 从 JSONL 文件读入全部记录。返回读到的条数；失败返回 -1。
 * recs 由调用者提供，cap 为其容量；超出则截断并告警（不 silent 丢数据）。
 */
long reporter_read_jsonl(const char *path, Record *recs, long cap);

#endif /* V2_REPORTER_H */
