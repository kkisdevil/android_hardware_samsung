/*
 * Copyright (C) 2026 YuZora
 *
 * Minimal BPF syscall wrappers for the lights/health HAL build.
 * YuZora-written (NOT byte-exact upstream): the upstream header
 * <BpfSyscallWrappers.h> is not present in AOSP android-15.0.0_r32
 * (absent from platform/system/bpf, platform/external/libbpf and
 * platform/system/bpfprogs at r32, and from LineageOS
 * android_system_bpf lineage-22.2 and lineage-21.0) — it cannot be
 * vendored byte-exact. Only one symbol is needed here:
 * android::bpf::retrieveProgram(), used by
 * hardware/interfaces/health/utils/libhealthloop/HealthLoop.cpp:170
 * to fetch the fd of the pinned filterPowerSupplyEvents program
 * (/sys/fs/bpf/vendor/prog_filterPowerSupplyEvents_skfilter_...).
 *
 * Logic mirrors AOSP android-11 platform/system/bpf
 * libbpf_android/include/bpf/BpfUtils.h (Apache-2.0), read verbatim:
 *   retrieveProgram(p) == bpfFdGet(p, BPF_F_RDONLY)
 *   bpfFdGet(p, flag)  == bpf(BPF_OBJ_GET, {.pathname=p, .file_flags=flag})
 *   bpf(cmd, attr)     == syscall(__NR_bpf, cmd, &attr, sizeof(attr))
 * The bpf() syscall wrapper and bpfFdGet() are included because
 * retrieveProgram() is defined in terms of them; nothing else from
 * the old BpfUtils.h is needed (HealthLoop.cpp calls no other bpf::
 * symbol — verified by grep over the file). All three are static
 * inline, so the header emits no symbols and needs no .cpp or
 * link-time libbpf: the only link dependency is the bpf() syscall
 * itself, which the kernel provides.
 *
 * Closure: <linux/bpf.h> (BPF_OBJ_GET, BPF_F_RDONLY, union bpf_attr)
 * comes from the bionic kernel-uapi isystem; <linux/unistd.h> provides
 * __NR_bpf; <sys/syscall.h> + <unistd.h> provide syscall(). No
 * android-base, libbpf or other project headers are needed.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <linux/bpf.h>
#include <linux/unistd.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <unistd.h>

// Upstream BpfUtils.h spells this ptr_to_u64; prefixed here so the macro
// cannot collide with any other header in a consuming TU.
#define yuzora_bpf_ptr_to_u64(x) ((uint64_t)(uintptr_t)(x))

namespace android {
namespace bpf {

// Raw bpf() syscall wrapper (AOSP BpfUtils.h, android-11).
inline int bpf(int cmd, const bpf_attr& attr) {
    return syscall(__NR_bpf, cmd, &attr, sizeof(attr));
}

// Fetch the fd of a pinned BPF object by its /sys/fs/bpf path
// (AOSP BpfUtils.h, android-11).
inline int bpfFdGet(const char* pathname, uint32_t flag) {
    return bpf(BPF_OBJ_GET, {
                                    .pathname = yuzora_bpf_ptr_to_u64(pathname),
                                    .file_flags = flag,
                            });
}

// Fetch the fd of a pinned BPF program, read-only
// (AOSP BpfUtils.h, android-11). Returns the fd, or -1 on error.
inline int retrieveProgram(const char* pathname) {
    return bpfFdGet(pathname, BPF_F_RDONLY);
}

}  // namespace bpf
}  // namespace android
