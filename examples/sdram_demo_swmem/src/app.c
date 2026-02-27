#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <stdint.h>
#include <xcore/hwtimer.h>
#include <xcore/interrupt_wrappers.h>
#include "xcore_device_memory.h"
#include "sdram.h"

#define SW_MEM_BASE_ADDR      0x40000000

#define APP_FN_PTR  __attribute__((fptrgroup("app_fns")))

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

typedef struct {
  void *context;
  APP_FN_PTR void (*write_words)(void *context,
                      unsigned address,
                      unsigned words,
                      const unsigned *source);
  APP_FN_PTR void (*read_words)(void *context,
                     unsigned address,
                     unsigned words,
                     unsigned *destination);
  const char *fail_prefix;
} sdram_test_backend_t;

typedef struct {
  chanend_t c_server;
  s_sdram_state *sdram_state;
} sdram_api_context_t;

typedef struct {
  volatile uint32_t *ptr;
} sdram_ptr_context_t;

APP_FN_PTR static void backend_api_write_words(void *context,
                                    unsigned address,
                                    unsigned words,
                                    const unsigned *source) {
  sdram_api_context_t *api_context = (sdram_api_context_t *)context;
  (void)sdram_api_write_words(api_context->c_server,
                              api_context->sdram_state,
                              address,
                              words,
                              (unsigned *)source);
}

APP_FN_PTR static void backend_api_read_words(void *context,
                                   unsigned address,
                                   unsigned words,
                                   unsigned *destination) {
  sdram_api_context_t *api_context = (sdram_api_context_t *)context;
  (void)sdram_api_read_words(api_context->c_server,
                             api_context->sdram_state,
                             address,
                             words,
                             destination);
}

APP_FN_PTR static void backend_ptr_write_words(void *context,
                                    unsigned address,
                                    unsigned words,
                                    const unsigned *source) {
  sdram_ptr_context_t *ptr_context = (sdram_ptr_context_t *)context;
  for(unsigned i = 0; i < words; i++) {
    sdram_ptr_write_word(ptr_context->ptr, address + i, (uint32_t)source[i]);
  }
}

APP_FN_PTR static void backend_ptr_read_words(void *context,
                                   unsigned address,
                                   unsigned words,
                                   unsigned *destination) {
  sdram_ptr_context_t *ptr_context = (sdram_ptr_context_t *)context;
  for(unsigned i = 0; i < words; i++) {
    destination[i] = (unsigned)sdram_ptr_read_word(ptr_context->ptr, address + i);
  }
}

static void run_test_stage_1(const sdram_test_backend_t *backend,
                             unsigned total_blocks,
                             unsigned *write_buffer,
                             unsigned *read_buffer) {
  for(unsigned i = 0; i < BUF_WORDS; i++) {
    write_buffer[i] = 0xDEADBEEF;
  }

  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;
    backend->write_words(backend->context, address, BUF_WORDS, write_buffer);
  }
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = 0;
    }

    backend->read_words(backend->context, address, BUF_WORDS, read_buffer);

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      if(read_buffer[i] != 0xDEADBEEF) {
        printf("%s at address 0x%x: expected 0xDEADBEEF, got 0x%08x\n",
               backend->fail_prefix, address + i, read_buffer[i]);
        _Exit(1);
      }
    }
  }
}

static void run_test_stage_2(const sdram_test_backend_t *backend,
                             unsigned total_blocks,
                             unsigned *write_buffer,
                             unsigned *read_buffer) {
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      write_buffer[i] = address + i;
    }

    backend->write_words(backend->context, address, BUF_WORDS, write_buffer);
  }
  for(unsigned block = 0; block < total_blocks; block++) {
    unsigned address = block * BUF_WORDS;

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      read_buffer[i] = 0;
    }

    backend->read_words(backend->context, address, BUF_WORDS, read_buffer);

    for(unsigned i = 0; i < BUF_WORDS; i++) {
      unsigned expected = address + i;
      if(read_buffer[i] != expected) {
        printf("%s at address 0x%x: expected 0x%08x, got 0x%08x\n",
               backend->fail_prefix, address + i, expected, read_buffer[i]);
        _Exit(1);
      }
    }
  }
}

typedef struct {
  chanend_t c_server;
  s_sdram_state *sdram_state; 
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

DEFINE_INTERRUPT_PERMITTED(SDRAM_INTERRUPTABLE_FUNCTIONS, void, application_isr_permitted, chanend_t c_server){

  s_sdram_state sdram_state;
  sdram_init_state_c(c_server, &sdram_state);


  isr_args_t isr_args = { .c_server = c_server, 
                      .sdram_state = &sdram_state };


  swmem_setup();
  enable_sw_mem_interrupt(INTERRUPT_CALLBACK(sw_mem_fill_isr), INTERRUPT_CALLBACK(sw_mem_evict_isr), &isr_args);
  // swmem_teardown();

  volatile uint32_t *ptr = (volatile uint32_t *)SW_MEM_BASE_ADDR;
  sdram_api_context_t api_context = {
    .c_server = c_server,
    .sdram_state = &sdram_state
  };
  sdram_ptr_context_t ptr_context = {
    .ptr = ptr
  };
  const sdram_test_backend_t api_backend = {
    .context = &api_context,
    .write_words = backend_api_write_words,
    .read_words = backend_api_read_words,
    .fail_prefix = "SDRAM TEST FAIL"
  };
  const sdram_test_backend_t ptr_backend = {
    .context = &ptr_context,
    .write_words = backend_ptr_write_words,
    .read_words = backend_ptr_read_words,
    .fail_prefix = "SDRAM PTR TEST FAIL"
  };
  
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

  t0 = get_reference_time();
  run_test_stage_1(&api_backend, total_blocks, write_buffer, read_buffer);
  t1 = get_reference_time();
  print_test_bandwidth("API Test 1 (IO write 0xDEADBEEF to full SDRAM, then read/verify full SDRAM)", t0, t1, stage_1_bytes);

  t0 = get_reference_time();
  run_test_stage_2(&api_backend, total_blocks, write_buffer, read_buffer);
  t1 = get_reference_time();
  print_test_bandwidth("API Test 2 (IO write address-based pattern to full SDRAM, then read/verify full SDRAM)", t0, t1, stage_2_bytes);

  printf("\n========================================\n");
  printf("ALL SDRAM TESTS PASSED!\n");
  printf("Tested %u words (%u MB)\n", SDRAM_SIZE_WORDS, (SDRAM_SIZE_WORDS * 4) / (1024 * 1024));
  printf("========================================\n");

  // Repeat SDRAM test using direct pointer access
  printf("\nRepeating SDRAM full memory test with pointer read/write...\n");
  printf("Software_mem base addr: 0x%X\n", SW_MEM_BASE_ADDR);

  t0 = get_reference_time();
  run_test_stage_1(&ptr_backend, total_blocks, write_buffer, read_buffer);
  t1 = get_reference_time();
  print_test_bandwidth("PTR Test 1 (pointer write 0xDEADBEEF to full SDRAM, then pointer read/verify full SDRAM)", t0, t1, stage_1_bytes);

  t0 = get_reference_time();
  run_test_stage_2(&ptr_backend, total_blocks, write_buffer, read_buffer);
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
