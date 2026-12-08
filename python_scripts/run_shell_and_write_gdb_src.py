import subprocess, shlex
import sys

def main():
    if len(sys.argv) < 4 or len(sys.argv) > 8: 
        print("Invalid arg count, expected <shell command> <out file> <var name> [split <to keep> [hex]] [status-only]", file=sys.stderr)
        exit(1)
    command = subprocess.Popen(shlex.split(sys.argv[1]), shell=True, stderr=subprocess.PIPE, stdout=subprocess.PIPE)
    command.wait()
    if 'status-only' in sys.argv:
        with open(sys.argv[2], "+w") as out_file:
            out_file.write(f'set ${sys.argv[3]} = {command.returncode}')
        return
    if command.returncode != 0:
        print(f"Command \"{sys.argv[1]}\" returned {command.returncode}: {command.stderr.read().decode('utf-8', 'ignore')}")
        exit(1)
    output = command.stdout.read().decode()
    if len(sys.argv) >= 6:
        to_keep_str = sys.argv[5].split(',')
        if len(to_keep_str) == 0:
            print("Missing at least one index in <to keep>", file=sys.stderr)
            exit(1)
        to_keep = list(map(lambda index: int(index), to_keep_str))
        print(to_keep)
        output_lines = output.split()
        print(output_lines)
        if len(output_lines) <= max(to_keep):
            print(f"Max index in <to keep> ({max(to_keep)}) is greater than max index ({len(output_lines)})", file=sys.stderr)
            exit(1)
        output_lines = [line for index, line in enumerate(output_lines) if index in to_keep]
        if len(sys.argv) == 7:
            output_lines = list(map(lambda line: hex(int(line)), output_lines))
        output = ' '.join(output_lines)
    with open(sys.argv[2], "+w") as out_file:
        out_file.write(f'set ${sys.argv[3]} = {output}')
    return

if __name__ == '__main__':
    main()