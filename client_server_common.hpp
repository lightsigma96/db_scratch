#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#define MAX_LOG_SIZE 1024

enum LOG_SERVERTY { FATAL, WARN, DEBUG, INTERNAL };
constexpr const char *log_serverty_text[] = {"FATAL", "WARN", "DEBUG", "INTERNAL"};

inline void Log(const char *msg, LOG_SERVERTY severity) {
    char to_stdout[MAX_LOG_SIZE];

    size_t msg_size = snprintf(to_stdout, MAX_LOG_SIZE, "[%s] %s", log_serverty_text[severity], msg);

    size_t bytes_left = msg_size;
    while (bytes_left > 0) {
        bytes_left -= write(STDOUT_FILENO, to_stdout, msg_size);
    }
}
