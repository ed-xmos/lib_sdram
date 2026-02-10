#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include "sdram.h"

void application(chanend_t c_server) {
#define BUF_WORDS (16)
  unsigned read_buffer[BUF_WORDS];
  unsigned write_buffer[BUF_WORDS];
  unsigned ** read_buffer_pointer = &read_buffer;
  unsigned ** write_buffer_pointer = &write_buffer;

  s_sdram_state sdram_state;
  sdram_init_state_c(c_server, &sdram_state);

  //Fill the memory initially with known pattern and verify
  for(unsigned i=0;i<BUF_WORDS;i++){
    write_buffer[i] = 0xdeadbeef;
    read_buffer[i] = 0; //And clear read pointer
  }
  //while(1){
  sdram_write_c(c_server, &sdram_state, 0x0, BUF_WORDS, write_buffer);
  sdram_complete_c(c_server, &sdram_state, write_buffer_pointer);
  //}

  sdram_read_c (c_server, &sdram_state, 0x0, BUF_WORDS, read_buffer);
  sdram_complete_c(c_server, &sdram_state, read_buffer_pointer);
  for(unsigned i=0;i<BUF_WORDS;i++) {
    //printf("%08x %d\n", read_buffer_pointer[i], i);
    if(read_buffer[i] != write_buffer[i]){
      printf("SDRAM demo fail.\nValue written at long word adress 0x%x is %08x but value read %08x\n", i, write_buffer_pointer[i], read_buffer_pointer[i]);
      _Exit(1);
    }
  }

  //Fill the memory with address walking one pattern and verify
  for(unsigned i=0;i<BUF_WORDS;i++){
    write_buffer_pointer[i] = 1 << i;
    read_buffer_pointer[i] = 0; //And clear read pointer
  }

  sdram_write_c(c_server, &sdram_state, 0x0, BUF_WORDS, write_buffer_pointer);
  sdram_complete_c(c_server, &sdram_state, &write_buffer_pointer);

  sdram_read_c (c_server, &sdram_state, 0x0, BUF_WORDS, read_buffer_pointer);
  sdram_complete_c(c_server, &sdram_state, &read_buffer_pointer);
  for(unsigned i=0;i<BUF_WORDS;i++){
    //printf("%08x %d\n", read_buffer_pointer[i], i);
    if(read_buffer_pointer[i] != write_buffer_pointer[i]){
      printf("SDRAM demo fail.\nValue written at long word adress 0x%x is %08x but value read %08x\n", i, write_buffer_pointer[i], read_buffer_pointer[i]);
     _Exit(1);
    }
  }
  printf("SDRAM demo complete with no errors.\n");
  _Exit(0);
}
