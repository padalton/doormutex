#include "dm_ota.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool version_like(const char *s)
{
    if (*s < '0' || *s > '9') {
        return false;
    }
    for (; *s; s++) {
        bool ok = (*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || *s == '.' ||
                  *s == '-' || *s == '+';
        if (!ok) {
            return false;
        }
    }
    return true;
}

int dm_ota_url(const char *releases, const char *board, const char *arg, char *out, size_t cap)
{
    int n;
    if (arg == NULL || arg[0] == '\0' || strcmp(arg, "latest") == 0) {
        n = snprintf(out, cap, "%s/latest/download/doormutex-firmware-%s.bin", releases, board);
    } else if (strncmp(arg, "https://", 8) == 0 && arg[8] != '\0' && strpbrk(arg, " \t\r\n") == NULL) {
        n = snprintf(out, cap, "%s", arg);
    } else if (version_like(arg[0] == 'v' ? arg + 1 : arg)) {
        n = snprintf(out, cap, "%s/download/v%s/doormutex-firmware-%s.bin", releases, arg[0] == 'v' ? arg + 1 : arg,
                     board);
    } else {
        return DM_OTA_ERR_ARG;
    }
    return n < 0 || (size_t)n >= cap ? DM_OTA_ERR_SPACE : DM_OTA_OK;
}

const char *dm_ota_board(const char *project_name)
{
    static const char prefix[] = "doormutex-";
    if (project_name == NULL || strncmp(project_name, prefix, sizeof(prefix) - 1) != 0 ||
        project_name[sizeof(prefix) - 1] == '\0') {
        return NULL;
    }
    return project_name + sizeof(prefix) - 1;
}
