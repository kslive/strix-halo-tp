//! Offline checks for single-client decode runs on one or two nodes.
use anyhow::{Result, ensure};
use serde::Deserialize;

#[derive(Clone, Debug, Deserialize)]
pub struct Sample {
    pub task: String,
    pub first: f64,
    pub last: f64,
    pub tokens: u64,
    pub rate: f64,
    #[serde(default)]
    pub same: Option<bool>,
}

impl Sample {
    /// Wire timestamps have 10 microsecond resolution. Compare intervals
    /// instead of rounded token rates so this bound does not depend on speed.
    pub fn check(&self, tokens: u64) -> Result<()> {
        ensure!(
            !self.task.is_empty() && self.tokens == tokens && tokens > 1,
            "wrong task or length"
        );
        ensure!(
            self.first.is_finite()
                && self.first >= 0.
                && self.last.is_finite()
                && self.last > self.first
                && self.rate.is_finite()
                && self.rate > 0.,
            "invalid time"
        );
        let delta = (self.tokens - 1) as f64 / self.rate;
        ensure!(
            (delta - self.interval()).abs() < 0.000011 + delta * 0.000006 / self.rate,
            "inconsistent rate for {}",
            self.task
        );
        Ok(())
    }

    pub fn interval(&self) -> f64 {
        self.last - self.first
    }
}

pub fn rate(rows: &[Sample]) -> Result<f64> {
    let count: u64 = rows.iter().map(|r| r.tokens.saturating_sub(1)).sum();
    let seconds: f64 = rows.iter().map(|r| r.interval()).sum();
    ensure!(
        count > 0 && seconds.is_finite() && seconds > 0.,
        "empty speed sample"
    );
    Ok(count as f64 / seconds)
}

pub fn median(mut values: Vec<f64>) -> Result<f64> {
    ensure!(
        !values.is_empty() && values.iter().all(|v| v.is_finite()),
        "invalid median"
    );
    values.sort_by(f64::total_cmp);
    Ok((values[values.len() / 2] + values[(values.len() - 1) / 2]) * 0.5)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn row(t: f64) -> Sample {
        Sample {
            task: "a".into(),
            first: 3.,
            last: t + 3.,
            tokens: 11,
            rate: 10. / t,
            same: Some(true),
        }
    }
    #[test]
    fn pooled_excludes_ttft_and_one_interval() {
        let v = [row(1.), row(4.)];
        assert_eq!(rate(&v).unwrap(), 4.);
        assert_eq!(median(v.iter().map(|x| x.rate).collect()).unwrap(), 6.25);
        assert!(rate(&[]).is_err());
    }
    #[test]
    fn catches_truncation_and_forged_speed() {
        let mut r = row(1.);
        assert!(r.check(11).is_ok());
        assert!(r.check(12).is_err());
        r.rate = 11.;
        assert!(r.check(11).is_err());
        r.rate = f64::NAN;
        assert!(r.check(11).is_err());
    }
}

pub mod weights;
