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
void http_stop(void);

/* api.c */
void api_handle(const HttpReq *req, HttpResp *resp);
int query_get(const char *query, const char *key, char *out, size_t n);
#endif
