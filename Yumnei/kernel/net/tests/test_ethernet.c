#include "../net.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static uint16_t checksum(const uint8_t *p, size_t n)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < n; i += 2) sum += ((uint16_t)p[i] << 8) | p[i + 1];
    while (sum >> 16) sum = (sum & 0xffffu) + (sum >> 16);
    return (uint16_t)~sum;
}

static size_t make_frame(uint8_t *f)
{
    memset(f, 0, 64);
    put16(f + 12, 0x0800);
    uint8_t *ip = f + 14;
    ip[0] = 0x45;
    put16(ip + 2, 33);
    ip[8] = 64;
    ip[9] = 17;
    ip[12] = 192; ip[13] = 0; ip[14] = 2; ip[15] = 1;
    ip[16] = 198; ip[17] = 51; ip[18] = 100; ip[19] = 2;
    put16(ip + 10, checksum(ip, 20));
    uint8_t *udp = ip + 20;
    put16(udp, 68); put16(udp + 2, 67); put16(udp + 4, 13);
    memcpy(udp + 8, "DHCP!", 5);
    return 14 + 33;
}

int main(void)
{
    uint8_t frame[64];
    struct yn_udp_datagram packet;
    size_t length = make_frame(frame);
    assert(yn_net_parse_udp_ipv4(frame, length, &packet) == 0);
    assert(packet.source_port == 68 && packet.destination_port == 67);
    assert(packet.payload_length == 5 && memcmp(packet.payload, "DHCP!", 5) == 0);
    assert(packet.source_ipv4 == 0xc0000201u);
    assert(yn_net_parse_udp_ipv4(frame, 10, &packet) != 0);
    frame[12] = 0x86; frame[13] = 0xdd;
    assert(yn_net_parse_udp_ipv4(frame, length, &packet) != 0);
    length = make_frame(frame);
    frame[14 + 20 + 5] = 0;
    assert(yn_net_parse_udp_ipv4(frame, length, &packet) != 0);
    puts("Yumnei network parser tests passed");
    return 0;
}
