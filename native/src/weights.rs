//! Pinned public manifests. Model IDs and file names are validated separately.
use anyhow::{Context, Result, bail, ensure};
use serde::Deserialize;
use sha1::Sha1;
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeMap, HashSet},
    fs::{self, File},
    io::Read,
    path::{Path, PathBuf},
};

#[derive(Debug, Deserialize)]
pub struct Item {
    pub repo: String,
    pub revision: String,
    pub path: String,
    pub size: u64,
    pub sha256: Option<String>,
    pub git_blob: Option<String>,
}
#[derive(Debug, Deserialize)]
pub struct Part {
    pub directory: String,
    pub files: Vec<Item>,
}
pub type Manifest = BTreeMap<String, Part>;

pub fn identifier(name: &str) -> bool {
    name.as_bytes()
        .first()
        .is_some_and(|c| c.is_ascii_alphanumeric() || *c == b'_')
        && name
            .bytes()
            .all(|c| c.is_ascii_alphanumeric() || b"_.-".contains(&c))
}
fn relative(s: &str) -> bool {
    s.as_bytes()
        .first()
        .is_some_and(|c| c.is_ascii_alphanumeric() || *c == b'_')
        && s.split('/').all(|c| !matches!(c, "" | "." | ".."))
        && s.bytes()
            .all(|c| c.is_ascii_alphanumeric() || b"_./+-".contains(&c))
}
fn hash(s: &str, n: usize) -> bool {
    s.len() == n
        && s.bytes()
            .all(|x| x.is_ascii_hexdigit() && !x.is_ascii_uppercase())
}
pub fn repo() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .to_path_buf()
}
pub fn model_dir(name: &str) -> Result<PathBuf> {
    ensure!(identifier(name), "invalid model name");
    let dir = repo().join("models").join(name);
    ensure!(dir.join("weights.json").is_file(), "unknown model");
    Ok(dir)
}
pub fn manifest(name: &str, draft: Option<&str>) -> Result<Manifest> {
    let d = model_dir(name)?;
    let mut m: Manifest = serde_json::from_slice(&fs::read(d.join("weights.json"))?)?;
    match (name, draft) {
        (_, None) | ("minimax-m31-flash", Some("dspark")) => {}
        ("minimax-m31-flash" | "qwen35-397b-a17b", Some("target-only")) => {
            m.remove("draft");
        }
        ("minimax-m31-flash", Some("dflash2")) => {
            m.insert(
                "draft".into(),
                serde_json::from_slice(&fs::read(d.join("dflash2.json"))?)?,
            );
        }
        ("qwen35-397b-a17b", Some("q4_k_m")) => {}
        ("qwen35-397b-a17b", Some("q8_0")) => {
            m.insert(
                "draft".into(),
                serde_json::from_slice(&fs::read(d.join("q8.json"))?)?,
            );
        }
        _ => bail!("unsupported draft option for this model"),
    }
    ensure!(m.contains_key("model"), "missing base weights");
    let mut seen = HashSet::new();
    for group in m.values() {
        ensure!(
            relative(&group.directory) && !group.files.is_empty(),
            "bad group"
        );
        for item in &group.files {
            ensure!(
                relative(&item.repo)
                    && item.repo.matches('/').count() == 1
                    && hash(&item.revision, 40),
                "bad model revision"
            );
            ensure!(
                relative(&item.path)
                    && item.size > 0
                    && seen.insert(format!("{}/{}", group.directory, item.path)),
                "invalid or duplicate model file"
            );
            match (&item.sha256, &item.git_blob) {
                (Some(d), None) if hash(d, 64) => (),
                (None, Some(d)) if hash(d, 40) => (),
                _ => bail!("invalid checksum in manifest"),
            }
        }
    }
    Ok(m)
}
pub fn paths(
    name: &str,
    m: &Manifest,
    root: &Path,
    draft: Option<&str>,
) -> BTreeMap<String, PathBuf> {
    let mut out = BTreeMap::new();
    for (role, g) in m {
        let dir = root.join("large").join(&g.directory);
        let path = dir.join(&g.files[0].path);
        let file = path.file_name().unwrap();
        let loc = match (name, role.as_str()) {
            ("muse-glimmer-15-30b", _) => dir,
            ("minimax-m31-flash", "model") => root.join("derived/mx31").join(file),
            ("qwen38-flash-next-q2", "model") => root.join("derived/fast").join(file),
            ("qwen35-397b-a17b", "draft") => root.join(if draft == Some("q8_0") {
                "derived/q397-q8-draft.gguf"
            } else {
                "derived/q397-standalone.gguf"
            }),
            _ => path,
        };
        out.insert(role.to_owned(), loc);
    }
    if name == "qwen4-35b-a3b" {
        out.insert(
            "tool_draft".into(),
            root.join("derived/db4/DBlazeFT-Qwen4-Q4_K_M.gguf"),
        );
    }
    out
}
pub fn check_file(p: &Path, item: &Item, full: bool) -> Result<()> {
    let mut data = File::open(p).with_context(|| format!("missing {}", item.path))?;
    let st = data.metadata()?;
    ensure!(
        st.is_file() && st.len() == item.size,
        "size mismatch for {}",
        item.path
    );
    if !full {
        return Ok(());
    }
    let mut buf = vec![0u8; 4 * 1024 * 1024];
    let actual = if item.sha256.is_some() {
        let mut h = Sha256::new();
        loop {
            let n = data.read(&mut buf)?;
            if n == 0 {
                break;
            }
            h.update(&buf[..n]);
        }
        hex::encode(h.finalize())
    } else {
        let mut h = Sha1::new();
        h.update(format!("blob {}\0", item.size).as_bytes());
        loop {
            let n = data.read(&mut buf)?;
            if n == 0 {
                break;
            }
            h.update(&buf[..n]);
        }
        hex::encode(h.finalize())
    };
    ensure!(
        Some(&actual) == item.sha256.as_ref().or(item.git_blob.as_ref()),
        "digest mismatch for {}",
        item.path
    );
    Ok(())
}
pub fn validate(root: &Path, m: &Manifest, full: bool) -> Result<u64> {
    let mut sum = 0u64;
    for g in m.values() {
        for item in &g.files {
            check_file(
                &root.join("large").join(&g.directory).join(&item.path),
                item,
                full,
            )?;
            sum = sum.checked_add(item.size).context("size overflow")?;
        }
    }
    Ok(sum)
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn malicious_paths() {
        for s in [
            "../bad",
            "/tmp/x",
            "foo//xxx",
            "foo/../x",
            "file name",
            "foo/$name",
            "-n",
            "x\\y",
            "a/./bad",
            "a/",
        ] {
            assert!(!relative(s), "{s}");
        }
        assert!(relative("model/4.0+draft.gguf"));
        assert!(!identifier("src/../../etc"));
    }
    #[test]
    fn every_manifest() {
        let mut count = 0;
        for entry in fs::read_dir(repo().join("models")).unwrap().flatten() {
            if entry.path().join("weights.json").exists() {
                let name = entry.file_name().into_string().unwrap();
                let m = manifest(&name, None).unwrap();
                let p = paths(&name, &m, Path::new("/data"), None);
                assert!(p["model"].starts_with("/data"));
                count += 1;
            }
        }
        assert!(count >= 10);
        for (model, choice) in [
            ("minimax-m31-flash", "dflash2"),
            ("minimax-m31-flash", "target-only"),
            ("minimax-m31-flash", "dspark"),
            ("qwen35-397b-a17b", "q4_k_m"),
            ("qwen35-397b-a17b", "q8_0"),
            ("qwen35-397b-a17b", "target-only"),
        ] {
            let m = manifest(model, Some(choice)).unwrap();
            assert_eq!(m.contains_key("draft"), choice != "target-only");
            if choice == "q8_0" {
                assert_ne!(
                    m["draft"].files[0].path,
                    manifest(model, None).unwrap()["draft"].files[0].path
                );
            }
        }
        let m = manifest("deepseek-v41-flash", None).unwrap();
        assert_eq!(
            m.values()
                .flat_map(|g| g.files.iter())
                .map(|r| r.size)
                .sum::<u64>(),
            340688805085
        );
    }
}
