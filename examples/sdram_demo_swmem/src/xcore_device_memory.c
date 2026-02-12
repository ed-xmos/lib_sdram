// Copyright 2020-2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#include "xcore_device_memory.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

#include <xcore/assert.h>
#include <xcore/swmem_fill.h>
#include <xcore/interrupt_wrappers.h>
#include <xcore/interrupt.h>
#include <xcore/triggerable.h>

swmem_fill_t swmem_fill_handle; //This will always be 0x8

// extern void fetch_line_asm(void);

void enable_sw_mem_interrupt(void * isr_fn, void * args) {
    triggerable_setup_interrupt_callback(swmem_fill_handle, args, isr_fn);
    interrupt_unmask_all();
    triggerable_enable_trigger(swmem_fill_handle);
    printf("enable_sw_mem_interrupt\n");
}


void swmem_setup(void) {
  printf("swmem_setup\n");
  swmem_fill_handle = swmem_fill_get();
}

void swmem_teardown(void) {
  printf("swmem_teardown\n");
  interrupt_mask_all();
  swmem_fill_free(swmem_fill_handle);
}


// uint32_t serve_line_asm(chanend_t c_wwe, const unsigned char vww_model_data[]);


// void memory_server(chanend_t c_wwe){
//   printf("memory_server\n");

//   while(1){
//     // uint32_t line_start_offset = serve_line_asm(c_wwe, vww_model_data);
//     serve_line_asm(c_wwe, vww_model_data);
//     // printf("**served** @ offset: 0x%lx\n", line_start_offset);

//   }
// }
