/* ti3ds HTTP/1.1 server: one request per connection, polled once per frame (BSD sockets: the
   PC and the 3DS's soc service alike). Requests are handled by api.c. */
#ifndef TI3DS_HTTP_H
#define TI3DS_HTTP_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char method[8], path[256], query[512], token[64];
    uint8_t *body; size_t body_len;
} HttpReq;

typedef struct {
    int status; const char *type;
    uint8_t *body; size_t len; int owned;    /* owned: free() after sending */
} HttpResp;

int http_start(int port);                    /* 0 = listening */
void http_poll(void);                        /* accept and serve pending requests */
int http_port(void);
const char *http_error(void);         /* why http_start failed */
uint32_t http_requests(void);
const char *http_last_client(void);
int http_serve_pc(int port, int realtime);   /* PC host main loop */
int http_start_thread(int port);             /* 3DS: network thread + http_service() per frame */
void http_service(void);
int http_pending(void);
void http_abort_all(void);                 /* cuts every open connection (quitting) */                     /* 3DS: a request waits for http_service */
int http_stop(void);

/* client: a request to http://host:port/path (the PC gateway); returns the status, 0 if no answer;
   the reply body (NUL-terminated, cut to n) in resp */
int http_request(const char *method, const char *url, const char *token, const char *ctype,
                 const uint8_t *body, size_t len, char *resp, size_t n, int timeout_s);
int http_request_ex(const char *method, const char *url, const char *token, const char *ctype,
                    const uint8_t *body, size_t len, char *resp, size_t n, int timeout_s, volatile int *cancel);

/* api.c */
void api_handle(const HttpReq *req, HttpResp *resp);
void api_fs(const HttpReq *req, HttpResp *resp);      /* /fs/ alone: safe off the main thread */
unsigned api_fs_gen(const char *rel);                 /* a file's writes so far (a hash slot) */
int query_get(const char *query, const char *key, char *out, size_t n);
#endif
