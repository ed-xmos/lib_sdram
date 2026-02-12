// Copyright 2014-2021 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.
#ifndef STRUCTS_AND_ENUMS_H_
#define STRUCTS_AND_ENUMS_H_

#define SDRAM_MAX_CMD_BUFFER 8

#ifndef __XC__
#define movable
#define unsafe
#endif

typedef struct {
    unsigned address;
    unsigned word_count;
    unsigned * movable buffer;
#ifndef __XC__
    // Padding to match XC struct size (XC movable pointers include metadata)
    // XC: 5 words (20 bytes), C without padding: 3 words (12 bytes)
    unsigned _padding[2];
#endif
} sdram_cmd;

/*
 * \typedef
 * This is the internal state used to manage the command buffers. It should not be accessed.
 */
typedef struct s_sdram_state {
  unsigned head;
  unsigned pending_cmds;
  sdram_cmd * unsafe cmd[SDRAM_MAX_CMD_BUFFER];
} s_sdram_state;

typedef enum {
    SDRAM_CMD_READ,
    SDRAM_CMD_WRITE,
    SDRAM_CMD_SHUTDOWN
} e_command;

#ifndef __XC__
#undef movable
#undef unsafe
#endif

#endif /* STRUCTS_AND_ENUMS_H_ */
