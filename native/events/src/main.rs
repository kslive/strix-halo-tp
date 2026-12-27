//! A transparent byte-for-byte copy on stdout, observations only on stderr.
use std::io::{self, Read, Write};
use strix_events::Scan;
fn main() -> io::Result<()> {
    let (mut input, mut output) = (io::stdin().lock(), io::stdout().lock());
    let mut scan = Scan::default();
    let mut buf = [0; 16384];
    loop {
        let n = input.read(&mut buf)?;
        if n == 0 {
            break;
        }
        scan.push(&buf[..n]);
        output.write_all(&buf[..n])?;
        output.flush()?;
    }
    writeln!(
        io::stderr().lock(),
        "event={} output={} done={} rate={:?}",
        scan.seen.event,
        scan.seen.output,
        scan.done(),
        scan.seen.rate
    )
}
