#ifndef YUMNEI_RAEX_H
#define YUMNEI_RAEX_H

#include "capability.h"

/*
 * Raex is the kernel authorization policy layer. These functions must only
 * be called by trusted kernel code; user programs cannot supply subjects.
 */
struct yn_raex_subject {
    struct yn_credentials credentials;
    uint64_t permitted_capabilities;
};

/* Boot-time creation of the initial trusted subject. */
int yn_raex_init_root(struct yn_raex_subject *subject);

/* Create a child with no more authority than the parent currently holds. */
int yn_raex_derive(const struct yn_raex_subject *parent,
                   struct yn_raex_subject *child,
                   uint32_t uid, uint32_t gid,
                   uint64_t effective_capabilities,\n                   uint64_t permitted_capabilities);

/* Drop authority permanently from this subject. */
int yn_raex_drop(struct yn_raex_subject *subject, uint64_t capabilities);

/* Delegation requires PROCESS_ADMIN and cannot exceed the actor's authority. */
int yn_raex_delegate(const struct yn_raex_subject *actor,
                     struct yn_raex_subject *target,
                     uint64_t capabilities);

int yn_raex_require(const struct yn_raex_subject *subject,
                    uint64_t capability);

#endif
