//! Measure a single local stream per input line. Save timings and digests, never prompt text.
use anyhow::{Context, Result, bail, ensure};
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::io::{BufRead, BufReader, Read, Write};
use std::process::{Command, Stdio};
use std::time::Instant;
#[derive(Default)]
struct Stream {
    first: Option<f64>,
    last: f64,
    visible: Option<f64>,
    end: bool,
    events: u64,
    text: String,
    thought: usize,
    calls: std::collections::BTreeMap<u64, (String, String)>,
    usage: Value,
    timings: Value,
    finish: Option<String>,
}
impl Stream {
    fn line(&mut self, line: &str, at: f64) -> Result<()> {
        let Some(data) = line.strip_prefix("data:") else {
            return Ok(());
        };
        let data = data.trim();
        if data.is_empty() {
            return Ok(());
        }
        ensure!(!self.end, "data after terminal frame");
        if data == "[DONE]" {
            self.end = true;
            return Ok(());
        }
        let v: Value = serde_json::from_str(data).context("invalid SSE JSON")?;
        ensure!(v["error"].is_null(), "inference error");
        if v["usage"].is_object() {
            self.usage = v["usage"].clone();
        }
        if v["timings"].is_object() {
            self.timings = v["timings"].clone();
        }
        let Some(choices) = v["choices"].as_array() else {
            return Ok(());
        };
        ensure!(choices.len() <= 1, "only one choice is supported");
        let Some(c) = choices.first() else {
            return Ok(());
        };
        let d = &c["delta"];
        if let Some(reason) = c["finish_reason"].as_str() {
            ensure!(
                matches!(reason, "stop" | "length" | "tool_calls" | "function_call"),
                "abnormally terminated stream"
            );
            self.finish = Some(reason.into());
        }
        let text = d["content"].as_str().unwrap_or("");
        let thought = d["reasoning_content"]
            .as_str()
            .or_else(|| d["reasoning"].as_str())
            .unwrap_or("");
        let calls = d["tool_calls"]
            .as_array()
            .map(|a| a.as_slice())
            .unwrap_or_default();
        if text.is_empty() && thought.is_empty() && calls.is_empty() {
            return Ok(());
        }
        self.events += 1;
        self.first.get_or_insert(at);
        self.last = at;
        if !text.is_empty() || !calls.is_empty() {
            self.visible.get_or_insert(at);
        }
        self.thought += thought.chars().count();
        self.text.push_str(text);
        for c in calls {
            let t = self
                .calls
                .entry(c["index"].as_u64().unwrap_or(0))
                .or_default();
            t.0.push_str(c["function"]["name"].as_str().unwrap_or(""));
            t.1.push_str(c["function"]["arguments"].as_str().unwrap_or(""));
        }
        Ok(())
    }
    fn summarize(&self, spec: &Value, elapsed: f64) -> Result<Value> {
        ensure!(self.end && self.finish.is_some(), "incomplete stream");
        let first = self.first.context("empty response")?;
        let n = self.usage["completion_tokens"]
            .as_u64()
            .or_else(|| self.timings["predicted_n"].as_u64())
            .context("no token count")?;
        ensure!(n > 0, "invalid completion size");
        let rate = if n > 1 && self.last > first {
            Some((n - 1) as f64 / (self.last - first))
        } else {
            None
        };
        let expected = spec
            .get("expect")
            .map(|v| v.as_str().context("expected text"))
            .transpose()?;
        let contains = spec
            .get("contains")
            .map(|v| v.as_str().context("substring"))
            .transpose()?;
        let want_tool = spec.get("tool");
        let mut valid = expected.is_none_or(|s| self.text.trim() == s)
            && contains.is_none_or(|s| self.text.to_lowercase().contains(&s.to_lowercase()));
        if let Some(tool) = want_tool {
            valid &= self.finish.as_deref() == Some("tool_calls")
                && self.calls.len() == 1
                && self.calls.get(&0).is_some_and(|(name, args)| {
                    tool["name"] == *name
                        && serde_json::from_str::<Value>(args).is_ok_and(|v| v == tool["arguments"])
                });
        }
        if let Some(count) = spec.get("tokens") {
            valid &= count.as_u64() == Some(n)
        }
        let mut digest = Sha256::new();
        digest.update(self.text.as_bytes());
        if !self.calls.is_empty() {
            digest.update([0]);
            digest.update(serde_json::to_vec(&self.calls)?);
        }
        let hash = hex::encode(digest.finalize());
        if let Some(control) = spec.get("sha256") {
            valid &= control == &hash;
        }
        Ok(
            json!({"task":spec["task"],"prompt":self.usage["prompt_tokens"].as_u64(),
      "first":first,"visible":self.visible,"last":self.last,"tokens":n,"rate":rate,"seconds":elapsed,
      "finish":self.finish,"reason_chars":self.thought,"chars":self.text.chars().count(),
      "deltas":self.events,"calls":self.calls.len(),"valid":valid,"sha256":hash}),
        )
    }
}
fn measure_one(spec: &Value, port: u16, model: &str) -> Result<Value> {
    let mut body = spec["body"].clone();
    ensure!(
        body["messages"].is_array() && body.is_object(),
        "messages required"
    );
    ensure!(
        spec["task"].as_str().is_some_and(|s| !s.is_empty()
            && s.len() <= 80
            && s.bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"._-".contains(&b))),
        "short task ID required"
    );
    body["model"] = json!(model);
    body["stream"] = json!(true);
    body["stream_options"] = json!({"include_usage":true});
    if body.get("temperature").is_none() {
        body["temperature"] = json!(0)
    }
    let data = serde_json::to_vec(&body)?;
    ensure!(data.len() < 32 << 20, "request too large");
    let start = Instant::now();
    let mut child = Command::new("/usr/bin/curl")
        .args([
            "-q",
            "--silent",
            "--show-error",
            "--fail",
            "--no-buffer",
            "--noproxy",
            "*",
            "--max-time",
            "2400",
            "--connect-timeout",
            "4",
            "--proto",
            "=http",
            "--header",
            "Content-Type: application/json",
            "--data-binary",
            "@-",
        ])
        .arg(format!("http://127.0.0.1:{port}/v1/chat/completions"))
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()?;
    let result = (|| -> Result<Value> {
        child.stdin.take().context("stdin")?.write_all(&data)?;
        let mut reader = BufReader::new(child.stdout.take().context("stdout")?).take(128 << 20);
        let mut stream = Stream::default();
        let mut line = String::new();
        loop {
            line.clear();
            let n = reader.by_ref().take(2 << 20).read_line(&mut line)?;
            if n == 0 {
                break;
            }
            ensure!(n < 2 << 20, "SSE line too long");
            stream.line(&line, start.elapsed().as_secs_f64())?;
        }
        ensure!(reader.limit() > 0, "response too large");
        stream.summarize(spec, start.elapsed().as_secs_f64())
    })();
    if result.is_err() {
        let _ = child.kill();
    }
    let status = child.wait()?;
    let measured = result?;
    ensure!(status.success(), "HTTP client failed");
    Ok(measured)
}
pub fn run(args: &[String]) -> Result<()> {
    if args.len() != 2 {
        bail!("usage: PORT MODEL < requests.jsonl")
    }
    let port = args[0].parse::<u16>()?;
    ensure!(
        port > 0 && args[1].len() <= 160 && !args[1].is_empty(),
        "invalid settings"
    );
    let mut src = std::io::stdin().lock();
    let mut line = String::new();
    let mut count = 0usize;
    let mut ok = true;
    loop {
        line.clear();
        let n = src.by_ref().take(36 << 20).read_line(&mut line)?;
        if n == 0 {
            break;
        }
        ensure!(n < 36 << 20, "input line too long");
        if line.trim().is_empty() {
            continue;
        }
        let spec: Value = serde_json::from_str(&line)?;
        let row =
            measure_one(&spec, port, &args[1]).with_context(|| format!("request {}", count + 1))?;
        ok &= row["valid"] == true;
        writeln!(std::io::stdout().lock(), "{row}")?;
        count += 1;
    }
    ensure!(count > 0 && ok, "empty run or failed check");
    Ok(())
}
fn main() -> Result<()> {
    run(&std::env::args().skip(1).collect::<Vec<_>>())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn reasoning_and_text() {
        let mut s = Stream::default();
        for (i, line) in [
            ": hello",
            "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"why\"}}]}",
            "data: {\"choices\":[{\"delta\":{\"content\":\"ok\"}}]}",
            "data: {\"choices\":[{\"delta\":{},\"finish_reason\":\"stop\"}]}",
            "data: {\"choices\":[],\"usage\":{\"completion_tokens\":3}}",
            "data: [DONE]\r\n",
        ]
        .into_iter()
        .enumerate()
        {
            s.line(line, i as f64).unwrap();
        }
        let row = s
            .summarize(&json!({"task":"a","expect":"ok","tokens":3}), 5.)
            .unwrap();
        assert!(
            row["valid"] == true
                && row["first"] == 1.0
                && row["visible"] == 2.0
                && row["rate"] == 2.0
                && row["reason_chars"] == 3
        );
        assert!(s.line("data: [DONE]", 6.).is_err());
    }
    #[test]
    fn reject_empty_or_partial() {
        let mut s = Stream::default();
        s.line("data: [DONE]", 0.).unwrap();
        assert!(s.summarize(&json!({}), 1.).is_err());
        assert!(Stream::default().line("data: {\"error\":{}}", 1.).is_err());
    }
    #[test]
    fn tool_args() {
        let mut s = Stream::default();
        for (i, part) in ["{\"n\":", "3}"].iter().enumerate() {
            let v = json!({"choices":[{"delta":{"tool_calls":[{"index":0,"function":{"name":if i==0{"pick"}else{""},"arguments":part}}]}}]});
            s.line(&format!("data: {v}"), i as f64).unwrap();
        }
        s.line("data: {\"choices\":[{\"delta\":{},\"finish_reason\":\"tool_calls\"}],\"usage\":{\"completion_tokens\":4}}",3.).unwrap();
        s.line("data: [DONE]", 4.).unwrap();
        assert!(
            s.summarize(&json!({"tool":{"name":"pick","arguments":{"n":3}}}), 5.)
                .unwrap()["valid"]
                == true
        );
    }
}
