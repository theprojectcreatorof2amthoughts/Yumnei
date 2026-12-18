# Raex kernel security

Raex is Yumnei's kernel-owned authorization layer. It uses capabilities rather
than treating a user ID check as sufficient authorization.

The policy engine provides:
- a trusted boot-time root subject;
- child credential derivation with separately bounded effective and permitted
  capability sets;
- permanent capability dropping;
- capability delegation restricted to subjects holding
  `YN_CAP_PROCESS_ADMIN`, and limited to the actor's own effective authority;
- a common authorization check for privileged kernel operations.

## Integration boundary

This is the policy engine, not yet a complete OS security boundary. The
current V2.1 kernel still has a single root shell and no general task/process
table. Before Raex can be called fully integrated, every process must own a
kernel-created subject, every syscall that accesses protected resources must
check that subject, and user memory must not be able to forge or overwrite
credentials. Filesystem ownership and mode checks, device access, package
installation, process control, and network administration must all route
through Raex. Both i686 and x86-64 must use the same policy semantics.

The subject structures are kernel data. User programs must never pass a
pointer to an arbitrary subject into these functions.
