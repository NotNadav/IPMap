# IP Map Tool

## Requirements

- windows
- MinGW compiler (gcc)

## Build

open a command prompt in the folder containing the file and run:

```
gcc ipmap.c -o ipmap.exe -lwinhttp -lshell32
```

## Usage

to look up a specific address:

```
ipmap.exe 8.8.8.8
```

to look up your own address, run without an address and press Enter:

```
ipmap.exe
```
