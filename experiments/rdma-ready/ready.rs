//! Single native object. It neither owns the flag nor calls into the ROCm runtime.
#![no_std]
use core::sync::atomic::{AtomicU64, Ordering};

/// # Safety
/// Caller provides a live, writable and AtomicU64-aligned flag. All concurrent
/// updates are atomic 64-bit stores. No pointer survives the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn strix_rs_probe(
    word: *mut u64, value: u64, count: u32
) -> u32 {
    let flag = unsafe { AtomicU64::from_ptr(word) };
    for _ in 0..count {
        core::hint::spin_loop();
        if flag.load(Ordering::Acquire) >= value { return 1; }
    }
    0
}
