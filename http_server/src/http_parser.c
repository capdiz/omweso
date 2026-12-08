#include "http_parser.h"
#include <stdio.h>
#include <string.h>

int parse_http_request(const char *buffer, size_t len, http_request_t *req) {
  if (!buffer || !req || len == 0)
    return -1;

  // Find end of line (\r\n\ or \n)
  const char *line_end = memchr(
      buffer, '\n', len); // assigning pointer (*line_end) to address of '\n'
  if (!line_end)
    return -1;

  size_t line_len = line_end - buffer;
  char line[line_len + 1];
  memcpy(line, buffer, line_len);
  line[line_len] = '\0';

  char *saveptr;
  char *token = strtok_r(line, " ", &saveptr);
  if (!token || strlen(token) >= MAX_HTTP_METHOD_SIZE)
    return -1;
  strncpy(req->method, token, MAX_HTTP_METHOD_SIZE - 1);
  req->uri[MAX_URI - 1] = '\0';

  token = strtok_r(NULL, " ", &saveptr);
  if (!token || strlen(token) >= MAX_HTTP_PROTOCOL_VERSION)
    return -1;
  req->version[MAX_HTTP_PROTOCOL_VERSION - 1] = '\0';

  return 0;
}
