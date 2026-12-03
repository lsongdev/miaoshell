#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
/* IPv4 or ASCII DNS hostname; no scheme, path, whitespace, or port suffix. */
static inline bool endpoint_host_valid(const char *host) {
    if (!host || !host[0] || strlen(host) > 63) return false;
    unsigned label = 0, octet = 0, parts = 0;
    bool numeric = true;
    char previous = 0;
    for (const char *p = host; *p; ++p) {
        char c = *p;
        if (c == '.') {
            if (!label || previous == '-') return false;
            if (octet > 255) numeric = false;
            ++parts; octet = 0; label = 0;
        } else {
            bool digit = c >= '0' && c <= '9';
            if (!digit && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '-') return false;
            if (!label && c == '-') return false;
            if (!digit) numeric = false;
            if (octet <= 255) octet = octet * 10 + (digit ? c - '0' : 0);
            ++label;
        }
        previous = c;
    }
    if (!label || previous == '-') return false;
    bool only_digits_dots = true;
    for (const char *p = host; *p; ++p) if ((*p < '0' || *p > '9') && *p != '.') only_digits_dots = false;
    return !only_digits_dots || (numeric && parts == 3 && octet <= 255);
}
