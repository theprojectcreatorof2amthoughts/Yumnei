#ifndef YUMNEI_CAPABILITY_H
#define YUMNEI_CAPABILITY_H

#include <stdint.h>

enum yn_capability {
    YN_CAP_PACKAGE_INSTALL = 1ull << 0,
    YN_CAP_SYSTEM_CONFIG   = 1ull << 1,
    YN_CAP_DEVICE_ADMIN    = 1ull << 2,
    YN_CAP_POWER_CONTROL   = 1ull << 3,
    YN_CAP_PROCESS_ADMIN   = 1ull << 4
};

#define YN_CAP_ALL ((uint64_t)(YN_CAP_PACKAGE_INSTALL | YN_CAP_SYSTEM_CONFIG | \
                               YN_CAP_DEVICE_ADMIN | YN_CAP_POWER_CONTROL | \
                               YN_CAP_PROCESS_ADMIN))

struct yn_credentials {
    uint32_t real_uid;
    uint32_t effective_uid;
    uint32_t real_gid;
    uint32_t effective_gid;
    uint64_t effective_capabilities;
};

/* Returns 1 if every requested capability is present, otherwise 0. */
int yn_capability_has(const struct yn_credentials *credentials, uint64_t requested);

/* Returns 0 when authorized; -1 for invalid requests or missing capabilities. */
int yn_capability_require(const struct yn_credentials *credentials, uint64_t requested);

#endif
