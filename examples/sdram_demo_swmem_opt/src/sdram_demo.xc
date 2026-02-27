// Copyright 2014-2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include "sdram.h"

//If using 256Mb slice, then define USE_256Mb below, otherwise leave commented out

#define USE_256Mb       1 //Else will assume 64Mb
#define SDRAM_CLK_DIV   4 //Note clock div 4 gives (500/ (4*2)) = 62.5MHz
void application(streaming chanend c_server);

//Use port mapping according to slicekit used

//Triangle slot tile 0 for XU216
#define      SERVER_TILE            0
on tile[SERVER_TILE] : out buffered port:32   sdram_dq_ah                 = XS1_PORT_16B;
on tile[SERVER_TILE] : out buffered port:32   sdram_cas                   = XS1_PORT_1J;
on tile[SERVER_TILE] : out buffered port:32   sdram_ras                   = XS1_PORT_1I;
on tile[SERVER_TILE] : out buffered port:8    sdram_we                    = XS1_PORT_1K;
on tile[SERVER_TILE] : out port               sdram_clk                   = XS1_PORT_1L;
on tile[SERVER_TILE] : clock                  sdram_cb                    = XS1_CLKBLK_2;

int main() {
  streaming chan c_sdram[1];
  par {
      on tile[SERVER_TILE]:sdram_server(c_sdram, 1,
              sdram_dq_ah,
              sdram_cas,
              sdram_ras,
              sdram_we,
              sdram_clk,
              sdram_cb,
#if USE_256Mb
              2, 256, 16, 9, 13, 2, 64, 8192, SDRAM_CLK_DIV); //IS45S16160D 256Mb option or similar
#else
              2, 128, 16, 8, 12, 2, 64, 4096, SDRAM_CLK_DIV); //Uses IS42S16400D 64Mb part supplied on SDRAM slice
#endif

    on tile[SERVER_TILE]: application(c_sdram[0]);
    // on tile[SERVER_TILE]: par(int i=0;i<6;i++) while(1); //Consume the remaining MHz
  }
  return 0;
}
