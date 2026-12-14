#include "net.h"

#define ETH_HEADER 14u
#define IPV4_MIN_HEADER 20u
#define UDP_HEADER 8u

static uint16_t read_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static int ipv4_checksum_valid(const uint8_t *header, size_t length)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < length; i += 2)
        sum += read_be16(header + i);
    while (sum >> 16)
        sum = (sum & 0xffffu) + (sum >> 16);
    return (sum & 0xffffu) == 0xffffu;
}

int yn_net_parse_udp_ipv4(const uint8_t *frame, size_t frame_length,
                          struct yn_udp_datagram *out)
{
    if (!frame || !out || frame_length < ETH_HEADER + IPV4_MIN_HEADER)
        return -1;

    if (read_be16(frame + 12) != YN_ETHERTYPE_IPV4)
        return -1;

    const uint8_t *ip = frame + ETH_HEADER;
    if ((ip[0] >> 4) != 4u)
        return -1;

    size_t ip_header_length = (size_t)(ip[0] & 0x0fu) * 4u;
    if (ip_header_length < IPV4_MIN_HEADER ||
        frame_length < ETH_HEADER + ip_header_length)
        return -1;

    uint16_t total_length = read_be16(ip + 2);
    if (total_length < ip_header_length + UDP_HEADER ||
        (size_t)total_length > frame_length - ETH_HEADER)
        return -1;

    /* Reject fragmented IPv4 until reassembly is implemented. */
    uint16_t fragment = read_be16(ip + 6);
    if ((fragment & 0x3fffu) != 0)
        return -1;

    if (ip[9] != YN_IPPROTO_UDP ||
        !ipv4_checksum_valid(ip, ip_header_length))
        return -1;

    const uint8_t *udp = ip + ip_header_length;
    uint16_t udp_length = read_be16(udp + 4);
    if (udp_length < UDP_HEADER ||
        udp_length != total_length - ip_header_length)
        return -1;

    out->source_ipv4 = read_be32(ip + 12);
    out->destination_ipv4 = read_be32(ip + 16);
    out->source_port = read_be16(udp);
    out->destination_port = read_be16(udp + 2);
    out->payload = udp + UDP_HEADER;
    out->payload_length = udp_length - UDP_HEADER;
    return 0;
}
