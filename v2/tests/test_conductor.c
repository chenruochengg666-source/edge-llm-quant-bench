/* test_conductor.c —— M3b：遍历 + 断点续跑 */
#define _POSIX_C_SOURCE 200809L

#include "../src/conductor.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* 测试用执行体：每被调用一次就计数，并把"跑过谁"记进 user 指向的缓冲区 */
typedef struct {
    int  calls;
    char last_key[64];
} probe_ctx;

static int fake_task(const ProtocolSpec *spec, void *user)
{
    probe_ctx *ctx = (probe_ctx *)user;
    ctx->calls++;
    (void)snprintf(ctx->last_key, sizeof ctx->last_key, "%s|%s",
                   spec->model_id, spec->quant_level);
    return 0;
}

/* 会失败的执行体（用于验证"失败不进状态文件"） */
static int failing_task(const ProtocolSpec *spec, void *user)
{
    (void)spec; (void)user;
    return 7;
}

int main(void)
{
    const char *state = "testdata/_state_test.txt";

    TEST_BEGIN("conductor");

    /* 参数检查 */
    {
        conductor_stats st;
        CHECK(conductor_run(NULL, state, fake_task, NULL, &st) == -1);
    }

    /* 首轮：3 个档位全部执行 */
    {
        conductor_stats st;
        probe_ctx ctx = {0, {0}};
        (void)remove(state);
        CHECK(conductor_run("testdata/protocols_ok.jsonl", state, fake_task, &ctx, &st) == 0);
        CHECK(st.total == 3);
        CHECK(st.executed == 3);
        CHECK(st.skipped == 0);
        CHECK(ctx.calls == 3);
    }

    /* 第二轮：全部跳过（断点续跑生效） */
    {
        conductor_stats st;
        probe_ctx ctx = {0, {0}};
        CHECK(conductor_run("testdata/protocols_ok.jsonl", state, fake_task, &ctx, &st) == 0);
        CHECK(st.executed == 0);
        CHECK(st.skipped == 3);
        CHECK(ctx.calls == 0);
    }

    /* 协议不一致：拒绝开跑，且不执行任何档位 */
    {
        conductor_stats st;
        probe_ctx ctx = {0, {0}};
        (void)remove(state);
        CHECK(conductor_run("testdata/protocols_bad.jsonl", state, fake_task, &ctx, &st) == -2);
        CHECK(ctx.calls == 0);
        CHECK(st.executed == 0);
    }

    /* 执行失败：不进状态文件，重跑仍会再试 */
    {
        conductor_stats st;
        probe_ctx ctx = {0, {0}};
        (void)remove(state);
        CHECK(conductor_run("testdata/protocols_ok.jsonl", state, failing_task, &ctx, &st) == 1);
        CHECK(st.failed == 3);
        CHECK(st.executed == 0);
        /* 重跑仍应全部重试 */
        CHECK(conductor_run("testdata/protocols_ok.jsonl", state, failing_task, &ctx, &st) == 1);
        CHECK(st.failed == 3);
    }

    (void)remove(state);
    TEST_END();
}
