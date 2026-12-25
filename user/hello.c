/* Qodora Kernel user program: a real freestanding ELF32 executable.
   Loaded by the kernel ELF loader, runs at ring 3 (CPL3), and can
   only talk to the kernel through int 0x80 syscalls.
   Designed and developed by Shiboshree Roy. */
#include <stdint.h>

static int syscall(int num, int a1, int a2, int a3)
{
    int ret;
    __asm__ volatile("int $0x80"
                     : "=a"(ret)
                     : "a"(num), "b"(a1), "c"(a2), "d"(a3)
                     : "memory");
    return ret;
}

static uint32_t slen(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static void print(const char *s)
{
    syscall(1, 1, (int)s, (int)slen(s)); /* write(1, s, len) */
}

static void print_uint(uint32_t v)
{
    char buf[12];
    int i = 0;
    if (!v) {
        print("0");
        return;
    }
    while (v) {
        buf[i++] = (char)('0' + (v % 10));
        v /= 10;
    }
    /* reverse in place */
    for (int a = 0, b = i - 1; a < b; a++, b--) {
        char t = buf[a];
        buf[a] = buf[b];
        buf[b] = t;
    }
    buf[i] = 0;
    print(buf);
}

/* writable data segment: proves the loader maps .data/.bss too */
static int counter = 40;
static char scratch[64];

void _start(void)
{
    uint32_t cs;
    __asm__ volatile("mov %%cs,%0" : "=r"(cs));

    print("Hello from ELF program! Loaded by the Qodora ELF loader.\n");
    print("hello.elf: running at CPL=");
    print_uint(cs & 3);
    print(", getpid()=");
    print_uint((uint32_t)syscall(5, 0, 0, 0));
    print(", uptime_ticks=");
    print_uint((uint32_t)syscall(3, 0, 0, 0));
    print("\n");

    counter += 2;                 /* .data write: 40 -> 42 */
    scratch[0] = 'O';             /* .bss write */
    scratch[1] = 'K';
    scratch[2] = 0;
    print("hello.elf: data+bss ");
    print(scratch);
    print(", exiting with code ");
    print_uint((uint32_t)counter);
    print("\n");

    syscall(2, counter, 0, 0);    /* exit(42) */
    for (;;) {
    }
}
