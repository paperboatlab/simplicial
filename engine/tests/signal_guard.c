// Loaded into a server a test starts (LD_PRELOAD, Linux): memory asked for inside a signal handler ends the process with
// 70. A handler that allocates deadlocks it when the signal finds the allocator's lock taken (#190), which no test can
// time; this catches the allocation itself.

#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

extern void* __libc_malloc(size_t size);

static __thread volatile sig_atomic_t in_handler;
static void (*handlers[NSIG])(int);

static void guarded(int sig) {
  in_handler = 1;
  handlers[sig](sig);
  in_handler = 0;
}

void (*signal(int sig, void (*handler)(int)))(int) {
  void (*(*real)(int, void (*)(int)))(int) = dlsym(RTLD_NEXT, "signal");
  if (handler == SIG_DFL || handler == SIG_IGN || sig < 1 || sig >= NSIG) return real(sig, handler);
  handlers[sig] = handler;
  return real(sig, guarded);
}

void* malloc(size_t size) {
  if (in_handler) _exit(70);
  return __libc_malloc(size);
}

__attribute__((constructor)) static void this_process_only(void) { unsetenv("LD_PRELOAD"); }
