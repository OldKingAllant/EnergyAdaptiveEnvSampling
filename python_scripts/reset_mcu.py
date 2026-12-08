import subprocess, shlex, sys

def main():
    subprocess.Popen(shlex.split("./bluenrg2-programmer/STM32_Programmer_CLI.exe -c ID=0 SWD SWCLK=10 -Rst"), 
                     stdout=sys.stdout, stderr=sys.stderr).wait()
    return 

if __name__ == '__main__':
    main()