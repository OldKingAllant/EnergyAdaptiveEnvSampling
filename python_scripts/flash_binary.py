import subprocess, shlex, sys

"""
Simple script to verify if the flash is already programmed with the current
binary and to reprogram if not
"""

def main():
    if len(sys.argv) != 3:
        print("Invalid command count, expected <bin path> <load address>", file=sys.stderr)
        exit(1)
    print("Comparing flash with current binary")
    prog = subprocess.Popen(shlex.split(f"./bluenrg2-programmer/STM32_Programmer_CLI.exe -c ID=0 SWD SWCLK=10 -Q -CmpFile {sys.argv[1]} {sys.argv[2]}"), 
                     stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if prog.wait() not in [0, 1]:
        print(f"Flash compare failed. Exit status {prog.returncode}: {prog.stderr.read().decode('utf-8', 'ignore')}")
        exit(1)
    output = prog.stdout.read().decode('utf-8', 'ignore')
    print(output)
    equal = any(["No difference found." in line for line in output.split('\n')])
    if equal:
        print("Already programmed")
        exit(0)
    print("Flash is different, reprogramming")
    prog = subprocess.Popen(shlex.split(f"./bluenrg2-programmer/STM32_Programmer_CLI.exe -c ID=0 SWD SWCLK=10 -Q -V -P {sys.argv[1]} {sys.argv[2]}"), 
                     stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    prog.wait()
    if prog.returncode != 0:
        print(f"Programming flash failed with status {prog.returncode}: {prog.stderr.read().decode('utf-8', 'ignore')}")
        exit(1)
    output = prog.stdout.read().decode('utf-8', 'ignore')
    print(output)
    equal = any(["OK" in line for line in output.split('\n')])
    if not equal:
        print("Programming failed")
        exit(1)
    print("Flash programmed successfully")
    return 

if __name__ == '__main__':
    main()