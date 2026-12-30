#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/err.h>
#include <linux/sched/signal.h>

#include "ftl_kernel_bridge.h"

static bool isPowerOfTwo(unsigned long value)
{
	return value != 0 && (value & (value - 1)) == 0;
}

void *ftlKernelAlloc(unsigned long bytes, unsigned long alignment)
{
	void *raw;
	unsigned long base;
	unsigned long aligned;
	unsigned long total;

	if (bytes == 0)
		return NULL;
	if (!isPowerOfTwo(alignment))
		return NULL;
	if (alignment < sizeof(void *))
		alignment = sizeof(void *);
	if (alignment > PAGE_SIZE)
		return NULL;
	if (bytes > ULONG_MAX - alignment - sizeof(void *))
		return NULL;

	total = bytes + alignment + sizeof(void *);
	raw = kmalloc(total, GFP_KERNEL);
	if (!raw)
		return NULL;

	base = (unsigned long)raw;
	aligned = (base + sizeof(void *) + alignment - 1) &
		  ~(alignment - 1);
	((void **)aligned)[-1] = raw;
	return (void *)aligned;
}

void ftlKernelFree(void *pointer)
{
	void *raw;

	if (!pointer)
		return;
	raw = ((void **)pointer)[-1];
	kfree(raw);
}

void *ftlKernelVmalloc(unsigned long bytes)
{
	if (bytes == 0)
		return NULL;
	return vmalloc(bytes);
}

void ftlKernelVfree(void *pointer)
{
	if (!pointer)
		return;
	vfree(pointer);
}

int ftlKernelCopyFromUser(void *destination, const void *userSource,
			  unsigned long bytes)
{
	return (int)copy_from_user(destination,
				   (const void __user *)userSource, bytes);
}

int ftlKernelCopyToUser(void *userDestination, const void *source,
			unsigned long bytes)
{
	return (int)copy_to_user((void __user *)userDestination, source,
				 bytes);
}

void *ftlKernelMutexCreate(void)
{
	struct mutex *mutex;

	mutex = kzalloc(sizeof(*mutex), GFP_KERNEL);
	if (!mutex)
		return NULL;
	mutex_init(mutex);
	return mutex;
}

void ftlKernelMutexDestroy(void *mutexPointer)
{
	struct mutex *mutex = mutexPointer;

	if (!mutex)
		return;
	mutex_destroy(mutex);
	kfree(mutex);
}

void ftlKernelMutexLock(void *mutexPointer)
{
	struct mutex *mutex = mutexPointer;

	if (!mutex)
		return;
	mutex_lock(mutex);
}

void ftlKernelMutexUnlock(void *mutexPointer)
{
	struct mutex *mutex = mutexPointer;

	if (!mutex)
		return;
	mutex_unlock(mutex);
}

void *ftlKernelThreadStart(int (*entry)(void *), void *context,
			   const char *name)
{
	struct task_struct *task;

	task = kthread_run(entry, context, "%s",
			   name ? name : "ftl_kthread");
	if (IS_ERR(task))
		return NULL;
	return task;
}

int ftlKernelThreadStop(void *thread)
{
	if (!thread)
		return -EINVAL;
	return kthread_stop(thread);
}

int ftlKernelThreadShouldStop(void)
{
	return kthread_should_stop() ? 1 : 0;
}

void ftlKernelSleepMs(unsigned int milliseconds)
{
	msleep(milliseconds);
}

int ftlKernelSleepMsInterruptible(unsigned int milliseconds)
{
	return msleep_interruptible(milliseconds) != 0 ? 1 : 0;
}

int ftlKernelSignalPending(void)
{
	return signal_pending(current) ? 1 : 0;
}

static int deviceOpen(struct inode *inode, struct file *file)
{
	(void)inode;
	(void)file;
	return ftlServerDeviceOpen();
}

static int deviceRelease(struct inode *inode, struct file *file)
{
	(void)inode;
	(void)file;
	return ftlServerDeviceRelease();
}

static ssize_t deviceRead(struct file *file, char __user *buffer,
			  size_t length, loff_t *offset)
{
	const int nonBlock = (file->f_flags & O_NONBLOCK) != 0 ? 1 : 0;

	(void)offset;
	return (ssize_t)ftlServerDeviceRead((void *)buffer,
					    (unsigned long)length, nonBlock);
}

static ssize_t deviceWrite(struct file *file, const char __user *buffer,
			   size_t length, loff_t *offset)
{
	const int nonBlock = (file->f_flags & O_NONBLOCK) != 0 ? 1 : 0;

	(void)offset;
	return (ssize_t)ftlServerDeviceWrite((const void *)buffer,
					     (unsigned long)length, nonBlock);
}

static const struct file_operations deviceOperations = {
	.owner = THIS_MODULE,
	.open = deviceOpen,
	.release = deviceRelease,
	.read = deviceRead,
	.write = deviceWrite,
};

static struct miscdevice gDevice = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "ftl_server",
	.nodename = "ftl_server",
	.mode = 0600,
	.fops = &deviceOperations,
};

int ftlKernelDeviceRegister(void)
{
	return misc_register(&gDevice);
}

void ftlKernelDeviceUnregister(void)
{
	misc_deregister(&gDevice);
}

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("FTL kernel server backend demo");
MODULE_AUTHOR("FTL");
