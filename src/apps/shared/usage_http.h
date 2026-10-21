#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct { const char *name, *value; } usage_http_header_t;
typedef struct {
    const char *url;
    const char *body; /* NULL selects GET, otherwise POST. */
    const usage_http_header_t *headers;
    size_t header_count;
} usage_http_request_t;
typedef bool (*usage_http_parse_t)(const char *json, void *context);
/* Blocking: call only from a worker. Inputs live through the call; the parser's
   context is owned by its caller. TLS/response memory is released before return. */
bool usage_http_fetch(const usage_http_request_t *request, usage_http_parse_t parse,
                      void *context, char *note, size_t note_size);
