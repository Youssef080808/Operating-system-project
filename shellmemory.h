#define MEM_SIZE 1000
#define FRAME_SIZE 3
#define FRAME_STORE_SIZE (((MEM_SIZE / 2) / FRAME_SIZE) * FRAME_SIZE) 

void assert_frame_store_is_empty(void);
size_t allocate_frame(const char *line1, const char *line2, const char *line3);
void free_frame(size_t index);
const char *get_line(size_t index);
void reset_frame_store_allocator(void);

void mem_init();
char *mem_get_value(char *var);
void mem_set_value(char *var, char *value);
