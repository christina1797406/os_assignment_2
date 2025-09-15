# OS-Assignment2
This repository is for a group assignment for operating systems

## To compile:
```
gcc -o output memsim.c
```

## To run the program: 
```
./output [tracefile] [number of frames] [replacement algorithm] [mode]
```

### Example: 
```
./output trace1 4 lru debug
./output trace2 8 clock quiet
```