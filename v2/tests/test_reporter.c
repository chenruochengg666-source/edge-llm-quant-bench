/* test_reporter.c —— M2 的单元测试（jsonl 解析 + CSV/MD 输出） */
#include "../src/jsonl.h"
#include "../src/reporter.h"
#include "../src/record.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>

static const char *LINE_1 =
    "{\"model_id\":\"llama-3.2-1b\",\"quant_level\":\"Q4_K_M\",\"item_id\":0,"
    "\"prediction\":\"B\",\"ground_truth\":\"B\",\"score\":1,"
    "\"protocol_version\":\"p2-20261201\",\"seed\":1234,\"timestamp\":1765500000}";

int main(void)
{
    TEST_BEGIN("jsonl");

    /* 单字段读取 */
    {
        char buf[32];
        CHECK(jsonl_get_str(LINE_1, "model_id", buf, (int)sizeof buf) == 1);
        CHECK(strcmp(buf, "llama-3.2-1b") == 0);
    }
    {
        char buf[16];
        CHECK(jsonl_get_str(LINE_1, "quant_level", buf, (int)sizeof buf) == 1);
        CHECK(strcmp(buf, "Q4_K_M") == 0);
    }
    {
        double v = -1.0;
        CHECK(jsonl_get_num(LINE_1, "seed", &v) == 1);
        CHECK(v == 1234.0);
    }
    /* 不存在的 key */
    {
        char buf[16];
        CHECK(jsonl_get_str(LINE_1, "no_such_key", buf, (int)sizeof buf) == 0);
    }
    /* 整行解析 */
    {
        Record r;
        memset(&r, 0, sizeof r);
        CHECK(jsonl_parse_line(LINE_1, &r) == 1);
        CHECK(strcmp(r.model_id, "llama-3.2-1b") == 0);
        CHECK(strcmp(r.quant_level, "Q4_K_M") == 0);
        CHECK(r.item_id == 0);
        CHECK(strcmp(r.prediction, "B") == 0);
        CHECK(strcmp(r.ground_truth, "B") == 0);
        CHECK(r.score == 1.0);
        CHECK(r.seed == 1234);
        CHECK(record_is_valid(&r) == 1);
    }
    /* 缺必需字段应失败 */
    {
        const char *bad = "{\"model_id\":\"x\"}";
        Record r;
        memset(&r, 0, sizeof r);
        CHECK(jsonl_parse_line(bad, &r) == 0);
    }

    TEST_BEGIN("reporter");
    {
        Record recs[4];
        long n = reporter_read_jsonl("testdata/sample.jsonl", recs, 4);
        CHECK(n == 3);
        CHECK(strcmp(recs[2].prediction, "A, because") == 0);   /* 含逗号，测转义 */

        FILE *fp = tmpfile();
        CHECK(fp != NULL);
        if (fp != NULL)
        {
            CHECK(reporter_write(fp, REPORTER_CSV, recs, n) == 0);
            (void)fclose(fp);
        }
        fp = tmpfile();
        if (fp != NULL)
        {
            CHECK(reporter_write(fp, REPORTER_MD, recs, n) == 0);
            (void)fclose(fp);
        }
    }

    TEST_END();
}
