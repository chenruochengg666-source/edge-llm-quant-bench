/* test_protocol.c —— M3a 协议校验的单元测试 */
#include "../src/protocol.h"
#include "../src/conductor.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    TEST_BEGIN("protocol");

    /* 参数检查 */
    {
        ProtocolReport rep;
        ProtocolSpec one = {0};
        CHECK(protocol_validate(NULL, 1, &rep) == -1);
        CHECK(protocol_validate(&one, 0, &rep) == -1);
        CHECK(protocol_validate(&one, 1, &rep) == 0);   /* 单档位视为通过 */
    }

    /* 一致的一批：差异应为 0 */
    {
        ProtocolSpec specs[8];
        ProtocolReport rep;
        long n = conductor_load_specs("testdata/protocols_ok.jsonl", specs, 8);
        CHECK(n == 3);
        CHECK(protocol_validate(specs, n, &rep) == 0);
        CHECK(rep.n_diff == 0);
    }

    /* 不一致的一批：max_tokens 与 seed 两处不同 */
    {
        ProtocolSpec specs[8];
        ProtocolReport rep;
        long n = conductor_load_specs("testdata/protocols_bad.jsonl", specs, 8);
        CHECK(n == 2);
        CHECK(protocol_validate(specs, n, &rep) >= 2);
        CHECK(strstr(rep.msg, "max_tokens") != NULL);
        CHECK(strstr(rep.msg, "seed") != NULL);
        /* 可解释性：报告里必须说明"哪两个档位"，不能只有字段名 */
        CHECK(strstr(rep.msg, "llama-3.2-1b/Q4_K_M") != NULL);
        CHECK(strstr(rep.msg, "qwen2.5-0.5b/Q8_0") != NULL);
        /* threads 也是协议字段：实测同一模型仅改线程数即可使吞吐相差数十倍 */
        CHECK(strstr(rep.msg, "threads") != NULL);
    }

    /* 新增 5 字段（2026-12-17）：instruction 不同必须被拦住 */
    {
        ProtocolSpec specs[8];
        ProtocolReport rep;
        long n = conductor_load_specs("testdata/protocols_bad_instruction.jsonl", specs, 8);
        CHECK(n == 2);
        CHECK(protocol_validate(specs, n, &rep) >= 1);
        CHECK(strstr(rep.msg, "instruction") != NULL);
    }

    /* 缺 threads 的配置行应被跳过（threads 为必需字段） */
    {
        ProtocolSpec specs[8];
        long n = conductor_load_specs("testdata/protocols_no_threads.jsonl", specs, 8);
        CHECK(n == 0);
    }

    TEST_END();
}
