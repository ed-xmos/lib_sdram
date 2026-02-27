// Copyright 2020-2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#include "xcore_device_memory.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

#include <xcore/assert.h>
#include <xcore/swmem_fill.h>
#include <xcore/swmem_evict.h>
#include <xcore/interrupt_wrappers.h>
#include <xcore/interrupt.h>
#include <xcore/triggerable.h>

swmem_fill_t swmem_fill_handle; //This will always be 0x8
swmem_evict_t swmem_evict_handle; //This will always be 0x9


void enable_sw_mem_interrupt(void * isr_fill_fn, void * isr_evict_fn, void * args) {
    triggerable_setup_interrupt_callback(swmem_fill_handle, args, isr_fill_fn);
    triggerable_setup_interrupt_callback(swmem_evict_handle, args, isr_evict_fn);
    triggerable_enable_trigger(swmem_fill_handle);
    triggerable_enable_trigger(swmem_evict_handle);
    interrupt_unmask_all();
    printf("enable_sw_mem_interrupt\n");
}


void swmem_setup(void) {
  printf("swmem_setup\n");
  swmem_fill_handle = swmem_fill_get();
  swmem_evict_handle = swmem_evict_get();
}

void swmem_teardown(void) {
  printf("swmem_teardown\n");
  interrupt_mask_all();
  swmem_fill_free(swmem_fill_handle);
  swmem_evict_free(swmem_evict_handle);
}


