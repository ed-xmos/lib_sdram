#include <xccompat.h>

#ifdef __XC__
#define out_port_t out port
#else
#define out_port_t unsigned
#endif

void application(
        out_buffered_port_32_t dq_ah,
        out_buffered_port_32_t cas,
        out_buffered_port_32_t ras,
        out_buffered_port_8_t we,
        out_port_t clk,
        xcore_clock_t cb,
        unsigned cas_latency,
        const unsigned row_words,
        const unsigned col_bits,
        const unsigned col_address_bits,
        const unsigned row_address_bits,
        const unsigned bank_address_bits,
        const unsigned refresh_ms,
        const unsigned refresh_cycles,
        const unsigned clock_divider);