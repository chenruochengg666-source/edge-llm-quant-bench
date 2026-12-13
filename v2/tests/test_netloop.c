/* test_netloop.c —— M5b-1：单连接收发与延迟测量
 *
 * 做法：父进程 fork 一个子进程当 echo 服务器（accept 一次、回写收到的内容），
 *       父进程用 netloop_once 连上去发一句、收一句，测 RTT。
 * 这样不需要任何外部服务，测试自成闭环。
 */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE 1

#include "../src/netloop.h"
#include "assert.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <time.h>

#define TEST_PORT 18080

/* 固定响应：带 \r\n\r\n，满足被测端"响应已完整"的判据 */
static const char *const HTTP_RESP =
    "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok";

/* 子进程：监听一次、accept、回写 */
static void run_echo_server(int port)
{
    int ls = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr;
    int one = 1;

    if (ls < 0) { _exit(1); }
    (void)setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, (socklen_t)sizeof one);

    (void)memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((unsigned short)port);

    if (bind(ls, (struct sockaddr *)&addr, (socklen_t)sizeof addr) != 0) { _exit(2); }
    if (listen(ls, 4) != 0) { _exit(3); }

    for (;;)
    {
        int cs = accept(ls, NULL, NULL);
        char buf[512];
        ssize_t n = 0;

        if (cs < 0) { _exit(4); }
        /* 该连接上持续响应：每收到一次请求就回一个固定 HTTP 响应 */
        for (;;)
        {
            n = recv(cs, buf, sizeof buf, 0);
            if (n <= 0) { break; }
            (void)send(cs, HTTP_RESP, strlen(HTTP_RESP), 0);
        }
        (void)close(cs);
    }
}

int main(void)
{
    pid_t pid = -1;
    long long rtt = 0;

    TEST_BEGIN("netloop");

    /* 参数检查 */
    CHECK(netloop_once(NULL, TEST_PORT, "x", 100, &rtt) == -1);
    CHECK(netloop_once("127.0.0.1", 0, "x", 100, &rtt) == -1);
    CHECK(netloop_once("127.0.0.1", TEST_PORT, "x", 100, NULL) == -1);

    /* 起 echo 服务器 */
    pid = fork();
    CHECK(pid >= 0);
    if (pid == 0)
    {
        run_echo_server(TEST_PORT);   /* 不返回 */
        _exit(0);
    }
    {
        struct timespec ts;
        ts.tv_sec = 0;
        ts.tv_nsec = 200 * 1000 * 1000L;   /* 200 ms，等服务器 bind 好 */
        (void)nanosleep(&ts, NULL);
    }

    /* 正常一次往返 */
    {
        long long r = 0;
        int rc = netloop_once("127.0.0.1", TEST_PORT, "ping\n", 1000, &r);
        CHECK(rc == 0);
        CHECK(r > 0);
        CHECK(r < 500000);            /* 本地回环应远小于 0.5 秒 */
    }

    /* 连不上的端口：应失败而不是挂住 */
    {
        long long r = 0;
        CHECK(netloop_once("127.0.0.1", 1, "x", 300, &r) == -1);
    }

    /* epoll 版：4 连接 × 2 请求，应全部成功 */
    {
        const char *const req = "GET /x HTTP/1.1\r\nHost: t\r\n\r\n";
        netloop_cfg cfg;
        netloop_result res;
        hist_t h;

        cfg.conns = 4;
        cfg.req_per_conn = 2;
        cfg.req = req;
        cfg.timeout_ms = 2000;

        hist_init(&h);
        CHECK(netloop_bench("127.0.0.1", TEST_PORT, &cfg, &h, &res) == 0);
        CHECK(res.ok == 8);
        CHECK(res.fail == 0);
        CHECK(h.total == 8);
        CHECK(hist_percentile(&h, 0.5) > 0);
    }

    if (pid > 0)
    {
        (void)kill(pid, SIGKILL);
        (void)waitpid(pid, NULL, 0);
    }

    TEST_END();
}
