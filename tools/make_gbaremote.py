#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes your own GBAREMOTE.BIN: remote input for GBA games with your network and the Wi-Fi firmware.
Asks for the password. Only the WPA2 key made from it is stored, but that is enough to join your network.
Never share GBAREMOTE.BIN. The firmware in it also belongs to Nintendo."""
import argparse, getpass, hashlib, os, struct, sys

MAX_NETWORKS = 3
HEADER = struct.Struct('<5I')    # See RiHeader in include/remote_input_arm11.h
NETWORK = struct.Struct('<32s32sI')


def make_network(ssid, password):
    ssid = ssid.encode()
    if not 1 <= len(ssid) <= 32:
        raise ValueError('The network name must have 1 to 32 bytes.')
    if not 8 <= len(password) <= 63 or not all(' ' <= c <= '~' for c in password):
        raise ValueError('The password must have 8 to 63 characters without special letters.')
    return NETWORK.pack(ssid, hashlib.pbkdf2_hmac('sha1', password.encode(), ssid, 4096, 32), len(ssid))


def make_file(core, firmware, networks):
    if len(core) < HEADER.size:
        raise ValueError('The core is not valid.')
    magic, version, size, start, data_offset = HEADER.unpack_from(core)
    if magic != 0x31314952 or version != 1 or size != data_offset or len(core) > size:
        raise ValueError('The core is not valid. Use build/bin/remote_arm11.bin')
    if firmware[:4] != b'A6FW':
        raise ValueError('wifi_fw.bin is not valid. See the README for how to make it.')
    if not 1 <= len(networks) <= MAX_NETWORKS:
        raise ValueError(f'Needs 1 to {MAX_NETWORKS} networks.')

    data = b''.join(networks).ljust(MAX_NETWORKS * NETWORK.size, b'\0') + struct.pack('<I', len(firmware)) + firmware
    out = bytearray(core.ljust(size, b'\0') + data)
    out += bytes(-len(out) % 32)
    HEADER.pack_into(out, 0, magic, version, len(out), start, data_offset)
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('core', help='build/bin/remote_arm11.bin')
    parser.add_argument('firmware', help='wifi_fw.bin')
    parser.add_argument('out_dir')
    parser.add_argument('--ssid', action='append', help=f'network name, up to {MAX_NETWORKS} times. Asks if missing')
    args = parser.parse_args()

    try:
        ssids = args.ssid or [input('Network name: ')]
        networks = [make_network(ssid, getpass.getpass(f'Password of {ssid}: ')) for ssid in ssids]
        with open(args.core, 'rb') as core, open(args.firmware, 'rb') as firmware:
            data = make_file(core.read(), firmware.read(), networks)
    except (ValueError, OSError) as e:
        sys.exit(f'Error: {e}')

    path = os.path.join(args.out_dir, 'GBAREMOTE.BIN')
    with open(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'wb') as f:
        f.write(data)
    print(f'Created {path}. Copy it to the root of the SD card and never share it.')


if __name__ == '__main__':
    main()
