#include <stdio.h>
#include <stdlib.h> /* for malloc, rand */
#include <string.h>
#include <time.h> /* for seeding rand */

int next_free = 0;    /* index of next free frame */
int current_time = 0; /* to keep track of time for lru */
int clock_hand = 0;   /* for clock replacement */
int last_index = -1;

typedef struct {
  int pageNo;
  int modified;
  int referenced; /* for clock and lru */
  int load_time;  /* for lru */
} page;

/* renaming enum valubes to avoid conflict */
enum repl {
  repl_random,
  repl_fifo, /* Ignore fifo replacement policy - not assessed according to
                assignment specs */
  repl_lru,
  repl_clock
};

page *frameTable; /* array to hold pages currently in memory */
int createMMU(int);
int checkInMemory(int);
int allocateFrame(int);
page selectVictim(int, enum repl);
const int pageoffset = 12; /* Page size is fixed to 4 KB */
int numFrames;

/* Creates the page table structure to record memory allocation */
int createMMU(int frames) {
  frameTable = (page *)malloc(frames * sizeof(page)); /* allocate page table */
  if (frameTable == NULL) {
    return -1;
  } /* error if page table allocation failed */

  for (int i = 0; i < frames; i++) {
    frameTable[i].pageNo = -1;    /* frame is empty */
    frameTable[i].modified = 0;   /* unmodified */
    frameTable[i].referenced = 0; /* not referenced */
    frameTable[i].load_time = 0;  /* not loaded */
  }

  return 0;
}

/* Checks for residency: returns frame no or -1 if not found */
int checkInMemory(int page_number) {
  for (int i = 0; i < numFrames; i++) {
    if (frameTable[i].pageNo == page_number) {
      frameTable[i].referenced = 1;
      frameTable[i].load_time = current_time;  // updates recency for LRU
      return i;                                // return the frame index
    }
  }
  return -1;  // page not resident
}

/* allocate page to the next free frame and record where it put it */
int allocateFrame(int page_number) {
  int frame_no = next_free; /* choose next free frame */
  frameTable[frame_no].pageNo = page_number;
  frameTable[frame_no].modified = 0;    /* not modified when first loaded */
  frameTable[frame_no].referenced = 1;  // initialize reference bit
  frameTable[frame_no].load_time = current_time;  // record load time here
  next_free++;                                    /* point to next free frame */
  return frame_no;
}

/* Selects a victim for eviction/discard according to the replacement algorithm,
 * returns chosen frame_no  */
page selectVictim(int page_number, enum repl mode) {
  page victim;

  // initialize victim index
  int victim_index = -1;

  // implement the replacement algorithms according to mode
  if (mode == repl_lru) {
    int min_time = frameTable[0].load_time;
    victim_index = 0;

    for (int i = 1; i < numFrames; i++) {
      if (frameTable[i].load_time < min_time) {
        min_time = frameTable[i].load_time;
        victim_index = i;
      }
    }
  } else if (mode == repl_random) {
    victim_index = rand() % numFrames;

  } else if (mode == repl_clock) {
    while (1) {
      if (frameTable[clock_hand].referenced == 0) {
        victim_index = clock_hand;
        clock_hand = (clock_hand + 1) % numFrames;  // move clock hand
        break;
      } else {
        frameTable[clock_hand].referenced = 0;      // give second chance
        clock_hand = (clock_hand + 1) % numFrames;  // move clock hand
      }
    }
  }

  last_index = victim_index;                          // update last_index
  victim = frameTable[victim_index];                  // get the victim page
  frameTable[victim_index].pageNo = page_number;      // replace with new page
  frameTable[victim_index].referenced = 1;            // mark as referenced
  frameTable[victim_index].load_time = current_time;  // update load time
  frameTable[victim_index].modified = 0;  // new page is not modified

  return (victim);
}

int main(int argc, char *argv[]) {
  char *tracename;
  int page_number, frame_no, done;
  int do_line, i;
  int no_events, disk_writes, disk_reads;
  int debugmode;
  enum repl replace;
  int allocated = 0;
  int victim_page;
  unsigned address;
  char rw;
  page Pvictim;
  FILE *trace;

  if (argc < 5) {
    printf(
        "Usage: ./memsim inputfile numberframes replacementmode debugmode \n");
    exit(-1);
  } else {
    tracename = argv[1];
    trace = fopen(tracename, "r");
    if (trace == NULL) {
      printf("Cannot open trace file %s \n", tracename);
      exit(-1);
    }
    numFrames = atoi(argv[2]);
    if (numFrames < 1) {
      printf("Frame number must be at least 1\n");
      exit(-1);
    }
    if (strcmp(argv[3], "lru\0") == 0)
      replace = repl_lru;
    else if (strcmp(argv[3], "rand\0") == 0)
      replace = repl_random;
    else if (strcmp(argv[3], "clock\0") == 0)
      replace = repl_clock;
    else if (strcmp(argv[3], "fifo\0") == 0)
      replace = repl_fifo;
    else {
      printf("Replacement algorithm must be rand/fifo/lru/clock  \n");
      exit(-1);
    }

    if (strcmp(argv[4], "quiet\0") == 0)
      debugmode = 0;
    else if (strcmp(argv[4], "debug\0") == 0)
      debugmode = 1;
    else {
      printf("Replacement algorithm must be quiet/debug  \n");
      exit(-1);
    }
  }

  done = createMMU(numFrames);
  if (done == -1) {
    printf("Cannot create MMU");
    exit(-1);
  }
  no_events = 0;
  disk_writes = 0;
  disk_reads = 0;

  do_line = fscanf(trace, "%x %c", &address, &rw);
  while (do_line == 2) {
    page_number = address >> pageoffset;
    frame_no = checkInMemory(page_number); /* ask for physical address */

    if (frame_no == -1) {
      disk_reads++; /* Page fault, need to load it into memory */
      if (debugmode) printf("Page fault %8d \n", page_number);
      if (allocated < numFrames) /* allocate it to an empty frame */
      {
        frame_no = allocateFrame(page_number);
        allocated++;
      } else {
        Pvictim = selectVictim(page_number,
                               replace); /* returns page number of the victim */
        frame_no = last_index; /* find out the frame the new page is in */

        if (Pvictim.modified) /* need to know victim page and modified  */
        {
          disk_writes++;
          if (debugmode) printf("Disk write %8d \n", Pvictim.pageNo);
        } else if (debugmode)
          printf("Discard    %8d \n", Pvictim.pageNo);
      }
    }
    if (rw == 'R') {
      if (debugmode) printf("reading    %8d \n", page_number);
    } else if (rw == 'W') {
      // mark page in page table as written - modified
      frameTable[frame_no].modified = 1; /* marked as modified */
      if (debugmode) printf("writing   %8d \n", page_number);
    } else {
      printf("Badly formatted file. Error on line %d\n", no_events + 1);
      exit(-1);
    }

    no_events++;
    current_time++; /* increment time after each event for lru */
    do_line = fscanf(trace, "%x %c", &address, &rw);
  }

  printf("total memory frames:  %d\n", numFrames);
  printf("events in trace:      %d\n", no_events);
  printf("total disk reads:     %d\n", disk_reads);
  printf("total disk writes:    %d\n", disk_writes);
  printf("page fault rate:      %.4f\n", (float)disk_reads / no_events);
}
