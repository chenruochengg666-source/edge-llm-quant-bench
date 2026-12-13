/* netloop.h —— epoll 并发压测（M5b，骨架阶段）
 *
 * 目标：向一个推理服务（如 llama-server）发起 N 个并发连接、每连接若干请求，
 *       记录每个请求的往返延迟，汇总进直方图，给出 p50/p95/p99。
 *
 * 为什么必须 epoll：V1.0 用 Python 线程池，8 并发就到顶；
 * 而结论"64 并发下吞吐是否饱和"需要真正的事件驱动。
 */
#ifndef V2_NETLOOP_H
#define V2_NETLOOP_H

#include "hist.h"

typedef struct {
    int         conns;          /* 并发连接数 */
    int         req_per_conn;   /* 每连接请求数 */
    const char *req;            /* 请求文本（如 "GET /health HTTP/1.1\r\nHost: x\r\n\r\n"） */
    int         timeout_ms;     /* 单请求超时 */
} netloop_cfg;

typedef struct {
    long ok;      /* 成功请求数 */
    long fail;    /* 失败/超时请求数 */
} netloop_result;

/* 第一步（M5b-1）：单连接、阻塞式跑一次，测往返延迟。
 *   host/port  目标地址
 *   req        请求文本（可为 NULL 表示只连接不发送）
 *   timeout_ms 连接与读写的超时
 *   rtt_us     输出：从发出请求到收到首个响应字节的微秒数（req 为 NULL 时置 0）
 * 返回 0 成功；-1 失败（连接/发送/接收出错或超时）。
 */
int netloop_once(const char *host, int port, const char *req,
                 int timeout_ms, long long *rtt_us);

/* 返回 0 表示跑完（不代表全部成功，看 res）；-1 表示参数或环境错误。 */
int netloop_bench(const char *host, int port, const netloop_cfg *cfg,
                  hist_t *lat, netloop_result *res);

#endif /* V2_NETLOOP_H */
