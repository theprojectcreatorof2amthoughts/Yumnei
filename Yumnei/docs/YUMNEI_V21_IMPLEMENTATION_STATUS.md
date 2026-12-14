# Yumnei V2.1 full-stack implementation status

This change addresses every component in the V2.1 system plan. It separates
working host-side bootstrap tools and portable kernel code from kernel
facilities that do not exist yet. A directory, interface, or document is not
counted as a working OS feature.

## Component matrix

| Component | Added in this change | Still required before native runtime |
| --- | --- | --- |
| Base system | Expanded rootfs staging with Yumnei identity, /exf, /ess, /etc, /var, root profile, package DB, repository config and init contract | x86-64 VFS, persistent root mount, process loader, PID 1, TTY, login and native shell |
| ypt | HTTPS index download, Ed25519 index verification, archive SHA-256 checks, dependency ordering, package search/install/upgrade/remove/list, local package support | Native executable, kernel package capability, TLS library integration and atomic VFS transactions |
| raex | Capability bit definitions and kernel policy primitive with tests, plus authenticated privilege contract | Kernel credentials/capabilities, authentication, process creation and audit subsystem; no host sudo fallback |
| network-core | Portable Ethernet II / IPv4 / UDP parser with bounds, checksum and fragmentation checks plus host tests | PCI, DMA, NIC driver, ARP, TCP, IPv4 routing, DHCP, DNS, sockets and kernel integration |
| wifi-manager | Secure Wi-Fi profile CRUD utility; hidden passphrase input and mode-0600 profile database | Supported chipset driver, firmware, scanning/association, WPA2/WPA3 supplicant and network service |
| tls-certificates | PEM import tool validates certificate blocks with OpenSSL and creates a package recipe | Reviewed CA bundle release, native TLS implementation, chain/hostname verification and update lifecycle |
| yumn-ins | Installer stages a built rootfs and kernel onto two explicitly selected, already-mounted filesystems; checks GRUB EFI and asks for confirmation | Partition UI/GPT, filesystem formatting, disk drivers, root UUID discovery and a kernel that mounts root and starts init |

## Important boundaries

- Yumnei remains its own operating system. No Linux kernel modules or host
  executables are copied into the target as native Yumnei programs.
- Yumnei/tools/ypt.py, wifi-manager.py, import_ca_bundle.py, and yumn-ins.py
  are host-side bootstrap tools. They help build and stage the system; they
  are not native .yex applications.
- raex intentionally has no fake implementation. It cannot safely elevate
  privileges until the kernel has a real credential and capability model.
- The capability primitive is not yet connected to process credentials, authentication, or a raex process-launch syscall. The x86-64 boot target still validates Multiboot2 entry and memory-map
  parsing, then halts. It does not mount a root filesystem or execute programs.
- yumn-ins does not partition or format disks. It only copies to existing
  mounted filesystems and installs GRUB EFI. It prints a warning that the
  current kernel cannot boot through to a usable shell.

## Developer checks

From the Yumnei directory:

    python3 -m py_compile tools/ypt.py tools/mkrootfs.py tools/yumn-ins.py tools/wifi-manager.py tools/import_ca_bundle.py
    make test-ypt
    make -C kernel/net test
    python3 tools/mkrootfs.py build/rootfs

The tests validate host-side packaging, rootfs staging, and the network packet
parser. They do not substitute for QEMU tests of the eventual kernel VFS,
drivers, process model, Wi-Fi hardware, TLS sockets, or physical-disk installer.
