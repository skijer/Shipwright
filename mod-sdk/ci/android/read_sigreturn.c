#include <errno.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

// NDK 26's ARM64 unwinder uses the syscall solely to inspect the current
// process's signal-return trampoline. API 24 has the libc wrapper already.
__attribute__((visibility("hidden")))
long unbound_unwind_read_sigreturn(long number, pid_t pid,
                                    const struct iovec* local, unsigned long local_count,
                                    const struct iovec* remote, unsigned long remote_count,
                                    unsigned long flags) {
    if (number != SYS_process_vm_readv || pid != getpid() || local_count != 1 ||
        remote_count != 1 || flags != 0 || local == NULL || remote == NULL ||
        local->iov_len != 2 * sizeof(uint32_t) || remote->iov_len != 2 * sizeof(uint32_t)) {
        errno = EINVAL;
        return -1;
    }
    return process_vm_readv(pid, local, local_count, remote, remote_count, flags);
}
