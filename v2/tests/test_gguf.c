/* test_gguf.c —— M6b：GGUF 头部与张量构成扫描
 *
 * 测试用文件 testdata/gguf_min.gguf 由脚本生成：
 *   版本 3、2 个张量、3 条元数据（含一条 int32 数组，用于验证递归跳过）
 *   张量 1：Q4_K  256×256
 *   张量 2：Q8_0  128×256
 */
#include "../src/gguf.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    TEST_BEGIN("gguf");

    /* 类型名与比特数 */
    {
        CHECK(strcmp(gguf_type_name(12), "Q4_K") == 0);
        CHECK(strcmp(gguf_type_name(8), "Q8_0") == 0);
        CHECK(strcmp(gguf_type_name(0), "F32") == 0);
        CHECK(strcmp(gguf_type_name(9999), "UNKNOWN") == 0);

        CHECK(gguf_bits_per_weight(12) > 4.4 && gguf_bits_per_weight(12) < 4.6);   /* Q4_K */
        CHECK(gguf_bits_per_weight(8) > 8.4 && gguf_bits_per_weight(8) < 8.6);     /* Q8_0 */
        CHECK(gguf_bits_per_weight(0) == 32.0);
        CHECK(gguf_bits_per_weight(9999) == 0.0);
    }

    /* 参数与错误文件 */
    {
        gguf_report r;
        CHECK(gguf_scan(NULL, &r) == -1);
        CHECK(gguf_scan("testdata/no_such.gguf", &r) == -1);
    }

    /* 正常扫描 */
    {
        gguf_report r;
        int rc = gguf_scan("testdata/gguf_min.gguf", &r);
        CHECK(rc == 0);
        CHECK(r.version == 3);
        CHECK(r.n_tensors == 2);
        CHECK(r.n_kv == 3);
        CHECK(r.n_type_kinds == 2);          /* Q4_K 与 Q8_0 两类 */

        /* 元素总数：256*256 + 128*256 = 65536 + 32768 = 98304 */
        CHECK(r.total_elements > 98303.0 && r.total_elements < 98305.0);
        CHECK(r.total_bytes > 0.0);
    }

    TEST_END();
}
