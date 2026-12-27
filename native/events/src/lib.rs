//! Observe an event stream without rebuilding frames or touching the outbound text.
use serde_json::Value;
#[repr(C)]
struct State {
    used: usize,
    skip: u8,
    boundary: u8,
    done: u8,
    reserved: u8,
    line: [u8; 65536],
}
unsafe extern "C" {
    fn station_scan_size() -> usize;
    fn station_scan(
        st: *mut State,
        data: *const u8,
        n: usize,
        ctx: *mut std::ffi::c_void,
        f: extern "C" fn(*mut std::ffi::c_void, *const u8, usize),
    );
}
#[derive(Default)]
pub struct Observation {
    pub event: bool,
    pub output: bool,
    pub rate: Option<f64>,
}
pub struct Scan {
    state: Box<State>,
    pub seen: Observation,
}
pub fn timing(v: &Value) -> Option<f64> {
    v.get("timings")?
        .get("predicted_per_second")?
        .as_f64()
        .filter(|v| *v > 0.0 && *v < 1e7 && v.is_finite())
}
fn filled(v: &Value) -> bool {
    match v {
        Value::String(s) => !s.is_empty(),
        Value::Array(a) => !a.is_empty(),
        Value::Object(o) => !o.is_empty(),
        _ => false,
    }
}
extern "C" fn visit(ctx: *mut std::ffi::c_void, data: *const u8, n: usize) {
    // The scanner calls this synchronously with a line in its own bounded buffer.
    let obs = unsafe { &mut *ctx.cast::<Observation>() };
    let line = unsafe { std::slice::from_raw_parts(data, n) };
    obs.event = true;
    if obs.output && memchr::memmem::find(line, b"\"timings\"").is_none() {
        return;
    }
    if let Ok(v) = serde_json::from_slice::<Value>(line) {
        if let Some(rate) = timing(&v) {
            obs.rate = Some(rate)
        }
        if !obs.output
            && let Some(a) = v["choices"].as_array()
        {
            obs.output = a.iter().any(|c| {
                [
                    "content",
                    "reasoning",
                    "reasoning_content",
                    "function_call",
                    "tool_calls",
                ]
                .iter()
                .any(|k| filled(&c["delta"][*k]))
            });
        }
    }
}
impl Default for Scan {
    fn default() -> Self {
        assert_eq!(unsafe { station_scan_size() }, std::mem::size_of::<State>());
        let mut raw = Box::<State>::new_uninit();
        // All fields are bytes and usize. Each bit pattern, including zero, is valid.
        let mut state = unsafe {
            raw.as_mut_ptr().write_bytes(0, 1);
            raw.assume_init()
        };
        state.boundary = 1;
        Self {
            state,
            seen: Observation::default(),
        }
    }
}
impl Scan {
    pub fn push(&mut self, chunk: &[u8]) {
        unsafe {
            station_scan(
                &mut *self.state,
                chunk.as_ptr(),
                chunk.len(),
                std::ptr::addr_of_mut!(self.seen).cast(),
                visit,
            )
        }
    }
    pub fn done(&self) -> bool {
        self.state.done != 0
    }
    pub fn safe(&self) -> bool {
        self.state.boundary != 0 && !self.done()
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn every_split() {
        let b=b": hello\r\n\r\ndata:{\"choices\":[{\"delta\":{\"reasoning_content\":\"yes\"}}]}\n\ndata: {\"timings\":{\"predicted_per_second\":12.5}}\n\ndata:\t[DONE] \r\n\r\n";
        for i in 0..=b.len() {
            let mut s = Scan::default();
            s.push(&b[..i]);
            s.push(&b[i..]);
            assert!(s.done() && s.seen.output && s.seen.event && !s.safe());
            assert_eq!(s.seen.rate, Some(12.5))
        }
    }
    #[test]
    fn oversized_and_false_done() {
        let mut s = Scan::default();
        s.push(&vec![b'x'; 65538]);
        s.push(b"data: [DONE]\n\ndata: {\"choices\":[{\"delta\":{\"tool_calls\":[{}]}}],\"text\":\"[DONE]\",\"v\":{\"timings\":{\"predicted_per_second\":10}}}\n");
        assert!(!s.done() && !s.safe() && s.seen.output && s.seen.rate.is_none());
        s.push(b"\r\n");
        assert!(s.safe());
        s.push(b"data: [DONE]\n");
        assert!(s.done());
    }
}
