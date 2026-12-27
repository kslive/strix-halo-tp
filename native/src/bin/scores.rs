use anyhow::{Context, Result, ensure};
use serde_json::Value;
use std::io::{self, Write};
use std::path::Path;
macro_rules! line { ($($arg:tt)*)=>{writeln!(io::stdout().lock(),$($arg)*)?} }
use strix_station::{Sample, median, rate};

fn load(file: &str) -> Result<Value> {
    let repo = Path::new(env!("CARGO_MANIFEST_DIR")).parent().unwrap();
    Ok(serde_json::from_slice(
        &std::fs::read(repo.join(file)).with_context(|| file.to_owned())?,
    )?)
}

fn check(name: &str, v: &Value, n: u64, tasks: &[String]) -> Result<Vec<Sample>> {
    let rows: Vec<Sample> = serde_json::from_value(v["speed"].clone())?;
    ensure!(tasks.len() == rows.len(), "{name} sample count");
    for (p, s) in rows.iter().zip(tasks) {
        p.check(n)?;
        ensure!(p.task == *s, "{name} order");
    }
    let times = median(rows.iter().map(|x| x.first * 1000.).collect())?;
    let med = median(rows.iter().map(|x| x.rate).collect())?;
    let same = rows.iter().filter(|x| x.same == Some(true)).count();
    if rows.iter().all(|x| x.same.is_none()) {
        line!(
            "{name:21} {med:7.2} {:7.2} {times:7.1}       —",
            rate(&rows)?
        );
        return Ok(rows);
    }
    line!(
        "{name:21} {med:7.2} {:7.2} {times:7.1} {same:3}/{}",
        rate(&rows)?,
        rows.len()
    );
    Ok(rows)
}

fn main() -> Result<()> {
    line!("profile                median  pooled  first ms   same");
    let pilot = load("models/deepseek-v41-flash/pilot.json")?;
    let gold = vec!["py_cache".to_string(), "ru_weather".to_string()];
    let runs = pilot["runs"].as_array().context("missing pilot")?;
    ensure!(runs.len() >= 2 && runs[0]["spec"] == "off" && runs[1]["spec"] == "dspark");
    for (i, p) in runs.iter().enumerate() {
        let label = p["label"].as_str().context("missing label")?;
        let rows = check(label, p, 128, &gold)?;
        ensure!(
            p["context"] == 32768
                && p["match"] == serde_json::json!([7, 7, 7])
                && rows.iter().all(|s| s.same == Some(true))
        );
        ensure!((rate(&rows)? - p["pooled"].as_f64().context("pooled")?).abs() < 0.001);
        line!(
            "  run {}  code {:.2}    prose {:.2}",
            i + 1,
            rows[0].rate,
            rows[1].rate
        );
    }
    let file = load("experiments/rdma-ready/runs.json")?;
    let tests = file.as_array().context("missing RDMA runs")?;
    let mut tasks: Vec<String> =
        "py_cache en_sky ts_queue en_shop ru_rail go_pool en_city rust_csv en_clock ru_weather"
            .split_whitespace()
            .map(str::to_string)
            .collect();
    tasks.extend(tasks.clone().into_iter().rev());
    for (source, ctx, label) in [
        (
            "models/deepseek-v41-flash/speed.json",
            131072,
            "DeepSeek 131k",
        ),
        (
            "models/deepseek-v41-flash/speed-1m.json",
            1048576,
            "DeepSeek 1M",
        ),
    ] {
        let full = load(source)?;
        ensure!(full["context"] == ctx && full["spec"] == "dspark" && full["thinking"] == false);
        let response = check(label, &full, 320, &tasks)?;
        if ctx == 1048576 {
            ensure!(
                response.iter().all(|r| r.same == Some(true)),
                "1M output changed"
            );
        }
        for (label, group) in [
            ("code", "py ts rust go"),
            ("prose", "en ru"),
            ("English", "en"),
            ("Russian", "ru"),
        ] {
            let part: Vec<Sample> = response
                .iter()
                .filter(|r| {
                    group
                        .split_whitespace()
                        .any(|k| r.task.split_once('_').unwrap().0 == k)
                })
                .cloned()
                .collect();
            let hits = part.iter().filter(|s| s.rate >= 50.0).count();
            line!(
                "  {label:9} {:7.3} tok/s   {hits:2}/{} at 50+",
                rate(&part)?,
                part.len()
            );
        }
    }
    let mut seen = std::collections::BTreeSet::new();
    for run in tests {
        let mode = run["mode"].as_u64().context("policy")?;
        let round = run["round"].as_u64().context("round")?;
        ensure!(
            mode <= 6 && round > 0 && seen.insert((mode, round)),
            "unknown or duplicate run"
        );
        let rows = check(&format!("Qwen4 policy {mode} / {round}"), run, 320, &tasks)?;
        ensure!(
            rows.iter().all(|s| s.same == Some(true)),
            "different response"
        );
        let s = run["sensors"]
            .as_array()
            .context("missing station counters")?;
        ensure!(
            s.len() == 2
                && s.iter()
                    .all(|r| r["power_samples"].as_u64().unwrap_or(0) > 0)
        );
    }
    ensure!(
        (0..7).all(|m| seen.contains(&(m, 1)))
            && (0..=2).all(|m| seen.contains(&(m, 2)))
            && seen.contains(&(0, 3))
            && seen.len() == 11,
        "missing policy or control"
    );
    Ok(())
}
