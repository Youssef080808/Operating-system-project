#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "shellmemory.h"

#define true 1
#define false 0
#define FRAME_SIZE 3
#define FRAME_STORE_SIZE (((MEM_SIZE / 2) / FRAME_SIZE) * FRAME_SIZE)
#define VAR_STORE_SIZE (MEM_SIZE - FRAME_STORE_SIZE)

// ---------------------
// Line memory for program lines; for part 2.
// ---------------------

// We know that program lines will be read, but not modified, until they are
// removed from the line memory. Therefore, we can provide the line directly
// to requests, rather than copying it. Freeing a program will free all of its
// lines.
// When a line is saved, it should be copied. This way, it can be saved from
// a stack-allocated buffer without fear of losing it when the buffer is freed.


// We have two choices:
//  1. Offer an API that lets the client allocate one line at a time.
//  2. Offer an API that allocates whole programs at a time, and tracks their
//      locations for being freed later.
// (2) sounds harder, and it is, but that work needs to be done _somewhere_.
// The description suggests that rather than doing it here, we can do it in
// the PCB, so we'll do that. This will translate better to having page tables
// in PCBs in part 3 so it's probably the more sensible approach.

// Therefore, our API is to allocate one line at a time. Normally, we'd have
// to worry about fragmentation and contiguity, but, we're supposed to allocate
// everything before anything runs, and everything runs to completion before
// any more commands can execute, AND there's no recursive source/exec.
// All of that combined means we don't have to worry about fragmentation
// at all: between invocations of source/exec, the linememory will be EMPTY!
//
// Actually, there is one case of 'recursive' exec: the tests that look like
//   exec .... #
//   echo shell
//   exec ....
// The 'shell program' will recursively exec. The correct behavior in these
// cases is to enqueue new program(s), not run them to completion immediately.
// We're told we can assume that 1000 lines is enough to hold every program
// that is being tested simultaneously, so we won't worry about the condition
// that the linememory is empty once exec has been called with #.
// At that point, the assumption tells us that there is enough memory left.
struct program_frame {
    int allocated; // for sanity-checking
    char *line[FRAME_SIZE];
};

#define NUM_FRAMES (FRAME_STORE_SIZE / FRAME_SIZE)

static struct program_frame frame_store[NUM_FRAMES];
// So we simply record the next free index in a variable.
// We can't reset this whenever a PCB is freed, because we might be running
// with # and the shell might be about to allocate another program and that
// program might not fit in the first hole! So we provide a function to reset
// this, which should be called whenever `exec` is called and we're not in
// 'background mode.'
void reset_frame_store_allocator() {
    assert_frame_store_is_empty();
}

// The comments above detail an important, nontrivial invariant, that the
// linememory is completely empty at certain times.
// For sanity checking, we provide an additional function to assert that the
// the linememory is empty.

void assert_frame_store_is_empty() {
    for (size_t i = 0; i < NUM_FRAMES; ++i) {
        assert(!frame_store[i].allocated);
        assert(frame_store[i].line[0] == NULL);
	assert(frame_store[i].line[1] == NULL);
	assert(frame_store[i].line[2] == NULL);
    }
}

// note that init_linemem is not exposed from the header.
// We made init_mem call init_linemem, down below.
void init_frame_store() {
    for (size_t i = 0; i < NUM_FRAMES; ++i) {
        frame_store[i].allocated = false;
        frame_store[i].line[0] = NULL;
	frame_store[i].line[1] = NULL;
	frame_store[i].line[2] = NULL;
    }
}

size_t get_free_frame() {
    for (size_t i = 0; i < NUM_FRAMES; i++) {
	if (!frame_store[i].allocated) return i;
    }
    return (size_t) -1;
}

size_t allocate_frame(const char *line1, const char *line2, const char *line3) {
    size_t index = get_free_frame();
    if (index == (size_t) -1) return (size_t) -1;

    assert(!frame_store[index].allocated);
    frame_store[index].allocated = true;
    // As described above, the allocator is only borrowing the string passed to it,
    // but linememory must own all strings it contains, so we need to copy the
    // string. (If you don't know what that means, see [Note: OBS].)
    frame_store[index].line[0] = strdup(line1);
    frame_store[index].line[1] = strdup(line2);
    frame_store[index].line[2] = strdup(line3);
    return index;
}

// To free a line, we must deallocate it and mark it unused.
// We don't mess with next_free_line for the reasons described above.
void free_frame(size_t index) {
    assert(index < NUM_FRAMES);
    free(frame_store[index].line[0]);
    free(frame_store[index].line[1]);
    free(frame_store[index].line[2]);
    frame_store[index].allocated = false;
    frame_store[index].line[0] = NULL;
    frame_store[index].line[1] = NULL;
    frame_store[index].line[2] = NULL;
}

// Return a const pointer to ensure the caller doesn't do something horrific,
// like try to free it.
const char *get_line(size_t index) {
	int frame = index / FRAME_SIZE;
	int offset = index % FRAME_SIZE;
	return frame_store[frame].line[offset];
}

// [Note: OBS]
// Thinking about memory in terms of "owners" and "borrowers" was
// popularized by Rust, and recently formalized by so-called
// Ownership and Borrowing Systems. They are a concrete way to ensure that our
// programs do not leak memory or access invalid memory, at the cost of
// potentially copying data sometimes that it is not necessary to.
// A small price to pay!
// We highly recommend looking into how this works and using it as
// a mental model when you program.

// --------------------- 
// Key-value memory for variables; from part 1.
// ---------------------

struct memory_struct {
    char *var;
    char *value;
};

struct memory_struct var_store[VAR_STORE_SIZE];

// Helper functions
int match(char *model, char *var) {
    int i, len = strlen(var), matchCount = 0;
    for (i = 0; i < len; i++) {
        if (model[i] == var[i]) matchCount++;
    }
    if (matchCount == len) {
        return 1;
    } else return 0;
}

// Shell memory functions

void mem_init(){
    int i;
    for (i = 0; i < VAR_STORE_SIZE; i++) {		
        // Include a character that's impossible to type so that
        // we don't mistake an empty entry for an entry named 'none'.
        var_store[i].var   = "none\1";
        var_store[i].value = "none";
    }

    init_frame_store();
}

// Set key value pair
void mem_set_value(char *var_in, char *value_in) {
    int i;

    for (i = 0; i < VAR_STORE_SIZE; i++) {
        if (strcmp(var_store[i].var, var_in) == 0) {
            free(var_store[i].value);
            var_store[i].value = strdup(value_in);
            return;
        } 
    }

    //Value does not exist, need to find a free spot.
    for (i = 0; i < VAR_STORE_SIZE; i++) {
        if (strcmp(var_store[i].var, "none\1") == 0) {
            var_store[i].var   = strdup(var_in);
            var_store[i].value = strdup(value_in);
            return;
        } 
    }

    return;
}

//get value based on input key
char *mem_get_value(char *var_in) {
    int i;

    for (i = 0; i < VAR_STORE_SIZE; i++) {
        if (strcmp(var_store[i].var, var_in) == 0){
            return strdup(var_store[i].value);
        } 
    }
    return NULL;
}
