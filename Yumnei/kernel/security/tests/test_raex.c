#include "../raex.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct yn_raex_subject root, editor, limited;

    assert(yn_raex_init_root(&root) == 0);
    assert(yn_raex_require(&root, YN_CAP_DEVICE_ADMIN) == 0);

    assert(yn_raex_derive(&root, &editor, 1000, 1000,
                          YN_CAP_PACKAGE_INSTALL, YN_CAP_PACKAGE_INSTALL) == 0);
    assert(yn_raex_require(&editor, YN_CAP_PACKAGE_INSTALL) == 0);
    assert(yn_raex_require(&editor, YN_CAP_DEVICE_ADMIN) != 0);

    assert(yn_raex_derive(&editor, &limited, 1001, 1001,
                          0, YN_CAP_PACKAGE_INSTALL) == 0);
    assert(yn_raex_require(&limited, YN_CAP_PACKAGE_INSTALL) != 0);
    assert(yn_raex_derive(&editor, &limited, 0, 0,
                          YN_CAP_PACKAGE_INSTALL, YN_CAP_PACKAGE_INSTALL) != 0);
    assert(yn_raex_derive(&editor, &limited, 1001, 1001,
                          YN_CAP_DEVICE_ADMIN, YN_CAP_DEVICE_ADMIN) != 0);

    assert(yn_raex_delegate(&editor, &limited,
                            YN_CAP_PACKAGE_INSTALL) != 0);
    assert(yn_raex_delegate(&root, &limited,
                            YN_CAP_PACKAGE_INSTALL) == 0);
    assert(yn_raex_require(&limited, YN_CAP_PACKAGE_INSTALL) == 0);

    assert(yn_raex_drop(&limited, YN_CAP_PACKAGE_INSTALL) == 0);
    assert(yn_raex_require(&limited, YN_CAP_PACKAGE_INSTALL) != 0);
    assert(yn_raex_delegate(&root, &limited,
                            YN_CAP_PACKAGE_INSTALL) != 0);

    puts("Yumnei Raex policy tests passed");
    return 0;
}
