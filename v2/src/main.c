/* main.c —— V2.0 命令行入口（M0 骨架阶段：只做自检与版本输出） */
#define _POSIX_C_SOURCE 200809L

#include "sysadapter.h"
#include "probe.h"
#include "reporter.h"
#include "protocol.h"
#include "conductor.h"
#include "mem_probe.h"
#include "ppl_parse.h"
#include "netloop.h"
#include "hist.h"
#include "gguf.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>   /* atof / atol */

#define V2_VERSION "0.1.0-m0"

static void print_help(const char *argv0)
{
    (void)printf("用法: %s [选项]\n\n", argv0);
    (void)printf("选项:\n");
    (void)printf("  --version      打印版本并退出\n");
    (void)printf("  --selftest     跑一次平台适配自检并退出\n");
    (void)printf("  --probe [ms] [n] 按 ms 毫秒间隔采 n 次 RSS，输出 CSV（默认 100 20）\n");
    (void)printf("  --report <file.jsonl> [csv|md]  把 JSONL 记录聚合成 CSV 或 Markdown\n");
    (void)printf("  --check <protocols.jsonl>       协议一致性校验（不一致则退出码 2）\n");
    (void)printf("  --memprobe [pid] [ms] [n]       内存三元组采样（VmSize/VmRSS/VmSwap），默认 0 100 10\n");
    (void)printf("  --ppl <logfile>                 解析 llama-perplexity 输出，取最终 PPL\n");
    (void)printf("  --bench <host> <port> [conns] [reqs]  并发压测（默认 8 2，请求为 GET /health）\n");
    (void)printf("  --gguf <model.gguf>             扫描 GGUF 张量构成，报告各类型占比\n");
    (void)printf("  -h, --help     显示本帮助\n");
}

static int do_selftest(void)
{
    long long t0 = sa_now_us();
    double rss0 = sa_rss_mib(0);
    long long pf0 = sa_page_faults();

    LOGI("platform      : %s", sa_platform());
    LOGI("cpu_count     : %d", sa_cpu_count());
    LOGI("monotonic_us  : %lld", t0);
    LOGI("rss_mib(self) : %.1f", rss0);
    LOGI("page_faults   : %lld", pf0);

    if (rss0 < 0.0)
    {
        LOGW("自检失败：读不到 RSS");
        return 1;
    }

    sa_sleep_ms(10);
    {
        long long t1 = sa_now_us();
        long long dt = t1 - t0;
        LOGI("sleep 10ms    : 实测 %lld us", dt);
        if (dt <= 0)
        {
            LOGW("自检失败：单调时钟没有前进");
            return 1;
        }
    }

    LOGI("selftest      : OK");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        print_help(argv[0]);
        return 0;
    }

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--version") == 0)
        {
            LOGI("v2 %s", V2_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--selftest") == 0)
        {
            return do_selftest();
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0)
        {
            print_help(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "--gguf") == 0)
        {
            gguf_report g;
            long k = 0;

            if (i + 1 >= argc)
            {
                LOGW("--gguf 需要 .gguf 路径");
                return 2;
            }
            if (gguf_scan(argv[i + 1], &g) != 0)
            {
                LOGW("--gguf: 扫描失败");
                return 1;
            }
            LOGW("gguf v%u：%lld 个张量、%lld 条元数据、%ld 种类型",
                 g.version, g.n_tensors, g.n_kv, g.n_type_kinds);
            LOGI("type,n_tensors,bytes_MiB,percent_bytes");
            for (k = 0; k < g.n_type_kinds; k++)
            {
                double pct = (g.total_bytes > 0.0)
                           ? (g.kinds[k].bytes / g.total_bytes * 100.0) : 0.0;
                LOGI("%s,%ld,%.2f,%.1f",
                     gguf_type_name(g.kinds[k].type_id),
                     g.kinds[k].n_tensors,
                     g.kinds[k].bytes / (1024.0 * 1024.0),
                     pct);
            }
            LOGW("合计 %.1f MiB（按 bits/weight 折算）", g.total_bytes / (1024.0 * 1024.0));
            return 0;
        }
        if (strcmp(argv[i], "--bench") == 0)
        {
            netloop_cfg cfg;
            netloop_result res;
            hist_t h;
            long conns = 8;
            long reqs  = 2;
            const char *req = "GET /health HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n";

            if (i + 2 >= argc)
            {
                LOGW("--bench 需要 <host> <port>");
                return 2;
            }
            if (i + 3 < argc) { conns = atol(argv[i + 3]); }
            if (i + 4 < argc) { reqs  = atol(argv[i + 4]); }

            cfg.conns = (int)conns;
            cfg.req_per_conn = (int)reqs;
            cfg.req = req;
            cfg.timeout_ms = 5000;

            hist_init(&h);
            if (netloop_bench(argv[i + 1], (int)atol(argv[i + 2]), &cfg, &h, &res) != 0)
            {
                LOGW("--bench 失败");
                return 1;
            }
            LOGW("连接 %ld × 每连接 %ld 请求：成功 %ld，失败 %ld", conns, reqs, res.ok, res.fail);
            LOGI("延迟 p50=%lld us  p95=%lld us  p99=%lld us  均值=%.0f us",
                 hist_percentile(&h, 0.50), hist_percentile(&h, 0.95),
                 hist_percentile(&h, 0.99), hist_mean(&h));
            return 0;
        }
        if (strcmp(argv[i], "--ppl") == 0)
        {
            ppl_result pr;

            if (i + 1 >= argc)
            {
                LOGW("--ppl 需要日志文件路径");
                return 2;
            }
            if (ppl_parse_file(argv[i + 1], &pr) != 0)
            {
                LOGW("--ppl: %s 中未找到 \"Final estimate\" 行", argv[i + 1]);
                return 1;
            }
            LOGI("ppl=%.6f err=%.6f", pr.ppl, pr.ppl_err);
            return 0;
        }
        if (strcmp(argv[i], "--memprobe") == 0)
        {
            long   pid  = 0;
            double ms   = 100.0;
            long   n    = 10;
            mem_probe_stats st;

            if (i + 1 < argc) { pid = atol(argv[i + 1]); }
            if (i + 2 < argc) { ms  = atof(argv[i + 2]); }
            if (i + 3 < argc) { n   = atol(argv[i + 3]); }

            if (mem_probe_sample(pid, ms, n, stdout, &st) != 0)
            {
                return 1;
            }
            LOGW("采样 %ld 点，目标 %.1f ms，实测 %.2f ± %.2f ms；峰值 VmSize %.1f / RSS %.1f MiB；swap=%s",
                 st.count, st.target_ms, st.mean_ms, st.stddev_ms,
                 st.peak_vmsize_mib, st.peak_rss_mib, st.saw_swap ? "出现过" : "无");
            return 0;
        }
        if (strcmp(argv[i], "--check") == 0)
        {
            ProtocolSpec specs[64];
            ProtocolReport rep;
            long n;
            int d;

            if (i + 1 >= argc)
            {
                LOGW("--check 需要配置文件路径");
                return 2;
            }
            n = conductor_load_specs(argv[i + 1], specs, 64);
            if (n < 0)
            {
                DIE("打开 %s 失败", argv[i + 1]);
            }
            d = protocol_validate(specs, n, &rep);
            if (d < 0)
            {
                LOGW("--check 参数非法");
                return 2;
            }
            LOGW("读到 %ld 个档位", n);
            if (d == 0)
            {
                LOGI("[协议校验] 通过：%ld 个档位参数一致", n);
                return 0;
            }
            LOGI("[协议校验] 失败：%d 处不一致", rep.n_diff);
            (void)fputs(rep.msg, stdout);
            return 2;
        }
        if (strcmp(argv[i], "--report") == 0)
        {
            Record recs[256];
            long n;
            reporter_format fmt = REPORTER_CSV;

            if (i + 1 >= argc)
            {
                LOGW("--report 需要文件路径");
                return 2;
            }
            if (i + 2 < argc && strcmp(argv[i + 2], "md") == 0)
            {
                fmt = REPORTER_MD;
            }
            n = reporter_read_jsonl(argv[i + 1], recs, 256);
            if (n < 0)
            {
                DIE("打开 %s 失败", argv[i + 1]);
            }
            LOGW("读到 %ld 条记录", n);
            return reporter_write(stdout, fmt, recs, n) == 0 ? 0 : 1;
        }
        if (strcmp(argv[i], "--probe") == 0)
        {
            double ms = 100.0;
            long   n  = 20;
            probe_stats st;

            if (i + 1 < argc) { ms = atof(argv[i + 1]); }
            if (i + 2 < argc) { n  = atol(argv[i + 2]); }

            if (probe_sample(ms, n, stdout, &st) != 0)
            {
                return 1;
            }
            LOGW("目标 %.1f ms，实测 %.2f ms ± %.2f（min %.2f / max %.2f）",
                 st.target_ms, st.mean_ms, st.stddev_ms, st.min_ms, st.max_ms);
            return 0;
        }
        LOGW("未知参数: %s", argv[i]);
        print_help(argv[0]);
        return 2;
    }
    return 0;
}
