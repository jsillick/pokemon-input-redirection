// SPDX-License-Identifier: GPL-3.0-or-later
/*
    Remote input together with the official WPA2 support of nds-bootstrap (DSI_WIFI, the binaries 831D, 7FBD and 6FEF of
    https://github.com/mikelan98/DSi-Wi-Fi-binaries).

    The binary has its own driver for the Wi-Fi chip and only turns it on while the game uses Nintendo WFC. We turn it on
    soon after the start of the game and keep the connection, and the game gets to use the same one:
     - A thread of ours in the game's system connects with the binary's functions and sends our packets.
     - The binary calls our functions instead of the ones of its driver. If the game wants to connect to the network that
       we already use, it is told that this has worked. If it disconnects, nothing happens.
     - If it asks the network for an address, we answer with ours. So the console keeps one address everywhere.
     - We see every received packet first. Remote input is for us, and everything else goes to the game, too.
    The rest of this program runs in interrupts like always and only exchanges packets with the thread.

    The addresses are the same in all 3 binaries. Those of the game's system come from the binary's own branches.
*/

#include <string.h>
#include "types.h"
#include "platform.h"
#include "official.h"
#include "wifi/input_redirection.h"
#include "wifi/net.h"
#include "wifi/wifi.h"

#define LINK_TIMEOUT_MS  (90000u)
#define IP_TIMEOUT_MS    (20000u)
#define ETH_HEADER       (14u)
#define SNAP_HEADER      (22u)
#define ETH_TYPE_IPV4    (0x0800u)
#define ETH_TYPE_ARP     (0x0806u)
#define DHCP_CLIENT_PORT (68u)
#define MAX_AP           (16u)   // What the game's list has space for.
#define NUM_SLOTS        (3u)
#define RING_SIZE        (16u)
#define FRAME_SIZE       (1024u) // Bigger than all packets for us, and than NET_MAX_PACKET with the header.
#define THREAD_PRIORITY  (14u)   // Behind everything that the game does on the ARM7, but before its idle loop.
#define POLL_MS          (4u)
#define START_FRAMES     (240u)  // After each start the game first needs the time for itself.
#define RETRY_MS         (5000u)

#define PTR(a)           ((void*)(a))
#define CALL(type, a)    ((type)(a))

// The binary.
#define B_INIT           (0x02600FDCu)
#define B_SCAN           (0x026040ACu) // (Ap *list, max): number or -1
#define B_SCAN_ONE       (0x02603BD4u) // (Ap *ap, ssid, size): 1 = it's this one
#define B_JOIN           (0x02603C60u) // (slot, bssid, channel, u16 *aid, u16 *reason): 1 = connected
#define B_CONNECT        (0x026042D4u) // (slot, NULL): 1 = connected
#define B_DISCONNECT     (0x02603EF8u)
#define B_OPEN           (0x02603A48u) // 1 = OK, also if it's already on
#define B_STOP           (0x02603F90u)
#define B_RADIO          (0x02603A0Cu)
#define B_SET_RECEIVE    (0x02604724u)
#define B_SEND           (0x02604734u) // (frame, size): 1 = OK
#define B_UNUSED         (0x02604264u) // A test that is never started. There is space for 9 jumps.
#define B_SLOTS          (0x02625E70u) // Saved networks, 0x28 bytes each.
#define B_IN_GAME        (0x026293E8u) // Not 0: The game gets to know when the connection is lost.
#define B_LINK           (0x02629524u) // u16. 4 = connected
#define LINK_UP          (4u)

typedef struct
{
	u8 bssid[6];
	u16 channel;     // Or something close. We only copy it.
	u16 other[3];
	u8 security;
	u8 ssidSize;
	u8 ssid[32];
} Ap;
static_assert(sizeof(Ap) == 0x30, "Error: Ap has the wrong size!");

typedef struct
{
	u8 unknown[4];
	u8 ssidSize;
	u8 unknown2[3];
	u8 ssid[32];
} Slot;
static_assert(sizeof(Slot) == 0x28, "Error: Slot has the wrong size!");

typedef void (*ReceiveFunc)(const u8 *frame, u32 size, s32 signal);

typedef struct
{
	volatile u32 in, out;
	u32 size[RING_SIZE];
	alignas(4) u8 data[RING_SIZE][FRAME_SIZE];
} Ring;

static Ring g_rx, g_tx; // g_rx: thread to interrupt. g_tx: interrupt to thread.

// Functions of the game's system.
static struct
{
	void (*createThread)(void *thread, void (*func)(void *arg), void *arg, void *stackEnd, u32 stackSize, u32 priority);
	void (*wakeThread)(void *thread);
	void (*sleep)(u32 ms);
	void (*initMutex)(void *mutex);
	void (*lock)(void *mutex);
	void (*unlock)(void *mutex);
} g_os;

static struct { u32 words[16]; } g_mutex;      // Smaller in all known versions.
static struct { u32 words[64]; } g_threadData;
alignas(8) static u32 g_threadStack[0x1000 / 4];

static ReceiveFunc volatile g_gameReceive;
static volatile bool g_go;       // The game has finished its startup.
static volatile bool g_created;  // The thread is waiting for its start.
static u32 g_bootFrames;
static volatile bool g_hasAnswer; // For the game, in g_answer. Our thread delivers it, after the game's thread is done sending.
alignas(4) static u8 g_answer[ETH_HEADER + NET_DHCP_ANSWER];
static volatile bool g_linked;
static volatile u32 g_linkCount; // Connections that we have to ask for a new address in.
static u32 g_slot;
static u16 g_aid;
static Ap g_aps[MAX_AP];
static s32 g_numAps;

static WifiStep g_step;
static bool g_running;
static u32 g_runningLink;

OfficialStatus g_officialStatus = {.magic = 0x4F525344}; // "DSRO"


static u32 linkState(void)
{
	return *(vu16*)PTR(B_LINK);
}

static bool isLinked(void)
{
	return g_linked && linkState() == LINK_UP;
}

static void lock(void)
{
	g_os.lock(&g_mutex);
}

static void unlock(void)
{
	g_os.unlock(&g_mutex);
}

// Returns false if there is no space. That's normal for networks, the sender tries again.
static bool ringPut(Ring *const ring, const u8 *const header, const void *const data, const u32 size)
{
	const u32 in = ring->in;
	if(in - ring->out >= RING_SIZE || ETH_HEADER + size > FRAME_SIZE) return false;

	u8 *const dst = ring->data[in % RING_SIZE];
	memcpy(dst, header, ETH_HEADER);
	memcpy(dst + ETH_HEADER, data, size);
	ring->size[in % RING_SIZE] = ETH_HEADER + size;
	ring->in = in + 1;
	return true;
}

static u32 getBe16(const u8 *const data)
{
	return (u32)data[0]<<8 | data[1];
}

// ---- Called by the binary in threads of the game ----

// Returns the size of the payload, 0 for everything that isn't for us. The chip gives us packets with a length and a SNAP
// header. The game's own function (0x02600990) also takes them with the type in that place, so we do the same.
static u32 getPayload(const u8 *const frame, const u32 size, const u8 **const payload, u32 *const type)
{
	static const u8 snap[6] = {0xAA, 0xAA, 3, 0, 0, 0};
	if(size < ETH_HEADER) return 0;

	const u32 length = getBe16(&frame[12]);
	if(length >= 0x600)
	{
		*type    = length;
		*payload = &frame[ETH_HEADER];
		return size - ETH_HEADER;
	}
	if(size < SNAP_HEADER || length < 8 || memcmp(&frame[ETH_HEADER], snap, sizeof(snap)) != 0) return 0;

	*type    = getBe16(&frame[20]);
	*payload = &frame[SNAP_HEADER];
	const u32 max = size - SNAP_HEADER;
	return (length - 8 < max ? length - 8 : max);
}

static void receive(const u8 *const frame, const u32 size, const s32 signal)
{
	bool gameToo = true;
	u32 type = 0;
	const u8 *ip = NULL;
	const u32 ipSize = getPayload(frame, size, &ip, &type);
	g_officialStatus.frames++;
	if(ipSize >= 20)
	{
		const u32 headerSize = (ip[0] & 0xFu) * 4;
		bool mine = type == ETH_TYPE_ARP;
		if(type == ETH_TYPE_IPV4 && ip[9] == 17 && ipSize >= headerSize + 8) // UDP.
		{
			const u32 port = getBe16(&ip[headerSize + 2]);
			if(port == INPUT_REDIRECTION_PORT)
			{
				mine    = true;
				gameToo = false; // It would answer that nobody listens.
			}
			else if(port == DHCP_CLIENT_PORT) mine = true;
		}
		if(mine)
		{
			u8 header[ETH_HEADER];
			memcpy(header, frame, 12);
			header[12] = type>>8;
			header[13] = type;
			if(ringPut(&g_rx, header, ip, ipSize)) g_officialStatus.received++;
			else                                   g_officialStatus.dropped++;
		}
	}

	const ReceiveFunc game = g_gameReceive;
	if(gameToo && game != NULL)
	{
		g_officialStatus.toGame++;
		game(frame, size, signal);
	}
}

static u32 openChip(void)
{
	const u32 res = CALL(u32 (*)(void), B_OPEN)();
	if(res != 0) CALL(void (*)(ReceiveFunc), B_SET_RECEIVE)(receive);
	return res;
}

static s32 scan(void)
{
	static Ap list[MAX_AP];
	const s32 num = CALL(s32 (*)(Ap*, u32), B_SCAN)(list, MAX_AP);
	if(num >= 0)
	{
		memcpy(g_aps, list, sizeof(list));
		g_numAps = num;
	}
	return num;
}

static void setLinked(const u32 slot, const u16 aid)
{
	g_slot   = slot;
	g_aid    = aid;
	g_linkCount++;
	g_linked = true;
	g_officialStatus.links++;
}

static u32 gameOpen(void)
{
	lock();
	const u32 res = openChip();
	unlock();
	g_officialStatus.gameOpens++;
	return res;
}

static s32 gameScan(Ap *const list, const u32 max)
{
	s32 num = -1;
	lock();
	if(isLinked())
	{
		// Scanning would interrupt the connection, and the game only needs the network that we use.
		const Slot *const slot = (const Slot*)PTR(B_SLOTS + g_slot * sizeof(Slot));
		const u32 ssidSize = slot->ssidSize;
		for(s32 i = 0; i < g_numAps && ssidSize <= 32; i++) // Not found if it's hidden.
		{
			if(g_aps[i].ssidSize != ssidSize || memcmp(g_aps[i].ssid, slot->ssid, ssidSize) != 0) continue;

			list[0] = g_aps[i];
			num = 1;
			break;
		}
	}
	if(num < 0)
	{
		num = scan();
		if(num > (s32)max) num = max;
		if(num > 0) memcpy(list, g_aps, num * sizeof(Ap));
	}
	unlock();
	g_officialStatus.gameScans++;
	return num;
}

static u32 gameScanOne(Ap *const ap, const u8 *const ssid, const u32 size)
{
	u32 res = 0;
	lock();
	if(!isLinked()) res = CALL(u32 (*)(Ap*, const u8*, u32), B_SCAN_ONE)(ap, ssid, size);
	unlock();
	return res;
}

static u32 gameJoin(const u32 slot, const u8 *const bssid, const u32 channel, u16 *const aid, u16 *const reason)
{
	u32 res = 1;
	lock();
	if(isLinked() && g_slot == slot)
	{
		*aid    = g_aid;
		*reason = 0;
		*(vu32*)PTR(B_IN_GAME) = 1;
		g_officialStatus.sharedJoins++;
	}
	else
	{
		g_linked = false;
		CALL(void (*)(void), B_DISCONNECT)();
		res = CALL(u32 (*)(u32, const u8*, u32, u16*, u16*), B_JOIN)(slot, bssid, channel, aid, reason);
		if(res != 0) setLinked(slot, *aid);
		g_officialStatus.gameJoins++;
	}
	unlock();
	return res;
}

static void gameLeave(void)
{
	*(vu32*)PTR(B_IN_GAME) = 0;
}

// The game is done with its wireless communication. Keep the chip on.
static void gameStop(void)
{
	*(vu32*)PTR(B_IN_GAME) = 0;
	g_officialStatus.gameStops++;
}

static void gameSetReceive(const ReceiveFunc func)
{
	g_gameReceive = func;
}

static u32 sendFrame(const u8 *const frame, const u32 size)
{
	lock();
	const u32 res = CALL(u32 (*)(const u8*, u32), B_SEND)(frame, size);
	unlock();
	return res;
}

static u32 gameSend(const u8 *const frame, const u32 size)
{
	g_officialStatus.fromGame++;
	if(size > ETH_HEADER && getBe16(&frame[12]) == ETH_TYPE_IPV4 && g_running && g_runningLink == g_linkCount)
	{
		g_hasAnswer = false;
		const s32 answer = netAnswerDhcp(&frame[ETH_HEADER], size - ETH_HEADER, &g_answer[ETH_HEADER], &g_answer[6]);
		if(answer > 0)
		{
			memset(g_answer, 0xFF, 6);
			g_answer[12] = ETH_TYPE_IPV4>>8;
			g_answer[13] = ETH_TYPE_IPV4 & 0xFFu;
			g_officialStatus.gameDhcp++;
			g_hasAnswer = true;
		}
		if(answer >= 0) return 1;
	}
	return sendFrame(frame, size);
}

// ---- Our thread ----

// Returns whether we are connected.
static bool stayConnected(void)
{
	if(isLinked()) return true;

	// The game may be connecting at the moment. Then it's done when we get the lock.
	g_officialStatus.phase = PHASE_LOCK;
	lock();
	if(!isLinked())
	{
		g_linked = false;
		g_officialStatus.tries++;
		g_officialStatus.phase = PHASE_OPEN;
		if(openChip() == 0)
		{
			g_officialStatus.openErrors++;
			g_officialStatus.phase = PHASE_STOP;
			CALL(void (*)(void), B_STOP)(); // Start over.
		}
		else
		{
			g_officialStatus.phase = PHASE_SCAN;
			const s32 num = scan();
			g_officialStatus.networks = num;
			for(u32 i = 0; i < NUM_SLOTS && num >= 0; i++) // Returns immediately for empty slots.
			{
				g_officialStatus.phase = PHASE_SLOT_0 + i;
				if(CALL(u32 (*)(u32, void*), B_CONNECT)(i, NULL) == 0) continue;
				setLinked(i, 1);
				break;
			}
		}
	}
	const bool res = isLinked();
	unlock();
	return res;
}

static void sendAll(void)
{
	g_officialStatus.phase = PHASE_SEND;
	while(g_tx.out != g_tx.in)
	{
		const u32 i = g_tx.out % RING_SIZE;
		if(sendFrame(g_tx.data[i], g_tx.size[i]) != 0) g_officialStatus.sent++;
		else                                           g_officialStatus.sendErrors++;
		g_tx.out++;
	}
}

static void threadStep(void)
{
	u32 ms = POLL_MS;
	if(g_go)
	{
		if(g_hasAnswer)
		{
			g_hasAnswer = false;
			const ReceiveFunc game = g_gameReceive;
			if(game != NULL) game(g_answer, sizeof(g_answer), 40);
		}
		if(stayConnected()) sendAll();
		else
		{
			g_tx.out = g_tx.in;
			ms = RETRY_MS;
		}
	}
	g_officialStatus.link  = linkState();
	g_officialStatus.phase = PHASE_SLEEP;
	g_officialStatus.steps++;
	g_os.sleep(ms);
}

__attribute__((target("arm"), noreturn)) static void threadMain(void *const arg)
{
	(void)arg;
	while(true) threadStep();
}

// Each time the game starts, also after a soft reset. The binary has just cleared its variables and the old threads don't
// exist anymore.
static void boot(void)
{
	g_linked = false;
	g_gameReceive = NULL;
	g_hasAnswer = false;
	g_tx.out = g_tx.in;
	g_os.initMutex(&g_mutex);
	CALL(void (*)(void), B_INIT)();

	memset(&g_threadData, 0, sizeof(g_threadData));
	g_officialStatus.boots++;
	g_os.createThread(&g_threadData, threadMain, NULL, (u8*)g_threadStack + sizeof(g_threadStack), sizeof(g_threadStack),
	                  THREAD_PRIORITY);
	// Not started here: The game hasn't set up its alarms yet, so the first sleep would never end.
	g_bootFrames = 0;
	g_created    = true;
}

void officialVblank(void)
{
	if(!g_created || ++g_bootFrames < START_FRAMES) return;
	g_created = false;
	g_os.wakeThread(&g_threadData);
}

// ---- Changing the binary before the game starts ----

static u32 branch(const u32 from, const u32 to)
{
	return 0xEB000000u | (((to - from - 8)>>2) & 0xFFFFFFu);
}

static void* target(const u32 from)
{
	const u32 instr = *(u32*)PTR(from);
	return (instr>>24 == 0xEB ? (void*)(from + 8 + ((s32)(instr<<8)>>6)) : NULL);
}

bool officialPatch(void)
{
	static const struct
	{
		u32 from, to;
		const void *func; // NULL: Do nothing.
	} calls[] =
	{
		{0x0260021C, B_INIT,        boot},
		{0x02601F0C, B_OPEN,        gameOpen},
		{0x026015E4, B_SCAN,        gameScan},
		{0x026016FC, B_SCAN_ONE,    gameScanOne},
		{0x026027CC, B_JOIN,        gameJoin},
		{0x02601C04, B_DISCONNECT,  gameLeave},
		{0x02601C54, B_STOP,        gameStop},
		{0x02602AB4, B_SET_RECEIVE, gameSetReceive},
		{0x02602C00, B_SEND,        gameSend},
		{0x02602F80, B_SEND,        gameSend}, // Must be behind the other one.
		{0x02601C5C, B_RADIO,       NULL}
	};
	const u32 num = sizeof(calls) / sizeof(*calls);

	// An unknown version or none.
	for(u32 i = 0; i < num; i++)
		if(*(u32*)PTR(calls[i].from) != branch(calls[i].from, calls[i].to)) return false;

	void *const funcs[6] =
	{
		target(0x02601CD4), target(0x02601CDC), target(0x026033F4),
		target(0x02601CB0), target(0x02601C30), target(0x02601C38)
	};
	for(u32 i = 0; i < 6; i++) if(funcs[i] == NULL) return false;
	memcpy(&g_os, funcs, sizeof(g_os));

	u32 jump = B_UNUSED;
	for(u32 i = 0; i < num; i++)
	{
		u32 *const from = (u32*)PTR(calls[i].from);
		if(calls[i].func == NULL)
		{
			*from = 0xE1A00000; // nop
			continue;
		}
		if(i == 0 || calls[i].func != calls[i - 1].func)
		{
			u32 *const code = (u32*)PTR(jump);
			code[0] = 0xE59FC000; // ldr r12, [pc]
			code[1] = 0xE12FFF1C; // bx r12
			code[2] = (u32)calls[i].func;
			jump += 12;
		}
		*from = branch(calls[i].from, jump - 12);
	}
	g_officialStatus.patched = 1;
	return true;
}

// ---- The functions in wifi.h, run in interrupts ----

static void netSend(const u8 dst[6], const u16 type, const void *const data, const u32 size)
{
	u8 header[ETH_HEADER];
	memcpy(header, dst, 6);
	memcpy(&header[6], officialMac(), 6);
	header[12] = type>>8;
	header[13] = type;
	if(!ringPut(&g_tx, header, data, size)) g_officialStatus.sendErrors++;
}

static void netUdp(const u16 port, const u8 *const data, const u32 size)
{
	if(port == INPUT_REDIRECTION_PORT) inputRedirectionHandle(data, size);
}

u32 wifiStart(void)
{
	g_running     = false;
	g_step        = WIFI_STEP_CONNECT;
	g_go          = true;
	u32 start = getMs();
	while(!isLinked())
	{
		if(getMs() - start >= LINK_TIMEOUT_MS) return WIFI_ERR_NOT_FOUND;
		coYield();
	}

	g_step        = WIFI_STEP_IP;
	g_runningLink = g_linkCount;
	g_rx.out      = g_rx.in;
	g_running     = true;
	inputRedirectionReset();
	netInit(officialMac(), PRNG_GetRand0(), netSend, netUdp);
	start = getMs();
	for(u32 last = start; last - start < IP_TIMEOUT_MS;)
	{
		coYield();
		const u32 now = getMs();
		const u32 res = wifiUpdate(now - last);
		if(res != 0) return res;
		last = now;
		if(netGetIp() != NULL) return 0;
	}
	g_running = false;
	return WIFI_ERR_LOST;
}

u32 wifiUpdate(const u32 ms)
{
	if(!g_running) return 0;

	u32 res = 0;
	if(!isLinked() || g_runningLink != g_linkCount) res = WIFI_ERR_DISCONNECTED;
	else
	{
		inputRedirectionNewFrame();
		while(g_rx.out != g_rx.in)
		{
			const u32 i = g_rx.out % RING_SIZE;
			const u8 *const frame = g_rx.data[i];
			netHandle(&frame[6], getBe16(&frame[12]), &frame[ETH_HEADER], g_rx.size[i] - ETH_HEADER);
			g_rx.out++;
		}
		netTick(ms);
		inputRedirectionTick(ms);

		// The chip may not have noticed. Connect again, but not while the game uses the connection: it has its own checks.
		if(netIsLost() && *(vu32*)PTR(B_IN_GAME) == 0)
		{
			g_linked = false;
			res = WIFI_ERR_LOST;
		}
	}
	if(res != 0)
	{
		g_running = false;
		inputRedirectionReset();
	}
	return res;
}

// Not used. The binary turns the chip off itself.
void wifiStop(void)
{
	g_running = false;
	g_go      = false;
}

WifiStep wifiGetStep(void)
{
	return g_step;
}

const u8* wifiGetIp(void)
{
	return (g_running ? netGetIp() : NULL);
}
