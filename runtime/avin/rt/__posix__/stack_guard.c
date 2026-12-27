/* What a program says when a thread runs out of stack.
 *
 * Recursion without a base case runs a thread's stack into its guard page, and the fault, with no
 * handler, ends the process with a segfault and no message, and with whatever the program had
 * printed still in standard output's buffer. Every other runtime failure is a trap that says why,
 * so this one is made into a trap as well: `avin: trap: stack overflow`.
 *
 * It is C because a handler runs between two instructions of whatever the thread was doing, on a
 * stack of its own, and may call only what is safe there. Each thread that runs Avin code calls
 * `avin_rt_stack_guard_install` before it starts and `avin_rt_stack_guard_remove` when it ends: the
 * first records where the thread's stack is and gives it an alternate signal stack, which is what
 * lets the handler run when the ordinary stack is the thing that is full.
 *
 * Under it the handler names the function that ran out, `  in descend`, from the program's own symbol
 * table, read with nothing but loads on macOS, where the table is mapped with the program, and with
 * `open`, `pread` and `close` on Linux, where it is not; all are safe in a handler. The function is the
 * one the thread was in, or where that is the runtime's or the C library's, the Avin function that
 * called it, found through the frame records between them. No stack is read outside the least a thread
 * has, and where nothing is found, in a program whose symbols were stripped for one, no line is written.
 *
 * The handler reports a fault inside the guard region of the faulting thread's own stack as a stack
 * overflow, and any other bus error as a trap of its own: a page of a mapped file the file no longer
 * reaches (`avin.fs.mapFile` and its writable twin). Any other fault is a real crash and is left to
 * crash: the handler puts the default action back and returns, so the instruction that faulted runs
 * again and ends the process as it would have.
 *
 * Standard output is flushed from the handler with `fflush`, which is not async-signal-safe: a
 * fault inside the C library's own output routines would find the stream half updated. The report
 * has been written by then, an alarm ends the process if the flush never returns, and the worst
 * case is that output buffered at that moment is lost.
 */

#define _GNU_SOURCE

#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <sys/ucontext.h>
#else
#include <elf.h>
#include <link.h>
#include <ucontext.h>
#endif

/* The alternate stack each thread's handler runs on. The handler writes two lines and flushes. */
#define AVIN_ALT_STACK_SIZE (64 * 1024)

/* How far below the lowest usable stack address, and how far above it, a fault still counts as the
 * guard's. A frame larger than a page can step over the guard page and fault further down, so the
 * window is wider than the guard itself; it stays small enough that a wild pointer is unlikely to
 * land in it. */
#define AVIN_GUARD_BELOW (256 * 1024)
#define AVIN_GUARD_ABOVE (64 * 1024)

/* How long a stuck flush is given before the alarm ends the process. */
#define AVIN_FLUSH_SECONDS 2

static _Thread_local char *avin_stack_low = 0;
static _Thread_local void *avin_alt_stack = 0;
static atomic_flag avin_handler_set = ATOMIC_FLAG_INIT;

static void avin_say(const char *s) {
    ssize_t ignored = write(2, s, strlen(s));

    (void)ignored;
}

/* How many places in the code, the newest first, the function that ran out is looked for among. */
#define AVIN_PLACES 32

/* The least stack a thread has (`LeastStack` in `scheduler.sysl`): what may be read of one that ran out. */
#define AVIN_LEAST_STACK (64 * 1024)

/* The longest name of a symbol read; a longer one is cut. */
#define AVIN_NAME 512

/* A place in the code, and the symbol nearest below it so far: where it starts and its name's offset in
 * the table of names. */
struct avin_place {
    uintptr_t at;
    uintptr_t symbol;
    uint64_t name;
};

/* Counts the function at `start`, named at `name`, for each place it is the nearest one below. */
static void avin_weigh(struct avin_place *places, int count, uintptr_t start, uint64_t name) {
    int i;

    for (i = 0; i < count; i++) {
        if (start <= places[i].at && start >= places[i].symbol && start != 0) {
            places[i].symbol = start;
            places[i].name = name;
        }
    }
}

static int avin_begins(const char *s, const char *with) {
    return strncmp(s, with, strlen(with)) == 0;
}

/* Writes the name in the source of the function whose symbol is `s`, in place, and answers whether it is
 * Avin code: a program's or its packages', or the standard library's. A symbol is a module's path and a
 * name, `<program>.Tree.depth[string]`, with the types an instance or an overload is for in brackets, and
 * a lambda is `<program>.main.lambda#1#closure` (`function_symbol` in the compiler's `lower.sysl`). */
static int avin_source_name(char *s) {
    char *from = s, *to = s;
    int depth = 0;

    if (avin_begins(from, "avin.cgu:")) from += 9;
    if (avin_begins(from, "avin-runtime.") || avin_begins(from, "avin_") || avin_begins(from, "arc.")) return 0;
    if (avin_begins(from, "<program>.")) from += 10;
    else {
        /* C's names have no dot, but for the parts a C compiler splits off a function, and Sysl's have a
         * `$` after the module's path, as no Avin function's has but an actor's `receive`. */
        const char *dot = strchr(from, '.');
        const char *dollar = strchr(from, '$');

        if (dot == 0 || avin_begins(dot, ".cold") || avin_begins(dot, ".part.") || avin_begins(dot, ".constprop.") || avin_begins(dot, ".isra.")) return 0;
        if (dollar != 0 && !avin_begins(dollar, "$receive")) return 0;
    }
    while (*from != 0) {
        if (*from == '[' || *from == '(') depth++;
        else if (*from == ']' || *from == ')') {
            if (depth > 0) depth--;
        } else if (depth == 0) {
            if (avin_begins(from, ".cold.")) break;
            if (*from == '#') {
                from++;
                while (*from != 0 && *from != '.' && *from != '[' && *from != '(') from++;
                continue;
            }
            if (avin_begins(from, "object ")) {
                from += 7;
                continue;
            }
            if (avin_begins(from, "actor$receive")) {
                from += 6;
                continue;
            }
            if (avin_begins(from, "actor ")) {
                from += 6;
                continue;
            }
            *to++ = *from;
        }
        from++;
    }
    *to = 0;
    return to != s;
}

/* Says which function of `places` ran out, given each one's symbol: `read` puts the name at an offset
 * of the table of names in a buffer. */
static void avin_say_first(struct avin_place *places, int count, int (*read)(uint64_t, char *, void *), void *with) {
    char name[AVIN_NAME];
    size_t length;
    int i;

    for (i = 0; i < count; i++) {
        if (places[i].symbol == 0 || !read(places[i].name, name, with) || !avin_source_name(name)) continue;
        length = strlen(name);
        avin_say("  in ");
        if (length > 7 && strcmp(name + length - 7, ".lambda") == 0) {
            name[length - 7] = 0;
            avin_say("lambda in ");
        }
        avin_say(name);
        avin_say("\n");
        return;
    }
}

#if defined(__APPLE__)
extern const struct mach_header_64 _mh_execute_header;

static int avin_read_name(uint64_t at, char *name, void *with) {
    const char *from = (const char *)with + at;

    /* The C compiler's underscore begins every symbol. */
    if (*from == '_') from++;
    strncpy(name, from, AVIN_NAME - 1);
    name[AVIN_NAME - 1] = 0;
    return 1;
}

static void avin_say_function(struct avin_place *places, int count) {
    const struct load_command *command = (const struct load_command *)(&_mh_execute_header + 1);
    const struct symtab_command *table = 0;
    uintptr_t slide = 0, linked = 0, text_end = 0;
    uint32_t i;
    int k;

    for (i = 0; i < _mh_execute_header.ncmds; i++) {
        if (command->cmd == LC_SYMTAB) table = (const struct symtab_command *)command;
        if (command->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *segment = (const struct segment_command_64 *)command;

            if (strcmp(segment->segname, SEG_TEXT) == 0) {
                slide = (uintptr_t)&_mh_execute_header - segment->vmaddr;
                text_end = (uintptr_t)&_mh_execute_header + segment->vmsize;
            }
            if (strcmp(segment->segname, SEG_LINKEDIT) == 0) linked = segment->vmaddr - segment->fileoff;
        }
        command = (const struct load_command *)((const char *)command + command->cmdsize);
    }
    if (table == 0 || linked == 0) return;
    linked += slide;
    /* A place outside the program's own code is in a library, which this table says nothing of. */
    for (k = 0; k < count; k++)
        if (places[k].at < (uintptr_t)&_mh_execute_header || places[k].at >= text_end) places[k].at = 0;
    for (i = 0; i < table->nsyms; i++) {
        const struct nlist_64 *symbol = (const struct nlist_64 *)(linked + table->symoff) + i;

        if ((symbol->n_type & N_STAB) == 0 && (symbol->n_type & N_TYPE) == N_SECT)
            avin_weigh(places, count, symbol->n_value + slide, symbol->n_un.n_strx);
    }
    avin_say_first(places, count, avin_read_name, (void *)(linked + table->stroff));
}
#else
extern const char __ehdr_start[] __attribute__((visibility("hidden")));

struct avin_names {
    int file;
    uint64_t at;
};

static int avin_read_name(uint64_t at, char *name, void *with) {
    const struct avin_names *names = (const struct avin_names *)with;
    ssize_t n = pread(names->file, name, AVIN_NAME - 1, (off_t)(names->at + at));

    if (n <= 0) return 0;
    name[n] = 0;
    return 1;
}

static void avin_say_function(struct avin_place *places, int count) {
    ElfW(Ehdr) head;
    ElfW(Phdr) segment;
    ElfW(Shdr) section, strings;
    ElfW(Sym) symbols[128];
    struct avin_names names;
    uintptr_t slide = 0, end = 0;
    int i, k;

    names.file = open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
    if (names.file < 0) return;
    if (pread(names.file, &head, sizeof head, 0) != (ssize_t)sizeof head) goto done;
    for (i = 0; i < head.e_phnum; i++) {
        if (pread(names.file, &segment, sizeof segment, (off_t)(head.e_phoff + (uint64_t)i * head.e_phentsize)) != (ssize_t)sizeof segment) goto done;
        if (segment.p_type != PT_LOAD) continue;
        if (segment.p_offset == 0) slide = (uintptr_t)__ehdr_start - segment.p_vaddr;
        if (slide + segment.p_vaddr + segment.p_memsz > end) end = slide + segment.p_vaddr + segment.p_memsz;
    }
    /* A place outside the program's own code is in a library, which this table says nothing of. */
    for (k = 0; k < count; k++)
        if (places[k].at < (uintptr_t)__ehdr_start || places[k].at >= end) places[k].at = 0;
    for (i = 0; i < head.e_shnum; i++) {
        uint64_t at;

        if (pread(names.file, &section, sizeof section, (off_t)(head.e_shoff + (uint64_t)i * head.e_shentsize)) != (ssize_t)sizeof section) goto done;
        if (section.sh_type != SHT_SYMTAB) continue;
        if (pread(names.file, &strings, sizeof strings, (off_t)(head.e_shoff + (uint64_t)section.sh_link * head.e_shentsize)) != (ssize_t)sizeof strings) goto done;
        for (at = 0; at < section.sh_size;) {
            uint64_t left = section.sh_size - at;
            ssize_t n = pread(names.file, symbols, left < sizeof symbols ? left : sizeof symbols, (off_t)(section.sh_offset + at));

            if (n < (ssize_t)sizeof symbols[0]) goto done;
            n /= (ssize_t)sizeof symbols[0];
            for (k = 0; k < n; k++)
                if ((symbols[k].st_info & 15) == STT_FUNC) avin_weigh(places, count, slide + symbols[k].st_value, symbols[k].st_name);
            at += (uint64_t)n * sizeof symbols[0];
        }
        names.at = strings.sh_offset;
        avin_say_first(places, count, avin_read_name, &names);
        break;
    }
done:
    close(names.file);
}
#endif

/* Says which function the thread was in when it ran out of stack, from the registers `context` holds: the
 * place it was at, the place it was to return to, which a function that has not yet made its frame has
 * only in a register, and the places in the frame records above, each of which begins with the address
 * of the next. The compiler's own functions keep none, so a record is a runtime function's, and the first
 * place in Avin code is the function that called the runtime. */
static void avin_say_where(void *context) {
    struct avin_place places[AVIN_PLACES];
    ucontext_t *u = (ucontext_t *)context;
    uintptr_t low = (uintptr_t)avin_stack_low, high = low + AVIN_LEAST_STACK;
    uintptr_t at = 0, back = 0, frame = 0, sp = 0;
    int count = 0;

#if defined(__APPLE__) && defined(__aarch64__)
    at = (uintptr_t)__darwin_arm_thread_state64_get_pc(u->uc_mcontext->__ss);
    back = (uintptr_t)__darwin_arm_thread_state64_get_lr(u->uc_mcontext->__ss);
    frame = (uintptr_t)__darwin_arm_thread_state64_get_fp(u->uc_mcontext->__ss);
    sp = (uintptr_t)__darwin_arm_thread_state64_get_sp(u->uc_mcontext->__ss);
#elif defined(__APPLE__)
    at = (uintptr_t)u->uc_mcontext->__ss.__rip;
    frame = (uintptr_t)u->uc_mcontext->__ss.__rbp;
    sp = (uintptr_t)u->uc_mcontext->__ss.__rsp;
#elif defined(__aarch64__)
    at = (uintptr_t)u->uc_mcontext.pc;
    back = (uintptr_t)u->uc_mcontext.regs[30];
    frame = (uintptr_t)u->uc_mcontext.regs[29];
    sp = (uintptr_t)u->uc_mcontext.sp;
#elif defined(__x86_64__)
    at = (uintptr_t)u->uc_mcontext.gregs[REG_RIP];
    frame = (uintptr_t)u->uc_mcontext.gregs[REG_RBP];
    sp = (uintptr_t)u->uc_mcontext.gregs[REG_RSP];
#endif
    if (sp > low) low = sp;
    places[count++] = (struct avin_place){at, 0, 0};
    /* A place to return to is after the call, so it may be the start of the function that follows. */
    if (back != 0) places[count++] = (struct avin_place){back - 1, 0, 0};
    while (count < AVIN_PLACES && frame >= low && frame + 2 * sizeof(uintptr_t) <= high && frame % sizeof(uintptr_t) == 0) {
        const uintptr_t *record = (const uintptr_t *)frame;

        if (record[1] != 0) places[count++] = (struct avin_place){record[1] - 1, 0, 0};
        if (record[0] <= frame) break;
        frame = record[0];
    }
    avin_say_function(places, count);
}

static void avin_fault(int sig, siginfo_t *info, void *context) {
    char *at = info ? (char *)info->si_addr : 0;
    int overflowed = avin_stack_low != 0 && at >= avin_stack_low - AVIN_GUARD_BELOW &&
                     at < avin_stack_low + AVIN_GUARD_ABOVE;

    if (!overflowed && sig == SIGBUS) {
        /* Avin code raises a bus error in one way only: touching a page of a mapped file that the
         * file no longer reaches, because something cut the file short underneath the mapping. The
         * access cannot be completed or skipped, so it ends the program, but with a reason, broken
         * here as `trap_report` (`report.sysl`), which no signal handler may call, would break it. */
        avin_say("avin: trap: bus error: touched a page with nothing behind it (a mapped file\n"
                 "            cut short under its mapping)\n");
        alarm(AVIN_FLUSH_SECONDS);
        fflush(NULL);
        __builtin_trap();
    }

    if (!overflowed) {
        signal(sig, SIG_DFL);
        return;
    }

    avin_say("avin: trap: stack overflow\n");
    alarm(AVIN_FLUSH_SECONDS);
    avin_say_where(context);
    fflush(NULL);
    __builtin_trap();
}

/* The lowest address of the calling thread's stack. macOS answers with the high address and the
 * size; Linux fills an attribute object with the low address and the size. */
static char *avin_stack_bottom(void) {
#if defined(__APPLE__)
    pthread_t self = pthread_self();

    return (char *)pthread_get_stackaddr_np(self) - pthread_get_stacksize_np(self);
#else
    pthread_attr_t attr;
    void *base = 0;
    size_t size = 0;
    char *low = 0;

    if (pthread_getattr_np(pthread_self(), &attr) == 0) {
        if (pthread_attr_getstack(&attr, &base, &size) == 0) low = (char *)base;
        pthread_attr_destroy(&attr);
    }

    return low;
#endif
}

/* Makes a stack overflow in the calling thread a trap. Called once by each thread before it runs
 * Avin code; a thread whose stack cannot be found, or that cannot have an alternate stack, keeps
 * the default behaviour. */
void avin_rt_stack_guard_install(void) {
    char *low = avin_stack_bottom();
    void *memory = malloc(AVIN_ALT_STACK_SIZE);
    stack_t alt;

    if (low == 0 || memory == 0) {
        free(memory);
        return;
    }

    alt.ss_sp = memory;
    alt.ss_size = AVIN_ALT_STACK_SIZE;
    alt.ss_flags = 0;

    if (sigaltstack(&alt, 0) != 0) {
        free(memory);
        return;
    }

    avin_alt_stack = memory;
    avin_stack_low = low;

    if (!atomic_flag_test_and_set(&avin_handler_set)) {
        struct sigaction sa;

        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = avin_fault;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);

        /* Which of the two a stack overflow raises is the operating system's choice: Linux raises
         * SIGSEGV and macOS raises SIGBUS for some of them. */
        sigaction(SIGSEGV, &sa, 0);
        sigaction(SIGBUS, &sa, 0);
    }
}

/* The lowest usable address of the stack the calling thread is running on, as the handler knows it. */
char *avin_rt_stack_guard_low(void) {
    return avin_stack_low;
}

/* Tells the handler that the calling thread now runs on a stack whose lowest usable address is
 * `low`. A worker of the scheduler calls it as it switches to a lightweight thread, whose stack is a
 * mapping of its own, and again as it switches back to its own stack, so an overflow on either is
 * reported as one. */
void avin_rt_stack_guard_use(char *low) {
    avin_stack_low = low;
}

/* Gives back what `avin_rt_stack_guard_install` made for the calling thread, which calls it last. */
void avin_rt_stack_guard_remove(void) {
    stack_t off;

    if (avin_alt_stack == 0) return;

    memset(&off, 0, sizeof off);
    off.ss_flags = SS_DISABLE;
    off.ss_size = AVIN_ALT_STACK_SIZE;
    sigaltstack(&off, 0);

    avin_stack_low = 0;
    free(avin_alt_stack);
    avin_alt_stack = 0;
}
