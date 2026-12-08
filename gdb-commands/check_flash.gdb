#Nothing works... Maybe we can run a python script which executes the command for us 
#and creates a GDB script with the proper fucking layout to have the fucking variable
#as we want it. Alternatively we need to build GDB ourselves with python support enabled

define compare_flash 
    shell python ./python_scripts/run_shell_and_write_gdb_src.py "wc -c $arg0" ./temp_files/gdb.tmp file_size split "0" hex
    source ./temp_files/gdb.tmp
    set $begin = $arg1 
    set $end = $begin + $file_size
    dump binary memory ./temp_files/flash.bin $begin $end 
    shell python ./python_scripts/run_shell_and_write_gdb_src.py "cmp -s $arg0 ./temp_files/flash.bin" ./temp_files/gdb2.tmp cmp_result status-only
    source ./temp_files/gdb2.tmp
    print/x $end
    if $cmp_result == 0
        set $equal = 1
    else 
        set $equal = 0
    end
end