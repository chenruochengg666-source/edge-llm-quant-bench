/* sysadapter.c —— Linux 侧实现（Windows 分支等 M1 之后再补） */
#define _POSIX_C_SOURCE 200809L

#include "sysadapter.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>   /* sysconf / nanosleep */

#if defined(__linux__) || defined(__WSL2__)
  #define SA_LINUX 1
#else
  #define SA_LINUX 0
#endif

static int g_warned = 0;

long long sa_now_us(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    {
        if (!g_warned) { LOGW("sa_now_us: clock_gettime 失败，回退到 0"); g_warned = 1; }
        return 0;
    }
    return (long long)ts.tv_sec * 1000000LL + (long long)(ts.tv_nsec / 1000);
}

double sa_rss_mib(long pid)
{
#if SA_LINUX
    char path[64];
    char buf[4096];
    FILE *fp = NULL;

    if (pid == 0)
    {
        if (snprintf(path, sizeof path, "/proc/self/status") >= (int)sizeof path)
        {
            return -1.0;
        }
    }
    else
    {
        if (snprintf(path, sizeof path, "/proc/%ld/status", pid) >= (int)sizeof path)
        {
            return -1.0;
        }
    }

    fp = fopen(path, "r");
    if (fp == NULL)
    {
        return -1.0;
    }

    /* VmRSS 行的单位是 kB */
    while (fgets(buf, (int)sizeof buf, fp) != NULL)
    {
        long kb = 0;
        if (sscanf(buf, "VmRSS: %ld kB", &kb) == 1)
        {
            (void)fclose(fp);
            return (double)kb / 1024.0;
        }
    }
    (void)fclose(fp);
    return -1.0;
#else
    (void)pid;
    return -1.0;   /* M1 之后再补 Windows 分支 */
#endif
}

long long sa_page_faults(void)
{
#if SA_LINUX
    char buf[1024];
    FILE *fp = fopen("/proc/self/stat", "r");

    if (fp == NULL)
    {
        return -1;
    }
    if (fgets(buf, (int)sizeof buf, fp) == NULL)
    {
        (void)fclose(fp);
        return -1;
    }
    (void)fclose(fp);

    /* /proc/self/stat 的第 2 个字段 comm 含在括号里且可能含空格，
       所以从最后一个 ')' 之后开始按空白切分：之后的第 1 个 token 是字段 3。 */
    {
        char *p = strrchr(buf, ')');
        int field = 0;
        char *q = NULL;

        if (p == NULL)
        {
            return -1;
        }
        p++;
        field = 3;
        q = p;
        while (*q != '\0' && field <= 10)
        {
            char *tok = NULL;
            char *end = NULL;

            while (*q == ' ')
            {
                q++;
            }
            if (*q == '\0')
            {
                return -1;
            }
            tok = q;
            while (*q != ' ' && *q != '\0')
            {
                q++;
            }
            if (field == 10)
            {
                long long v = strtoll(tok, &end, 10);
                if (end == tok)
                {
                    return -1;
                }
                return v;
            }
            field++;
        }
    }
    return -1;
#else
    return -1;
#endif
}

int sa_cpu_count(void)
{
#if SA_LINUX
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1)
    {
        return 1;
    }
    return (int)n;
#else
    return 1;
#endif
}

void sa_sleep_ms(long ms)
{
    if (ms <= 0)
    {
        return;
    }
#if SA_LINUX
    {
        struct timespec req;
        req.tv_sec = ms / 1000;
        req.tv_nsec = (ms % 1000) * 1000000L;
        (void)nanosleep(&req, NULL);
    }
#else
    /* M1 之后再补 Sleep() */
#endif
}

int sa_meminfo(long pid, sa_meminfo_t *out)
{
#if SA_LINUX
    char path[64];
    char buf[4096];
    FILE *fp = NULL;
    int got_size = 0;
    int got_rss = 0;
    int got_swap = 0;

    if (out == NULL) return -1;
    out->vmsize_mib = 0.0;
    out->rss_mib = 0.0;
    out->swap_mib = 0.0;

    if (pid == 0) {
        if (snprintf(path, sizeof path, "/proc/self/status") >= (int)sizeof path) return -1;
    } else {
        if (snprintf(path, sizeof path, "/proc/%ld/status", pid) >= (int)sizeof path) return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) return -1;

    /* 逐行扫描 */
    while (fgets(buf, (int)sizeof buf, fp) != NULL) {
        long kb = 0;
        
        if (sscanf(buf, "VmSize: %ld kB", &kb) == 1) {
            out->vmsize_mib = (double)kb / 1024.0;
            got_size = 1;
        } else if (sscanf(buf, "VmRSS: %ld kB", &kb) == 1) {
            out->rss_mib = (double)kb / 1024.0;
            got_rss = 1;
        } else if (sscanf(buf, "VmSwap: %ld kB", &kb) == 1) {
            out->swap_mib = (double)kb / 1024.0;
            got_swap = 1;
        }

        /* 三个都找到了，提前收工 */
        if (got_size && got_rss && got_swap) {
            break;
        }
    }

    (void)fclose(fp);
    return (got_size && got_rss && got_swap) ? 0 : -1;
#else
    (void)pid; (void)out;
    return -1;   /* Windows 分支留到后续 */
#endif
}

const char *sa_platform(void)
{
#if SA_LINUX
    #if defined(__x86_64__)
        return "linux-x86_64";
    #elif defined(__aarch64__)
        return "linux-aarch64";
    #else
        return "linux-unknown";
    #endif
#else
    return "unknown";
#endif
}
