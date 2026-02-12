// Copyright 2014-2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#include <xs1.h>
//#include <xassert.h>
#include "sdram.h"
#include "structs_and_enums.h"
#include <stdio.h>

void sdram_init_state_c(chanend_t c_sdram_server, s_sdram_state *s){
    s->cmd[0] = (sdram_cmd *)s_chan_in_word(c_sdram_server);
    for(unsigned i=1;i<SDRAM_MAX_CMD_BUFFER;i++){
        s->cmd[i] = s->cmd[i-1] + 1;
    }
    s->head = 0;
    s->pending_cmds = 0;

    unsigned local_tile_id = s_chan_in_word(c_sdram_server);
    (void)local_tile_id;

    //if(local_tile_id != get_local_tile_id())
    //    fail(1);//FIXME

}

static int send_cmd_c(chanend_t c_sdram_server, s_sdram_state *state, unsigned address, unsigned word_count,
        unsigned * buffer, e_command cmd){
    if(state->pending_cmds == SDRAM_MAX_CMD_BUFFER){
        return 1;
    }

    unsigned index = (state->head + state->pending_cmds)%SDRAM_MAX_CMD_BUFFER;

    sdram_cmd * c = state->cmd[index];
    // printf("client cmd: %s, ptr c: %p, idx:%u, buffer: %p, address: %u, word_count: %u\n", cmd == SDRAM_CMD_READ ? "READ" : "WRITE", c, index, buffer, address, word_count);
    c->address = address;
    c->word_count = word_count;
    c->buffer = buffer;
    
    s_chan_out_byte(c_sdram_server, (char)cmd);

    state->pending_cmds++;
    return 0;
}

int sdram_read_c(chanend_t c_sdram_server, s_sdram_state *state, unsigned address, unsigned word_count, unsigned * buffer){
    return send_cmd_c(c_sdram_server, state, address, word_count, buffer, SDRAM_CMD_READ);
}

int sdram_write_c(chanend_t c_sdram_server, s_sdram_state *state, unsigned address, unsigned word_count, unsigned * buffer){
    return send_cmd_c(c_sdram_server, state, address, word_count, buffer, SDRAM_CMD_WRITE);
}

void sdram_complete_c(chanend_t c_sdram_server, s_sdram_state *state, unsigned ** buffer) {
    s_chan_in_byte(c_sdram_server);
    state->pending_cmds--;
    unsigned index = state->head%SDRAM_MAX_CMD_BUFFER;
    *buffer = state->cmd[index]->buffer;
    state->head++;
}

void sdram_shutdown_c(chanend_t c_sdram_server){
    s_chan_out_byte(c_sdram_server, (char)SDRAM_CMD_SHUTDOWN);
}
