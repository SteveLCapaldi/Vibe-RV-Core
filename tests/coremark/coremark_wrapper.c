#include "core_portme.h"

volatile ee_u32 tohost;
volatile ee_u32 fromhost;

extern int coremark_entry(void);

#ifdef COREMARK_RUN_VALIDATION
#define RV_CORE_COREMARK_RUN_TYPE RV_CORE_COREMARK_RUN_VALIDATION
#else
#define RV_CORE_COREMARK_RUN_TYPE RV_CORE_COREMARK_RUN_PERFORMANCE
#endif

int main(void)
{
    int rc = coremark_entry();
    ee_u32 status = 0u;

    (void)rc;

    coremark_publish_result(RV_CORE_COREMARK_RUN_TYPE, (ee_u32)ITERATIONS);
    status = coremark_status_code();
    tohost = status;

    for (;;)
    {
    }
}
