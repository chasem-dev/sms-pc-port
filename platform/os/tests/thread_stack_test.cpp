// OSThread scheduler check, Windows x64: a stack below 2 GiB goes to a new
// thread only once the last thread on it has left.
//
// os_thread.cpp reused a stack as soon as _pthread_tryjoin called its thread
// ended, which winpthreads can say of a thread that still runs: a thread
// that ends leaves its record to the next pthread_create, then marks it as
// ended from its detach callback. Super Mario Eclipse's music thread lost its
// stack that way, to the thread that loads the next stage. Here a thread that
// ends is followed at once by one that stays (blocked on a queue), then by
// more short ones, and none of them may be given the staying thread's stack.
#include <dolphin/os.h>
#include <dolphin/os/OSMessage.h>
#include <dolphin/os/OSThread.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "os/crash.h"

extern "C" __declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);
extern "C" void port_os_threads_init(void);

// What os_thread.cpp needs from the rest of the port.
extern "C" void port_log(const char* fmt, ...)
{
	va_list a;
	va_start(a, fmt);
	vfprintf(stderr, fmt, a);
	va_end(a);
}
static int stacks;
extern "C" void* port_low_alloc(unsigned long n)
{
	for (uintptr_t at = 0x10000000u; at + n <= 0x80000000u; at += 0x100000u)
		if (void* p = VirtualAlloc((void*)at, n, 0x3000 /* reserve, commit */, 0x04 /* read, write */))
			return stacks++, p;
	return NULL;
}
extern "C" int port_vi_idle_advance(void) { return 0; }
void port_crash_thread_init() {}
void port_crash_emit(PortCrashLine&) {}
bool port_crash_module(uintptr_t, uintptr_t*, const char**) { return false; }
void port_crash_set_thread_describer(PortCrashDescriber) {}

static OSThread keeper, brief[4];
static OSMessageQueue queue;
static OSMessage slots[1];
static uintptr_t kept; // the staying thread's stack, by its MiB
static int shared;     // short threads that were given it

static uintptr_t here()
{
	volatile char local = 0;
	return (uintptr_t)&local >> 20;
}
static void* stay(void*)
{
	kept = here();
	OSMessage m;
	OSReceiveMessage(&queue, &m, OS_MESSAGE_BLOCK);
	return NULL;
}
static void* pass(void*)
{
	if (here() == kept)
		shared++;
	return NULL;
}
static void run(OSThread* t, void* (*body)(void*))
{
	static char stack[1 << 12];
	// Priority 8 over the main thread's 16: runs at once, until it blocks or ends.
	OSCreateThread(t, body, NULL, stack + sizeof stack, sizeof stack, 8, 0);
	OSResumeThread(t);
}

int main(int argc, char** argv)
{
	const int rounds = argc > 1 ? atoi(argv[1]) : 5000;
	setvbuf(stdout, NULL, _IONBF, 0);
	port_os_threads_init();
	OSInitMessageQueue(&queue, slots, 1);
	for (int i = 0; i < rounds; i++) {
		run(&brief[0], pass);
		run(&keeper, stay);
		for (int k = 1; k < 4; k++)
			run(&brief[k], pass);
		if (shared) // the staying thread's stack is gone: waking it would crash
			break;
		kept = 0;
		OSSendMessage(&queue, (OSMessage)1, OS_MESSAGE_NOBLOCK);
		OSJoinThread(&keeper, NULL);
	}
	printf("%s: %d stacks used, a running thread's stack was given away %d times\n", shared ? "FAILED" : "passed", stacks, shared);
	fflush(stdout);
	_Exit(shared ? 1 : 0);
}
