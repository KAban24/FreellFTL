#pragma once

// C ABI between the FTL C++ kernel module and Linux kernel services.
// C ABI между C++ модулем FTL и службами ядра Linux.

#ifdef __cplusplus
extern "C" {
#endif

void* ftlKernelAlloc(unsigned long bytes, unsigned long alignment);
void ftlKernelFree(void* pointer);
void* ftlKernelVmalloc(unsigned long bytes);
void ftlKernelVfree(void* pointer);

int ftlKernelCopyFromUser(void* destination, const void* userSource,
                          unsigned long bytes);
int ftlKernelCopyToUser(void* userDestination, const void* source,
                        unsigned long bytes);

void* ftlKernelMutexCreate(void);
void ftlKernelMutexDestroy(void* mutex);
void ftlKernelMutexLock(void* mutex);
void ftlKernelMutexUnlock(void* mutex);

void* ftlKernelThreadStart(int (*entry)(void*), void* context,
                           const char* name);
int ftlKernelThreadStop(void* thread);
int ftlKernelThreadShouldStop(void);
void ftlKernelSleepMs(unsigned int milliseconds);
int ftlKernelSleepMsInterruptible(unsigned int milliseconds);
int ftlKernelSignalPending(void);

int ftlKernelDeviceRegister(void);
void ftlKernelDeviceUnregister(void);

int ftlServerDeviceOpen(void);
int ftlServerDeviceRelease(void);
long ftlServerDeviceRead(void* userBuffer, unsigned long bytes, int nonBlock);
long ftlServerDeviceWrite(const void* userBuffer, unsigned long bytes,
                          int nonBlock);

#ifdef __cplusplus
}
#endif
