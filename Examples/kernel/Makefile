# External kernel module build for the C++ FTL demos.
# Build: make -C /lib/modules/$(uname -r)/build M=$PWD/Examples/kernel modules
# Or simply: make

ifneq ($(KERNELRELEASE),)

obj-m := ftl_kernel_demo.o ftl_kernel_server.o
ftl_kernel_demo-y := ftl_kernel_demo_cpp.o
ftl_kernel_server-y := ftl_kernel_server_cpp.o ftl_kernel_bridge.o

ifneq ($(filter default undefined,$(origin CXX)),)
ifeq ($(CONFIG_CC_IS_CLANG),y)
CXX := clang++
else
CXX := g++
endif
endif

FTL_KERNEL_CXX_IS_CLANG := $(findstring clang,$(CXX))
FTL_KERNEL_CXXFLAGS := \
	-std=c++20 -O2 -DNDEBUG -ffreestanding \
	-fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
	-fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables \
	-fno-tree-vectorize -fno-strict-aliasing -fno-pic -fno-PIE \
	-mcmodel=kernel -mno-red-zone -mno-sse -mno-sse2 -mno-mmx \
	-mno-avx -mno-avx2 -mno-80387 -mno-fp-ret-in-387 -fno-jump-tables \
	-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror \
	-I$(src)/../..

ifeq ($(CONFIG_X86_KERNEL_IBT),y)
FTL_KERNEL_CXXFLAGS += -fcf-protection=branch
else
FTL_KERNEL_CXXFLAGS += -fcf-protection=none
endif

ifneq ($(filter y,$(CONFIG_MITIGATION_RETPOLINE) $(CONFIG_RETPOLINE)),)
ifneq ($(FTL_KERNEL_CXX_IS_CLANG),)
FTL_KERNEL_CXXFLAGS += -mretpoline-external-thunk
else
FTL_KERNEL_CXXFLAGS += -mindirect-branch=thunk-extern -mindirect-branch-register
endif
endif
ifneq ($(filter y,$(CONFIG_MITIGATION_RETHUNK) $(CONFIG_RETHUNK)),)
FTL_KERNEL_CXXFLAGS += -mfunction-return=thunk-extern
endif
ifneq ($(filter y,$(CONFIG_MITIGATION_SLS) $(CONFIG_SLS)),)
FTL_KERNEL_CXXFLAGS += -mharden-sls=all
endif
ifdef CONFIG_CALL_PADDING
ifneq ($(CONFIG_FUNCTION_PADDING_BYTES),)
FTL_KERNEL_CXXFLAGS += -fpatchable-function-entry=$(CONFIG_FUNCTION_PADDING_BYTES),$(CONFIG_FUNCTION_PADDING_BYTES)
endif
endif
ifneq ($(CONFIG_FUNCTION_ALIGNMENT),)
ifneq ($(CONFIG_FUNCTION_ALIGNMENT),0)
ifneq ($(FTL_KERNEL_CXX_IS_CLANG),)
FTL_KERNEL_CXXFLAGS += -falign-functions=$(CONFIG_FUNCTION_ALIGNMENT)
else ifdef CONFIG_CC_HAS_MIN_FUNCTION_ALIGNMENT
FTL_KERNEL_CXXFLAGS += -fmin-function-alignment=$(CONFIG_FUNCTION_ALIGNMENT)
else
FTL_KERNEL_CXXFLAGS += -falign-functions=$(CONFIG_FUNCTION_ALIGNMENT)
endif
endif
endif

$(obj)/ftl_kernel_demo_cpp.o: $(src)/ftl_kernel_demo.cpp \
		$(src)/../../algorithms.hpp $(src)/../../entry.hpp FORCE
	$(CXX) $(FTL_KERNEL_CXXFLAGS) -c $< -o $@

$(obj)/ftl_kernel_server_cpp.o: $(src)/ftl_kernel_server.cpp \
		$(src)/ftl_kernel_bridge.h $(src)/../../algorithms.hpp \
		$(src)/../../entry.hpp $(src)/../../core/containers.hpp \
		$(src)/../../osdev/allocator.hpp FORCE
	$(CXX) $(FTL_KERNEL_CXXFLAGS) -c $< -o $@

else

KDIR ?= /lib/modules/$(shell uname -r)/build
MODULE_DIR := $(CURDIR)

.PHONY: all modules clean qemu-test

all modules:
	$(MAKE) -C $(KDIR) M=$(MODULE_DIR) modules

qemu-test:
	sh $(MODULE_DIR)/../../Tools/test_kernel_qemu.sh

clean:
	$(MAKE) -C $(KDIR) M=$(MODULE_DIR) clean

endif
