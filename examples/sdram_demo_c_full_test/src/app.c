#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include "sdram.h"

// 256Mb SDRAM = 32MB = 8,388,608 words (8M words)
#define SDRAM_SIZE_WORDS (8 * 1024 * 1024)  // 0x800000 words
#define BUF_WORDS (1024)  // 1KB buffer for transfers

void application(chanend_t c_server) {
  unsigned read_buffer[BUF_WORDS];
  unsigned write_buffer[BUF_WORDS];
  unsigned * read_buffer_pointer = read_buffer;
  unsigned * write_buffer_pointer = write_buffer;

  s_sdram_state sdram_state;
  sdram_init_state_c(c_server, &sdram_state);

  printf("Starting SDRAM full memory test...\n");
  printf("SDRAM size: %u words (%u MB)\n", SDRAM_SIZE_WORDS, (SDRAM_SIZE_WORDS * 4) / (1024 * 1024));
  printf("Buffer size: %u words\n", BUF_WORDS);
  
  // Test 1: Fill entire SDRAM with pattern 0xDEADBEEF and verify
  printf("\nTest 1: Writing 0xDEADBEEF pattern to entire SDRAM...\n");
  for(unsigned i=0; i<BUF_WORDS; i++){
    write_buffer[i] = 0xDEADBEEF;
  }
  
  unsigned total_blocks = SDRAM_SIZE_WORDS / BUF_WORDS;
  for(unsigned block = 0; block < total_blocks; block++){
    unsigned address = block * BUF_WORDS;
    sdram_write_c(c_server, &sdram_state, address, BUF_WORDS, write_buffer);
    sdram_complete_c(c_server, &sdram_state, &write_buffer_pointer);
    
    if(block % 1024 == 0) {
      printf("  Written %u / %u blocks (%.1f%%)\n", block, total_blocks, 
             (block * 100.0) / total_blocks);
    }
  }
  printf("  Write complete.\n");
  
  // Verify entire SDRAM
  printf("Verifying 0xDEADBEEF pattern...\n");
  for(unsigned block = 0; block < total_blocks; block++){
    unsigned address = block * BUF_WORDS;
    
    for(unsigned i=0; i<BUF_WORDS; i++){
      read_buffer[i] = 0;
    }
    
    sdram_read_c(c_server, &sdram_state, address, BUF_WORDS, read_buffer);
    sdram_complete_c(c_server, &sdram_state, &read_buffer_pointer);
    
    for(unsigned i=0; i<BUF_WORDS; i++){
      if(read_buffer[i] != 0xDEADBEEF){
        printf("SDRAM TEST FAIL at address 0x%x: expected 0xDEADBEEF, got 0x%08x\n", 
               address + i, read_buffer[i]);
        _Exit(1);
      }
    }
    
    if(block % 1024 == 0) {
      printf("  Verified %u / %u blocks (%.1f%%)\n", block, total_blocks, 
             (block * 100.0) / total_blocks);
    }
  }
  printf("  Verification complete.\n");

  // Test 2: Fill entire SDRAM with address-based pattern and verify
  printf("\nTest 2: Writing address-based pattern to entire SDRAM...\n");
  for(unsigned block = 0; block < total_blocks; block++){
    unsigned address = block * BUF_WORDS;
    
    // Fill buffer with address-based pattern
    for(unsigned i=0; i<BUF_WORDS; i++){
      write_buffer[i] = address + i;
    }
    
    sdram_write_c(c_server, &sdram_state, address, BUF_WORDS, write_buffer);
    sdram_complete_c(c_server, &sdram_state, &write_buffer_pointer);
    
    if(block % 1024 == 0) {
      printf("  Written %u / %u blocks (%.1f%%)\n", block, total_blocks, 
             (block * 100.0) / total_blocks);
    }
  }
  printf("  Write complete.\n");
  
  // Verify entire SDRAM with address-based pattern
  printf("Verifying address-based pattern...\n");
  for(unsigned block = 0; block < total_blocks; block++){
    unsigned address = block * BUF_WORDS;
    
    for(unsigned i=0; i<BUF_WORDS; i++){
      read_buffer[i] = 0;
    }
    
    sdram_read_c(c_server, &sdram_state, address, BUF_WORDS, read_buffer);
    sdram_complete_c(c_server, &sdram_state, &read_buffer_pointer);
    
    for(unsigned i=0; i<BUF_WORDS; i++){
      unsigned expected = address + i;
      if(read_buffer[i] != expected){
        printf("SDRAM TEST FAIL at address 0x%x: expected 0x%08x, got 0x%08x\n", 
               address + i, expected, read_buffer[i]);
        _Exit(1);
      }
    }
    
    if(block % 1024 == 0) {
      printf("  Verified %u / %u blocks (%.1f%%)\n", block, total_blocks, 
             (block * 100.0) / total_blocks);
    }
  }
  printf("  Verification complete.\n");

  // Test 3: Walking bit pattern
  printf("\nTest 3: Walking bit pattern test (first 16 words)...\n");
  for(unsigned i=0; i<16; i++){
    write_buffer[i] = 1 << i;
    read_buffer[i] = 0;
  }
  
  sdram_write_c(c_server, &sdram_state, 0x0, 16, write_buffer);
  sdram_complete_c(c_server, &sdram_state, &write_buffer_pointer);

  sdram_read_c(c_server, &sdram_state, 0x0, 16, read_buffer);
  sdram_complete_c(c_server, &sdram_state, &read_buffer_pointer);
  
  for(unsigned i=0; i<16; i++){
    if(read_buffer[i] != write_buffer[i]){
      printf("SDRAM TEST FAIL at address 0x%x: expected 0x%08x, got 0x%08x\n", 
             i, write_buffer[i], read_buffer[i]);
      _Exit(1);
    }
  }
  printf("  Walking bit test passed.\n");

  printf("\n========================================\n");
  printf("ALL SDRAM TESTS PASSED!\n");
  printf("Tested %u words (%u MB)\n", SDRAM_SIZE_WORDS, (SDRAM_SIZE_WORDS * 4) / (1024 * 1024));
  printf("========================================\n");
  _Exit(0);
}
