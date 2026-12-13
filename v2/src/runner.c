/* runner.c —— 子进程执行 */
#define _POSIX_C_SOURCE 200809L

#include "runner.h"
#include "sysadapter.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>

/* 把 path 打开成可写的 fd；失败返回 -1 */
static int open_out(const char *path)
{
    if (path == NULL)
    {
        return open("/dev/null", O_WRONLY);
    }
    return open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
}

int runner_exec(const char *const argv[], const char *out_path,
                const char *err_path, int timeout_ms, runner_result *res)
{
    pid_t pid = -1;
    long long t0 = 0;
    int out_fd = -1;
    int err_fd = -1;
    int status = 0;

    if (argv == NULL || argv[0] == NULL)
    {
        return -1;
    }

    if (res != NULL)
    {
        res->exit_code = -1;
        res->timed_out = 0;
        res->elapsed_ms = 0;
    }

    out_fd = open_out(out_path);
    err_fd = open_out(err_path);
    if (out_fd < 0 || err_fd < 0)
    {
        if (out_fd >= 0) { (void)close(out_fd); }
        if (err_fd >= 0) { (void)close(err_fd); }
        LOGW("runner_exec: 打不开输出文件");
        return -1;
    }

    t0 = sa_now_us();

    pid = fork();
    if (pid < 0)
    {
        LOGW("runner_exec: fork 失败（errno=%d）", errno);
        (void)close(out_fd);
        (void)close(err_fd);
        return -1;
    }

    if (pid == 0)
    {
    /* 子进程 */
    /*重定向 */
    if (dup2(out_fd, STDOUT_FILENO) < 0 ||
        dup2(err_fd, STDERR_FILENO) < 0)
        {
            _exit(126);   /* 重定向都失败，直接退 */
        }

    /*关掉不再需要的原 fd */
        (void)close(out_fd);
        (void)close(err_fd);

    /*执行目标程序 */
        execvp(argv[0], (char *const *)argv);

    /* 如果走到这里，说明 execvp 失败了 */
        fprintf(stderr, "runner_exec: 执行 %s 失败（errno=%d）\n", argv[0], errno);
        _exit(127);       /* 约定：127 表示 exec 失败 */
    }

    /* ===== 父进程 ===== */
    
    (void)close(out_fd);
    (void)close(err_fd);

    /*  等待与超时 */
    if (timeout_ms <= 0)
    {
        /* 阻塞等待 */
        (void)waitpid(pid, &status, 0);
    }
    else
    {
        /* 轮询等待 */
        for (;;)
        {
            pid_t w = waitpid(pid, &status, WNOHANG);

            if (w == pid)
            {
                break;          /* 子进程正常结束或被杀了 */
            }
            else if (w < 0)
            {
                /* waitpid 出错（比如被信号打断） */
                if (errno == EINTR) continue;
                break;
            }

            /* w == 0：子进程还活着，检查超时 */
            long elapsed = (long)((sa_now_us() - t0) / 1000);
            if (elapsed >= timeout_ms)
            {
                (void)kill(pid, SIGKILL);      /* 强杀 */
                (void)waitpid(pid, &status, 0); /* 回收僵尸 */
                if (res != NULL) res->timed_out = 1;
                break;
            }

            sa_sleep_ms(10);   /* 小睡 10ms 再查 */
        }
    }

    if (res != NULL)
    {
        res->elapsed_ms = (long)((sa_now_us() - t0) / 1000);

        if (res->timed_out)
        {
            res->exit_code = -1;              /* 被我方杀掉，无退出码可言 */
        }
        else if (WIFEXITED(status))
        {
            res->exit_code = WEXITSTATUS(status);   /* 正常退出：如实反映 */
        }
        else
        {
            res->exit_code = -1;              /* 被信号终止 */
        }
    }
    return 0;
}
