/* jsonl.h —— 极简 JSONL 读取器
 *
 * 【重要设计决定】不做通用 JSON 解析器。
 *   - 通用解析器要处理嵌套、转义、Unicode、类型推断，代码量上千行；
 *   - 本项目的 JSON 是**自己写的**，结构固定：每行一个扁平对象，
 *     值只有字符串("...")、整数、浮点三种；
 *   - 因此只实现"够用"的解析：扫描 "key" 后找冒号，按类型取值。
 *
 * 这不是偷懒，是工程取舍：先解决自己的格式，通用需求真出现了再扩。
 */
#ifndef V2_JSONL_H
#define V2_JSONL_H

#include "record.h"

/* 解析一行 JSONL 到 out。
 * 成功返回 1；该行不是合法对象、或缺少必需字段，返回 0。
 * 注意：本函数**不修改** line（只读）。
 */
int jsonl_parse_line(const char *line, Record *out);

/* 取字符串字段：在 line 里找 "key" : "value"，把 value 拷进 buf。
 * 成功返回 1，未找到返回 0。buf 不足时截断（保证以 '\0' 结尾）。
 */
int jsonl_get_str(const char *line, const char *key, char *buf, int bufsize);

/* 取数值字段：找 "key" : <number>，写进 *out。成功返回 1。 */
int jsonl_get_num(const char *line, const char *key, double *out);

#endif /* V2_JSONL_H */
