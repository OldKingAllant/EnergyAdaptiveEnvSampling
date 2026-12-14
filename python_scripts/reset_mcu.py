import subprocess, shlex, sys, os

def calc_stack_usage(stack_size: int, fill_byte: int):
    STACK_BASE = 0x20006000
    STACK_END = STACK_BASE - stack_size
    DUMP_PATH = './temp_files/stack.bin'
    
    proc = subprocess.Popen(shlex.split(f"./bluenrg2-programmer/STM32_Programmer_CLI.exe -c ID=0 SWD SWCLK=10 -Q -Dump {STACK_END} {stack_size} {DUMP_PATH}"), 
                     stdout=sys.stdout, stderr=sys.stderr, stdin=subprocess.PIPE)
    proc.communicate(input=b'Y')
    if proc.returncode != 0:
        print("Dump failed")
        return
    
    dumped_stack: bytes = []
    with open(DUMP_PATH, 'b+r') as dumped_stack_fd:
        dumped_stack = dumped_stack_fd.read()
    last_index = 0
    for index, byte in enumerate(dumped_stack):
        if byte != fill_byte:
            last_index = index
            break 
    print(f'Last fill byte index: {byte}')
    used = stack_size - last_index
    print(f'Stack Usage: Used {used} bytes, or {used/stack_size * 100}% of {stack_size/1024} KB\n\n')
    return

def main():
    if len(sys.argv) == 4 and sys.argv[1] == 'stack-usage':
        calc_stack_usage(int(sys.argv[2], base=0), int(sys.argv[3], base=0))
    subprocess.Popen(shlex.split("./bluenrg2-programmer/STM32_Programmer_CLI.exe -c ID=0 SWD SWCLK=10 -Rst"), 
                     stdout=sys.stdout, stderr=sys.stderr).wait()
    return 

if __name__ == '__main__':
    main()