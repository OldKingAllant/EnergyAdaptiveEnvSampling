# This is a much harder way to reprogram the flash on debug startup than just using the python script,
# but it is much much more interesting. Anyway, it is an interesting exercise to better learn about
# the platform

set $loader_ready = 0
set $loader_err = 0

define run_function
    set $start = $arg0 
    set $end = $arg1
    set $sp = $arg2
    set $r0 = $arg3
    set $r1 = $arg4
    set $r2 = $arg5
    set $r3 = $arg6

    set $r4 = 0x0
    set $r5 = 0x0
    set $r6 = 0x0
    set $r7 = 0x0
    set $r8 = 0x0
    set $r9 = 0x0
    set $r10 = 0x0
    set $r11 = 0x0

    set $r12 = 0x0

    set $lr = $loader_fallback_begin

    set $pc = $start
    break *$loader_fallback_begin
    continue
    clear *$loader_fallback_begin
end

define init_loader
    if $loader_ready == 0
        source ./temp_files/LoaderFunctionBounds.gdb
        run_function $loader_init_begin $loader_init_end 0x20006000 0x0 0x0 0x0 0x0
        set $exit_status = (unsigned int)return_code
        if $exit_status == 1
            set $loader_ready = 1
        else 
            set $loader_err = 1
        end
    end
    if $loader_err == 1
        print "Error during loader init, you may want to the debug"
    else 
        print "Loader ready"
    end
end

define mass_erase
    if $loader_ready == 0
        init_loader
    end
    if $loader_ready == 1
        run_function $loader_mass_erase_begin $loader_mass_erase_end 0x20006000 0x0 0x0 0x0 0x0
        monitor reset
    else 
        print "Cannot erase flash. Loader init has failed"
    end
end

define checksum_flash
    if $loader_ready == 0
        init_loader
    end
    if $loader_ready == 1
        run_function $loader_checksum_begin $loader_checksum_end 0x20006000 $arg0 $arg1 $arg2 0x0
        set $checksum = (unsigned int)out_checksum
    else 
        print "Cannot checksum flash. Loader init has failed"
    end
end