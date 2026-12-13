/* test_pplparse.c —— PPL 输出解析 */
#include "../src/ppl_parse.h"
#include "assert.h"

#include <stdio.h>

int main(void)
{
    TEST_BEGIN("pplparse");

    /* 单行：带误差 */
    {
        ppl_result r;
        CHECK(ppl_parse_line("Final estimate: PPL = 4.8701 +/- 0.02431", &r) == 1);
        CHECK(r.found == 1);
        CHECK(r.ppl > 4.86 && r.ppl < 4.88);
        CHECK(r.ppl_err > 0.02 && r.ppl_err < 0.03);
    }

    /* 单行：只有 PPL */
    {
        ppl_result r;
        CHECK(ppl_parse_line("Final estimate: PPL = 6.5000", &r) == 1);
        CHECK(r.ppl > 6.49 && r.ppl < 6.51);
        CHECK(r.ppl_err == 0.0);
    }

    /* 无关行 */
    {
        ppl_result r;
        CHECK(ppl_parse_line("[1]15.258,[2]14.771", &r) == 0);
        CHECK(ppl_parse_line("", &r) == 0);
    }

    /* 文件解析：取最后一条 */
    {
        ppl_result r;
        FILE *fp = fopen("testdata/ppl_sample.txt", "w");
        CHECK(fp != NULL);
        if (fp != NULL)
        {
            (void)fputs("[1]15.258,[2]14.771\n", fp);
            (void)fputs("Final estimate: PPL = 9.9999 +/- 0.1\n", fp);
            (void)fputs("Final estimate: PPL = 4.8701 +/- 0.02431\n", fp);
            (void)fclose(fp);
        }
        CHECK(ppl_parse_file("testdata/ppl_sample.txt", &r) == 0);
        CHECK(r.ppl > 4.86 && r.ppl < 4.88);
    }

    /* 文件不存在 */
    {
        ppl_result r;
        CHECK(ppl_parse_file("testdata/no_such_ppl.txt", &r) == -1);
    }

    (void)remove("testdata/ppl_sample.txt");
    TEST_END();
}
