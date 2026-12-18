#include "raex.h"

#include <string.h>

static int valid_capabilities(uint64_t capabilities)
{
    return (capabilities & ~YN_CAP_ALL) == 0;
}

int yn_raex_init_root(struct yn_raex_subject *subject)
{
    if (!subject) return -1;
    memset(subject, 0, sizeof(*subject));
    subject->credentials.real_uid = 0;
    subject->credentials.effective_uid = 0;
    subject->credentials.real_gid = 0;
    subject->credentials.effective_gid = 0;
    subject->credentials.effective_capabilities = YN_CAP_ALL;
    subject->permitted_capabilities = YN_CAP_ALL;
    return 0;
}

int yn_raex_derive(const struct yn_raex_subject *parent,
                   struct yn_raex_subject *child,
                   uint32_t uid, uint32_t gid,
                   uint64_t effective_capabilities,
                   uint64_t permitted_capabilities)
{
    if (!parent || !child ||
        !valid_capabilities(effective_capabilities) ||
        !valid_capabilities(permitted_capabilities))
        return -1;
    if ((effective_capabilities & permitted_capabilities) != effective_capabilities ||
        (permitted_capabilities & parent->credentials.effective_capabilities)
        != permitted_capabilities ||
        (permitted_capabilities & parent->permitted_capabilities)
        != permitted_capabilities)
        return -1;
    if (uid == 0 && parent->credentials.effective_uid != 0)
        return -1;

    memset(child, 0, sizeof(*child));
    child->credentials.real_uid = uid;
    child->credentials.effective_uid = uid;
    child->credentials.real_gid = gid;
    child->credentials.effective_gid = gid;
    child->credentials.effective_capabilities = effective_capabilities;
    child->permitted_capabilities = permitted_capabilities;
    return 0;
}

int yn_raex_drop(struct yn_raex_subject *subject, uint64_t capabilities)
{
    if (!subject || !valid_capabilities(capabilities)) return -1;
    subject->credentials.effective_capabilities &= ~capabilities;
    subject->permitted_capabilities &= ~capabilities;
    return 0;
}

int yn_raex_delegate(const struct yn_raex_subject *actor,
                     struct yn_raex_subject *target,
                     uint64_t capabilities)
{
    if (!actor || !target || !capabilities ||
        !valid_capabilities(capabilities))
        return -1;
    if (yn_capability_require(&actor->credentials,
                              YN_CAP_PROCESS_ADMIN) != 0)
        return -1;
    if ((capabilities & actor->credentials.effective_capabilities)
        != capabilities)
        return -1;
    if ((capabilities & target->permitted_capabilities) != capabilities)
        return -1;
    target->credentials.effective_capabilities |= capabilities;
    return 0;
}

int yn_raex_require(const struct yn_raex_subject *subject,
                    uint64_t capability)
{
    if (!subject) return -1;
    return yn_capability_require(&subject->credentials, capability);
}
