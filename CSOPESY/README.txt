CSOPESY Major Output 2: Multitasking OS (Process Scheduler + Demand-Paging Memory Manager)
Group 15 members:
  1. Ronnie Abiog Jr.
  2. Dlareinnej Jherby Jaime
  3. Jonah Paolo Pajarillo

Entry file (main function): src/main.cpp

Build (requires g++ with C++17 and pthreads, e.g. MSYS2/MinGW-w64 on Windows).
Open a terminal in this folder, then use ONE of these:

  1. Windows, easiest: double-click build.bat (or type build.bat).

  2. With make installed (on MinGW-w64 the tool is usually called mingw32-make):
       make
     or
       mingw32-make

  3. Without make, in any terminal (cmd, PowerShell, Git Bash, MSYS2, Linux) - one line:
       g++ -std=c++17 -O2 -Wall -Wextra -pthread -static -Isrc src/config/Config.cpp src/console/CommandInterpreter.cpp src/console/ConsoleUI.cpp src/console/MainMenu.cpp src/console/ProcessScreen.cpp src/main.cpp src/memory/BackingStore.cpp src/memory/MemoryManager.cpp src/process/Instruction.cpp src/process/InstructionGenerator.cpp src/process/InstructionParser.cpp src/process/Process.cpp src/process/ProcessTable.cpp src/report/MemoryReport.cpp src/report/ReportGenerator.cpp src/scheduler/CpuCore.cpp src/scheduler/FCFSScheduler.cpp src/scheduler/ProcessGenerator.cpp src/scheduler/RRScheduler.cpp src/scheduler/Scheduler.cpp src/util/CpuClock.cpp src/util/NumberParse.cpp src/util/Timestamp.cpp -o csopesy.exe

     Shorter form for bash shells only (cmd and PowerShell do not expand the * wildcards):
       g++ -std=c++17 -O2 -Wall -Wextra -pthread -static -Isrc src/*.cpp src/*/*.cpp -o csopesy

  -static lets csopesy.exe run on machines without MSYS2 installed. On Linux it can be removed.
  Close a running csopesy.exe before rebuilding, or the build fails with "Permission denied".

Run:
  Windows:  csopesy.exe
  Linux:    ./csopesy
  config.txt is read from the current folder; if it is not there, from the folder that holds
  the exe. "initialize <path>" reads a config file from any other location.

Memory model: demand paging with FIFO page replacement. Pages that are evicted are written to
csopesy-backing-store.txt (created on initialize). One CPU tick is about 10 ms of real time.

Note: only config.txt is edited during the quiz; do not recompile.
