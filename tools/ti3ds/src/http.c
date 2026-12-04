/* ti3ds HTTP server (see http.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "http.h"

static int lsock = -1, lport;
static char lerr[64];
const char *http_error(void) { return lerr; }
static uint32_t nreq;
static char last_client[32];

int http_port(void) { return lport; }
uint32_t http_requests(void) { return nreq; }
const char *http_last_client(void) { return last_client; }

int http_start(int port)
{
    struct sockaddr_in a;
    int one = 1;
    lsock = socket(AF_INET, SOCK_STREAM, 0);
    if (lsock < 0) { snprintf(lerr, sizeof lerr, "socket errno %d", errno); return -1; }
    setsockopt(lsock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(lsock, (struct sockaddr *)&a, sizeof a)) { snprintf(lerr, sizeof lerr, "bind errno %d", errno); close(lsock); lsock = -1; return -1; }
    if (listen(lsock, 4)) { snprintf(lerr, sizeof lerr, "listen errno %d", errno); close(lsock); lsock = -1; return -1; }
    fcntl(lsock, F_SETFL, fcntl(lsock, F_GETFL, 0) | O_NONBLOCK);
    lport = port;
    return 0;
}

static int send_all(int s, const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n) {
        ssize_t k = send(s, b, n > 16384 ? 16384 : n, 0);
        if (k < 0) { if (errno == EAGAIN || errno == EINTR) continue; return -1; }
        b += k; n -= (size_t)k;
    }
    return 0;
}

static const char *reason(int st)
{
    switch (st) {
    case 200: return "OK"; case 400: return "Bad Request"; case 401: return "Unauthorized";
    case 404: return "Not Found"; case 409: return "Conflict"; case 413: return "Too Large";
    default: return "Error";
    }
}

static void (*dispatch)(const HttpReq *, HttpResp *) = api_handle;

/* deadlines without poll(): on the real 3DS poll() waited its whole timeout although the data
   was there (every API request took ~15 s, 2026-12-03); non-blocking calls + 1 ms naps instead */
#ifdef __3DS__
#include <3ds.h>
static uint64_t now_ms(void) { return osGetTime(); }
static void nap_ms(void) { svcSleepThread(1000000LL); }
#else
#include <time.h>
static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }
static void nap_ms(void) { struct timespec t = { 0, 1000000 }; nanosleep(&t, NULL); }
#endif
static void set_nonblock(int s, int on)
{
    int f = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, on ? f | O_NONBLOCK : f & ~O_NONBLOCK);
}
/* recv on a non-blocking socket: data (>0), end (0), error (-1) or nothing before the deadline (-2) */
static ssize_t recv_until(int s, void *buf, size_t n, uint64_t deadline)
{
    for (;;) {
        ssize_t k = recv(s, buf, n, 0);
        if (k >= 0) return k;
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) return -1;
        if (now_ms() >= deadline) return -2;
        nap_ms();
    }
}

int http_request(const char *method, const char *url, const char *token, const char *ctype,
                 const uint8_t *body, size_t len, char *resp, size_t n, int timeout_s)
{
    char host[128], head[512];
    const char *p = url, *path;
    int port = 80, s, status = 0;
    size_t got = 0, hl;
    struct sockaddr_in a;
    struct timeval tv;
    static char buf[16384];
    if (n) resp[0] = 0;
    if (!strncmp(p, "http://", 7)) p += 7;
    path = strchr(p, '/');
    if (!path) path = "/";
    hl = (size_t)(path - p);
    if (hl >= sizeof host) return 0;
    memcpy(host, p, hl); host[hl] = 0;
    if (strchr(host, ':')) { port = atoi(strchr(host, ':') + 1); *strchr(host, ':') = 0; }
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port);
    if (!inet_aton(host, &a.sin_addr)) return 0;                /* the paired PC: an IP address */
    if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) return 0;
    (void)tv;
    {   /* connect with a deadline (the 3DS has no SO_RCVTIMEO): non-blocking, asked again until
           it says connected (EISCONN) */
        uint64_t end = now_ms() + (uint64_t)timeout_s * 1000;
        set_nonblock(s, 1);
        while (connect(s, (struct sockaddr *)&a, sizeof a)) {
            if (errno == EISCONN) break;
            if ((errno != EINPROGRESS && errno != EALREADY && errno != EAGAIN && errno != EINTR) || now_ms() >= end) {
                close(s); return 0;
            }
            nap_ms();
        }
        set_nonblock(s, 0);
    }
    snprintf(head, sizeof head, "%s %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Length: %zu\r\n"
             "%s%s%s%s%s\r\n", method, path, host, len,
             ctype ? "Content-Type: " : "", ctype ? ctype : "", ctype ? "\r\n" : "",
             token && token[0] ? "X-TI3DS-Token: " : "", token && token[0] ? token : "");
    if (token && token[0]) strcat(head, "\r\n");
    if (send_all(s, head, strlen(head)) || (len && send_all(s, body, len))) { close(s); return 0; }
    set_nonblock(s, 1);
    for (;;) {
        ssize_t k = recv_until(s, buf + got, sizeof buf - 1 - got, now_ms() + (uint64_t)timeout_s * 1000);
        if (k <= 0) break;
        got += (size_t)k;
        if (got >= sizeof buf - 1) break;
    }
    close(s);
    buf[got] = 0;
    if (sscanf(buf, "HTTP/%*s %d", &status) != 1) return 0;
    {
        char *b = strstr(buf, "\r\n\r\n");
        if (b && n) snprintf(resp, n, "%s", b + 4);
    }
    return status;
}

static void serve(int c)
{
    static char head[8192];
    size_t hn = 0, clen = 0;
    char *end = NULL, *line, *save;
    HttpReq req;
    HttpResp resp;
    char hdr[256];
    memset(&req, 0, sizeof req);
    set_nonblock(c, 1);                                  /* one connection at a time: a silent */
    while (hn < sizeof head - 1) {                       /* client gets 5 s, not the server */
        ssize_t k = recv_until(c, head + hn, sizeof head - 1 - hn, now_ms() + 5000);
        if (k <= 0) return;                              /* closed, error or silent for 5 s */
        hn += (size_t)k; head[hn] = 0;
        if ((end = strstr(head, "\r\n\r\n"))) break;
    }
    if (!end) return;
    *end = 0;
    line = strtok_r(head, "\r\n", &save);
    if (!line || sscanf(line, "%7s %255s", req.method, req.path) != 2) return;
    {
        char *qm = strchr(req.path, '?');
        if (qm) { snprintf(req.query, sizeof req.query, "%s", qm + 1); *qm = 0; }
    }
    while ((line = strtok_r(NULL, "\r\n", &save))) {
        if (!strncasecmp(line, "Content-Length:", 15)) clen = (size_t)strtoul(line + 15, NULL, 10);
        else if (!strncasecmp(line, "X-TI3DS-Token:", 14)) {
            const char *v = line + 14; while (*v == ' ') v++;
            snprintf(req.token, sizeof req.token, "%s", v);
        }
    }
    if (clen > 16u << 20) { clen = 0; }
    if (clen) {                                          /* the body: what came with the head, then the rest */
        size_t have = hn - (size_t)(end + 4 - head);
        req.body = malloc(clen + 1);
        if (!req.body) return;
        if (have > clen) have = clen;
        memcpy(req.body, end + 4, have);
        while (have < clen) {
            ssize_t k = recv_until(c, req.body + have, clen - have, now_ms() + 5000);
            if (k <= 0) { free(req.body); return; }
            have += (size_t)k;
        }
        req.body[clen] = 0;
        req.body_len = clen;
    }
    memset(&resp, 0, sizeof resp);
    resp.status = 200; resp.type = "application/json";
    dispatch(&req, &resp);
    nreq++;
    set_nonblock(c, 0);                                  /* the answer (states, PNGs) sent blocking */
    snprintf(hdr, sizeof hdr, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
             resp.status, reason(resp.status), resp.type, resp.len);
    if (!send_all(c, hdr, strlen(hdr)) && resp.len) send_all(c, resp.body, resp.len);
    if (resp.owned) free(resp.body);
    free(req.body);
}

void http_poll(void)
{
    struct sockaddr_in a;
    socklen_t al = sizeof a;
    int c;
    if (lsock < 0) return;
    while ((c = accept(lsock, (struct sockaddr *)&a, &al)) >= 0) {
        fcntl(c, F_SETFL, fcntl(c, F_GETFL, 0) & ~O_NONBLOCK);
        snprintf(last_client, sizeof last_client, "%s", inet_ntoa(a.sin_addr));
        serve(c);
        shutdown(c, SHUT_RDWR);
        close(c);
        al = sizeof a;
    }
}

#ifdef __3DS__
/* 3DS: a network thread blocks in accept() and reads each request; the main loop runs it
   between two frames (http_service), so no socket call is made per frame. */
#include <3ds.h>
static const HttpReq *volatile pending_req;
static HttpResp *pending_resp;
static LightEvent done;
static volatile int net_running;
static Thread net_thread;

static void dispatch_main(const HttpReq *r, HttpResp *s)
{
    pending_resp = s;
    __sync_synchronize();
    pending_req = r;
    LightEvent_Wait(&done);
}

void http_service(void)
{
    if (!pending_req) return;
    api_handle(pending_req, pending_resp);
    pending_req = NULL;
    __sync_synchronize();
    LightEvent_Signal(&done);
}

static void net_main(void *arg)
{
    (void)arg;
    while (net_running) {
        struct sockaddr_in a;
        socklen_t al = sizeof a;
        int c = accept(lsock, (struct sockaddr *)&a, &al);
        if (c < 0) { svcSleepThread(50000000LL); continue; }
        snprintf(last_client, sizeof last_client, "%s", inet_ntoa(a.sin_addr));
        serve(c);
        shutdown(c, SHUT_RDWR);
        close(c);
    }
}

int http_start_thread(int port)
{
    s32 prio = 0x30;
    if (http_start(port)) return -1;
    fcntl(lsock, F_SETFL, fcntl(lsock, F_GETFL, 0) & ~O_NONBLOCK);
    LightEvent_Init(&done, RESET_ONESHOT);
    dispatch = dispatch_main;
    net_running = 1;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    net_thread = threadCreate(net_main, NULL, 64 * 1024, prio + 1, -2, true);
    if (!net_thread) { snprintf(lerr, sizeof lerr, "thread"); return -1; }
    return 0;
}

void http_stop(void)
{
    net_running = 0;
    if (lsock >= 0) { shutdown(lsock, SHUT_RDWR); close(lsock); lsock = -1; }
}
#else
#include <time.h>
#include "session.h"
int http_serve_pc(int port, int realtime)
{
    struct timespec next, now;
    if (http_start(port)) { perror("ti3ds: listen"); return 1; }
    fprintf(stderr, "ti3ds: serving on port %d (%s)\n", port, realtime ? "real time" : "paused");
    if (!realtime) session_set_speed(0);
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        http_poll();
        session_frame();
        next.tv_nsec += 1000000000L / 60;
        if (next.tv_nsec >= 1000000000L) { next.tv_nsec -= 1000000000L; next.tv_sec++; }
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec > next.tv_sec || (now.tv_sec == next.tv_sec && now.tv_nsec > next.tv_nsec)) next = now;
        else clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
    }
}
#endif
