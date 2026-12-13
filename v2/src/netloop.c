/* netloop.c —— epoll 并发压测（骨架：TODO 较多，M5b 逐步填） */
#define _POSIX_C_SOURCE 200809L

#include "netloop.h"
#include "sysadapter.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <sys/time.h>   /* struct timeval：SO_RCVTIMEO 需要 */
#include <netinet/tcp.h> /* TCP_NODELAY */

typedef enum {
    STATE_CONNECTING,
    STATE_SENDING,
    STATE_RECVING,
    STATE_CLOSED
} conn_state_t;

typedef struct {
    int fd;
    conn_state_t state;
    size_t sent;
    size_t recvd;
    long req_done;
    long long t_start_us;
    char recv_buf[1024];
} conn_ctx_t;

/* ---------- 第一步：单连接、阻塞式（M5b-1） ---------- */
int netloop_once(const char *host, int port, const char *req,
                 int timeout_ms, long long *rtt_us)
{
    int fd = -1;
    struct sockaddr_in addr;
    char buf[1024];
    long long t0 = 0;
    ssize_t n = 0;

    if (host == NULL || port <= 0 || timeout_ms <= 0 || rtt_us == NULL)
    {
        return -1;
    }
    *rtt_us = 0;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        LOGW("netloop_once: socket 失败");
        return -1;
    }

    /* 读写超时：用 SO_RCVTIMEO / SO_SNDTIMEO，避免永久阻塞 */
    {
        struct timeval tv;
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, (socklen_t)sizeof tv);
        (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, (socklen_t)sizeof tv);
    }

    (void)memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1)
    {
        LOGW("netloop_once: 地址无效 %s", host);
        (void)close(fd);
        return -1;
    }

    if (connect(fd, (struct sockaddr *)&addr, (socklen_t)sizeof addr) != 0)
    {
        LOGW("netloop_once: 连接 %s:%d 失败", host, port);
        (void)close(fd);
        return -1;
    }

    /* 关掉 Nagle：小请求 + 小响应走本地回环时，Nagle 与延迟 ACK
       叠加会把 RTT 拖到几十毫秒（典型 40 ms），测出来的不是真实服务延迟。 */
    {
        int one = 1;
        (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, (socklen_t)sizeof one);
    }

    if (req == NULL)
    {
        (void)close(fd);
        return 0;   /* 只测连接 */
    }

    t0 = sa_now_us();
    n = send(fd, req, strlen(req), 0);
    if (n != (ssize_t)strlen(req))
    {
        LOGW("netloop_once: 发送不完整（%ld/%ld）", (long)n, (long)strlen(req));
        (void)close(fd);
        return -1;
    }

    n = recv(fd, buf, sizeof buf, 0);
    if (n <= 0)
    {
        LOGW("netloop_once: 未收到响应（n=%ld）", (long)n);
        (void)close(fd);
        return -1;
    }

    *rtt_us = sa_now_us() - t0;
    (void)close(fd);
    return 0;
}

int netloop_bench(const char *host, int port, const netloop_cfg *cfg,
                  hist_t *lat, netloop_result *res)
{
    int epfd = -1;

    if (host == NULL || cfg == NULL || lat == NULL || res == NULL)
    {
        return -1;
    }
    if (cfg->conns <= 0 || cfg->req_per_conn <= 0 || cfg->req == NULL)
    {
        LOGW("netloop_bench: 参数不合法");
        return -1;
    }

    /* 结果必须清零：若不初始化，调用者拿到的是栈垃圾 */
    res->ok = 0;
    res->fail = 0;

    epfd = epoll_create1(0);
    if (epfd < 0) return -1;

    struct epoll_event ev;
    struct epoll_event *events = calloc((size_t)cfg->conns, sizeof(struct epoll_event));
    conn_ctx_t *ctxs = calloc((size_t)cfg->conns, sizeof(conn_ctx_t));

    if (events == NULL || ctxs == NULL)
    {
        free(events);
        free(ctxs);
        (void)close(epfd);
        LOGW("netloop_bench: 内存分配失败");
        return -1;
    }
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    inet_pton(AF_INET, host, &addr.sin_addr);

    long connected = 0;
    long finished = 0;

    for (int i = 0; i < cfg->conns; i++) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        fcntl(fd, F_SETFL, O_NONBLOCK); /* 非阻塞 */
        
        {
            int one = 1;
            (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, (socklen_t)sizeof one);
        }
        ctxs[i].fd = fd;
        ctxs[i].state = STATE_CONNECTING;
        ctxs[i].req_done = 0;
        ctxs[i].sent = 0;
        ctxs[i].recvd = 0;
        ctxs[i].t_start_us = sa_now_us();

        /* 发起连接，非阻塞下大概率返回 EINPROGRESS */
        int rc = connect(fd, (struct sockaddr *)&addr, (socklen_t)sizeof addr);
        /* 非阻塞 connect 通常返回 -1 且 errno == EINPROGRESS，属正常；
           这里只检查“立即失败”的明显错误 */
        if (rc != 0 && errno != EINPROGRESS)
        {
            LOGW("netloop_bench: connect 立即失败（errno=%d）", errno);
            (void)close(fd);
            ctxs[i].state = STATE_CLOSED;
            res->fail++;
            finished++;
            continue;
        }
        
        /* 用水平触发（不加 EPOLLET）：ET 下必须读到 EAGAIN 为止，
           漏读一次就再也不会有事件，容易挂住。先用 LT 保证正确性。 */
        ev.events = EPOLLIN | EPOLLOUT;
        ev.data.u64 = (uint64_t)i; /* 用下标作为 user data，方便找回 ctx */
        epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev);
        connected++;
    }

    while (finished < cfg->conns) {
        /* 可以加个超时时间，比如 1000ms */
        int nfds = epoll_wait(epfd, events, cfg->conns, 1000);
        if (nfds < 0) {
            if (errno == EINTR) continue;
            break;
        }

        for (int k = 0; k < nfds; k++) {
            long idx = (long)events[k].data.u64;
            conn_ctx_t *c = &ctxs[idx];
            uint32_t mask = events[k].events;

            if (mask & (EPOLLERR | EPOLLHUP)) {
                (void)epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL);
                close(c->fd);
                c->state = STATE_CLOSED;
                res->fail++;
                finished++;
                continue;
            }

            if (c->state == STATE_CONNECTING) {
                int err = 0; socklen_t len = sizeof(err);
                getsockopt(c->fd, SOL_SOCKET, SO_ERROR, &err, &len);
                if (err == 0) {
                    c->state = STATE_SENDING;
                    c->t_start_us = sa_now_us(); /* 准备发请求 */
                } else {
                    /* 连不上 */
                    (void)epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL); close(c->fd); c->state = STATE_CLOSED; res->fail++; finished++;
                }
            }

            if (c->state == STATE_SENDING && (mask & EPOLLOUT)) {
                const char *req = cfg->req;
                size_t req_len = strlen(req);
                ssize_t n = send(c->fd, req + c->sent, req_len - c->sent, 0);
                if (n > 0) {
                    c->sent += (size_t)n;
                    if (c->sent == req_len) {
                        c->state = STATE_RECVING; /* 发完了 */
                        c->recvd = 0;
                    }
                } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                    (void)epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL); close(c->fd); c->state = STATE_CLOSED; res->fail++; finished++;
                }
            }

            if (c->state == STATE_RECVING && (mask & EPOLLIN)) {
                ssize_t n = recv(c->fd, c->recv_buf + c->recvd, sizeof(c->recv_buf) - 1 - c->recvd, 0);
                if (n > 0) {
                    c->recvd += (size_t)n;
                    c->recv_buf[c->recvd] = '\0';
                    
                    /* 判据：简单的 HTTP 响应，如果看到了 \r\n\r\n 或者收到了完整包 */
                    if (strstr(c->recv_buf, "\r\n\r\n") != NULL || n == 0) {
                        long long dt = sa_now_us() - c->t_start_us;
                        hist_add(lat, dt);
                        res->ok++;
                        c->req_done++;
                        
                        if (c->req_done < cfg->req_per_conn) {
                            /* 还没发够，重置状态继续发 */
                            c->state = STATE_SENDING;
                            c->sent = 0;
                            c->recvd = 0;
                            c->recv_buf[0] = '\0';   /* 必须清缓冲，否则旧响应的 \r\n\r\n 会误判本次已完成 */
                            c->t_start_us = sa_now_us();
                        } else {
                            (void)epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL); close(c->fd); c->state = STATE_CLOSED; finished++;
                        }
                    }
                } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                    (void)epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL); close(c->fd); c->state = STATE_CLOSED; res->fail++; finished++;
                }
            }
        }
    }
    free(events);
    free(ctxs);
    (void)close(epfd);
    return 0;
}
