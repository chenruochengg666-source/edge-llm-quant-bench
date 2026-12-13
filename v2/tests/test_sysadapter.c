/* test_sysadapter.c —— sysadapter 五函数的单元测试 */
#define _POSIX_C_SOURCE 200809L

#include "../src/sysadapter.h"
#include "assert.h"

int main(void)
{
    TEST_BEGIN("sysadapter");

    CHECK(sa_cpu_count() >= 1);
    CHECK(sa_platform() != NULL);

    {
        long long t0 = sa_now_us();
        CHECK(t0 > 0);
        sa_sleep_ms(5);
        CHECK(sa_now_us() > t0);
    }

    CHECK(sa_rss_mib(0) > 0.0);
    CHECK(sa_page_faults() >= 0);

    TEST_END();
}
