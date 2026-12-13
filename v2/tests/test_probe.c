/* test_probe.c —— probe 的单元测试 */
#define _POSIX_C_SOURCE 200809L

#include "../src/probe.h"
#include "assert.h"

int main(void)
{
    TEST_BEGIN("probe");

    /* 参数检查 */
    CHECK(probe_sample(10.0, 0, NULL, NULL) == -1);
    CHECK(probe_sample(0.0, 5, NULL, NULL) == -1);

    /* 正常采样 5 次，20ms 间隔 */
    {
        probe_stats st;
        int rc = probe_sample(20.0, 5, NULL, &st);
        CHECK(rc == 0);
        CHECK(st.count == 5);
        CHECK(st.target_ms == 20.0);
        CHECK(st.mean_ms > 0.0);
        CHECK(st.stddev_ms >= 0.0);
        CHECK(st.min_ms > 0.0);
        CHECK(st.max_ms >= st.min_ms);
    }

    TEST_END();
}
