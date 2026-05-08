#include "coremark.h"
#include "core_portme.h"

#if VALIDATION_RUN
volatile ee_s32 seed1_volatile = 0x3415;
volatile ee_s32 seed2_volatile = 0x3415;
volatile ee_s32 seed3_volatile = 0x66;
#endif
#if PERFORMANCE_RUN
volatile ee_s32 seed1_volatile = 0x0;
volatile ee_s32 seed2_volatile = 0x0;
volatile ee_s32 seed3_volatile = 0x66;
#endif
#if PROFILE_RUN
volatile ee_s32 seed1_volatile = 0x8;
volatile ee_s32 seed2_volatile = 0x8;
volatile ee_s32 seed3_volatile = 0x8;
#endif

volatile ee_s32 seed4_volatile = ITERATIONS;
volatile ee_s32 seed5_volatile = COREMARK_EXECS_MASK;

#define COREMARK_TICKS_PER_SEC 1000u
#define GETMYTIME(_t)          (*_t = barebones_clock())
#define MYTIMEDIFF(fin, ini)   ((fin) - (ini))
#define TIMER_RES_DIVIDER      1
#define SAMPLE_TIME_IMPLEMENTATION 1
#define EE_TICKS_PER_SEC       (COREMARK_TICKS_PER_SEC / TIMER_RES_DIVIDER)

static CORETIMETYPE start_time_val = 0u;
static CORETIMETYPE stop_time_val = 0u;
static ee_u64       start_instret_val = 0u;
static ee_u64       stop_instret_val = 0u;

static ee_u32 validation_seen_r = 0u;
static ee_u32 error_seen_r = 0u;
static ee_u32 line_length_r = 0u;
static char   line_buffer_r[256];

volatile rv_core_coremark_result_t coremark_result;
volatile ee_u32                    coremark_log_length = 0u;
volatile char                      coremark_log_buffer[4096];

ee_u32 default_num_contexts = 1u;

static ee_u64 read_cycle64(void)
{
    ee_u32 hi0 = 0u;
    ee_u32 hi1 = 0u;
    ee_u32 lo = 0u;

    do
    {
        __asm__ volatile("csrr %0, cycleh" : "=r"(hi0));
        __asm__ volatile("csrr %0, cycle" : "=r"(lo));
        __asm__ volatile("csrr %0, cycleh" : "=r"(hi1));
    } while (hi0 != hi1);

    return (((ee_u64)hi1) << 32) | (ee_u64)lo;
}

static ee_u64 read_instret64(void)
{
    ee_u32 hi0 = 0u;
    ee_u32 hi1 = 0u;
    ee_u32 lo = 0u;

    do
    {
        __asm__ volatile("csrr %0, instreth" : "=r"(hi0));
        __asm__ volatile("csrr %0, instret" : "=r"(lo));
        __asm__ volatile("csrr %0, instreth" : "=r"(hi1));
    } while (hi0 != hi1);

    return (((ee_u64)hi1) << 32) | (ee_u64)lo;
}

static CORETIMETYPE barebones_clock(void)
{
    return read_cycle64();
}

static int string_contains(const char *text, const char *needle)
{
    ee_u32 text_idx = 0u;

    while (text[text_idx] != '\0')
    {
        ee_u32 sub_idx = 0u;
        while ((needle[sub_idx] != '\0')
               && (text[text_idx + sub_idx] == needle[sub_idx]))
        {
            sub_idx = sub_idx + 1u;
        }
        if (needle[sub_idx] == '\0')
        {
            return 1;
        }
        text_idx = text_idx + 1u;
    }

    return 0;
}

void start_time(void)
{
    GETMYTIME(&start_time_val);
    start_instret_val = read_instret64();
}

void stop_time(void)
{
    GETMYTIME(&stop_time_val);
    stop_instret_val = read_instret64();
}

CORE_TICKS get_time(void)
{
    return (CORE_TICKS)(MYTIMEDIFF(stop_time_val, start_time_val));
}

secs_ret time_in_secs(CORE_TICKS ticks)
{
    secs_ret retval = (secs_ret)(ticks / (CORE_TICKS)EE_TICKS_PER_SEC);
    return retval;
}

void portable_init(core_portable *p, int *argc, char *argv[])
{
    (void)argc;
    (void)argv;

    validation_seen_r = 0u;
    error_seen_r = 0u;
    line_length_r = 0u;
    start_time_val = 0u;
    stop_time_val = 0u;
    start_instret_val = 0u;
    stop_instret_val = 0u;
    coremark_log_length = 0u;
    coremark_log_buffer[0] = '\0';
    line_buffer_r[0] = '\0';

    coremark_result.magic = RV_CORE_COREMARK_MAGIC;
    coremark_result.status = 0u;
    coremark_result.run_type = 0u;
    coremark_result.iterations = 0u;
    coremark_result.total_ticks_lo = 0u;
    coremark_result.total_ticks_hi = 0u;
    coremark_result.cycle_lo = 0u;
    coremark_result.cycle_hi = 0u;
    coremark_result.instret_lo = 0u;
    coremark_result.instret_hi = 0u;
    coremark_result.log_length = 0u;
    coremark_result.validation_seen = 0u;
    coremark_result.error_seen = 0u;
    coremark_result.reserved0 = 0u;
    coremark_result.reserved1 = 0u;
    coremark_result.reserved2 = 0u;

    if (sizeof(ee_ptr_int) != sizeof(ee_u8 *))
    {
        error_seen_r = 1u;
    }
    if (sizeof(ee_u32) != 4u)
    {
        error_seen_r = 1u;
    }

    p->portable_id = 1u;
}

void portable_fini(core_portable *p)
{
    p->portable_id = 0u;
}

void uart_send_char(char c)
{
    if (coremark_log_length < ((ee_u32)sizeof(coremark_log_buffer) - 1u))
    {
        coremark_log_buffer[coremark_log_length] = c;
        coremark_log_length = coremark_log_length + 1u;
        coremark_log_buffer[coremark_log_length] = '\0';
    }

    if (c == '\n')
    {
        line_buffer_r[line_length_r] = '\0';

        if (string_contains(line_buffer_r, "Correct operation validated") != 0)
        {
            validation_seen_r = 1u;
        }
        if ((string_contains(line_buffer_r, "ERROR!") != 0)
            || (string_contains(line_buffer_r, "Errors detected") != 0))
        {
            error_seen_r = 1u;
        }

        line_length_r = 0u;
        line_buffer_r[0] = '\0';
    }
    else if (line_length_r < ((ee_u32)sizeof(line_buffer_r) - 1u))
    {
        line_buffer_r[line_length_r] = c;
        line_length_r = line_length_r + 1u;
        line_buffer_r[line_length_r] = '\0';
    }
}

void coremark_publish_result(ee_u32 run_type, ee_u32 iterations)
{
    ee_u64 cycle_delta = (ee_u64)(stop_time_val - start_time_val);
    ee_u64 instret_delta = stop_instret_val - start_instret_val;
    ee_u32 status = RV_CORE_COREMARK_STATUS_PASS;

    if (validation_seen_r == 0u)
    {
        status = RV_CORE_COREMARK_STATUS_NO_VALIDATE;
    }
    if (error_seen_r != 0u)
    {
        status = RV_CORE_COREMARK_STATUS_ERROR;
    }

    coremark_result.magic = RV_CORE_COREMARK_MAGIC;
    coremark_result.status = status;
    coremark_result.run_type = run_type;
    coremark_result.iterations = iterations;
    coremark_result.total_ticks_lo = (ee_u32)(cycle_delta & 0xFFFFFFFFu);
    coremark_result.total_ticks_hi = (ee_u32)(cycle_delta >> 32);
    coremark_result.cycle_lo = (ee_u32)(cycle_delta & 0xFFFFFFFFu);
    coremark_result.cycle_hi = (ee_u32)(cycle_delta >> 32);
    coremark_result.instret_lo = (ee_u32)(instret_delta & 0xFFFFFFFFu);
    coremark_result.instret_hi = (ee_u32)(instret_delta >> 32);
    coremark_result.log_length = coremark_log_length;
    coremark_result.validation_seen = validation_seen_r;
    coremark_result.error_seen = error_seen_r;
}

ee_u32 coremark_status_code(void)
{
    if (error_seen_r != 0u)
    {
        return RV_CORE_COREMARK_STATUS_ERROR;
    }
    if (validation_seen_r == 0u)
    {
        return RV_CORE_COREMARK_STATUS_NO_VALIDATE;
    }
    return RV_CORE_COREMARK_STATUS_PASS;
}
