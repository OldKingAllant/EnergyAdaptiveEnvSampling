import subprocess
import sys
from os.path import *
import os

def run_objdump(objdump_path: str, symbol_name: str, elf_path: str) -> tuple[str, str]:
    objdump = subprocess.Popen([f'{objdump_path}/arm-none-eabi-objdump.exe',f'--disassemble={symbol_name}',elf_path], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        if objdump.wait(2) != 0:
            print(f"Objdump error: {objdump.stderr.read().decode()}")
            exit(1)
    except:
        print("Wait timeout, continue...")
    if objdump.returncode != 0:
        print(f"Objdump error: {objdump.stderr.read().decode()}")
        exit(1)
    lines = objdump.stdout.read().decode().splitlines()
    lines = list(filter(lambda line: len(line) != 0 and line[0] == '2', lines))
    lines = list(map(lambda line: line.split(':')[0], lines))
    return (lines[0].split(' ')[0], lines[-1])

def main():
    if len(sys.argv) != 4:
        print("Invalid argument count, expected <objdump path> <elf path> <output path>", file=sys.stderr)
        exit(1)

    objdump_path = sys.argv[1]
    if not exists(f'{objdump_path}/arm-none-eabi-objdump.exe'):
        print(f"Objdump binary not found, {objdump_path}/arm-none-eabi-objdump.exe", file=sys.stderr)
        exit(1)

    elf_path = sys.argv[2]
    if not exists(elf_path):
        print("Elf not found", file=sys.stderr)
        exit(1)

    out_path = sys.argv[3]

    init_bounds = run_objdump(objdump_path, 'Init', elf_path)
    mass_erase_bounds = run_objdump(objdump_path, 'MassErase', elf_path)
    fallback_bounds = run_objdump(objdump_path, 'fallback', elf_path)
    checksum_bounds = run_objdump(objdump_path, 'Checksum', elf_path)
    #write_bounds = run_objdump(objdump_path, 'WriteFlash', elf_path)

    with open(out_path, "+w") as out_file:
        out_file.writelines([
            f'set $loader_init_begin = 0x{init_bounds[0]}\n',
            f'set $loader_init_end = 0x{init_bounds[1]}\n',
            f'set $loader_mass_erase_begin = 0x{mass_erase_bounds[0]}\n',
            f'set $loader_mass_erase_end = 0x{mass_erase_bounds[1]}\n',
            f'set $loader_fallback_begin = 0x{fallback_bounds[0]}\n',
            f'set $loader_fallback_end = 0x{fallback_bounds[1]}\n',
            f'set $loader_checksum_begin = 0x{checksum_bounds[0]}\n',
            f'set $loader_checksum_end = 0x{checksum_bounds[1]}\n'
            #f'set $loader_write_begin = 0x{write_bounds[0]}\n',
            #f'set $loader_write_end = 0x{write_bounds[1]}'
            ])
    return

if __name__ == '__main__':
    main()