#ifndef YUMNEI_NET_H
#define YUMNEI_NET_H

#include <stddef.h>
#include <stdint.h>

#define YN_ETHERTYPE_IPV4 0x0800u
#define YN_IPPROTO_UDP 17u

struct yn_udp_datagram {
    uint32_t source_ipv4;      /* network byte order */
    uint32_t destination_ipv4; /* network byte order */
    uint16_t source_port;      /* host byte order */
    uint16_t destination_port; /* host byte order */
    const uint8_t *payload;    /* points into caller-owned frame */
    size_t payload_length;
};

/* Parse a complete Ethernet II / unfragmented IPv4 / UDP frame.
 * Returns 0 on success, -1 for malformed or unsupported packets.
 * Does not retain or modify the input frame.
 */
int yn_net_parse_udp_ipv4(const uint8_t *frame, size_t frame_length,
                          struct yn_udp_datagram *out);

#endif
