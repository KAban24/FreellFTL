#ifndef FTL_C_MT_H
#define FTL_C_MT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ftlTaskFn)(void* context);
typedef struct ftlWorkerPool ftlWorkerPool;

typedef struct ftlPoolStats {
    uint64_t submitted;
    uint64_t executed;
    uint64_t rejected;
    uint64_t active;
    uint64_t queued;
    uint32_t workers;
} ftlPoolStats;

typedef struct ftlMutex ftlMutex;
typedef struct ftlThread ftlThread;

ftlMutex* ftlMutexCreate(void);
void ftlMutexDestroy(ftlMutex* mutex);
void ftlMutexLock(ftlMutex* mutex);
void ftlMutexUnlock(ftlMutex* mutex);
int ftlMutexTryLock(ftlMutex* mutex);

ftlThread* ftlThreadCreate(ftlTaskFn function, void* context);
ftlStatus ftlThreadJoin(ftlThread* thread);
void ftlThreadDetach(ftlThread* thread);
void ftlThreadDestroy(ftlThread* thread);
uint32_t ftlThreadHardwareCount(void);

ftlWorkerPool* ftlWorkerPoolCreate(void);
void ftlWorkerPoolDestroy(ftlWorkerPool* pool);
ftlStatus ftlWorkerPoolSetWorkers(ftlWorkerPool* pool, uint32_t count);
ftlStatus ftlWorkerPoolSetQueue(ftlWorkerPool* pool, uint32_t depth);
ftlStatus ftlWorkerPoolSetAutoStart(ftlWorkerPool* pool, int enabled);
ftlStatus ftlWorkerPoolSetDrain(ftlWorkerPool* pool, int enabled);
ftlStatus ftlWorkerPoolSetFlags(ftlWorkerPool* pool, uint32_t flags);
ftlStatus ftlWorkerPoolStart(ftlWorkerPool* pool);
ftlStatus ftlWorkerPoolStop(ftlWorkerPool* pool);
ftlStatus ftlWorkerPoolSubmit(ftlWorkerPool* pool, ftlTaskFn function, void* context);
ftlStatus ftlWorkerPoolWait(ftlWorkerPool* pool);
ftlStatus ftlWorkerPoolWaitFor(ftlWorkerPool* pool, uint64_t timeoutNs);
int ftlWorkerPoolIsRunning(const ftlWorkerPool* pool);
uint32_t ftlWorkerPoolWorkers(const ftlWorkerPool* pool);
ftlStatus ftlWorkerPoolStats(const ftlWorkerPool* pool, ftlPoolStats* outStats);

#ifdef __cplusplus
}
#endif

#endif
