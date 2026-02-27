#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <stdint.h>
#include <xcore/hwtimer.h>
#include <xcore/interrupt_wrappers.h>
#include <xcore/triggerable.h>
#include "xcore_device_memory.h"
#include "sdram.h"

#define SW_MEM_BASE_ADDR      0x40000000

#define ROW_REFRESH_TICKS     4096

// 256Mb SDRAM = 32MB = 8,388,608 words (8M words)
#define SDRAM_SIZE_WORDS (8 * 1024 * 1024)  // 0x800000 words
#define BUF_WORDS (1024)  // 1KB buffer for transfers

extern uint32_t get_reference_time(void);

static void print_test_bandwidth(const char *label,
                                 uint32_t start_ticks,
                                 uint32_t end_ticks,
                                 uint64_t bytes_transferred) {
  uint32_t elapsed_ticks = end_ticks - start_ticks;
  if(elapsed_ticks == 0) {
    printf("%s bandwidth: n/a (elapsed ticks = 0)\n", label);
    return;
  }

  double elapsed_ms = (double)elapsed_ticks * 1e-5;
  double mbytes_per_sec = ((double)bytes_transferred * 100.0) / (double)elapsed_ticks;
  printf("%s bandwidth: %.2f MB/s (%.3f ms)\n", label, mbytes_per_sec, elapsed_ms);
}

static inline unsigned *sdram_api_read_words(chanend_t c_server,
                                             s_sdram_state *sdram_state,
                                             unsigned address,
                                             unsigned words,
                                             unsigned *buffer) {
  unsigned *completed_buffer;
  sdram_read_c(c_server, sdram_state, address, words, buffer);
  sdram_complete_c(c_server, sdram_state, &completed_buffer);
  return completed_buffer;
}

static inline unsigned *sdram_api_write_words(chanend_t c_server,
                                              s_sdram_state *sdram_state,
                                              unsigned address,
                                              unsigned words,
                                              unsigned *buffer) {
  unsigned *completed_buffer;
  sdram_write_c(c_server, sdram_state, address, words, buffer);
  sdram_complete_c(c_server, sdram_state, &completed_buffer);
  return completed_buffer;
}

static inline void sdram_ptr_write_word(volatile uint32_t *ptr,
                                        unsigned address,
                                        uint32_t value) {
  ptr[address] = value;
}

static inline uint32_t sdram_ptr_read_word(volatile uint32_t *ptr,
                                           unsigned address) {
  return ptr[address];
}

static void run_test_stage_1(volatile uint32_t *ptr,
                             unsigned total_blocks,
                             unsigned *write_buffer,
                             unsigned *read_buffer) {
  for(unsigned i = 0; i < BUF_WORDS; i++) {
    write_buffer[i] = 0xDEADBEEF;
  }

  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;
    for(unsigned i = 0; i < BUF_WORDS; i++) {
      sdram_ptr_write_word(ptr, address + i, (uint32_t)write_buffer[i]);
    }
  }
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = 0;
    }

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = (unsigned)sdram_ptr_read_word(ptr, address + i);
    }

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      if(read_buffer[i] != 0xDEADBEEF) {
        printf("SDRAM PTR TEST FAIL at address 0x%x: expected 0xDEADBEEF, got 0x%08x\n",
               address + i, read_buffer[i]);
        _Exit(1);
      }
    }
  }
}

static void run_test_stage_2(volatile uint32_t *ptr,
                             unsigned total_blocks,
                             unsigned *write_buffer,
                             unsigned *read_buffer) {
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      write_buffer[i] = address + i;
    }

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      sdram_ptr_write_word(ptr, address + i, (uint32_t)write_buffer[i]);
    }
  }
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = 0;
    }

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = (unsigned)sdram_ptr_read_word(ptr, address + i);
    }

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      unsigned expected = address + i;
      if(read_buffer[i] != expected) {
        printf("SDRAM PTR TEST FAIL at address 0x%x: expected 0x%08x, got 0x%08x\n",
               address + i, expected, read_buffer[i]);
        _Exit(1);
      }
    }
  }
}

typedef struct {
  chanend_t c_server;
  s_sdram_state *sdram_state;
  uint32_t refresh_trigger;
  hwtimer_t refresh_timer;
} isr_args_t;

extern swmem_fill_t swmem_fill_handle;
extern swmem_evict_t swmem_evict_handle;

DEFINE_INTERRUPT_CALLBACK(SDRAM_INTERRUPTABLE_FUNCTIONS, sw_mem_fill_isr, args){
  // printf("isr fill\n");
  isr_args_t *isr_args = (isr_args_t *)args; 

  swmem_fill_buffer_t buf; // 8 words

  fill_slot_t swmem_byte_address = swmem_fill_in_address(swmem_fill_handle);
  const uint32_t sdram_word_address = ((uint32_t)swmem_byte_address - SW_MEM_BASE_ADDR) / sizeof(uint32_t);

  unsigned *read_buffer_pointer = sdram_api_read_words(isr_args->c_server,
                                                       isr_args->sdram_state,
                                                       sdram_word_address,
                                                       SWMEM_FILL_SIZE_WORDS,
                                                       (unsigned *)buf);
  
  swmem_fill_populate_from_buffer(swmem_fill_handle, swmem_byte_address, (const uint32_t *)read_buffer_pointer);

}

DEFINE_INTERRUPT_CALLBACK(SDRAM_INTERRUPTABLE_FUNCTIONS, sw_mem_evict_isr, args){
  // printf("isr evict\n");
  isr_args_t *isr_args = (isr_args_t *)args; 

  uint32_t evict_buff[SWMEM_EVICT_SIZE_WORDS]; // 8 words

  evict_slot_t swmem_byte_address = swmem_evict_in_address(swmem_evict_handle);
  evict_mask_t dirty_mask = swmem_evict_get_dirty_mask(swmem_evict_handle, swmem_byte_address); // byte wise dirty mask (32 bits for 8 words)
  swmem_evict_to_buffer(swmem_evict_handle, swmem_byte_address, evict_buff);
  
  if(dirty_mask != 0xffffffff) printf("Evict slot: %p, dirty mask: 0x%08lX\n", swmem_byte_address, dirty_mask);

  unsigned sdram_word_address = ((uint32_t)swmem_byte_address - SW_MEM_BASE_ADDR) / sizeof(uint32_t);
  (void)sdram_api_write_words(isr_args->c_server,
                              isr_args->sdram_state,
                              sdram_word_address,
                              SWMEM_EVICT_SIZE_WORDS,
                              (unsigned *)evict_buff);
}

DEFINE_INTERRUPT_CALLBACK(SDRAM_INTERRUPTABLE_FUNCTIONS, refresh_isr, args){
  static int count = 0;
  if(++count == 8192){
    printf("isr refresh\n");
    count = 0;
  }
  isr_args_t *isr_args = (isr_args_t *)args; 
  isr_args->refresh_trigger += ROW_REFRESH_TICKS;
  hwtimer_set_trigger_time(isr_args->refresh_timer, isr_args->refresh_trigger);
  // sdram_refresh(isr_args->c_server, isr_args->sdram_state);

}

DEFINE_INTERRUPT_PERMITTED(SDRAM_INTERRUPTABLE_FUNCTIONS, void, application_isr_permitted, chanend_t c_server){

  s_sdram_state sdram_state;
  sdram_init_state_c(c_server, &sdram_state);



  isr_args_t isr_args = { .c_server = c_server, 
                      .sdram_state = &sdram_state,
                      .refresh_trigger = get_reference_time(), // All timers are same physical counter so OK
                      .refresh_timer = hwtimer_alloc()
                    };

  // REFRESH timer
  hwtimer_set_trigger_time(isr_args.refresh_timer, isr_args.refresh_trigger);
  triggerable_setup_interrupt_callback(isr_args.refresh_timer, &isr_args, INTERRUPT_CALLBACK(refresh_isr));
  triggerable_enable_trigger(isr_args.refresh_timer);

  // SW_MEM
  swmem_setup();
  enable_sw_mem_interrupt(INTERRUPT_CALLBACK(sw_mem_fill_isr), INTERRUPT_CALLBACK(sw_mem_evict_isr), &isr_args);




  volatile uint32_t *ptr = (volatile uint32_t *)SW_MEM_BASE_ADDR;
  
  unsigned read_buffer[BUF_WORDS];
  unsigned write_buffer[BUF_WORDS];


  printf("Starting SDRAM full memory test...\n");
  printf("SDRAM size: %u words (%u MB)\n", SDRAM_SIZE_WORDS, (SDRAM_SIZE_WORDS * 4) / (1024 * 1024));
  printf("Buffer size: %u words\n", BUF_WORDS);

  unsigned total_blocks = SDRAM_SIZE_WORDS / BUF_WORDS;
  const uint64_t stage_1_bytes = (uint64_t)SDRAM_SIZE_WORDS * sizeof(uint32_t) * 2;
  const uint64_t stage_2_bytes = (uint64_t)SDRAM_SIZE_WORDS * sizeof(uint32_t) * 2;
  uint32_t t0;
  uint32_t t1;

  printf("\nRunning SDRAM full memory test with pointer read/write...\n");
  printf("Software_mem base addr: 0x%X\n", SW_MEM_BASE_ADDR);

  t0 = get_reference_time();
  run_test_stage_1(ptr, total_blocks, write_buffer, read_buffer);
  t1 = get_reference_time();
  print_test_bandwidth("PTR Test 1 (pointer write 0xDEADBEEF to full SDRAM, then pointer read/verify full SDRAM)", t0, t1, stage_1_bytes);

  t0 = get_reference_time();
  run_test_stage_2(ptr, total_blocks, write_buffer, read_buffer);
  t1 = get_reference_time();
  print_test_bandwidth("PTR Test 2 (pointer write address-based pattern to full SDRAM, then pointer read/verify full SDRAM)", t0, t1, stage_2_bytes);

  printf("\n========================================\n");
  printf("ALL SDRAM POINTER TESTS PASSED!\n");
  printf("Retested %u words (%u MB)\n", SDRAM_SIZE_WORDS, (SDRAM_SIZE_WORDS * 4) / (1024 * 1024));
  printf("========================================\n");
  _Exit(0);
}


void application(chanend_t c_server) {
    INTERRUPT_PERMITTED(application_isr_permitted)(c_server);
}
