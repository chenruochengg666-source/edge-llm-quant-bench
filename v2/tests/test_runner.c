/* test_runner.c —— M3c：子进程执行、重定向、退出码、超时 */
#define _POSIX_C_SOURCE 200809L

#include "../src/runner.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int file_contains(const char *path, const char *needle)
{
    FILE *fp = fopen(path, "r");
    char buf[512];
    int found = 0;

    if (fp == NULL) { return 0; }
    if (fgets(buf, (int)sizeof buf, fp) != NULL && strstr(buf, needle) != NULL) { found = 1; }
    (void)fclose(fp);
    return found;
}

int main(void)
{
    const char *out = "testdata/_run_out.txt";
    const char *err = "testdata/_run_err.txt";

    TEST_BEGIN("runner");

    /* 参数检查 */
    {
        const char *const bad[] = { NULL };
        CHECK(runner_exec(NULL, out, err, 0, NULL) == -1);
        CHECK(runner_exec(bad, out, err, 0, NULL) == -1);
    }

    /* 正常命令：stdout 落到文件，退出码 0 */
    {
        const char *const argv[] = { "/bin/sh", "-c", "echo hello-v2", NULL };
        runner_result r;
        CHECK(runner_exec(argv, out, err, 1000, &r) == 0);
        CHECK(r.exit_code == 0);
        CHECK(r.timed_out == 0);
        CHECK(file_contains(out, "hello-v2") == 1);
    }

    /* 非零退出码：应如实反映，不当作失败 */
    {
        const char *const argv[] = { "/bin/sh", "-c", "exit 3", NULL };
        runner_result r;
        CHECK(runner_exec(argv, out, err, 1000, &r) == 0);
        CHECK(r.exit_code == 3);
        CHECK(r.timed_out == 0);
    }

    /* stderr 分开落盘 */
    {
        const char *const argv[] = { "/bin/sh", "-c", "echo boom 1>&2", NULL };
        runner_result r;
        CHECK(runner_exec(argv, out, err, 1000, &r) == 0);
        CHECK(file_contains(err, "boom") == 1);
    }

    /* 超时：睡 1 秒但只给 200 ms，应被杀 */
    {
        const char *const argv[] = { "/bin/sh", "-c", "sleep 1", NULL };
        runner_result r;
        CHECK(runner_exec(argv, out, err, 200, &r) == 0);
        CHECK(r.timed_out == 1);
        CHECK(r.exit_code == -1);
        CHECK(r.elapsed_ms < 900);   /* 明显早于 1 秒 */
    }

    /* 命令不存在：exec 失败，子进程以 127 退出 */
    {
        const char *const argv[] = { "/nonexistent_binary_v2", NULL };
        runner_result r;
        CHECK(runner_exec(argv, out, err, 1000, &r) == 0);
        CHECK(r.exit_code == 127);
    }

    (void)remove(out);
    (void)remove(err);
    TEST_END();
}
