/* ============================================================
   Qodora Kernel v1.0.0 — a real, bootable, from-scratch x86 kernel
   Designed and developed by Shiboshree Roy (Qodora)
   32-bit protected mode, Multiboot 1, freestanding C (no libc).
   VGA + serial console, GDT/IDT/PIC/PIT, PS/2 keyboard,
   physical frame allocator, heap, RamFS, cooperative tasks, shell.
   ============================================================ */
#include <stdint.h>
#include <stddef.h>

/* ---------------- port IO ---------------- */
static inline void outb(uint16_t p, uint8_t v){ __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline uint8_t inb(uint16_t p){ uint8_t r; __asm__ volatile("inb %1,%0":"=a"(r):"Nd"(p)); return r; }
static inline void io_wait(void){ outb(0x80,0); }

/* ---------------- own string/memory ---------------- */
static size_t kstrlen(const char*s){ size_t n=0; while(s[n])n++; return n; }
static int kstrcmp(const char*a,const char*b){ while(*a&&*a==*b){a++;b++;} return (uint8_t)*a-(uint8_t)*b; }
static int kstrncmp(const char*a,const char*b,size_t n){ for(size_t i=0;i<n;i++){ if(a[i]!=b[i]||!a[i]) return (uint8_t)a[i]-(uint8_t)b[i]; } return 0; }
static void *kmemset(void*d,int v,size_t n){ uint8_t*p=d; while(n--)*p++=(uint8_t)v; return d; }
static void *kmemcpy(void*d,const void*s,size_t n){ uint8_t*dd=d; const uint8_t*ss=s; while(n--)*dd++=*ss++; return d; }
static char *kstrcpy(char*d,const char*s){ char*r=d; while((*d++=*s++)); return r; }

/* ---------------- serial COM1 ---------------- */
#define COM1 0x3F8
static void serial_init(void){
    outb(COM1+1,0x00); outb(COM1+3,0x80); outb(COM1+0,0x01); outb(COM1+1,0x00);
    outb(COM1+3,0x03); outb(COM1+2,0xC7); outb(COM1+4,0x0B);
}
static void serial_putc(char c){
    if(c=='\n') serial_putc('\r');
    while(!(inb(COM1+5)&0x20)){}
    outb(COM1,(uint8_t)c);
}
static int serial_ready(void){ return inb(COM1+5)&0x01; }
static char serial_getc(void){ return (char)inb(COM1); }

/* ---------------- VGA text 80x25 ---------------- */
#define VGA_W 80
#define VGA_H 25
static volatile uint16_t *vga = (volatile uint16_t*)0xB8000;
static int vga_x=0, vga_y=0;
static uint8_t vga_attr=0x0F; /* white on black */
static void vga_cursor(void){
    uint16_t pos=(uint16_t)(vga_y*VGA_W+vga_x);
    outb(0x3D4,0x0F); outb(0x3D5,(uint8_t)(pos&0xFF));
    outb(0x3D4,0x0E); outb(0x3D5,(uint8_t)(pos>>8));
}
static void vga_scroll(void){
    if(vga_y<VGA_H) return;
    for(int i=0;i<(VGA_H-1)*VGA_W;i++) vga[i]=vga[i+VGA_W];
    for(int i=(VGA_H-1)*VGA_W;i<VGA_H*VGA_W;i++) vga[i]=(uint16_t)(vga_attr<<8|' ');
    vga_y=VGA_H-1;
}
static void vga_putc(char c){
    if(c=='\n'){ vga_x=0; vga_y++; }
    else if(c=='\r'){ vga_x=0; }
    else if(c=='\b'){ if(vga_x>0){ vga_x--; vga[vga_y*VGA_W+vga_x]=(uint16_t)(vga_attr<<8|' ');} }
    else if(c=='\t'){ vga_x=(vga_x+8)&~7; if(vga_x>=VGA_W){vga_x=0;vga_y++;} }
    else{
        vga[vga_y*VGA_W+vga_x]=(uint16_t)(vga_attr<<8|(uint8_t)c);
        if(++vga_x>=VGA_W){ vga_x=0; vga_y++; }
    }
    vga_scroll(); vga_cursor();
}
static void vga_clear(void){
    for(int i=0;i<VGA_W*VGA_H;i++) vga[i]=(uint16_t)(vga_attr<<8|' ');
    vga_x=vga_y=0; vga_cursor();
}

/* ---------------- console print ---------------- */
static void putc(char c){ vga_putc(c); serial_putc(c); }
static void puts(const char*s){ while(*s) putc(*s++); }
static void putu(uint32_t v){
    char buf[12]; int i=0;
    if(!v){ putc('0'); return; }
    while(v){ buf[i++]='0'+(v%10); v/=10; }
    while(i--) putc(buf[i]);
}
static void puti(int32_t v){ if(v<0){ putc('-'); putu((uint32_t)(-v)); } else putu((uint32_t)v); }
static void puthex(uint32_t v){
    puts("0x");
    for(int i=28;i>=0;i-=4){ uint32_t d=(v>>i)&0xF; putc(d<10?'0'+d:'A'+d-10); }
}
static void panic(const char*msg){
    __asm__ volatile("cli");
    vga_attr=0x4F;
    puts("\n*** QODORA KERNEL PANIC: "); puts(msg); puts(" ***\nSystem halted.\n");
    for(;;) __asm__ volatile("hlt");
}

/* ---------------- GDT ---------------- */
struct gdt_entry{ uint16_t limit_lo, base_lo; uint8_t base_mid, access, gran, base_hi; } __attribute__((packed));
struct gdt_ptr{ uint16_t limit; uint32_t base; } __attribute__((packed));
static struct gdt_entry gdt[3];
static struct gdt_ptr gdtp;
extern void gdt_flush(uint32_t);
static void gdt_set(int i,uint32_t base,uint32_t limit,uint8_t access,uint8_t gran){
    gdt[i].base_lo=base&0xFFFF; gdt[i].base_mid=(base>>16)&0xFF; gdt[i].base_hi=(base>>24)&0xFF;
    gdt[i].limit_lo=limit&0xFFFF; gdt[i].gran=((limit>>16)&0x0F)|(gran&0xF0); gdt[i].access=access;
}
static void gdt_init(void){
    gdtp.limit=sizeof(gdt)-1; gdtp.base=(uint32_t)&gdt;
    gdt_set(0,0,0,0,0);
    gdt_set(1,0,0xFFFFFFFF,0x9A,0xCF); /* code */
    gdt_set(2,0,0xFFFFFFFF,0x92,0xCF); /* data */
    gdt_flush((uint32_t)&gdtp);
}

/* ---------------- IDT / PIC / PIT / keyboard ---------------- */
struct idt_entry{ uint16_t base_lo, sel; uint8_t zero, flags; uint16_t base_hi; } __attribute__((packed));
struct idt_ptr{ uint16_t limit; uint32_t base; } __attribute__((packed));
static struct idt_entry idt[256];
static struct idt_ptr idtp;
extern void idt_flush(uint32_t);
#define ISR(n) extern void isr##n(void)
ISR(0);ISR(1);ISR(2);ISR(3);ISR(4);ISR(5);ISR(6);ISR(7);ISR(8);ISR(9);ISR(10);ISR(11);
ISR(12);ISR(13);ISR(14);ISR(15);ISR(16);ISR(17);ISR(18);ISR(19);ISR(20);ISR(21);ISR(22);
ISR(23);ISR(24);ISR(25);ISR(26);ISR(27);ISR(28);ISR(29);ISR(30);ISR(31);
extern void irq0(void); extern void irq1(void);

struct regs{ uint32_t ds, edi, esi, ebp, esp, ebx, edx, ecx, eax, int_no, err; };
static volatile uint32_t ticks=0;

#define KB_BUF 256
static volatile char kb_buf[KB_BUF];
static volatile int kb_head=0, kb_tail=0;
static int shift_down=0;
static const char kb_map[128]={
 0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b', '\t',
 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0, 'a', 's',
 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ', 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const char kb_map_shift[128]={
 0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b', '\t',
 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n', 0, 'A', 'S',
 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0, '|', 'Z', 'X', 'C', 'V',
 'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' ', 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static void idt_set(int i,uint32_t base,uint16_t sel,uint8_t flags){
    idt[i].base_lo=base&0xFFFF; idt[i].base_hi=(base>>16)&0xFFFF;
    idt[i].sel=sel; idt[i].zero=0; idt[i].flags=flags;
}
static void pic_remap(void){
    outb(0x20,0x11); io_wait(); outb(0xA0,0x11); io_wait();
    outb(0x21,0x20); io_wait(); outb(0xA1,0x28); io_wait();
    outb(0x21,0x04); io_wait(); outb(0xA1,0x02); io_wait();
    outb(0x21,0x01); io_wait(); outb(0xA1,0x01); io_wait();
    outb(0x21,0xFC); outb(0xA1,0xFF); /* unmask IRQ0 timer + IRQ1 keyboard only */
}
static void idt_init(void){
    idtp.limit=sizeof(idt)-1; idtp.base=(uint32_t)&idt;
    kmemset(&idt,0,sizeof(idt));
    void (*isrs[32])(void)={isr0,isr1,isr2,isr3,isr4,isr5,isr6,isr7,isr8,isr9,isr10,isr11,
        isr12,isr13,isr14,isr15,isr16,isr17,isr18,isr19,isr20,isr21,isr22,isr23,isr24,
        isr25,isr26,isr27,isr28,isr29,isr30,isr31};
    for(int i=0;i<32;i++) idt_set(i,(uint32_t)isrs[i],0x08,0x8E);
    pic_remap();
    idt_set(32,(uint32_t)irq0,0x08,0x8E);
    idt_set(33,(uint32_t)irq1,0x08,0x8E);
    idt_flush((uint32_t)&idtp);
    /* PIT channel 0, 100 Hz */
    uint16_t div=1193182/100;
    outb(0x43,0x36); outb(0x40,div&0xFF); outb(0x40,div>>8);
}
void isr_handler(struct regs r){
    puts("\nCPU exception "); putu(r.int_no); puts(" err="); putu(r.err); putc('\n');
    panic("unhandled CPU exception");
}
void irq_handler(struct regs r){
    if(r.int_no==32){ ticks++; }
    else if(r.int_no==33){
        uint8_t sc=inb(0x60);
        if(sc==0x2A||sc==0x36) shift_down=1;
        else if(sc==0xAA||sc==0xB6) shift_down=0;
        else if(!(sc&0x80)){
            char c=shift_down?kb_map_shift[sc]:kb_map[sc];
            if(c){
                int next=(kb_head+1)%KB_BUF;
                if(next!=kb_tail){ kb_buf[kb_head]=c; kb_head=next; }
            }
        }
    }
    if(r.int_no>=40) outb(0xA0,0x20);
    outb(0x20,0x20);
}

/* ---------------- multiboot + physical frames ---------------- */
struct mb_info{ uint32_t flags, mem_lo, mem_hi, boot_dev, cmdline, mods_count, mods_addr,
    syms[4], mmap_len, mmap_addr; } __attribute__((packed));
struct mb_mmap{ uint32_t size; uint64_t base, len; uint32_t type; } __attribute__((packed));
extern uint32_t kernel_end;
static uint32_t total_ram_kb=0, usable_ram_kb=0;
#define MAX_FRAMES (1024*1024)          /* 4GB / 4KB */
static uint8_t frame_bitmap[MAX_FRAMES/8];
static uint32_t frames_total=0, frames_used=0;
static void frame_set(uint32_t f,int used){
    if(used){ if(!(frame_bitmap[f/8]&(1<<(f%8)))) frames_used++; frame_bitmap[f/8]|=(1<<(f%8)); }
    else{ if(frame_bitmap[f/8]&(1<<(f%8))) frames_used--; frame_bitmap[f/8]&=~(1<<(f%8)); }
}
static uint32_t frame_alloc(void){
    for(uint32_t f=0;f<frames_total;f++)
        if(!(frame_bitmap[f/8]&(1<<(f%8)))){ frame_set(f,1); return f*4096; }
    return 0;
}
static void frame_free(uint32_t addr){ frame_set(addr/4096,0); }
static void memory_init(struct mb_info*mbi){
    kmemset(frame_bitmap,0xFF,sizeof(frame_bitmap)); /* all used, then free usable */
    frames_used=0;
    if(mbi && (mbi->flags&0x40)){
        uint32_t addr=mbi->mmap_addr, end=addr+mbi->mmap_len;
        while(addr<end){
            struct mb_mmap*e=(struct mb_mmap*)addr;
            uint64_t base=e->base, len=e->len;
            total_ram_kb+=(uint32_t)(len/1024);
            if(e->type==1){
                usable_ram_kb+=(uint32_t)(len/1024);
                uint32_t start=(uint32_t)((base+4095)/4096);
                uint32_t count=(uint32_t)(len/4096);
                if(start+count>frames_total) frames_total=start+count;
                for(uint32_t f=start;f<start+count&&f<MAX_FRAMES;f++)
                    frame_bitmap[f/8]&=~(1<<(f%8));
            }
            addr+=e->size+4;
        }
    }
    if(!frames_total){ frames_total=32768; total_ram_kb=usable_ram_kb=131072; }
    /* reserve first 1MB + kernel image */
    uint32_t kend=(uint32_t)&kernel_end;
    for(uint32_t a=0;a<kend+4096;a+=4096) frame_set(a/4096,1);
}

/* ---------------- heap (kmalloc/kfree free-list) ---------------- */
#define HEAP_SIZE (4*1024*1024)
static uint8_t heap_arena[HEAP_SIZE] __attribute__((aligned(16)));
struct block{ uint32_t size; int free; struct block*next; };
static struct block*heap_head=NULL;
static uint32_t heap_used=0;
static void heap_init(void){
    heap_head=(struct block*)heap_arena;
    heap_head->size=HEAP_SIZE-sizeof(struct block);
    heap_head->free=1; heap_head->next=NULL;
}
static void*kmalloc(size_t n){
    n=(n+15)&~15;
    for(struct block*b=heap_head;b;b=b->next){
        if(b->free&&b->size>=n){
            if(b->size>n+sizeof(struct block)+16){
                struct block*nb=(struct block*)((uint8_t*)b+sizeof(struct block)+n);
                nb->size=b->size-n-sizeof(struct block); nb->free=1; nb->next=b->next;
                b->next=nb; b->size=n;
            }
            b->free=0; heap_used+=b->size+sizeof(struct block);
            return (uint8_t*)b+sizeof(struct block);
        }
    }
    return NULL;
}
static void kfree(void*p){
    if(!p) return;
    struct block*b=(struct block*)((uint8_t*)p-sizeof(struct block));
    b->free=1; heap_used-=b->size+sizeof(struct block);
    if(b->next&&b->next->free){ b->size+=sizeof(struct block)+b->next->size; b->next=b->next->next; }
}

/* ---------------- RamFS ---------------- */
#define MAX_FILES 32
#define FILE_SIZE 4096
struct file{ char name[32]; char data[FILE_SIZE]; uint32_t size; int used; };
static struct file ramfs[MAX_FILES];
static struct file*fs_find(const char*name){
    for(int i=0;i<MAX_FILES;i++) if(ramfs[i].used&&!kstrcmp(ramfs[i].name,name)) return &ramfs[i];
    return NULL;
}
static int fs_write(const char*name,const char*data){
    struct file*f=fs_find(name);
    if(!f){
        for(int i=0;i<MAX_FILES;i++) if(!ramfs[i].used){ f=&ramfs[i]; break; }
        if(!f) return -1;
        kmemset(f,0,sizeof(*f)); kstrcpy(f->name,name); f->used=1;
    }
    size_t n=kstrlen(data); if(n>=FILE_SIZE)n=FILE_SIZE-1;
    kmemcpy(f->data,data,n); f->data[n]=0; f->size=n;
    return 0;
}
static void fs_init(void){
    kmemset(ramfs,0,sizeof(ramfs));
    fs_write("README.txt",
        "Qodora Kernel v1.0.0\n"
        "Designed and developed by Shiboshree Roy.\n"
        "Type 'help' for commands. Files live in RAM (RamFS).\n");
    fs_write("about.txt",
        "Qodora Kernel: from-scratch x86 kernel.\n"
        "VGA+serial console, interrupts, timer, keyboard,\n"
        "frame allocator, heap, RamFS, cooperative tasks, shell.\n");
}

/* ---------------- cooperative multitasking ---------------- */
extern void context_switch(uint32_t*old_esp,uint32_t new_esp);
#define MAX_TASKS 8
#define TASK_STACK 8192
struct task{ uint32_t esp; int state; /*0 empty 1 ready 2 done*/ char name[16]; };
static struct task tasks[MAX_TASKS];
static uint8_t task_stacks[MAX_TASKS][TASK_STACK] __attribute__((aligned(16)));
static int current_task=0;
static void task_yield(void){
    int next=-1;
    for(int i=1;i<=MAX_TASKS;i++){
        int idx=(current_task+i)%MAX_TASKS;
        if(tasks[idx].state==1){ next=idx; break; }
    }
    if(next<0||next==current_task) return;
    int prev=current_task; current_task=next;
    context_switch(&tasks[prev].esp,tasks[next].esp);
}
static void task_exit(void){
    tasks[current_task].state=2;
    task_yield();
    panic("task_exit returned");
}
static int task_create(const char*name,void(*entry)(void)){
    for(int i=1;i<MAX_TASKS;i++){
        if(tasks[i].state==0||tasks[i].state==2){
            uint32_t*sp=(uint32_t*)(task_stacks[i]+TASK_STACK);
            *--sp=(uint32_t)task_exit;   /* return address if entry returns */
            *--sp=(uint32_t)entry;       /* ret target after popf */
            *--sp=0x202;                 /* eflags (IF set) */
            for(int r=0;r<8;r++) *--sp=0;/* pusha registers */
            tasks[i].esp=(uint32_t)sp;
            tasks[i].state=1;
            kstrcpy(tasks[i].name,name);
            return i;
        }
    }
    return -1;
}
static void demo_task_a(void){ for(int i=1;i<=5;i++){ puts("[task A] step "); putu(i); putc('\n'); task_yield(); } }
static void demo_task_b(void){ for(int i=1;i<=5;i++){ puts("[task B] step "); putu(i); putc('\n'); task_yield(); } }
static void demo_task_c(void){ for(int i=1;i<=5;i++){ puts("[task C] step "); putu(i); putc('\n'); task_yield(); } }
static void tasks_demo(void){
    tasks[0].state=1; kstrcpy(tasks[0].name,"shell");
    task_create("A",demo_task_a);
    task_create("B",demo_task_b);
    task_create("C",demo_task_c);
    puts("Running 3 cooperative tasks (round-robin context switch):\n");
    for(;;){
        int alive=0;
        for(int i=1;i<MAX_TASKS;i++) if(tasks[i].state==1) alive=1;
        if(!alive) break;
        task_yield();
    }
    puts("All tasks finished.\n");
}

/* ---------------- CPUID ---------------- */
static void cpuid(uint32_t leaf,uint32_t*a,uint32_t*b,uint32_t*c,uint32_t*d){
    __asm__ volatile("cpuid":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(leaf));
}
static void cpu_brand(char*out){
    uint32_t a,b,c,d;
    cpuid(0x80000000,&a,&b,&c,&d);
    if(a>=0x80000004){
        uint32_t*p=(uint32_t*)out;
        for(uint32_t leaf=0x80000002;leaf<=0x80000004;leaf++){
            cpuid(leaf,&a,&b,&c,&d);
            *p++=a;*p++=b;*p++=c;*p++=d;
        }
        out[48]=0;
    }else{
        cpuid(0,&a,&b,&c,&d);
        uint32_t*p=(uint32_t*)out; *p++=b;*p++=d;*p++=c; out[12]=0;
    }
}

/* ---------------- shell ---------------- */
static char line_buf[256];
static int parse_int(const char*s,int*out){
    int sign=1,v=0,any=0;
    while(*s==' ')s++;
    if(*s=='-'){sign=-1;s++;}
    while(*s>='0'&&*s<='9'){ v=v*10+(*s-'0'); s++; any=1; }
    *out=v*sign;
    return any;
}
static const char*skip_word(const char*s){ while(*s&&*s!=' ')s++; while(*s==' ')s++; return s; }

static void cmd_help(void){
    puts("Qodora Shell commands:\n"
         "  help            this list\n"
         "  about           about Qodora Kernel\n"
         "  sysinfo         CPU, RAM, uptime\n"
         "  mem             frame + heap statistics\n"
         "  ls              list RamFS files\n"
         "  cat <file>      show file\n"
         "  write <f> <txt> write file\n"
         "  rm <file>       delete file\n"
         "  echo <text>     print text\n"
         "  calc <a> <op> <b>  calculator (+ - * / %)\n"
         "  tasks           cooperative multitasking demo\n"
         "  uptime          seconds since boot\n"
         "  color <name>    green|cyan|yellow|white|magenta\n"
         "  clear           clear screen\n"
         "  version         kernel version\n"
         "  reboot          reboot machine\n"
         "  halt            halt CPU\n");
}
static void run_command(char*line){
    while(*line==' ')line++;
    if(!*line) return;
    if(!kstrcmp(line,"help")) cmd_help();
    else if(!kstrcmp(line,"about"))
        puts("Qodora Kernel v1.0.0 — designed and developed by Shiboshree Roy.\n"
             "From-scratch x86 kernel: interrupts, timer, keyboard, memory\n"
             "allocator, heap, RamFS, cooperative tasks and shell.\n");
    else if(!kstrcmp(line,"version")) puts("Qodora Kernel 1.0.0 (i386, Multiboot)\n");
    else if(!kstrcmp(line,"clear")){ vga_clear(); puts("\x1b[2J\x1b[H"); }
    else if(!kstrcmp(line,"uptime")){ puts("uptime: "); putu(ticks/100); puts(" seconds ("); putu(ticks); puts(" ticks)\n"); }
    else if(!kstrcmp(line,"sysinfo")){
        char brand[64]; cpu_brand(brand);
        puts("CPU: "); puts(brand); putc('\n');
        puts("RAM total: "); putu(total_ram_kb/1024); puts(" MB, usable: ");
        putu(usable_ram_kb/1024); puts(" MB\n");
        puts("Uptime: "); putu(ticks/100); puts(" s, timer 100 Hz, keyboard PS/2\n");
        puts("Kernel: Qodora Kernel 1.0.0 by Shiboshree Roy\n");
    }
    else if(!kstrcmp(line,"mem")){
        /* exercise allocators so stats are real */
        uint32_t f1=frame_alloc(), f2=frame_alloc();
        void*p1=kmalloc(1024), *p2=kmalloc(4096);
        puts("Frames: total "); putu(frames_total); puts(", used "); putu(frames_used);
        puts(", free "); putu(frames_total-frames_used); puts(" (4 KB each)\n");
        puts("Frame test: allocated "); puthex(f1); puts(" and "); puthex(f2); puts(", freeing\n");
        frame_free(f1); frame_free(f2);
        puts("Heap: "); putu(HEAP_SIZE/1024); puts(" KB arena, used "); putu(heap_used);
        puts(" bytes (test allocs "); puthex((uint32_t)p1); putc(' '); puthex((uint32_t)p2); puts(")\n");
        kfree(p1); kfree(p2);
    }
    else if(!kstrcmp(line,"ls")){
        int any=0;
        for(int i=0;i<MAX_FILES;i++) if(ramfs[i].used){
            puts(ramfs[i].name); puts("  "); putu(ramfs[i].size); puts(" bytes\n"); any=1;
        }
        if(!any) puts("(empty)\n");
    }
    else if(!kstrncmp(line,"cat ",4)){
        struct file*f=fs_find(skip_word(line));
        if(f){ puts(f->data); if(f->size&&f->data[f->size-1]!='\n')putc('\n'); }
        else puts("cat: file not found\n");
    }
    else if(!kstrncmp(line,"write ",6)){
        const char*rest=skip_word(line);
        char name[32]; int i=0;
        while(rest[i]&&rest[i]!=' '&&i<31){ name[i]=rest[i]; i++; }
        name[i]=0;
        const char*text=skip_word(rest);
        if(fs_write(name,text)==0){ puts("wrote "); puts(name); putc('\n'); }
        else puts("write: RamFS full\n");
    }
    else if(!kstrncmp(line,"rm ",3)){
        struct file*f=fs_find(skip_word(line));
        if(f){ f->used=0; puts("deleted\n"); } else puts("rm: file not found\n");
    }
    else if(!kstrncmp(line,"echo ",5)){ puts(skip_word(line)); putc('\n'); }
    else if(!kstrncmp(line,"calc ",5)){
        const char*s=skip_word(line); int a=0,b=0;
        if(!parse_int(s,&a)){ puts("usage: calc <a> <op> <b>\n"); return; }
        while(*s=='-'||(*s>='0'&&*s<='9'))s++;
        while(*s==' ')s++;
        char op=*s; if(op)s++;
        if(!parse_int(s,&b)){ puts("usage: calc <a> <op> <b>\n"); return; }
        int r=0,ok=1;
        switch(op){
            case '+': r=a+b; break; case '-': r=a-b; break;
            case '*': case 'x': r=a*b; break;
            case '/': if(!b){puts("error: division by zero\n");return;} r=a/b; break;
            case '%': if(!b){puts("error: division by zero\n");return;} r=a%b; break;
            default: ok=0;
        }
        if(!ok){ puts("unknown operator\n"); return; }
        puti(a); putc(' '); putc(op); putc(' '); puti(b); puts(" = "); puti(r); putc('\n');
    }
    else if(!kstrcmp(line,"tasks")) tasks_demo();
    else if(!kstrncmp(line,"color ",6)){
        const char*c=skip_word(line);
        if(!kstrcmp(c,"green"))vga_attr=0x0A;
        else if(!kstrcmp(c,"cyan"))vga_attr=0x0B;
        else if(!kstrcmp(c,"yellow"))vga_attr=0x0E;
        else if(!kstrcmp(c,"magenta"))vga_attr=0x0D;
        else vga_attr=0x0F;
        puts("color set\n");
    }
    else if(!kstrcmp(line,"reboot")){
        puts("Rebooting...\n");
        uint8_t good=0x02;
        while(good&0x02) good=inb(0x64);
        outb(0x64,0xFE);
        panic("reboot failed");
    }
    else if(!kstrcmp(line,"halt")){ puts("Halting CPU. Bye!\n"); __asm__ volatile("cli"); for(;;)__asm__ volatile("hlt"); }
    else{ puts("unknown command: "); puts(line); puts(" (type 'help')\n"); }
}

static char shell_getc(void){
    for(;;){
        if(kb_tail!=kb_head){
            char c=kb_buf[kb_tail];
            kb_tail=(kb_tail+1)%KB_BUF;
            return c;
        }
        if(serial_ready()){
            char c=serial_getc();
            if(c=='\r') c='\n';
            return c;
        }
        __asm__ volatile("hlt");
    }
}
static void shell(void){
    for(;;){
        vga_attr=0x0B;
        puts("qodora> ");
        vga_attr=0x0F;
        int len=0;
        for(;;){
            char c=shell_getc();
            if(c=='\n'){
                putc('\n');
                line_buf[len]=0;
                break;
            }else if(c=='\b'||c==127){
                if(len>0){ len--; puts("\b \b"); }
            }else if(c>=32&&c<127&&len<255){
                line_buf[len++]=c;
                putc(c);
            }
        }
        run_command(line_buf);
    }
}

/* ---------------- entry ---------------- */
void kernel_main(uint32_t magic, struct mb_info*mbi){
    serial_init();
    vga_clear();
    vga_attr=0x0B;
    puts("============================================================\n");
    puts("  Qodora Kernel v1.0.0\n");
    puts("  Designed and developed by Shiboshree Roy\n");
    puts("============================================================\n");
    vga_attr=0x0F;
    if(magic!=0x2BADB002) panic("not booted by a Multiboot bootloader");
    puts("[ok] Multiboot boot, 32-bit protected mode\n");
    gdt_init();  puts("[ok] GDT loaded (flat code/data)\n");
    idt_init();  puts("[ok] IDT + PIC remapped, PIT timer 100 Hz, PS/2 keyboard IRQ\n");
    memory_init(mbi);
    puts("[ok] Memory map parsed: "); putu(total_ram_kb/1024); puts(" MB total, ");
    putu(usable_ram_kb/1024); puts(" MB usable, frame allocator ready\n");
    heap_init(); puts("[ok] Heap ready ("); putu(HEAP_SIZE/1024); puts(" KB, kmalloc/kfree)\n");
    fs_init();   puts("[ok] RamFS mounted (README.txt, about.txt)\n");
    __asm__ volatile("sti");
    puts("[ok] Interrupts enabled\n");
    puts("\nWelcome to Qodora Shell. Type 'help' and press Enter.\n\n");
    shell();
}
