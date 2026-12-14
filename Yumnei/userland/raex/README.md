# raex — Yumnei privilege frontend

`raex` is the privileged-command frontend, not an alias for host `sudo`.
It must request a privilege transition from the Yumnei kernel's credential
service and pass a structured command request. The kernel must authenticate
the caller, check the requested capability, audit the decision, and launch
the child process with a narrowly scoped credential set.

## Required kernel contract

- Per-process real/effective user and group identity.
- Capability set with at least package-install, system-configure, device-admin,
  and power-control capabilities.
- Authenticated credential transition (password or configured authenticator).
- Kernel-mediated process creation and wait/exit reporting.
- Audit record containing caller, requested capability, command identity,
  result, and timestamp.

The command must fail closed when the kernel privilege service is absent.
It must never invoke host `sudo`, setuid Python, shell-evaluate untrusted
arguments, or grant blanket root access to a package script.

Target syntax:

```sh
raex ypt ins firefox
raex ypt upgrade
raex wifi-manager add "Network name"
```

The current x86-64 smoke kernel has no user process, credential, or privilege
service ABI. Therefore this document defines the contract; a functioning
native `raex` binary is not claimed yet.
