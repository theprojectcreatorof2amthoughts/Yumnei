#include "../capability.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct yn_credentials root = {0, 0, 0, 0, YN_CAP_ALL};
    struct yn_credentials limited = {1000, 1000, 1000, 1000, YN_CAP_PACKAGE_INSTALL};
    assert(yn_capability_has(&root, YN_CAP_PACKAGE_INSTALL));
    assert(yn_capability_require(&root, YN_CAP_DEVICE_ADMIN | YN_CAP_POWER_CONTROL) == 0);
    assert(yn_capability_has(&limited, YN_CAP_PACKAGE_INSTALL));
    assert(!yn_capability_has(&limited, YN_CAP_DEVICE_ADMIN));
    assert(yn_capability_require(&limited, YN_CAP_DEVICE_ADMIN) == -1);
    assert(!yn_capability_has(&root, 0));
    assert(!yn_capability_has(&root, 1ull << 63));
    assert(!yn_capability_has(NULL, YN_CAP_PACKAGE_INSTALL));
    puts("Yumnei capability policy tests passed");
    return 0;
}
