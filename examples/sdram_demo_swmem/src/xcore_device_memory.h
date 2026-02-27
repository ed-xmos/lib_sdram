// Copyright 2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#ifndef XCORE_DEVICE_MEMORY_H_
#define XCORE_DEVICE_MEMORY_H_

#include <stddef.h>
#include <xs1.h>
#include <xcore/channel.h>
#include <xcore/swmem_fill.h>
#include <xcore/swmem_evict.h>


#define SW_MEM_BASE_ADDR    0x40000000
#define SW_MEM_LINE_SIZE    32

void swmem_setup(void);
void enable_sw_mem_interrupt(void * isr_fill_fn, void * isr_evict_fn, void * args);
void swmem_teardown(void);


#endif  // XCORE_DEVICE_MEMORY_H_
