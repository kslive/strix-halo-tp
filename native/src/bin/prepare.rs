//! Fetch pinned public sources or check an existing local Git mirror.
use anyhow::{Context, Result, bail, ensure};
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::{
    collections::BTreeMap,
    fs,
    path::{Path, PathBuf},
    process::Command,
};
use strix_station::weights::{identifier, repo};

#[derive(Deserialize)]
struct Pin {
    commit: String,
    upstream: String,
    patch: String,
    sha256: String,
    base: Option<String>,
}
type Lock = BTreeMap<String, Pin>;
fn lock() -> Result<Lock> {
    Ok(serde_json::from_slice(&fs::read(
        repo().join("engines/lock.json"),
    )?)?)
}

fn layers(db: &Lock, name: &str) -> Result<Vec<PathBuf>> {
    let pin = db.get(name).context("unknown engine")?;
    ensure!(
        identifier(name)
            && pin.commit.len() == 40
            && pin.commit.bytes().all(|c| c.is_ascii_hexdigit()),
        "invalid engine or revision"
    );
    let slug = pin
        .upstream
        .strip_prefix("https://github.com/")
        .context("expected HTTPS upstream")?;
    ensure!(
        slug.split('/').count() == 2 && slug.split('/').all(identifier),
        "unexpected source"
    );
    let mut list = Vec::new();
    if let Some(base) = &pin.base {
        list.push(db.get(base).context("missing base engine")?);
    }
    list.push(pin);
    list.into_iter()
        .map(|p| {
            ensure!(
                p.commit == pin.commit && p.upstream == pin.upstream,
                "overlay for a different source"
            );
            let file = repo().join(&p.patch).canonicalize()?;
            ensure!(
                file.starts_with(repo().join("engines")) && file.is_file(),
                "unexpected patch location"
            );
            ensure!(
                hex::encode(Sha256::digest(fs::read(&file)?)) == p.sha256,
                "patch digest mismatch for {name}"
            );
            Ok(file)
        })
        .collect()
}
fn git(dir: &Path, args: &[&str]) -> Result<String> {
    let out = Command::new("git")
        .current_dir(dir)
        .env("GIT_LFS_SKIP_SMUDGE", "1")
        .env("GIT_TERMINAL_PROMPT", "0")
        .env_remove("GIT_DIR")
        .env_remove("GIT_WORK_TREE")
        .env_remove("GIT_INDEX_FILE")
        .args([
            "-c",
            "core.hooksPath=/dev/null",
            "-c",
            "protocol.ext.allow=never",
        ])
        .args(args)
        .output()?;
    ensure!(
        out.status.success(),
        "git {} failed: {}",
        args[0],
        String::from_utf8_lossy(&out.stderr).trim()
    );
    Ok(String::from_utf8(out.stdout)?)
}
fn prepare(db: &Lock, name: &str, parent: &Path, mirror: Option<&Path>) -> Result<()> {
    let inputs = layers(db, name)?;
    let pin = &db[name];
    let out = parent.join(name);
    ensure!(
        matches!(out.symlink_metadata(),Err(ref e) if e.kind()==std::io::ErrorKind::NotFound),
        "choose a new output directory"
    );
    fs::create_dir_all(parent)?;
    let tmp = tempfile::Builder::new()
        .prefix(".source-")
        .tempdir_in(parent)?;
    let root = tmp.path();
    git(root, &["init", "--quiet"])?;
    git(root, &["remote", "add", "origin", &pin.upstream])?;
    let src = if let Some(m) = mirror {
        let d = m.join(name).canonicalize()?;
        ensure!(
            d.is_dir() && d.starts_with(m.canonicalize()?),
            "invalid mirror"
        );
        d.to_str().context("non UTF-8 mirror")?.to_owned()
    } else {
        "origin".to_owned()
    };
    git(
        root,
        &[
            "fetch",
            "--quiet",
            "--depth=1",
            "--no-tags",
            &src,
            &pin.commit,
        ],
    )?;
    git(root, &["checkout", "--quiet", "--detach", "FETCH_HEAD"])?;
    ensure!(
        git(root, &["rev-parse", "HEAD"])?.trim() == pin.commit,
        "wrong commit"
    );
    for patch in inputs {
        let p = patch.to_str().context("non UTF-8 patch path")?;
        git(root, &["apply", "--check", "--whitespace=nowarn", p])?;
        git(root, &["apply", "--whitespace=nowarn", p])?;
        git(
            root,
            &["apply", "--check", "--reverse", "--whitespace=nowarn", p],
        )?;
    }
    ensure!(
        !out.try_exists()?,
        "destination appeared during preparation"
    );
    fs::rename(root, out)?;
    let _ = tmp.keep();
    println!("{name}  {}  patched", pin.commit);
    Ok(())
}
fn main() -> Result<()> {
    let mut args = std::env::args().skip(1);
    let mut names = vec![];
    let mut dest = repo().join("work");
    let mut mirror = None;
    let db = lock()?;
    while let Some(k) = args.next() {
        match k.as_str() {
            "--out" => dest = std::path::absolute(args.next().context("missing --out path")?)?,
            "--mirror" => {
                mirror = Some(std::path::absolute(
                    args.next().context("missing mirror path")?,
                )?)
            }
            "--help" => {
                println!("prepare [--out DIR] [--mirror DIR] ENGINE ...");
                return Ok(());
            }
            _ if db.contains_key(&k) && !names.contains(&k) => names.push(k),
            _ => bail!("unknown or repeated engine"),
        }
    }
    ensure!(!names.is_empty(), "specify engine names");
    for name in names {
        prepare(&db, &name, &dest, mirror.as_deref())?;
    }
    Ok(())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn all_pins_and_bad_overlays() {
        let mut db = lock().unwrap();
        for k in db.keys() {
            assert!(!layers(&db, k).unwrap().is_empty());
        }
        assert_eq!(layers(&db, "gufo-rx4").unwrap().len(), 2);
        db.get_mut("gufo").unwrap().sha256 = "0".repeat(64);
        assert!(layers(&db, "gufo-rx4").is_err());
    }
}
