# CSOPESY Major Output 2

Group 15's C++17 multitasking OS emulator combines FCFS and round-robin scheduling with demand paging and FIFO page replacement.

## Run the emulator

Download or clone this repository. From the CSOPESY folder on Windows, run:

```powershell
.\csopesy.exe
```

Enter `initialize` to load the configuration. The [project README](CSOPESY/README.txt) lists the group members, source entry point, and build commands.

## Technical report and practice recording

- [Group 15 PowerPoint technical report](CSOPESY_MO2_Group15_Technical_Report.pptx)
- [Assignment example recording (MP4)](examples/MO2_Assignment_Example.mp4)
- [Practice configuration with one physical frame](examples/config-one-frame.txt)

To reproduce the recording, start a fresh emulator from the `CSOPESY` folder and enter the following lines. Wait for the process to finish before typing `process-smi`.

```text
initialize ../examples/config-one-frame.txt
screen -c process2 2048 "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; READ varC 0x500; PRINT(\"Result: \" + varC)"
process-smi
exit
vmstat
exit
```

The process log prints `Result: 15`. In a fresh run with this configuration, `vmstat` reports three pages brought into RAM and two evictions. Core IDs, timestamps, and idle ticks vary. The video demonstrates the assignment example. Each official quiz question supplies its own test case and parameters.
