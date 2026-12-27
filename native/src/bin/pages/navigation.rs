//! GitHub relative destinations used by the public guides.
//! This checker intentionally only visits documentation, never local builds or dependency trees.
use anyhow::{Context, Result, bail, ensure};
use std::{
    collections::BTreeSet,
    fs,
    path::{Path, PathBuf},
};

fn files_in(dir: &Path, files: &mut BTreeSet<PathBuf>) -> Result<()> {
    for entry in fs::read_dir(dir)? {
        let e = entry?;
        let path = e.path();
        let kind = e.file_type()?;
        if kind.is_file() && path.extension().is_some_and(|s| s == "md") {
            files.insert(path);
        } else if kind.is_dir()
            && !matches!(
                e.file_name().to_str(),
                Some("target" | "node_modules" | ".git" | "work" | "build" | "out")
            )
        {
            files_in(&path, files)?;
        }
    }
    Ok(())
}
fn targets(line: &str) -> Vec<&str> {
    let mut out = Vec::new();
    for (open, close) in [
        ("](", ')'),
        ("href=\"", '"'),
        ("src=\"", '"'),
        ("srcset=\"", '"'),
    ] {
        for part in line.split(open).skip(1) {
            if let Some((name, _)) = part.split_once(close)
                && !name.is_empty()
                && !name.contains(char::is_whitespace)
            {
                out.push(name);
            }
        }
    }
    out
}
fn anchor(value: &str) -> String {
    value
        .to_lowercase()
        .chars()
        .filter(|ch| ch.is_alphanumeric() || matches!(ch, '-' | '_' | ' '))
        .map(|ch| if ch == ' ' { '-' } else { ch })
        .collect()
}
pub fn verify(base: &Path) -> Result<()> {
    let root = base.canonicalize()?;
    let mut docs = BTreeSet::new();
    for e in fs::read_dir(&root)? {
        let e = e?;
        let p = e.path();
        if e.file_type()?.is_file() && p.extension().is_some_and(|v| v == "md") {
            docs.insert(p);
        } else if e.file_type()?.is_dir()
            && matches!(
                e.file_name().to_str(),
                Some("bench" | "docs" | "engines" | "experiments" | "models" | "native" | "tools")
            )
        {
            files_in(&p, &mut docs)?
        }
    }
    let mut links = 0;
    let mut anchors = 0;
    for source in &docs {
        let dir = source.parent().context("missing parent")?;
        let mut fence = false;
        for line in fs::read_to_string(source)?.lines() {
            if line.trim_start().starts_with("~~~") || line.trim_start().starts_with("```") {
                fence = !fence;
                continue;
            }
            if fence {
                continue;
            }
            for dest in targets(line) {
                if dest.starts_with("https://") || dest.starts_with("http://") {
                    continue;
                }
                let (to, frag) = dest.split_once('#').unwrap_or((dest, ""));
                let label = source.strip_prefix(&root)?.display();
                let mut file = if to.is_empty() {
                    source.clone()
                } else {
                    ensure!(!Path::new(to).is_absolute(), "absolute path in {label}");
                    dir.join(to)
                        .canonicalize()
                        .with_context(|| format!("broken link in {label} to {to}"))?
                };
                ensure!(file.starts_with(&root), "outside checkout in {label}");
                links += 1;
                if frag.is_empty() {
                    continue;
                }
                if file.is_dir() {
                    file = file.join("README.md");
                }
                ensure!(file.canonicalize()?.starts_with(&root));
                let text = fs::read_to_string(&file)?;
                if let Some(n) = frag.strip_prefix('L').and_then(|v| v.parse::<usize>().ok()) {
                    ensure!(
                        n > 0 && n <= text.lines().count(),
                        "bad source line in {label} to {dest}"
                    );
                } else if !text
                    .lines()
                    .filter(|s| s.starts_with('#'))
                    .any(|s| anchor(s.trim_start_matches('#').trim()) == frag)
                {
                    bail!("unknown section in {label} to {dest}");
                }
                anchors += 1;
            }
        }
    }
    ensure!(
        docs.len() >= 25 && links >= 100 && anchors > 0,
        "documentation set is incomplete"
    );
    println!(
        "{} guides · {links} local links · {anchors} anchors",
        docs.len()
    );
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn sources() {
        assert_eq!(
            targets("<source media=\"(max-width: 600px)\" srcset=\"assets/m.svg\">"),
            vec!["assets/m.svg"]
        );
    }
    #[test]
    fn nested() {
        assert_eq!(
            targets("[![a](chart.svg)](RESULTS.md#details)"),
            vec!["chart.svg", "RESULTS.md#details"]
        );
    }
}
