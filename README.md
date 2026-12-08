# Energy Adaptive Environmental Sampling

Project for the Embedded Systems 25/26 course at UniTn

## This project uses the STMicroelectronics STEVAL-BCN002V1 (BlueTile)

### Build instructions

> Note that the project is being developed on windows
> On a sidenote, the board that I'm using is:
> <ol>
> <li>First and foremost an evaluation board</li>
> <li>Second, a very unsupported one at that</li>
> </ol>
> The only official IDE and software that supports this
> board is at this point 8/9 years old (no, STM32CubeIde and CubeMx 
> do not support it). Since I wanted
> to work with more up-to-date tools, expect a very peculiar
> way of building/debugging this project.

#### Prerequisites
- STLink GDB server: put it in the stlink-gdb-server folder in the root dir of the project
- GNU GDB for STM32: put it in the gnu-gdb-for-stm32 folder in the root dir of the project
- GNU tools for STM32: put the entire toolchain in gnu-tools-stm32 (bin+lib+share+arm-none-eabi)
- Install the BlueNRG-1 ST-Link utility from STM (for the USB drivers) and copy the contents of its ST-LINK_Utility folder inside bluenrg2-programmer
- Cmake somewhere on the PATH env variable
- ninja, also in the PATH
- Python (idk what version, say at least 3.10)

> ***N.B.*** Even if I'm on Windows, I have MinGW 32 and 64 installed + Bash for Windows, with all their Linux commands on the PATH. So I almost always use Linux shell commands during both the building and debugging. If you're using a normal Windows shell, you won't be able to use this project. But also on Linux you won't be able to use it as-is, since all external executables are used with a .exe extension! So make sure to change that (also, I don't think the BlueNRG programmer exists for Linux)

#### Building
> First, build the CRC computation program found under Crc32Compute
> Just use cmake+ninja to build the executable. It will be automatically copied where expected
1. Use cmake in the root dir of the project with either "Debug" or "Release" configuration (Release is probably broken for now), to generate the build files
2. Run ninja with target "EnergyAdaptiveEnvSampling" to build the elf file and the .bin counterpart

### Debugging

> ***Since I'm working with Visual Studio Code, the following setup is only for that IDE***

- If you intend to modify/view the source files, also make sure to install the Clangd extension and to have the clangd server on the PATH
- Install the Cortex-Debug extension
- In launch.json replace "serialNumber" with your ST-Link's SN
- Start the debugging session and hope it works. 

Before launching the debugger, the following happens:
-  ./python_scripts/flash_binary.py is called with the project's binary file and its start in the flash. The script uses the BlueNRG-1 programmer to verify if the contents of the flash differ from the binary. If not, the debugger starts, else it performs reprogramming and then the debugger is launched

As I said before, this board is very much unsopprted officially by the modern tools provided by STM, and the ST-Link debugger is a demonstration of that. As far as I know, debugging the device with the latest server works perfectly, but since it is not recognized as supported, the server provides a useless memory map to the GDB client, to add insult to injury, you cannot either directly or indirectly tell the server to use a custom mmap (that would either require compiling an open source server while adding support for the board, such as https://github.com/stlink-org/stlink, or writing a middleman program that filters the TCP connection between the client and server and sends the correct map when requestes, which would still mean that automatically programming the flash is still not possible because even if the client considers some memory as flash, the server does not and even if it did, no one tells you that it would be able to interact with the very old programmer for the BlueNRG. Other options, such as runtime-patching the server, are insane for such project). All of this can be summirized in the fact that the flash programming is currently performed by an external script and writing during the debugging session is currently unsopported. A flasher has been implemented and some GDB commands to use it are defined at the start of the session, but for now it is not really usable (p.s. using GDB script system to define those commands has been frustrating. I would have used python support for GDB, if it was'nt disabled in the precompiled client). 
Other problems do exist, for example: breakpoints in flash memory do not automatically work, since the GDB client expects all memory to be directly R/W, which is a lie told by the server. To solve that specific problem, a custom memory map is defined (only client side) immediately after attach.

When quitting the debugging session, a postDebug task runs ./python_scripts/reset_mcu.py, which, as the name suggests, resets the target device 

#### Regarding SVD files

They seem to be a good idea in general, but some peripherals and core registers have specific behaviour triggered on read (even in debug mode), which is done automatically by extension supporting SVD files. I do not want to debug problems caused by such thing. However, I will leave the SVD files I found inside the SVD directory