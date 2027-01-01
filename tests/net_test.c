// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the network code and the receiver for the packets of the apps against a simulated router.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "platform.h"
#include "wifi/input_redirection.h"
#include "wifi/net.h"

DsrShared g_shared;
#define CHECK(x) do { if(!(x)) { printf("check failed: %s (line %d)\n", #x, __LINE__); exit(1); } } while(0)

static const u8 MAC[6] = {0x34, 1, 2, 3, 4, 5}, ROUTER_MAC[6] = {0xD8, 9, 8, 7, 6, 5}, ALL[6] = {255, 255, 255, 255, 255, 255};
static const u8 ROUTER[4] = {192, 168, 1, 1}, OURS[4] = {192, 168, 1, 77};
static bool dhcpSilent, arpAnswers;
static u32 renewals, questions, replies, pings, discovers[2];
static struct { u8 data[600]; u32 size; u16 type; } queue[16];
static u32 qHead, qTail;

static u16 sum16(const u8 *const d, const u32 size, u32 sum)
{
	for(u32 i = 0; i < size; i++) sum += i & 1 ? d[i] : d[i]<<8;
	while(sum>>16) sum = (sum & 0xFFFF) + (sum>>16);
	return ~sum;
}
static void put16(u8 *const d, const u32 v) { d[0] = v>>8; d[1] = v; }

static void toUs(const u16 type, const void *const d, const u32 size)
{
	CHECK(qTail - qHead < 16 && size <= 600);
	memcpy(queue[qTail % 16].data, d, size);
	queue[qTail % 16].size = size;
	queue[qTail++ % 16].type = type;
}
static void ip(const u8 protocol, const u8 dst[4], const void *const d, const u32 size)
{
	u8 p[600] = {0x45};
	put16(&p[2], 20 + size); p[8] = 64; p[9] = protocol;
	memcpy(&p[12], ROUTER, 4); memcpy(&p[16], dst, 4);
	put16(&p[10], sum16(p, 20, 0));
	memcpy(&p[20], d, size);
	toUs(0x0800, p, 20 + size);
}
static void udp(const u8 dst[4], const u16 from, const u16 to, const void *const d, const u32 size, const bool badSum)
{
	u8 p[580] = {0}, pseudo[12] = {0};
	put16(p, from); put16(&p[2], to); put16(&p[4], 8 + size);
	memcpy(&p[8], d, size);
	memcpy(pseudo, ROUTER, 4); memcpy(&pseudo[4], dst, 4); pseudo[9] = 17; put16(&pseudo[10], 8 + size);
	const u32 first = (u16)~sum16(pseudo, 12, 0);
	put16(&p[6], sum16(p, 8 + size, first) ^ (badSum ? 1 : 0));
	ip(17, dst, p, 8 + size);
}
static const u8* option(const u8 *const dhcp, const u32 size, const u8 type)
{
	for(u32 i = 240; i + 1 < size && dhcp[i] != 255; i += 2 + dhcp[i + 1]) if(dhcp[i] == type) return &dhcp[i + 1];
	return NULL;
}

static void fromUs(const u8 dst[6], const u16 type, const void *const data, const u32 size)
{
	const u8 *const d = data;
	if(type == 0x0806)
	{
		CHECK(size == 28 && memcmp(&d[8], MAC, 6) == 0);
		if(d[7] == 2) { CHECK(memcmp(dst, ROUTER_MAC, 6) == 0 && memcmp(&d[14], OURS, 4) == 0); replies++; return; }
		if(memcmp(&d[24], ROUTER, 4) != 0) return; // Our own address, for everyone.
		questions++;
		if(!arpAnswers) return;
		u8 a[28] = {0, 1, 8, 0, 6, 4, 0, 2};
		memcpy(&a[8], ROUTER_MAC, 6); memcpy(&a[14], ROUTER, 4); memcpy(&a[18], MAC, 6); memcpy(&a[24], OURS, 4);
		toUs(0x0806, a, 28);
		return;
	}
	CHECK(type == 0x0800 && sum16(d, 20, 0) == 0);
	if(d[9] == 1) { CHECK(d[20] == 0 && sum16(&d[20], size - 20, 0) == 0); pings++; return; }

	CHECK(d[9] == 17 && d[21] == 68 && d[23] == 67 && memcmp(dst, ALL, 6) == 0);
	u8 pseudo[12] = {0}; memcpy(pseudo, &d[12], 8); pseudo[9] = 17; memcpy(&pseudo[10], &d[24], 2);
	CHECK(sum16(&d[20], size - 20, (u16)~sum16(pseudo, 12, 0)) == 0);
	const u8 *const dhcp = &d[28];
	const u8 kind = option(dhcp, size - 28, 53)[1];
	const u8 *const wanted = option(dhcp, size - 28, 50);
	if(kind == 1)
	{
		const bool set = g_netWantedIp.ip[0] != 0;
		CHECK(set ? wanted != NULL && memcmp(wanted + 1, (const u8*)g_netWantedIp.ip, 4) == 0 : wanted == NULL);
		discovers[set]++;
	}
	else
	{
		CHECK(kind == 3);
		if(memcmp(&dhcp[12], OURS, 4) == 0) renewals++; // Otherwise the first request.
		else CHECK(wanted != NULL && memcmp(wanted + 1, OURS, 4) == 0);
	}
	if(dhcpSilent) return;

	u8 r[300] = {2, 1, 6};
	memcpy(&r[4], &dhcp[4], 4); memcpy(&r[16], OURS, 4); memcpy(&r[28], MAC, 6); memcpy(&r[236], &dhcp[236], 4);
	const u8 opt[] = {53, 1, kind == 1 ? 2 : 5, 54, 4, 192, 168, 1, 1, 51, 4, 0, 0, 14, 16, 255}; // 1 hour.
	memcpy(&r[240], opt, sizeof(opt));
	udp(ALL, 67, 68, r, sizeof(r), false);
}
static void received(const u16 port, const u8 *const data, const u32 size)
{
	if(port == INPUT_REDIRECTION_PORT) inputRedirectionHandle(data, size);
}

// Same order as in wifiUpdate().
static void step(const u32 n)
{
	for(u32 i = 0; i < n; i++)
	{
		g_shared.frames++;
		inputRedirectionNewFrame();
		for(; qHead != qTail; qHead++) netHandle(ROUTER_MAC, queue[qHead % 16].type, queue[qHead % 16].data, queue[qHead % 16].size);
		netTick(17);
		inputRedirectionTick(17);
	}
}
static void input(const u32 keys, const u32 touch, const u32 cpad, const u8 special, const u32 size, const bool bad)
{
	const u32 d[5] = {keys, touch, cpad, 0, special};
	udp(OURS, 5000, INPUT_REDIRECTION_PORT, d, size, bad);
}
#define TOUCH_NONE   0x2000000
#define CPAD_CENTER  0x800800
#define KEYS(k)      input(0xFFF & ~(k), TOUCH_NONE, CPAD_CENTER, 0, 20, false)
#define MINUTES(n)   do { for(int m = 0; m < (n) * 60; m++) { step(59); CHECK(netGetIp() != NULL && !netIsLost()); } } while(0)

static void connectNow(void)
{
	qHead = qTail;
	netInit(MAC, 1234, fromUs, received);
	step(5);
	CHECK(netGetIp() != NULL && memcmp(netGetIp(), OURS, 4) == 0);
}

int main(void)
{
	// The router doesn't answer at first.
	dhcpSilent = true; netInit(MAC, 1234, fromUs, received); step(600); CHECK(netGetIp() == NULL && discovers[0] >= 4);
	dhcpSilent = false; connectNow();

	// Buttons, circle pad and touch screen.
	KEYS(0x805); step(1); CHECK(inputRedirectionGetPressed() == 0x805 && inputRedirectionGetTouch() == 0);
	input(0xFFF, 1u<<24 | 0x123<<12 | 0x456, CPAD_CENTER, 0, 12, false); step(3); // Presses last at least 2 frames.
	CHECK(inputRedirectionGetPressed() == 0 && inputRedirectionGetTouch() == (1u<<24 | 0x123<<12 | 0x456));
	input(0xFFE, TOUCH_NONE, 0x800FFF, 0, 20, false); step(1); CHECK(inputRedirectionGetPressed() == 0x011);
	input(0xFFF, TOUCH_NONE, CPAD_CENTER, 0, 20, true); step(1); CHECK(inputRedirectionGetPressed() == 0x011); // Bad checksum.
	input(0xFFF, TOUCH_NONE, CPAD_CENTER, 0, 8, false); step(1); CHECK(inputRedirectionGetPressed() == 0x011); // Too short.
	step(40); CHECK(inputRedirectionGetPressed() == 0 && inputRedirectionGetPackets() == 3);                   // Timeout.

	// HOME and POWER count once while they are held, also after an interruption. Short packets don't have them.
	for(int i = 0; i < 20; i++) { input(0xFFF, TOUCH_NONE, CPAD_CENTER, 1, 20, false); step(1); CHECK(inputRedirectionHomePressed() == (i == 0)); }
	step(60); input(0xFFF, TOUCH_NONE, CPAD_CENTER, 1, 20, false); step(1); CHECK(!inputRedirectionHomePressed());
	input(0xFFF, TOUCH_NONE, CPAD_CENTER, 2, 20, false); step(1); CHECK(inputRedirectionPowerPressed() && !inputRedirectionHomePressed());
	KEYS(0); input(0xFFF, TOUCH_NONE, CPAD_CENTER, 1, 12, false); step(1); CHECK(!inputRedirectionHomePressed());

	// It answers others.
	u8 a[28] = {0, 1, 8, 0, 6, 4, 0, 1};
	memcpy(&a[8], ROUTER_MAC, 6); memcpy(&a[14], ROUTER, 4); memcpy(&a[24], OURS, 4);
	toUs(0x0806, a, 28); step(1); CHECK(replies == 1);
	u8 ping[40] = {8}; put16(&ping[2], sum16(ping, 40, 0)); ip(1, OURS, ping, 40); step(1); CHECK(pings == 1);

	// The address is valid for 1 hour and gets renewed after half of it. 60 frames are about 1 second.
	connectNow();
	renewals = 0; MINUTES(28); CHECK(renewals == 0); MINUTES(4); CHECK(renewals == 1);
	MINUTES(60); CHECK(renewals >= 2 && renewals <= 4);
	dhcpSilent = true; renewals = 0; MINUTES(35); CHECK(renewals >= 2); // No answer, tries again and keeps the address.
	dhcpSilent = false; MINUTES(60); CHECK(memcmp(netGetIp(), OURS, 4) == 0);

	// The router never answered until now, so that didn't count as a lost connection.
	CHECK(questions > 100); arpAnswers = true; step(60 * 12); questions = 0; MINUTES(1); CHECK(questions >= 10 && questions <= 13);
	questions = 0; for(int i = 0; i < 600; i++) { KEYS(1); step(1); } CHECK(questions == 0); // Not needed while playing.
	arpAnswers = false; step(60 * 7); CHECK(questions >= 2 && !netIsLost()); arpAnswers = true; step(60 * 5); // Some lost packets.
	arpAnswers = false; u32 lost = 0; while(!netIsLost() && lost < 2000) { step(1); lost++; }
	CHECK(lost > 60 * 4 && lost < 60 * 12);

	// The router may still give us another address than the wanted one.
	g_netWantedIp.ip[0] = 192; g_netWantedIp.ip[1] = 168; g_netWantedIp.ip[2] = 1; g_netWantedIp.ip[3] = 206;
	connectNow(); CHECK(discovers[1] == 1);
	puts("Network test OK");
}
