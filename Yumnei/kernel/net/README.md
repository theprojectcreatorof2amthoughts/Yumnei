# Yumnei native network stack

This directory starts the kernel-owned network stack; it is not a wrapper around
a host network API. The current code implements a bounded Ethernet II /
IPv4 / UDP frame parser and rejects fragmented IPv4 until reassembly exists.
It is portable C and has host unit tests.

## Current code

- `ethernet.c`: validates Ethernet type, IPv4 version/IHL/length,
  IPv4 header checksum, fragmentation flags, UDP protocol and UDP length.
- `net.h`: zero-copy UDP datagram view over the caller-owned frame.
- `tests/`: parser tests, including malformed length and EtherType cases.

The parser does not drive a NIC, transmit frames, implement ARP, TCP, DHCP,
DNS, IPv6, routing, sockets, or TLS. Those are explicit follow-on modules.
The x86-64 smoke kernel currently does not link this directory.

## Integration order

1. PCI enumeration and DMA-capable NIC driver (start with emulated QEMU e1000).
2. RX/TX descriptor rings and interrupt/polling interface.
3. Ethernet receive path -> ARP -> IPv4 -> UDP/TCP.
4. DHCP client, DNS resolver, route table and socket API.
5. TLS 1.3 implementation and trust store.
6. Wi-Fi device bus/firmware interface and WPA2/WPA3 supplicant integration.

Wi-Fi support is hardware- and firmware-specific. The first supported device
must be selected from actual hardware testing; this repository does not claim
universal Intel/Realtek compatibility.
