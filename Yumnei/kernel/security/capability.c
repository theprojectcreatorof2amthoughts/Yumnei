#include "capability.h"

int yn_capability_has(const struct yn_credentials *credentials, uint64_t requested)
{
    if (!credentials || requested == 0 || (requested & ~YN_CAP_ALL) != 0)
        return 0;
    return (credentials->effective_capabilities & requested) == requested;
}

int yn_capability_require(const struct yn_credentials *credentials, uint64_t requested)
{
    return yn_capability_has(credentials, requested) ? 0 : -1;
}
