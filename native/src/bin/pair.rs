//! Dry run by default. Keep the token itself out of argv and the preview.
use anyhow::{Context, Result, bail, ensure};
use serde::Deserialize;
use std::{
    collections::BTreeMap,
    fs,
    os::unix::{fs::MetadataExt, process::CommandExt},
    path::Path,
    process::Command,
};
use strix_station::weights::*;

#[derive(Deserialize)]
struct Profile {
    alias: String,
    engine: String,
    processes: BTreeMap<String, Role>,
}
#[derive(Deserialize)]
struct Role {
    args: Vec<String>,
    env: BTreeMap<String, String>,
}

fn private(p: &Path, dir: bool) -> Result<()> {
    let s = p.symlink_metadata()?;
    // SAFETY: geteuid has no arguments or preconditions.
    ensure!(
        s.uid() == unsafe { libc::geteuid() } && s.mode() & 0o077 == 0,
        "keep private input owner-only"
    );
    ensure!(
        if dir {
            s.is_dir()
        } else {
            s.is_file() && s.nlink() == 1 && s.len() == 64
        },
        "unexpected private input type or length"
    );
    Ok(())
}
fn render(value: &str, map: &BTreeMap<String, String>) -> Result<String> {
    if value.contains('{') || value.contains('}') {
        let id = value
            .strip_prefix('{')
            .and_then(|v| v.strip_suffix('}'))
            .context("bad placeholder")?;
        Ok(map.get(id).context("unknown argument placeholder")?.clone())
    } else {
        Ok(value.into())
    }
}
fn replace(a: &mut [String], flag: &str, value: String) -> Result<()> {
    ensure!(
        a.iter().filter(|s| *s == flag).count() == 1,
        "missing or repeated option"
    );
    let i = a.iter().position(|k| k == flag).unwrap();
    *a.get_mut(i + 1).context("missing option value")? = value;
    Ok(())
}
fn check_marker(bin: &[u8], name: &str) -> Result<()> {
    ensure!(
        bin.windows(name.len()).any(|s| s == name.as_bytes()),
        "missing {name} in executable, check patch and build"
    );
    Ok(())
}
fn path(p: &Path) -> Result<String> {
    Ok(p.to_str().context("expected UTF-8 paths")?.to_owned())
}

fn main() -> Result<()> {
    let mut args = std::env::args().skip(1);
    let Some(name) = args.next().filter(|v| v != "--help") else {
        println!(
            "pair MODEL rank0|rank1 --root DATA --rail DEVICE [--build BUILD] [--rocm DIR] [--policy 0..6] [--read-slice 0|1] [--context 32768|131072|1048576] [--no-draft] [--run]"
        );
        return Ok(());
    };
    let ds = name == "deepseek-v41-flash";
    ensure!(
        ds || name == "qwen4-35b-a3b",
        "this experimental runner is for DeepSeek 1214 and Qwen4 35B"
    );
    let rank = args.next().context("missing rank")?;
    ensure!(
        rank == "rank0" || rank == "rank1",
        "expected rank0 or rank1"
    );
    let mut values = BTreeMap::new();
    while let Some(k) = args.next() {
        let v = match k.as_str() {
            "--run" | "--no-draft" => "1".into(),
            "--root" | "--rail" | "--build" | "--rocm" | "--policy" | "--read-slice"
            | "--context" => args
                .next()
                .filter(|x| !x.starts_with("--"))
                .context("missing flag value")?,
            _ => bail!("unknown option"),
        };
        ensure!(values.insert(k, v).is_none(), "repeated option");
    }
    let opt = |k: &str| values.get(k).map(String::as_str);
    let root = std::path::absolute(opt("--root").context("missing --root")?)?;
    let rail = opt("--rail").context("missing --rail")?;
    ensure!(identifier(rail), "invalid device name");
    let build = match opt("--build") {
        Some(s) => std::path::absolute(s)?,
        None => repo().join("build"),
    };
    let rocm = std::path::absolute(opt("--rocm").unwrap_or("/opt/rocm"))?;
    let file = model_dir(&name)?.join("preset.json");
    let mut profile: Profile = serde_json::from_slice(&fs::read(file)?)?;
    ensure!(
        profile.engine == "gufo-rx4" && profile.alias == name,
        "unexpected preset"
    );
    let binary = build.join(&profile.engine).join("gufo");
    let mut role = profile
        .processes
        .remove(&rank)
        .context("missing preset role")?;
    let m = manifest(&name, None)?;
    let locs = paths(&name, &m, &root, None);
    let mut map = BTreeMap::from([
        ("root".into(), path(&root)?),
        ("token".into(), path(&root.join("conf/tp.token"))?),
        ("rail".into(), rail.to_owned()),
    ]);
    for (k, v) in &locs {
        map.insert(k.clone(), path(v)?);
    }
    if ds {
        ensure!(opt("--policy").is_none(), "use --policy with Qwen4");
        let s = opt("--read-slice").unwrap_or("1");
        ensure!(s == "0" || s == "1", "unknown read mode");
        role.env.insert("STRIX_READ_SLICE".into(), s.into());
        if let Some(ctx) = opt("--context") {
            ensure!(
                matches!(ctx, "32768" | "131072" | "1048576"),
                "unsupported context"
            );
            replace(&mut role.args, "--context", ctx.into())?;
        }
        if opt("--no-draft").is_some() {
            replace(&mut role.args, "--speculative", "off".into())?;
            let i = role
                .args
                .iter()
                .position(|s| s == "--dspark-model")
                .context("draft argument")?;
            ensure!(role.args.get(i + 1).map(String::as_str) == Some("{draft}"));
            role.args.drain(i..=i + 1);
        }
    } else {
        ensure!(
            opt("--read-slice").is_none()
                && opt("--context").is_none()
                && opt("--no-draft").is_none(),
            "DeepSeek options on a Qwen preset"
        );
        let p = opt("--policy").unwrap_or("0");
        ensure!(
            p.len() == 1 && matches!(p.as_bytes()[0], b'0'..=b'6'),
            "invalid RDMA policy"
        );
        role.env.insert("STRIX_RX_POLICY".into(), p.into());
    }
    let argv: Vec<String> = role
        .args
        .iter()
        .map(|s| render(s, &map))
        .collect::<Result<_>>()?;
    for (k, v) in &mut role.env {
        ensure!(
            k.starts_with("GUFO_")
                || k.starts_with("STRIX_")
                || matches!(k.as_str(), "HIP_VISIBLE_DEVICES" | "HF_HUB_OFFLINE"),
            "unknown preset variable"
        );
        *v = render(v, &map)?;
    }
    let lib = rocm.join("lib");
    role.env.insert(
        "LD_LIBRARY_PATH".into(),
        std::env::join_paths([binary.parent().unwrap(), &build, &lib])?
            .into_string()
            .map_err(|_| anyhow::anyhow!("invalid library path"))?,
    );
    if opt("--run").is_none() {
        println!(
            "{}",
            serde_json::to_string_pretty(
                &serde_json::json!({"executable":binary,"argv":argv,"env":role.env})
            )?
        );
        return Ok(());
    }
    private(&root, true)?;
    private(&root.join("conf"), true)?;
    private(&root.join("conf/tp.token"), false)?;
    validate(&root, &m, false)?;
    ensure!(
        locs.values().all(|p| p.is_file()),
        "missing model or derived file"
    );
    ensure!(
        Path::new("/sys/class/infiniband").join(rail).is_dir(),
        "missing RDMA rail"
    );
    ensure!(
        binary.is_file() && binary.metadata()?.mode() & 0o111 != 0,
        "missing engine"
    );
    {
        let bytes = fs::read(&binary)?;
        check_marker(
            &bytes,
            if ds {
                "STRIX_READ_SLICE"
            } else {
                "STRIX_RX_POLICY"
            },
        )?;
    }
    let mut cmd = Command::new(&binary);
    for (k, _) in std::env::vars_os() {
        if k.as_encoded_bytes().starts_with(b"GUFO_") || k.as_encoded_bytes().starts_with(b"STRIX_")
        {
            cmd.env_remove(k);
        }
    }
    let err = cmd.args(argv).envs(role.env).exec();
    Err(err.into())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn no_unknown_or_partial_substitution() {
        let d = BTreeMap::from([("model".into(), "m x".into())]);
        assert_eq!(render("{model}", &d).unwrap(), "m x");
        for bad in ["{draft}", "--name={model}", "{model}/..", "{rail"] {
            assert!(render(bad, &d).is_err());
        }
        assert!(replace(&mut ["a".into()], "a", "x".into()).is_err());
    }
}
