#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Sets the address that pokemon-input-redirection.bin asks the router for. Use the one that ftpd shows after turning the
console off and on. Then games and the 3DS system use the same one. The router may still choose another one.
0.0.0.0 lets the router choose again."""
import argparse, ipaddress, sys

MAGIC = b'DSRWANTEDIP4'  # See NetWantedIp in core/include/wifi/net.h


def set_ip(data, ip):
    if data.count(MAGIC) != 1:
        raise ValueError('This file is not valid or too old.')
    pos = data.index(MAGIC) + len(MAGIC)
    return data[:pos] + ipaddress.IPv4Address(ip).packed + data[pos + 4:]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('ip')
    parser.add_argument('files', nargs='+', help='pokemon-input-redirection.bin')
    args = parser.parse_args()
    for path in args.files:
        try:
            with open(path, 'r+b') as f:
                data = set_ip(f.read(), args.ip)
                f.seek(0)
                f.write(data)
        except (ValueError, OSError) as e:
            sys.exit(f'Error: {path}: {e}')


if __name__ == '__main__':
    main()
