#!/usr/bin/env python3
"""ped_addr.h (addresses), ped_cave.bin and ped_cave.h (cave bytes + expected game bytes) for 01.003.001."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from elf import Elf
if len(sys.argv) != 2:
    sys.exit('usage: gen_ped.py <decrypted 01.003.001 eboot.bin>')
EBOOT = os.path.abspath(sys.argv[1]); os.chdir(HERE)
LLVM = os.environ.get('LLVM', '/opt/homebrew/opt/llvm@18/bin')
CAVE, CAVE_END = 0x8eca400, 0x8ecb000          # free text padding: not used by the game or by vi-lite
HOOK = 0x6b98eb0                               # PLAYER_PED_ID handler
FUNCS = dict(FN_LOCK=0x1040, FN_UNLOCK=0xff0, FN_TYPE_COMP=0x13740, FN_PLAYER_COMP=0x10520, FN_TASK_COMP=0x64cbd0,
             FN_APPEAR_COMP=0x5b6f0, FN_VEHICLE_COMP=0x10480, FN_REFERENCE=0x740400, FN_RESOLVE=0x5c6ca0, FN_CHANGE=0x6b99480,
             FN_SET_COORDS=0x6a96a20)      # native 0xA3DF0FC3F6E71CA9: move an entity
DATA = dict(D_PLAYER=0xdbf8000, D_POOL=0xdc092b0, D_LOCK=0xe5d3610, D_PAD=0xdf7fcb0 + 0x30,
            D_STATE=0xe6e1e00)                 # unused page tail after bss, below vi-lite's area (0xe6e2000)
STATUS = ['ST_NONE', 'ST_SWITCHED', 'ST_BACK', 'ST_NOBODY', 'ST_NO_PLAYER', 'ST_BAD_POOL', 'ST_NO_ORIGINAL',
          'ST_ORIGINAL_GONE', 'ST_ALREADY', 'ST_UNFIT', 'ST_BAD_REFERENCE', 'ST_REJECTED', 'ST_CALLING']
with open('ped_addr.h', 'w') as f:
    f.write('/* made by gen_ped.py */\n#include <stdint.h>\n')
    f.write(f'#define CAVE_RVA {CAVE:#x}\n#define HOOK_RVA {HOOK:#x}\n#define CAVE_STR "{CAVE:#x}"\n#define HOOK_BACK_STR "{HOOK + 6:#x}"\n')
    for k, v in {**FUNCS, **DATA}.items():
        f.write(f'#define {k} {v:#x}u\n')
    f.write('#define STATE_MAGIC 0x50454431u\n')
    f.write('enum { ' + ', '.join(STATUS) + ' };\n')
    f.write('typedef struct { uint32_t magic, busy, calls, pad, seq, status, detail, near, orig_handle, spare; uint64_t orig, mine; } State;\n')
cc = [f'{LLVM}/clang', '-target', 'x86_64-unknown-linux-gnu', '-O2', '-Wall', '-Wextra', '-ffreestanding', '-fPIE',
      '-fno-stack-protector', '-fno-builtin', '-fno-jump-tables', '-fno-asynchronous-unwind-tables', '-mno-red-zone',
      '-fno-vectorize', '-fno-slp-vectorize', '-fcf-protection=none', '-I.', '-c', 'ped_cave.c', '-o', 'ped_cave.o']
subprocess.run(cc, check=True)
lld = next(p for p in (f'{LLVM}/ld.lld', '/opt/homebrew/opt/lld@18/bin/ld.lld', '/opt/homebrew/bin/ld.lld') if os.path.exists(p))
subprocess.run([lld, '-T', 'ped.ld', '-e', 'cave_entry', 'ped_cave.o', '-o', 'ped_cave.elf'], check=True)
subprocess.run([f'{LLVM}/llvm-objcopy', '-O', 'binary', '-j', '.text', 'ped_cave.elf', 'ped_cave.bin'], check=True)
sizes = subprocess.run([f'{LLVM}/llvm-size', '-A', 'ped_cave.elf'], check=True, capture_output=True, text=True).stdout
assert not any(l.split()[:1] == ['.data'] and int(l.split()[1]) for l in sizes.splitlines()), 'cave has writable data'
code = open('ped_cave.bin', 'rb').read()
assert len(code) <= CAVE_END - CAVE, len(code)
game = Elf(EBOOT)
assert game.rd(HOOK, 6) == bytes.fromhex('554889e54157'), 'hook site'
assert game.rd(CAVE, CAVE_END - CAVE) == bytes(CAVE_END - CAVE), 'cave area not empty in the file'
def arr(b): return '{' + ','.join(f'0x{x:02x}' for x in b) + '}'
with open('ped_cave.h', 'w') as f:
    f.write('/* made by gen_ped.py */\n')
    f.write(f'static const unsigned char CAVE_CODE[{len(code)}] = {arr(code)};\n')
    f.write('static const struct { const char *name; uint32_t rva; unsigned char b[16]; } SIGS[] = {\n')
    for k, v in FUNCS.items():
        f.write(f'    {{"{k}", {v:#x}, {arr(game.rd(v, 16))}}},\n')
    f.write('};\n')
print('cave', len(code), 'bytes')
