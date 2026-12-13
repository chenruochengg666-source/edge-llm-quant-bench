/* test_memprobe.c —— M4：内存三元组采样 */
#define _POSIX_C_SOURCE 200809L

#include "../src/mem_probe.h"
#include "../src/sysadapter.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    TEST_BEGIN("memprobe");

    /* 单次读取：三元组的关系必须成立 */
    {
        sa_meminfo_t m;
        CHECK(sa_meminfo(0, &m) == 0);
        CHECK(m.vmsize_mib > 0.0);
        CHECK(m.rss_mib > 0.0);
        CHECK(m.vmsize_mib >= m.rss_mib);   /* 虚拟空间不小于驻留 */
        CHECK(m.swap_mib >= 0.0);
    }

    /* 不存在的 pid：应失败 */
    {
        sa_meminfo_t m;
        CHECK(sa_meminfo(99999999L, &m) == -1);
    }

    /* 参数检查 */
    CHECK(mem_probe_sample(0, 10.0, 0, NULL, NULL) == -1);
    CHECK(mem_probe_sample(0, 0.0, 5, NULL, NULL) == -1);

    /* 采样 5 次，20ms 间隔 */
    {
        mem_probe_stats st;
        int rc = mem_probe_sample(0, 20.0, 5, NULL, &st);
        CHECK(rc == 0);
        CHECK(st.count == 5);
        CHECK(st.peak_rss_mib > 0.0);
        CHECK(st.peak_vmsize_mib >= st.peak_rss_mib);
        CHECK(st.mean_ms > 0.0);
        CHECK(st.saw_swap == 0 || st.saw_swap == 1);
    }

    /* CSV 表头与行数 */
    {
        FILE *fp = tmpfile();
        CHECK(fp != NULL);
        if (fp != NULL)
        {
            mem_probe_stats st;
            char buf[256];
            int lines = 0;

            CHECK(mem_probe_sample(0, 10.0, 3, fp, &st) == 0);
            rewind(fp);
            if (fgets(buf, (int)sizeof buf, fp) != NULL)
            {
                CHECK(strncmp(buf, "t_ms,vmsize_mib,rss_mib,swap_mib", 32) == 0);
            }
            lines = 1;
            while (fgets(buf, (int)sizeof buf, fp) != NULL)
            {
                lines++;
            }
            CHECK(lines == 4);   /* 表头 + 3 行数据 */
            (void)fclose(fp);
        }
    }

    TEST_END();
}
