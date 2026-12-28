#ifndef LIBBT_PORT_STUBS_H
#define LIBBT_PORT_STUBS_H

#include <stdint.h>

/* Logs the first call of each stub, or every call when the LIBBT_TRACE_STUBS env var is set. */
void libbt_report_stub(const char* name, int* isReported);

#define LIBBT_STUB_REPORT(name)           \
    static int name##_isReported = 0;     \
    libbt_report_stub(#name, &name##_isReported);

#define LIBBT_STUB_INT(name)    \
    int64_t name(void);         \
    int64_t name(void)          \
    {                           \
        LIBBT_STUB_REPORT(name) \
        return 0;               \
    }

#define LIBBT_STUB_FLOAT(name)  \
    float name(void);           \
    float name(void)            \
    {                           \
        LIBBT_STUB_REPORT(name) \
        return 0.0f;            \
    }

#define LIBBT_STUB_DOUBLE(name) \
    double name(void);          \
    double name(void)           \
    {                           \
        LIBBT_STUB_REPORT(name) \
        return 0.0;             \
    }

#if defined(_MSC_VER)
#define LIBBT_STUB_DATA(name, size) __declspec(align(16)) uint8_t name[size];
#else
#define LIBBT_STUB_DATA(name, size) uint8_t name[size] __attribute__((aligned(16)));
#endif

#endif
