/* workloads/arm64-fs/driver/ub_urma_uapi.h — Shared UAPI between ub_urma.ko and /init */
#ifndef UB_URMA_UAPI_H
#define UB_URMA_UAPI_H

#ifdef __KERNEL__
#include <linux/types.h>
#include <linux/ioctl.h>
#else
#include <linux/ioctl.h>
typedef unsigned int __u32;
typedef unsigned long long __u64;
#endif

struct ub_rem_rw {
	__u32 offset;
	__u32 value;
};

struct ub_urma_req {
	__u64 src_pa;
	__u64 dst_pa;
	__u32 len;
	__u32 op;        /* 1 = DMA_COPY, 2 = REMOTE_ATOMIC_ADD */
	__u32 cq_count;  /* out */
	__u32 irq_count; /* out */
	__u32 remote_txns; /* out */
};

#define UB_URMA_IOC_MAGIC       'U'
#define UB_URMA_IOC_REM_WRITE32 _IOW(UB_URMA_IOC_MAGIC, 1, struct ub_rem_rw)
#define UB_URMA_IOC_REM_READ32  _IOWR(UB_URMA_IOC_MAGIC, 2, struct ub_rem_rw)
#define UB_URMA_IOC_SUBMIT      _IOWR(UB_URMA_IOC_MAGIC, 3, struct ub_urma_req)

#endif
