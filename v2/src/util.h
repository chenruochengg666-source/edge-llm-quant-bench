/* util.h —— 日志与错误处理（全项目共用，不依赖平台） */
#ifndef V2_UTIL_H
#define V2_UTIL_H

#include <stdio.h>
#include <stdlib.h>

/* 结果日志走 stdout（与第 3 关 stdin/stdout 纪律一致） */
#define LOGI(...) do { printf(__VA_ARGS__); printf("\n"); } while (0)
/* 告警与错误走 stderr */
#define LOGW(...) do { fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } while (0)

/* 致命错误：打印后以非零码退出。
   注意：这是"程序无法继续"时用的，不是用来处理可恢复错误的。 */
#define DIE(...) do { \
    fprintf(stderr, "[FATAL] "); \
    fprintf(stderr, __VA_ARGS__); \
    fprintf(stderr, "\n"); \
    exit(1); \
} while (0)

#endif /* V2_UTIL_H */
