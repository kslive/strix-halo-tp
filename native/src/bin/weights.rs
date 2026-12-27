use anyhow::{Context, Result, bail, ensure};
use std::io::{self, Write};
use std::path::PathBuf;
use strix_station::weights::*;

fn quote(s: &str) -> String {
    if !s.is_empty()
        && s.bytes()
            .all(|c| c.is_ascii_alphanumeric() || b"@%_=+:,./-".contains(&c))
    {
        s.into()
    } else {
        format!("'{}'", s.replace('\'', "'\"'\"'"))
    }
}

fn main() -> Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    if args.is_empty() || args[0] == "--help" {
        println!("weights plan|paths|verify MODEL ROOT [--minimax-draft NAME | --q397-draft NAME]");
        if args.is_empty() {
            bail!("missing arguments")
        }
        return Ok(());
    }
    ensure!(matches!(args.len(), 3 | 5), "expected 3 or 5 arguments");
    let (action, name) = (args[0].as_str(), args[1].as_str());
    ensure!(
        matches!(action, "plan" | "paths" | "verify"),
        "unknown action"
    );
    let draft = match args.get(3).map(|a| a.as_str()) {
        None => None,
        Some("--minimax-draft") if name == "minimax-m31-flash" => Some(args[4].as_str()),
        Some("--q397-draft") if name == "qwen35-397b-a17b" => Some(args[4].as_str()),
        _ => bail!("invalid draft flag or model"),
    };
    let root = std::path::absolute(PathBuf::from(&args[2]))?;
    let m = manifest(name, draft)?;
    let mut out = io::stdout().lock();
    if action == "paths" {
        for (role, p) in paths(name, &m, &root, draft) {
            writeln!(out, "{role} = {}", p.display())?;
        }
        return Ok(());
    }
    let count: usize = m.values().map(|g| g.files.len()).sum();
    let size = m
        .values()
        .flat_map(|g| g.files.iter())
        .try_fold(0_u64, |sum, f| sum.checked_add(f.size))
        .context("size overflow")?;
    writeln!(
        out,
        "# {count} source files, {size} bytes before conversion"
    )?;
    let mut errors = 0;
    for group in m.values() {
        let folder = root.join("large").join(&group.directory);
        for f in &group.files {
            if action == "plan" {
                writeln!(
                    out,
                    "hf download {} {} --revision {} --local-dir {}",
                    quote(&f.repo),
                    quote(&f.path),
                    quote(&f.revision),
                    quote(folder.to_str().context("UTF-8 path required")?)
                )?;
            } else {
                let path = folder.join(&f.path);
                let label = path.strip_prefix(&root)?.display();
                match check_file(&path, f, true) {
                    Ok(()) => writeln!(out, "OK {label}")?,
                    Err(e) => {
                        eprintln!("FAIL {label} {e}");
                        errors += 1
                    }
                }
            }
        }
    }
    ensure!(errors == 0, "{errors} failed file checks");
    Ok(())
}
#[cfg(test)]
mod tests {
    #[test]
    fn safe_names() {
        assert_eq!(super::quote("a b"), "'a b'");
        assert_eq!(super::quote("a'b"), "'a'\"'\"'b'");
    }
}
