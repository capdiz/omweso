#define _POSIX_C_SOURCE 200809L

#ifndef HTTP_PARSER_H
#define HTTP_PARSER_H

#include <stddef.h>

#define MAX_HTTP_METHOD_SIZE 8
#define MAX_URI 256
#define MAX_HTTP_PROTOCOL_VERSION 16

typedef struct {
  char method[MAX_HTTP_METHOD_SIZE];
  char uri[MAX_URI];
  char version[MAX_HTTP_PROTOCOL_VERSION];
} http_request_t;

/**
 * Parse first line of HTTP/1.1 request: "GET /omweso HTTP/1.1\r\n"
 * Return 0 on success, -1 on malformed input.
 **/
int parse_http_request(const char *buffer, size_t len, http_request_t *req);

#endif
