/*
 * Project-local CoreMark bare-metal port for the RV32 single-cycle core.
 *
 * Upstream CoreMark sources remain unchanged. This file replaces the template
 * under coremark.upstream/barebones for this repository's simulation target.
 */
#ifndef RV_CORE_COREMARK_PORTME_H
#define RV_CORE_COREMARK_PORTME_H

#ifndef HAS_FLOAT
#define HAS_FLOAT 0
#endif

#ifndef HAS_TIME_H
#define HAS_TIME_H 0
#endif

#ifndef USE_CLOCK
#define USE_CLOCK 0
#endif

#ifndef HAS_STDIO
#define HAS_STDIO 0
#endif

#ifndef HAS_PRINTF
#define HAS_PRINTF 0
#endif

#ifndef COMPILER_VERSION
#ifdef __GNUC__
#define COMPILER_VERSION "GCC " __VERSION__
#else
#define COMPILER_VERSION "Unknown compiler"
#endif
#endif

#ifndef COMPILER_FLAGS
#define COMPILER_FLAGS FLAGS_STR
#endif

#ifndef MEM_LOCATION
#define MEM_LOCATION "Code in IMEM, data in DMEM"
#endif

typedef signed short          ee_s16;
typedef unsigned short        ee_u16;
typedef signed int            ee_s32;
typedef unsigned char         ee_u8;
typedef unsigned int          ee_u32;
typedef unsigned long long    ee_u64;
typedef ee_u32                ee_ptr_int;
typedef unsigned int          ee_size_t;
#define NULL ((void *)0)

#define align_mem(x) (void *)(4 + (((ee_ptr_int)(x)-1) & ~3))

#define CORETIMETYPE ee_u64
typedef ee_u64 CORE_TICKS;

#ifndef SEED_METHOD
#define SEED_METHOD SEED_VOLATILE
#endif

#ifndef MEM_METHOD
#define MEM_METHOD MEM_STATIC
#endif

#ifndef MULTITHREAD
#define MULTITHREAD 1
#define USE_PTHREAD 0
#define USE_FORK    0
#define USE_SOCKET  0
#endif

#ifndef MAIN_HAS_NOARGC
#define MAIN_HAS_NOARGC 1
#endif

#ifndef MAIN_HAS_NORETURN
#define MAIN_HAS_NORETURN 0
#endif

extern ee_u32 default_num_contexts;

typedef struct CORE_PORTABLE_S
{
    ee_u8 portable_id;
} core_portable;

typedef struct rv_core_coremark_result_s
{
    ee_u32 magic;
    ee_u32 status;
    ee_u32 run_type;
    ee_u32 iterations;
    ee_u32 total_ticks_lo;
    ee_u32 total_ticks_hi;
    ee_u32 cycle_lo;
    ee_u32 cycle_hi;
    ee_u32 instret_lo;
    ee_u32 instret_hi;
    ee_u32 log_length;
    ee_u32 validation_seen;
    ee_u32 error_seen;
    ee_u32 reserved0;
    ee_u32 reserved1;
    ee_u32 reserved2;
} rv_core_coremark_result_t;

#define RV_CORE_COREMARK_MAGIC              0x434D524BUL
#define RV_CORE_COREMARK_STATUS_PASS        1u
#define RV_CORE_COREMARK_STATUS_NO_VALIDATE 2u
#define RV_CORE_COREMARK_STATUS_ERROR       3u

#define RV_CORE_COREMARK_RUN_VALIDATION     1u
#define RV_CORE_COREMARK_RUN_PERFORMANCE    2u

extern volatile rv_core_coremark_result_t coremark_result;
extern volatile ee_u32                    coremark_log_length;
extern volatile char                      coremark_log_buffer[4096];

void portable_init(core_portable *p, int *argc, char *argv[]);
void portable_fini(core_portable *p);

void   coremark_publish_result(ee_u32 run_type, ee_u32 iterations);
ee_u32 coremark_status_code(void);

#if !defined(PROFILE_RUN) && !defined(PERFORMANCE_RUN) && !defined(VALIDATION_RUN)
#if (TOTAL_DATA_SIZE == 1200)
#define PROFILE_RUN 1
#elif (TOTAL_DATA_SIZE == 2000)
#define PERFORMANCE_RUN 1
#else
#define VALIDATION_RUN 1
#endif
#endif

int ee_printf(const char *fmt, ...);

#endif
