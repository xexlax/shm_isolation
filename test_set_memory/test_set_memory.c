#include <linux/module.h>
#include <asm/set_memory.h>

int init_module(void) {
    unsigned long addr = 0;
    set_memory_np(addr, 1);
    set_memory_p(addr, 1);
    return 0;
}
void cleanup_module(void) {}
MODULE_LICENSE("GPL");
