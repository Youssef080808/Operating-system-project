#include <stdio.h>
#include <stdlib.h>
#include <string.h> // memset
#include "shell.h" // MAX_USER_INPUT
#include "shellmemory.h"
#include "pcb.h"

int pcb_has_next_instruction(struct PCB *pcb) {
    // have next if pc < line_count.
    // Sanity check: count = 0  ==> never have next. Good!
    return pcb->pc < *pcb->max_pages * FRAME_SIZE;
}


size_t pcb_next_instruction(struct PCB *pcb) {
    int page = pcb->pc / FRAME_SIZE;
    int offset = pcb->pc % FRAME_SIZE;
    int frame = (*pcb->pageTable)[page];
    return frame * FRAME_SIZE + offset;
}

struct PCB *create_process(const char *filename, struct PCB *repeat) {
    // We have 2 main tasks:
    // load all the code in the script file into shellmemory, and
    // allocate+fill a PCB.

    // We don't want to allocate a PCB until we know we actually need one,
    // so let's first make sure we can open the file.
    FILE *script = fopen(filename, "rt");
    if (!script) {
        perror("failed to open file for create_process");
        return NULL;
    }
    struct PCB *pcb = create_process_from_FILE(script, repeat);
    // Update the pcb name according to the filename we received.
    pcb->name = strdup(filename);
}

struct PCB *create_process_from_FILE(FILE *script, struct PCB *repeat) {
    // We can open the file, so we'll be making a process.
    struct PCB *pcb = malloc(sizeof(struct PCB));

    // The PID is the only weird part. They need to be distinct,
    // so let's use a static counter.
    static pid fresh_pid = 1;
    pcb->pid = fresh_pid++;

    // name should be the empty string, according to doc comment.
    pcb->name = "";
    // next should be NULL, according to doc comment.
    pcb->next = NULL;

    // pc is always initially 0.
    pcb->pc = 0;

    for (int i = 0; i < FRAME_STORE_SIZE / 3; i++) *pcb->pageTable[i] = -1;

    if (repeat->pid != -1) {
	    pcb->line_count = repeat->line_count;
	    pcb->line_base = repeat->line_base;
	    pcb->pageTable = repeat->pageTable;
	    pcb->max_pages = repeat->max_pages;
    } else {
	free(repeat);
        // create initial values for base and count, in case we fail to read
        // any lines from the file. That way we'll end up with an empty process
        // that terminates as soon as it is scheduled -- reasonable behavior for
        // an empty script.
        // If we don't do this, and the loop below never runs, base would be
        // unitialized, which would be catastrophic.
        pcb->line_count = 0;
        pcb->line_base = 0;

        // We're told to assume lines of files are limited to 100 characters.
        // That's all well and good, but for implementing # we need to read
        // actual user input, and _that_ is limited to 1000 characters.
        // It's unclear if we should assume it's also limited to 100 for this
        // purpose. If you did assume that, that's OK! We didn't.
        char linebuf[MAX_USER_INPUT];
        char linebuf2[MAX_USER_INPUT];
        char linebuf3[MAX_USER_INPUT];
        int page_index = 0;
        while (!feof(script)) {
            memset(linebuf, 0, sizeof(linebuf));
            fgets(linebuf, MAX_USER_INPUT, script);
	    memset(linebuf2, 0, sizeof(linebuf));
            if (NULL == fgets(linebuf2, MAX_USER_INPUT, script)) strcpy(linebuf2, "\n");
	    memset(linebuf3, 0, sizeof(linebuf));
            if (NULL == fgets(linebuf3, MAX_USER_INPUT, script)) strcpy(linebuf3, "\n");

            size_t index = allocate_frame(linebuf, linebuf2, linebuf3);
            // If we've run out of memory, clean up the partially-allocated
            // pcb and return NULL.
            if (index == (size_t)(-1)) {
                free_pcb(pcb);
                fclose(script);
                return NULL;
            }

	    (*pcb->pageTable)[page_index] = index;
	    page_index++;

            if (pcb->line_count == 0) {
                // do this on the first iteration only.
                pcb->line_base = index;
            }
            pcb->line_count++;
        }
	*pcb->max_pages = page_index;
    }


    // We're done with the file, don't forget to close it!
    fclose(script);

    // duration should initially match line_count.
    pcb->duration = pcb->line_count;

    return pcb;
}

void free_pcb(struct PCB *pcb) {
    for (size_t ix = 0; ix < *pcb->max_pages; ++ix) {
	int i = (*pcb->pageTable)[ix];
        if (i >= 0) free_frame(i);
    }
    // Free the process name, but only if it's not the empty string.
    // The empty name (for the shell input process) was not malloc'd.
    if (strcmp("", pcb->name)) {
        free(pcb->name);
    }
    free(*pcb->pageTable);
    free(pcb);
}
