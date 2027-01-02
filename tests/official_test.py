#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs pokemon-input-redirection next to the real Wi-Fi binaries of nds-bootstrap in an emulated ARM7 (needs the package unicorn).

official_test.py pokemon-input-redirection.elf folder-with-the-binaries
The game's system and the driver in the binary are replaced, so this tests how we are connected to the binary, not the radio.
"""
import struct, subprocess, sys
from pathlib import Path
from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_READ
from unicorn.arm_const import *

BASE, CORE, STOP = 0x02600020, 0x0DFCC000, 0x0DF00000
MAC, AP, PEER = bytes.fromhex('020000000001'), bytes.fromhex('020000000002'), bytes.fromhex('020000000003')
IP = bytes([10, 0, 0, 7])
SCAN, SCAN_ONE, JOIN, CONNECT, DISCONNECT, OPEN, CHIP_STOP, SET_RX, SEND, INIT = (
	0x026040AC, 0x02603BD4, 0x02603C60, 0x026042D4, 0x02603EF8, 0x02603A48, 0x02603F90, 0x02604724, 0x02604734, 0x02600FDC)
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]

def csum(data):
	data += b'\0' * (len(data) % 2)
	s = sum(struct.unpack(f'>{len(data) // 2}H', data))
	while s >> 16: s = (s & 0xFFFF) + (s >> 16)
	return ~s & 0xFFFF

def snap(frame): # The format that the chip gives us, with some padding.
	return frame[:12] + struct.pack('>H', len(frame) - 14 + 8) + b'\xaa\xaa\x03\0\0\0' + frame[12:] + bytes(5)

def udp(src, dst, sport, dport, data, mac=MAC):
	u = struct.pack('>4H', sport, dport, 8 + len(data), 0) + data
	h = struct.pack('>BBHHHBBH', 0x45, 0, 20 + len(u), 1, 0, 64, 17, 0) + src + dst
	return mac + PEER + b'\x08\0' + h[:10] + struct.pack('>H', csum(h)) + h[12:] + u

class Machine:
	def __init__(self, elf, binary):
		self.sym = {}
		for line in subprocess.check_output(['arm-none-eabi-nm', elf], text=True).splitlines():
			part = line.split()
			if len(part) == 3: self.sym[part[2]] = int(part[0], 16)
		flat = Path(elf).with_suffix('.test.bin')
		subprocess.check_call(['arm-none-eabi-objcopy', '-O', 'binary', elf, flat])
		uc = self.uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
		for start, size in ((0x02000000, 0x01000000), (0x03000000, 0x01000000), (0x04000000, 0x10000), (0x0DF00000, 0x100000)):
			uc.mem_map(start, size)
		self.binary = binary.read_bytes()
		uc.mem_write(BASE, self.binary)
		uc.mem_write(CORE, flat.read_bytes())
		flat.unlink()
		uc.mem_write(self.sym['dsrMac'], MAC)
		self.line, self.calls, self.sent, self.fail = 0, [], [], set()
		self.stubs = {a: n for n, a in globals().items() if n in
			('SCAN', 'SCAN_ONE', 'JOIN', 'CONNECT', 'DISCONNECT', 'OPEN', 'CHIP_STOP', 'SET_RX', 'SEND', 'INIT')}
		for name, at in (('thread', 0x02601CD4), ('wake', 0x02601CDC), ('sleep', 0x026033F4), ('mutex', 0x02601CB0),
		                 ('lock', 0x02601C30), ('unlock', 0x02601C38)):
			self.stubs[self.target(at)] = name
		self.stubs[0x02700000] = 'game'
		self.locked = 0
		uc.hook_add(UC_HOOK_CODE, self.code)
		uc.hook_add(UC_HOOK_MEM_READ, self.vcount, None, 0x04000006, 0x04000007)

	def target(self, at):
		instr = self.r32(at)
		offset = (instr & 0xFFFFFF) - ((instr & 0x800000) << 1)
		return (at + 8 + offset * 4) & 0xFFFFFFFF
	def r32(self, a): return struct.unpack('<I', self.uc.mem_read(a, 4))[0]
	def w32(self, a, v): self.uc.mem_write(a, struct.pack('<I', v & 0xFFFFFFFF))
	def status(self, i): return self.r32(self.sym['g_officialStatus'] + i * 4)

	def vcount(self, uc, kind, addr, size, value, data):
		self.line = (self.line + 1) % 263
		uc.mem_write(0x04000006, struct.pack('<H', self.line))

	def code(self, uc, addr, size, data):
		name = self.stubs.get(addr)
		if name is None: return
		arg = [uc.reg_read(r) for r in REGS]
		self.calls.append((name, *arg))
		res = 1
		if name in ('SCAN', 'SCAN_ONE', 'JOIN', 'CONNECT', 'DISCONNECT', 'OPEN', 'CHIP_STOP', 'SEND'):
			assert self.locked == 1, f'{name} without the lock'
		if name == 'lock': self.locked += 1; assert self.locked == 1
		elif name == 'unlock': self.locked -= 1; assert self.locked == 0
		elif name == 'sleep': uc.emu_stop(); self.resume = uc.reg_read(UC_ARM_REG_LR); return
		elif name == 'SCAN':
			if 'scan' in self.fail: res = 0xFFFFFFFF
			else:
				for i, (mac, name) in enumerate(((PEER, b'xyz'), (AP, b'abc'))):
					uc.mem_write(arg[0] + i * 0x30, mac + bytes([1, 0, 9, 0, 0, 0, 0, 0, 3, 3]) + name + bytes(29))
				res = 2
		elif name == 'CONNECT':
			res = int(arg[0] == 1 and 'connect' not in self.fail)
			if res: self.link(True)
		elif name == 'JOIN':
			res = int('join' not in self.fail)
			if res:
				self.link(True)
				uc.mem_write(arg[3], b'\x05\0')
		elif name in ('DISCONNECT', 'CHIP_STOP'): self.link(False)
		elif name == 'OPEN': res = int('open' not in self.fail)
		elif name == 'SET_RX': self.w32(0x026293F4, arg[0])
		elif name == 'SEND': self.sent.append(bytes(uc.mem_read(arg[0], arg[1]))); assert arg[0] % 4 == 0
		uc.reg_write(UC_ARM_REG_R0, res)
		for r in (UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R12): uc.reg_write(r, 0xDEADBEEF)
		lr = uc.reg_read(UC_ARM_REG_LR)
		uc.reg_write(UC_ARM_REG_PC, lr)

	def link(self, up):
		self.uc.mem_write(0x02629524, struct.pack('<H', 4 if up else 3))

	def start(self, pc, until, *args, sp=0x0DFC0000):
		uc = self.uc
		for r, v in zip(REGS, args): uc.reg_write(r, v)
		saved = [UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11]
		for i, r in enumerate(saved): uc.reg_write(r, 0x1000 + i)
		uc.reg_write(UC_ARM_REG_SP, sp)
		uc.reg_write(UC_ARM_REG_LR, STOP)
		uc.emu_start(pc, until, count=3000000)
		assert uc.reg_read(UC_ARM_REG_PC) == until, hex(uc.reg_read(UC_ARM_REG_PC))
		assert uc.reg_read(UC_ARM_REG_SP) == sp and [uc.reg_read(r) for r in saved] == [0x1000 + i for i in range(8)]
		return uc.reg_read(UC_ARM_REG_R0)
	def call(self, name, *args): # A function of the core.
		return self.start(self.sym[name] | (name != 'threadMain'), STOP, *args)
	def site(self, at, *args, sp=0x0DFC0000): # One patched branch of the binary.
		return self.start(at, at + 4, *args, sp=sp)

	def thread(self, first=None): # Until the next sleep. Returns its time.
		uc = self.uc
		if first is not None:
			for r, v in zip(REGS, [first]): uc.reg_write(r, v)
			uc.reg_write(UC_ARM_REG_SP, self.sym['g_threadStack'] + 0x1000)
			pc = self.sym['threadMain']
		else:
			for r, v in self.saved.items(): uc.reg_write(r, v)
			pc = self.resume
		uc.emu_start(pc, STOP, count=3000000)
		assert self.calls[-1][0] == 'sleep', self.calls[-1]
		keep = [UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11, UC_ARM_REG_SP]
		self.saved = {r: uc.reg_read(r) for r in keep}
		uc.emu_stop()
		return self.calls[-1][1]
	def receive(self, frame, ethernet=False):
		if not ethernet: frame = snap(frame)
		self.uc.mem_write(0x02710000, frame)
		self.start(self.r32(0x026293F4), STOP, 0x02710000, len(frame), 40)
	def names(self):
		res = [c[0] for c in self.calls if c[0] not in ('lock', 'unlock', 'sleep')]
		self.calls.clear()
		return res

def dhcp(m): # Answers what was sent.
	for frame in m.sent:
		if frame[12:14] != b'\x08\0' or frame[36:38] != b'\0\x43': continue
		kind = frame[42 + 240 + 2]
		body = b'\x02\x01\x06\0' + frame[46:50] + bytes(8) + IP + bytes(8) + MAC + bytes(202) + b'\x63\x82\x53\x63'
		body += bytes([53, 1, {1: 2, 3: 5}[kind], 54, 4, 10, 0, 0, 1, 51, 4, 0, 0, 14, 16, 1, 4, 255, 0, 0, 0, 3, 4, 10, 0, 0, 2, 6, 8, 1, 1, 1, 1, 8, 8, 8, 8, 255])
		m.sent.clear()
		m.receive(udp(bytes([10, 0, 0, 1]), b'\xff' * 4, 67, 68, body, b'\xff' * 6))
		return

def game_dhcp(kind, options=b'', client=bytes(4)): # What the game sends.
	body = b'\x01\x01\x06\0\x12\x34\x56\x78' + bytes(4) + client + bytes(12) + MAC + bytes(202) + b'\x63\x82\x53\x63'
	frame = udp(client, b'\xff' * 4, 68, 67, body + bytes([53, 1, kind]) + options + b'\xff', b'\xff' * 6)
	return frame[:6] + MAC + frame[12:]

def ask(m, frame): # Returns what the game gets from us.
	m.uc.mem_write(0x02628DDC, frame)
	m.names()
	assert m.site(0x02602C00, 0x02628DDC, len(frame)) == 1 and m.names() == []
	m.thread()
	got = [c for c in m.calls if c[0] == 'game']
	if not got: return None
	answer = bytes(m.uc.mem_read(got[0][1], got[0][2]))
	assert answer[:14] == b'\xff' * 6 + PEER + b'\x08\0' and answer[34:38] == b'\0\x43\0\x44' and answer[46:50] == b'\x12\x34\x56\x78'
	assert csum(answer[14:34]) == 0 and csum(answer[26:34] + b'\0\x11' + answer[38:40] + answer[34:]) == 0
	options, i = {}, 42 + 240
	while answer[i] != 255: options[answer[i]] = answer[i + 2:i + 2 + answer[i + 1]]; i += 2 + answer[i + 1]
	return answer[58:62], options

def frames(m, num):
	for _ in range(num):
		m.call('run', 64)
		if m.r32(m.sym['g_officialStatus'] + 8): m.thread()
		dhcp(m)

def test(elf, path):
	m = Machine(elf, path)
	shared = m.sym['g_shared']
	# An unknown version stays as it is.
	old = m.r32(0x02602AB4)
	m.w32(0x02602AB4, 0)
	assert m.call('officialPatch') & 0xFF == 0
	m.w32(0x02602AB4, old)
	assert bytes(m.uc.mem_read(BASE, len(m.binary))) == m.binary
	assert m.call('officialPatch') & 0xFF == 1

	# The game starts. Nothing happens before the game has finished its startup.
	m.site(0x0260021C)
	assert m.calls[2][0] == 'thread' and m.calls[2][5 - 1] == m.sym['g_threadStack'] + 0x1000, m.calls
	assert m.names() == ['mutex', 'INIT', 'thread']
	for i in range(239): m.call('officialVblank')
	assert m.names() == []
	for i in range(3): m.call('officialVblank')
	assert m.names() == ['wake']
	assert m.thread(0) == 4 and m.thread() == 4 and m.names() == []

	# Connect. The first tries fail.
	for i in range(3): m.w32(shared + 64 + i * 68 + 64, 4) # ssidSize
	m.call('run', 64); m.call('run', 64)
	m.fail = {'open'}; assert m.thread() == 5000 and m.names() == ['OPEN', 'CHIP_STOP']
	m.fail = {'connect'}; assert m.thread() == 5000 and m.names() == ['OPEN', 'SET_RX', 'SCAN', 'CONNECT', 'CONNECT', 'CONNECT']
	m.fail = set(); assert m.thread() == 4 and m.names() == ['OPEN', 'SET_RX', 'SCAN', 'CONNECT', 'CONNECT']
	frames(m, 10)
	m.call('wifiGetIp'); got = m.uc.reg_read(UC_ARM_REG_R0)
	assert got and bytes(m.uc.mem_read(got, 4)) == IP, got
	m.names()

	pad = udp(PEER[:4], IP, 1234, 4950, struct.pack('<5I', 0xFFE, 0x02000000, 0x7FF7FF, 0x80800081, 0))
	frames(m, 1)
	m.receive(pad); frames(m, 1)
	m.receive(pad, True); frames(m, 1); m.receive(snap(pad)[:21], True); m.receive(pad[:13], True)
	packets = m.call('inputRedirectionGetPackets')
	assert packets == 2 and m.call('inputRedirectionGetPressed') == 1

	# The game goes online in the same connection.
	m.names()
	assert m.site(0x02601F0C) == 1 and m.names() == ['OPEN', 'SET_RX']
	m.uc.mem_write(0x02625E70 + 0x28 + 4, b'\x03\0\0\0abc' + bytes(29))
	lst = 0x02626EE0
	assert m.site(0x026015E4, lst, 16) == 1 and m.names() == []
	entry = bytes(m.uc.mem_read(lst, 0x30))
	assert entry[:6] == AP and entry[14:] == b'\x03\x03abc' + bytes(29)
	assert m.site(0x026016FC, lst, lst, 3) == 0 and m.names() == []
	sp = 0x0DFC0000
	m.w32(sp, 0x0270000C)
	assert m.site(0x026027CC, 1, lst, 1, 0x02700008, sp=sp) == 1 and m.names() == []
	assert m.r32(0x02700008) & 0xFFFF == 1 and m.r32(0x0270000C) & 0xFFFF == 0 and m.r32(0x026293E8) == 1
	m.site(0x02602AB4, 0x02700000); assert m.names() == []
	m.sent.clear()
	m.uc.mem_write(0x02628DDC, bytes(range(100)))
	assert m.site(0x02602C00, 0x02628DDC, 100) == 1 and m.site(0x02602F80, 0x02628DDC, 42) == 1
	assert m.sent == [bytes(range(100)), bytes(range(42))] and m.names() == ['SEND', 'SEND']
	m.sent.clear()
	# The game asks for an address and gets ours. The router doesn't notice anything.
	lease = {54: bytes([10, 0, 0, 1]), 51: b'\0\x01\x51\x80', 1: bytes([255, 0, 0, 0]), 3: bytes([10, 0, 0, 2]), 6: bytes([1] * 4 + [8] * 4)}
	assert ask(m, game_dhcp(1)) == (IP, {53: b'\x02', **lease})
	assert ask(m, game_dhcp(3, b'\x32\x04' + IP)) == (IP, {53: b'\x05', **lease}) == ask(m, game_dhcp(3, client=IP))
	assert ask(m, game_dhcp(3, b'\x32\x04' + bytes([10, 0, 0, 8]))) == (bytes(4), {53: b'\x06', 54: lease[54]})
	assert ask(m, game_dhcp(7, client=IP)) is None and ask(m, game_dhcp(1)[:200]) is None # It gives it back. Broken.
	m.names(); assert m.sent == []
	# Everything but remote input goes to the game, which keeps working meanwhile.
	tcp = bytearray(pad); tcp[23] = 6
	m.receive(bytes(tcp)); assert m.calls == [('game', 0x02710000, len(snap(tcp)), 40, m.calls[0][4])]; m.calls.clear()
	m.receive(pad); assert m.names() == []
	arp = b'\xff' * 6 + PEER + bytes.fromhex('08060001080006040001') + PEER + bytes([10, 0, 0, 9]) + bytes(6) + IP
	m.receive(arp); assert m.names() == ['game']
	frames(m, 2)
	assert m.call('inputRedirectionGetPackets') == 3
	assert [f[20:22] for f in m.sent if f[12:14] == b'\x08\x06' and f[:6] == PEER] == [b'\0\x02'] # Our answer.

	# It leaves. We stay.
	m.names()
	m.site(0x02601C04); m.site(0x02601C54, 1); m.site(0x02601C5C, 0)
	assert m.r32(0x026293E8) == 0 and m.names() == []
	m.receive(pad); frames(m, 1); assert m.call('inputRedirectionGetPackets') == 4
	m.names()

	# Another network of the game. We follow and ask for an address there.
	m.w32(sp, 0x0270000C)
	assert m.site(0x026027CC, 0, lst, 1, 0x02700008, sp=sp) == 1 and m.names() == ['DISCONNECT', 'JOIN']
	assert m.r32(0x02700008) & 0xFFFF == 5
	m.uc.mem_write(0x02628DDC, game_dhcp(1)); m.sent.clear() # We have no address there yet.
	assert m.site(0x02602C00, 0x02628DDC, len(game_dhcp(1))) == 1 and m.names() == ['SEND']
	m.sent.clear()
	frames(m, 90); m.call('wifiGetIp'); assert m.uc.reg_read(UC_ARM_REG_R0)
	m.site(0x02601C04)

	# The connection breaks.
	m.names(); m.link(False); m.call('run', 64)
	assert m.call('wifiGetIp') == 0 and m.thread() == 4 and m.names() == ['OPEN', 'SET_RX', 'SCAN', 'CONNECT', 'CONNECT']
	frames(m, 90); m.receive(pad); frames(m, 1); assert m.call('inputRedirectionGetPressed') == 1

	# A soft reset.
	m.link(False); m.names(); m.site(0x0260021C)
	assert m.names() == ['mutex', 'INIT', 'thread']
	for i in range(240): m.call('officialVblank')
	assert m.names() == ['wake'] and m.thread(0) == 4
	frames(m, 90); m.receive(pad); frames(m, 1); assert m.call('inputRedirectionGetPressed') == 1
	print(path.stem, 'OK')

if __name__ == '__main__':
	for name in ('7FBD', '831D', '6FEF'): test(sys.argv[1], Path(sys.argv[2]) / f'{name}.bin')
