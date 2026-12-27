//! Streaming marker detector and replay worker. Stable Rust, no crates.
use std::hint::black_box;
use std::io::{self, Read, Write};

#[derive(Default)]
struct Scan {
    buf: Vec<u8>,
    events: u32,
    done: bool,
}

fn sentinel(line: &[u8]) -> bool {
    let Some(mut s) = line.strip_prefix(b"data:") else { return false };
    if let Some(t) = s.strip_suffix(b"\r") { s = t; }
    while matches!(s.first(), Some(b' ' | b'\t')) { s = &s[1..]; }
    while matches!(s.last(), Some(b' ' | b'\t')) { s = &s[..s.len()-1]; }
    s == b"[DONE]"
}

impl Scan {
    fn feed(&mut self, data: &[u8]) -> u8 {
        let kept = self.buf.len();
        self.buf.extend_from_slice(data);
        let all = self.buf.as_slice();
        let mut left = 0;
        for (i, &b) in all.iter().enumerate() {
            if b != b'\n' { continue; }
            self.done |= !self.done && sentinel(&all[left..i]);
            if i >= kept && (all[..i].ends_with(b"\n") || all[..i].ends_with(b"\n\r")) {
                self.events += 1;
            }
            left = i + 1;
        }
        let safe = all.ends_with(b"\n\n") || all.ends_with(b"\n\r\n");
        let from = all.len().saturating_sub(64);
        self.buf.copy_within(from.., 0);
        self.buf.truncate(64);
        ((self.events & 63) as u8) << 2 | (self.done as u8) << 1 | safe as u8
    }
}

fn send(w: &mut impl Write, b: &[u8]) -> io::Result<()> {
    w.write_all(b)?;
    w.flush()
}

fn run() -> io::Result<()> {
    let mut src = io::stdin().lock();
    let mut dst = io::stdout().lock();
    let mut head = [0; 4];
    src.read_exact(&mut head)?;
    let reps = u32::from_le_bytes(head);
    if reps > 10000 { return Err(io::ErrorKind::InvalidData.into()); }
    let mut packets = Vec::new();
    let mut total = 0;
    let mut state = Scan::default();
    loop {
        if src.read(&mut head[..1])? == 0 && reps == 0 { return Ok(()); }
        src.read_exact(&mut head[1..])?;
        let size = u32::from_le_bytes(head) as usize;
        if size > 65536 { return Err(io::ErrorKind::InvalidData.into()); }
        if size == 0 {
            if reps != 0 { break; }
            state = Scan::default();
            send(&mut dst, &[0])?;
            continue;
        }
        let mut data = vec![0; size];
        src.read_exact(&mut data)?;
        if reps == 0 {
            send(&mut dst, &[state.feed(&data)])?;
        } else {
            total += size;
            if total > 16777216 || packets.len() >= 65536 {
                return Err(io::ErrorKind::InvalidData.into());
            }
            packets.push(data);
        }
    }
    send(&mut dst, b"R")?;
    let mut cmd = [0];
    while src.read_exact(&mut cmd).is_ok() && cmd[0] == b'G' {
        let mut value: u32 = 0;
        for _ in 0..reps {
            let mut state = Scan::default();
            for data in black_box(&packets) {
                value = value.wrapping_add(state.feed(data) as u32);
            }
        }
        send(&mut dst, &value.to_le_bytes())?;
    }
    Ok(())
}

fn main() {
    if run().is_err() { std::process::exit(2); }
}
