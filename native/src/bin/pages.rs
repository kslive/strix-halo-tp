//! Render both language editions and their public charts from the recorded streams.
//! Default mode checks the files byte for byte. --write only changes generated regions.
#[path = "pages/navigation.rs"]
mod navigation;
use anyhow::{Context, Result, bail, ensure};
use serde_json::Value;
use std::{collections::BTreeSet, fmt::Write as _, fs, path::Path};
use strix_station::{Sample, median, rate};

const DS: &str = "deepseek-v41-flash";
const MODELS: [(&str, &str, &str, &str); 8] = [
    (
        "qwen4-35b-a3b",
        "Qwen4 35B A3B",
        "Gufo RX4 · DFlash2",
        "engines/gufo/rx4.patch",
    ),
    (
        "qwen4-35b-a3b-uncensored",
        "Qwen4 35B Uncensored",
        "Gufo · HIP",
        "engines/gufo/engine.patch",
    ),
    (
        "qwen38-flash-next-q2",
        "Qwen3.8 Flash Next Q2",
        "Gufo RX4 · GSQ-RCO",
        "engines/gufo/rx4.patch",
    ),
    (
        "qwen38-flash-next-q4",
        "Qwen3.8 Flash Next Q4",
        "Gufo RX4 · Q4",
        "engines/gufo/rx4.patch",
    ),
    (
        "muse-glimmer-15-30b",
        "Muse Glimmer 1.5 30B",
        "Muse · INT4",
        "engines/muse/engine.patch",
    ),
    (
        DS,
        "DeepSeek V4.1 Flash",
        "Gufo · DSpark",
        "experiments/deepseek-load/",
    ),
    (
        "glm53-flash",
        "GLM-5.3 Flash",
        "Laguna · HIP",
        "engines/laguna/engine.patch",
    ),
    (
        "qwen38-27b",
        "Qwen3.8 27B",
        "Gufo · HIP",
        "engines/gufo/engine.patch",
    ),
];
const ARCHIVED: [&str; 2] = ["qwen35-397b-a17b", "minimax-m31-flash"];
const ROOT: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/..");

fn read(path: &str) -> Result<String> {
    fs::read_to_string(Path::new(ROOT).join(path)).with_context(|| path.to_owned())
}
fn json(path: &str) -> Result<Value> {
    Ok(serde_json::from_str(&read(path)?)?)
}
fn rows(v: &Value) -> Result<&Vec<Value>> {
    v.as_array().context("missing list")
}
fn num(v: &Value) -> Result<f64> {
    v.as_f64().context("missing number")
}
fn fixed() -> Result<Vec<String>> {
    let doc = json("bench/prompts.json")?;
    let ids = doc["fixed"]
        .as_object()
        .context("prompts")?
        .keys()
        .cloned()
        .collect::<Vec<_>>();
    ensure!(ids.len() == 10);
    Ok(ids)
}
#[derive(Debug)]
struct Run {
    median: f64,
    first: f64,
    pooled: f64,
    samples: Vec<Sample>,
}
fn summary(raw: &[Value], reverse_only: bool) -> Result<Run> {
    let ids = fixed()?;
    let order = ids
        .iter()
        .filter(|_| !reverse_only)
        .chain(ids.iter().rev())
        .collect::<Vec<_>>();
    let mut list = Vec::new();
    for v in raw
        .iter()
        .filter(|r| r.get("limit").is_none_or(|n| n == 320))
    {
        let s: Sample = serde_json::from_value(v.clone())?;
        ensure!(
            s.tokens == 320
                && s.last > s.first
                && s.first > 0.0
                && (319.0 / s.interval() - s.rate).abs() < 0.02,
            "invalid speed record"
        );
        if let Some(vis) = v.get("visible") {
            let shown = num(vis)?;
            ensure!(s.first <= shown && shown <= s.last);
        } else {
            ensure!(
                v["same"] == true && v["finish"] == "length",
                "missing visible token time outside matched streams"
            );
        }
        ensure!(s.last <= num(&v["seconds"])?);
        ensure!(v["reason_chars"] == 0 && num(&v["chars"])? > 0.0);
        list.push(s);
    }
    ensure!(list.iter().map(|s| &s.task).eq(order), "wrong task order");
    Ok(Run {
        median: median(list.iter().map(|s| s.rate).collect())?,
        first: median(list.iter().map(|s| s.first * 1000.).collect())?,
        pooled: rate(&list)?,
        samples: list,
    })
}
#[derive(Debug)]
struct Entry {
    id: &'static str,
    name: &'static str,
    engine: &'static str,
    link: &'static str,
    context: u64,
    single: Option<f64>,
    pair: Run,
}
impl Entry {
    fn gain(&self) -> Option<f64> {
        self.single.map(|n| 100. * (self.pair.median / n - 1.))
    }
    fn window(&self) -> &str {
        if self.context == 1_048_576 {
            "1M"
        } else {
            "256K"
        }
    }
}
fn load() -> Result<Vec<Entry>> {
    let dirs = fs::read_dir(Path::new(ROOT).join("models"))?
        .map(|e| Ok(e?.file_name().to_string_lossy().to_string()))
        .collect::<Result<BTreeSet<String>>>()?;
    let known = MODELS
        .iter()
        .map(|m| m.0.to_owned())
        .chain(ARCHIVED.map(str::to_owned))
        .collect::<BTreeSet<_>>();
    ensure!(
        dirs == known,
        "model folders and current/archive lists differ"
    );
    let mut list = Vec::new();
    for (id, name, engine, link) in MODELS {
        let (context, single, pair) = if id == DS {
            let d = json(&format!("models/{id}/speed-1m.json"))?;
            ensure!(d["thinking"] == false && d["context"] == 1048576 && d["spec"] == "dspark");
            (1_048_576, None, summary(rows(&d["speed"])?, false)?)
        } else {
            let d = json(&format!("models/{id}/measurements.json"))?;
            let rev = d["engine"] == "muse";
            let single = d["passes"]
                .get("one")
                .map(|v| summary(rows(&v["rows"])?, rev).map(|p| p.median))
                .transpose()?;
            (
                d["context"].as_u64().context("context")?,
                single,
                summary(rows(&d["passes"]["two"]["rows"])?, rev)?,
            )
        };
        ensure!(matches!(context, 262144 | 1048576));
        ensure!(Path::new(ROOT).join(link).exists(), "{link}");
        list.push(Entry {
            id,
            name,
            engine,
            link,
            context,
            single,
            pair,
        });
    }
    list.sort_by(|a, b| b.pair.median.total_cmp(&a.pair.median));
    Ok(list)
}

fn tr<'a>(ru: bool, en: &'a str, local: &'a str) -> &'a str {
    if ru { local } else { en }
}
fn fmt(v: f64, ru: bool) -> String {
    let s = format!("{v:.2}");
    if ru { s.replace('.', ",") } else { s }
}
fn table(list: &[Entry], ru: bool) -> Result<String> {
    let mut out = tr(
        ru,
        "| Model · context | tok/s | Source |",
        "| Модель · окно | ток/с | Код |",
    )
    .to_string();
    out.push_str("\n| :-- | --: | :-- |\n");
    for m in list {
        let label = if m.id == DS {
            "DSpark"
        } else if m.engine.starts_with("Gufo RX4") {
            "RX4"
        } else {
            m.engine.split(' ').next().context("engine")?
        };
        writeln!(
            out,
            "| [{}](models/{}/) · {} | **{}** | [{}]({}) |",
            m.name,
            m.id,
            m.window(),
            fmt(m.pair.median, ru),
            label,
            m.link
        )?;
    }
    Ok(out)
}

struct Svg(String);
const PAPER: &str = "#f4f7ff";
const GREY: &str = "#b4c1d9";
const MINT: &str = "#53e3d3";
const LILAC: &str = "#bca7ff";
const ORANGE: &str = "#ff9b67";
impl Svg {
    fn new(height: u32, title: &str, description: &str) -> Self {
        Self(format!(
            r##"<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="{height}" viewBox="0 0 1120 {height}" role="img" aria-labelledby="title description">
<title id="title">{title}</title><desc id="description">{description}</desc>
<rect width="1120" height="{height}" rx="22" fill="#101426"/>
<g font-family="Inter, Arial, Helvetica, sans-serif">
"##
        ))
    }
    fn rect(&mut self, x: i32, y: i32, width: i32, height: i32, r: i32, fill: &str) {
        writeln!(
            self.0,
            r#"<rect x="{x}" y="{y}" width="{width}" height="{height}" rx="{r}" fill="{fill}"/>"#
        )
        .unwrap()
    }
    fn text(&mut self, x: i32, y: i32, size: i32, color: &str, end: bool, label: &str) {
        let align = if end { "end" } else { "start" };
        let weight = if size >= 23 { 700 } else { 500 };
        let plain = label
            .replace('&', "&amp;")
            .replace('<', "&lt;")
            .replace('>', "&gt;");
        writeln!(self.0,r#"<text x="{x}" y="{y}" text-anchor="{align}" font-size="{size}" font-weight="{weight}" fill="{color}">{plain}</text>"#).unwrap();
    }
    fn narrow(mut self) -> Self {
        self.0 = self
            .0
            .replacen("width=\"1120\"", "width=\"560\"", 2)
            .replace("viewBox=\"0 0 1120 ", "viewBox=\"0 0 560 ");
        self
    }
    fn finish(self) -> String {
        self.0 + "</g>\n</svg>\n"
    }
}
fn overview(list: &[Entry], ru: bool) -> String {
    let mut svg = Svg::new(
        614,
        tr(ru, "Median decode speed", "Медианная скорость генерации"),
        tr(
            ru,
            "Eight active models, one request at a time. DeepSeek uses a one million token window.",
            "Восемь моделей, по одному запросу. Окно DeepSeek составляет миллион токенов.",
        ),
    );
    svg.text(
        32,
        50,
        31,
        PAPER,
        false,
        tr(ru, "Decode speed", "Скорость генерации"),
    );
    svg.text(
        1086,
        49,
        21,
        GREY,
        true,
        tr(
            ru,
            "Median tok/s  ·  320 tokens per answer",
            "Медиана, ток/с  ·  320 токенов в ответе",
        ),
    );
    svg.text(34, 99, 19, GREY, false, tr(ru, "Model", "Модель"));
    svg.text(391, 99, 19, GREY, true, tr(ru, "Single", "Одна"));
    svg.text(500, 99, 19, MINT, true, tr(ru, "Pair", "Пара"));
    svg.text(1085, 99, 19, GREY, true, tr(ru, "Gain", "Прирост"));
    let ceiling = (list[0].pair.median / 25.).ceil() * 25.;
    for t in (0..=ceiling as i32).step_by(25) {
        let x = 536 + (403. * t as f64 / ceiling).round() as i32;
        svg.text(x + 7, 99, 16, GREY, true, &t.to_string());
        svg.rect(x, 113, 1, 438, 0, "#29334e");
    }
    let best = list.iter().filter_map(Entry::gain).fold(0., f64::max);
    for (i, m) in list.iter().enumerate() {
        let y = 113 + i as i32 * 55;
        let c = if m.id == DS { LILAC } else { MINT };
        let speed = fmt(m.pair.median, ru);
        let base = m.single.map(|n| fmt(n, ru)).unwrap_or_else(|| "—".into());
        let gain = m
            .gain()
            .map(|n| format!("+{}%", fmt(n, ru)))
            .unwrap_or_else(|| "—".into());
        if m.id == DS {
            svg.rect(17, y + 2, 1086, 51, 9, "#27213f");
        }
        svg.text(
            32,
            y + 35,
            23,
            if m.id == DS { c } else { PAPER },
            false,
            m.name,
        );
        svg.text(391, y + 35, 22, GREY, true, &base);
        svg.text(500, y + 35, 24, c, true, &speed);
        let scale = |v: f64| (v * 403. / ceiling).round() as i32;
        svg.rect(536, y + 18, scale(m.pair.median), 15, 5, c);
        if let Some(one) = m.single {
            svg.rect(536, y + 37, scale(one), 4, 2, "#8d9cbf");
        }
        let col = match m.gain() {
            None => GREY,
            Some(v) if v == best => ORANGE,
            _ => PAPER,
        };
        svg.text(1085, y + 35, 22, col, true, &gain);
        svg.rect(31, y + 54, 1056, 1, 0, "#28314c");
    }
    svg.text(
        32,
        590,
        19,
        GREY,
        false,
        tr(
            ru,
            "—   No matched single-station measurement",
            "—   Нет сопоставимого замера на одной станции",
        ),
    );
    svg.text(
        1085,
        590,
        19,
        GREY,
        true,
        tr(
            ru,
            "One stream · two Radeon 8060S",
            "Один поток · две Radeon 8060S",
        ),
    );
    svg.finish()
}
struct Focus {
    code: f64,
    prose: f64,
    old: f64,
    new: f64,
    fast: usize,
    pass: usize,
}
fn focus(m: &Entry) -> Result<Focus> {
    let (code, prose): (Vec<_>, Vec<_>) = m.pair.samples.iter().cloned().partition(|s| {
        ["py_", "go_", "ts_", "rust_"]
            .iter()
            .any(|k| s.task.starts_with(k))
    });
    ensure!(code.len() == 8 && prose.len() == 12);
    let starts = json("experiments/deepseek-load/starts.json")?;
    let avg = |sliced: bool| -> Result<f64> {
        let v = rows(&starts)?
            .iter()
            .filter(|v| v["sliced"] == sliced)
            .map(|v| num(&v["ready_s"]))
            .collect::<Result<Vec<_>>>()?;
        ensure!(v.len() == 2);
        Ok((v[0] + v[1]) / 2.)
    };
    Ok(Focus {
        code: rate(&code)?,
        prose: rate(&prose)?,
        old: avg(false)?,
        new: avg(true)?,
        fast: code.iter().filter(|s| s.rate >= 50.).count(),
        pass: prose.iter().filter(|s| s.rate >= 50.).count(),
    })
}
fn detail(m: &Entry, f: &Focus, ru: bool) -> String {
    let mut s = Svg::new(
        366,
        "DeepSeek V4.1 Flash 1214",
        tr(
            ru,
            "Pooled short answers at 1M context. Startup is a separate comparison at 32K.",
            "Общая скорость коротких ответов при окне 1М. Загрузку замеряли отдельно при 32К.",
        ),
    );
    s.text(34, 49, 28, PAPER, false, "DeepSeek V4.1 Flash 1214");
    s.text(
        1084,
        48,
        20,
        LILAC,
        true,
        "DSpark   /   UD-Q2_K_XL   /   1M",
    );
    s.rect(34, 72, 1050, 1, 0, "#343b52");
    let n = f.code.max(f.prose).max(m.pair.pooled).max(50.);
    let width = |v: f64| (v / n * 320.).round() as i32;
    s.text(
        34,
        111,
        19,
        GREY,
        false,
        tr(
            ru,
            "Throughput by task · tok/s",
            "Скорость по задачам · ток/с",
        ),
    );
    for (i, (name, v, fill)) in [
        (tr(ru, "Code", "Код"), f.code, MINT),
        (tr(ru, "Prose", "Текст"), f.prose, "#91acf8"),
        (tr(ru, "All 20", "Все 20"), m.pair.pooled, LILAC),
    ]
    .iter()
    .enumerate()
    {
        let y = 136 + 54 * i as i32;
        s.text(35, y + 21, 23, PAPER, false, name);
        s.rect(143, y, 320, 24, 7, "#232e48");
        s.rect(143, y, width(*v), 24, 7, fill);
        s.text(567, y + 24, 29, fill, true, &fmt(*v, ru));
    }
    let x = 143 + width(50.);
    writeln!(
        s.0,
        r##"<path d="M{x} 124v162" stroke="#f4f7ff" stroke-width="2" stroke-dasharray="4 5"/>"##
    )
    .unwrap();
    s.text(x + 8, 302, 17, GREY, true, "50");
    s.text(
        34,
        339,
        19,
        GREY,
        false,
        &format!(
            "{}  {}/8 {}   ·   {}/12 {}",
            tr(ru, "≥50 tok/s", "≥50 ток/с"),
            f.fast,
            tr(ru, "code", "код"),
            f.pass,
            tr(ru, "prose", "текст")
        ),
    );
    s.rect(619, 102, 1, 232, 0, "#333e57");
    s.text(
        665,
        111,
        20,
        GREY,
        false,
        tr(
            ru,
            "C++ loader · separate 32K run",
            "Загрузчик C++ · отдельно при 32К",
        ),
    );
    s.text(
        665,
        177,
        55,
        ORANGE,
        false,
        &format!("{}×", fmt(f.old / f.new, ru)),
    );
    s.text(
        665,
        215,
        22,
        PAPER,
        false,
        tr(
            ru,
            "Faster startup with sliced reads",
            "Ускорение запуска при чтении по частям",
        ),
    );
    let unit = tr(ru, "s", "с");
    s.text(
        665,
        274,
        31,
        PAPER,
        false,
        &format!("{} {unit}   →   {} {unit}", fmt(f.old, ru), fmt(f.new, ru)),
    );
    s.text(
        665,
        339,
        19,
        GREY,
        false,
        tr(
            ru,
            "Mean of two starts per build",
            "Среднее по двум запускам каждой сборки",
        ),
    );
    s.finish()
}
fn compact(list: &[Entry], ru: bool) -> String {
    let mut svg = Svg::new(
        702,
        tr(ru, "Pair speeds", "Скорость пары"),
        tr(
            ru,
            "Eight model medians, tokens per second.",
            "Восемь моделей. Медиана в токенах за секунду.",
        ),
    )
    .narrow();
    svg.text(
        24,
        43,
        27,
        PAPER,
        false,
        tr(ru, "Decode speed", "Скорость генерации"),
    );
    svg.text(534, 43, 21, GREY, true, tr(ru, "tok/s", "ток/с"));
    svg.rect(24, 62, 511, 1, 0, "#354057");
    let max = list[0].pair.median;
    for (i, e) in list.iter().enumerate() {
        let y = 103 + i as i32 * 71;
        let c = if e.id == DS { LILAC } else { MINT };
        svg.text(24, y, 24, if e.id == DS { c } else { PAPER }, false, e.name);
        svg.text(534, y, 25, c, true, &fmt(e.pair.median, ru));
        let w = |value: f64| (510. * value / max).round() as i32;
        svg.rect(25, y + 13, 510, 10, 5, "#29334d");
        svg.rect(25, y + 13, w(e.pair.median), 10, 5, c);
        if let Some(single) = e.single {
            svg.rect(25, y + 28, w(single), 4, 2, "#8e9dc1");
        }
    }
    svg.rect(24, 660, 29, 10, 4, MINT);
    svg.text(64, 672, 20, GREY, false, tr(ru, "Pair", "Две станции"));
    svg.rect(270, 663, 29, 4, 2, "#8e9dc1");
    svg.text(309, 672, 20, GREY, false, tr(ru, "Single", "Одна станция"));
    svg.finish()
}
fn compact_detail(m: &Entry, f: &Focus, ru: bool) -> String {
    let mut svg = Svg::new(432, "DeepSeek V4.1 Flash", "DSpark / UD-Q2_K_XL").narrow();
    svg.text(24, 47, 28, PAPER, false, "DeepSeek V4.1 Flash 1214");
    svg.text(24, 88, 21, LILAC, false, "DSpark   /   UD-Q2_K_XL   /   1M");
    svg.text(534, 88, 21, GREY, true, tr(ru, "tok/s", "ток/с"));
    let max = f.code.max(f.prose).max(m.pair.pooled);
    for (i, (title, value, color)) in [
        (tr(ru, "Code", "Код"), f.code, MINT),
        (tr(ru, "Prose", "Текст"), f.prose, "#91acf8"),
        (tr(ru, "All 20", "Все 20"), m.pair.pooled, LILAC),
    ]
    .iter()
    .enumerate()
    {
        let y = 143 + i as i32 * 53;
        svg.text(24, y, 23, PAPER, false, title);
        svg.rect(129, y - 21, 283, 20, 7, "#232e48");
        svg.rect(
            129,
            y - 21,
            (*value * 283. / max).round() as i32,
            20,
            7,
            color,
        );
        svg.text(535, y, 27, color, true, &fmt(*value, ru));
    }
    svg.rect(25, 286, 510, 1, 0, "#343b52");
    svg.text(
        25,
        334,
        22,
        GREY,
        false,
        tr(
            ru,
            "C++ loader · separate run at 32K",
            "Загрузчик C++ · отдельно при 32К",
        ),
    );
    let unit = tr(ru, "s", "с");
    svg.text(
        24,
        391,
        29,
        PAPER,
        false,
        &format!("{} {unit} → {} {unit}", fmt(f.old, ru), fmt(f.new, ru)),
    );
    svg.text(
        533,
        391,
        35,
        ORANGE,
        true,
        &format!("{}×", fmt(f.old / f.new, ru)),
    );
    svg.finish()
}

// Relative URLs on the default branch can be cached longer than the rendered README.
// Use the image bytes to name every front-page illustration, including narrow sources.
fn current_asset(doc: &str, stem: &str) -> Result<String> {
    let base = format!("assets/{stem}");
    let mut names = BTreeSet::new();
    for (index, _) in doc.match_indices(&base) {
        let Some((name, _)) = doc[index..].split_once(".svg") else {
            continue;
        };
        let suffix = &name[base.len()..];
        if suffix.is_empty()
            || suffix
                .strip_prefix("-v")
                .is_some_and(|h| h.len() == 12 && h.bytes().all(|v| v.is_ascii_hexdigit()))
        {
            names.insert(format!("{name}.svg"));
        }
    }
    ensure!(
        names.len() == 1,
        "missing or inconsistent illustration {stem}"
    );
    names.pop_first().context("missing illustration")
}

fn fingerprinted(stem: &str, svg: &str) -> String {
    use sha2::{Digest, Sha256};
    let hash = hex::encode(Sha256::digest(svg.as_bytes()));
    format!("assets/{stem}-v{}.svg", &hash[..12])
}
fn publish_figure(
    doc: &mut String,
    stem: &str,
    body: &str,
    also: &[&str],
    write: bool,
) -> Result<()> {
    let path = fingerprinted(stem, body);
    update(&path, body, write)?;
    let previous = current_asset(doc, stem)?;
    if previous != path {
        ensure!(write, "stale image address for {stem}");
        *doc = doc.replace(&previous, &path);
        println!("updated {previous} to {path}");
    }
    for file in also {
        let content = read(file)?;
        let old = current_asset(&content, stem)?;
        if old != path {
            ensure!(write, "unexpected asset URL in {file}");
            update(file, &content.replace(&old, &path), write)?;
        }
    }
    Ok(())
}
fn group(n: u64) -> String {
    let mut s = n.to_string();
    let mut i = s.len();
    while i > 3 {
        i -= 3;
        s.insert(i, ',');
    }
    s
}
fn checked(a: &Value) -> Result<usize> {
    let v = rows(a)?;
    ensure!(v.len() == 24 && v.iter().all(Value::is_boolean));
    Ok(v.iter().filter(|x| **x == true).count())
}
const HEAD: &str = "| Model | Quant | Window | One | Two | Gain | Pair TTFT |\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
fn result_row(m: &Entry, label: &str, quant: &str) -> String {
    let base = m
        .single
        .map(|n| format!("{n:.2}"))
        .unwrap_or_else(|| "—".into());
    let delta = m
        .gain()
        .map(|n| format!("+{n:.2}%"))
        .unwrap_or_else(|| "—".into());
    format!(
        "| [{label}](models/{}/) | {quant} | {} | {base} | **{:.2}** | {delta} | {} ms |\n",
        m.id,
        m.window(),
        m.pair.median,
        group(m.pair.first.round_ties_even() as u64)
    )
}
fn detailed(list: &[Entry]) -> Result<(String, String)> {
    let mut timings = HEAD.to_string();
    let mut quality = String::from(
        "| Pair | Input tokens | Long tok/s | Standard | Thinking |\n| :-- | --: | --: | --: | --: |\n",
    );
    for m in list {
        let id = m.id;
        if id == DS {
            let d = json("models/deepseek-v41-flash/checks.json")?;
            timings.push_str(&result_row(
                m,
                "DeepSeek V4.1 Flash 1214",
                d["format"].as_str().context("format")?,
            ));
            let ledger = json("models/deepseek-v41-flash/retrieval.json")?;
            let r = rows(&ledger["tests"])?
                .iter()
                .find(|r| r["context"] == m.context)
                .context("no retrieval")?;
            ensure!(
                r["exact"] == true
                    && r["matches"] == 3
                    && r["ordered"] == true
                    && r["completion_tokens"] == 10
            );
            let a = rows(&d["items"])?;
            ensure!(a.len() == 48);
            let score = |r: &[Value]| r.iter().filter(|s| s["valid"] == true).count();
            writeln!(
                quality,
                "| [DeepSeek V4.1 Flash 1214](models/{id}/) · UD-Q2_K_XL | {} | — | {}/24 | {}/24 |",
                group(r["prompt_tokens"].as_u64().context("prompt")?),
                score(&a[..24]),
                score(&a[24..])
            )?;
        } else {
            let d = json(&format!("models/{id}/measurements.json"))?;
            let name = d["name"].as_str().context("name")?;
            let q = d["quant"].as_str().context("format")?;
            timings.push_str(&result_row(m, name, q));
            let end = &d["near_limit"];
            let input = end["prompt"].as_u64().context("length")?;
            ensure!(end["completion"] == 320 && input + 320 <= m.context);
            let p = &d["passes"]["two"];
            let standard = checked(&p["standard"])?;
            let thinking = checked(&p["thinking"])?;
            if let Some(one) = d["passes"].get("one") {
                checked(&one["standard"])?;
                checked(&one["thinking"])?;
            }
            writeln!(
                quality,
                "| [{name}](models/{id}/) · {q} | {} | {:.2} | {standard}/24 | {thinking}/24 |",
                group(input),
                num(&end["decode_tps"])?
            )?;
        }
    }
    Ok((timings, quality))
}

fn archive() -> Result<String> {
    let id = ARCHIVED[0];
    let file = |tag: &str| json(&format!("models/{id}/{tag}.json"));
    let data = file("measurements")?;
    let prev = file("earlier-pair")?;
    let two = &data["passes"]["two"];
    let before = rows(&prev["earlier"])?;
    let current = rows(&two["rows"])?;
    let first = summary(before, false)?;
    let paired = summary(current, false)?;
    ensure!(
        prev["stations"] == 2 && prev["context"] == data["context"] && data["context"] == 262144
    );
    for (a, b) in before.iter().zip(current) {
        ensure!(
            a["task"] == b["task"]
                && a["prompt"] == b["prompt"]
                && num(&a["rate"])? < num(&b["rate"])?
        );
    }
    let claim = format!(
        "{:.2} to {:.2} tok/s (+{:.2}%)",
        first.median,
        paired.median,
        100. * (paired.median / first.median - 1.)
    );
    ensure!(read("ARCHIVE.md")?.contains(&claim), "update 397B trial");
    let mm = json("models/minimax-m31-flash/target.json")?;
    let mut samples = Vec::new();
    for row in rows(&mm["pairs"])? {
        let mut p = row["dspark"].clone();
        p["task"] = row["task"].clone();
        samples.push(p);
    }
    let pilot = summary(&samples, false)?;
    let mut out = HEAD.to_string();
    writeln!(
        out,
        "| [Qwen3.5-397B-A17B](models/{id}/) | UD-IQ4_XS | 256K | — | **{:.2}** | — | {:.0} ms |",
        paired.median, paired.first
    )?;
    writeln!(
        out,
        "| [MiniMax M3.1 Flash · pilot](models/{}/) | UD-IQ3_S | 1,000,000 | — | **{:.2}** | — | {} ms |",
        ARCHIVED[1],
        pilot.median,
        group(pilot.first.round_ties_even() as u64)
    )?;
    let end = &data["near_limit"];
    let input = end["prompt"].as_u64().context("length")?;
    ensure!(end["completion"] == 320 && input + 320 <= 262144);
    writeln!(
        out,
        "\nThe 397B run at {} input tokens delivered **{:.2} tok/s**. Exact scores were {}/24 with direct answers and {}/24 with thinking. MiniMax used a different allowance.",
        group(input),
        num(&end["decode_tps"])?,
        checked(&two["standard"])?,
        checked(&two["thinking"])?
    )?;
    Ok(out)
}
fn verify_lock() -> Result<()> {
    use sha2::{Digest, Sha256};
    let data = json("engines/lock.json")?;
    for (name, e) in data.as_object().context("lock")? {
        let path = e["patch"].as_str().context("patch")?;
        ensure!(path.starts_with("engines/") && !path.contains(".."));
        let actual = hex::encode(Sha256::digest(fs::read(Path::new(ROOT).join(path))?));
        ensure!(e["sha256"] == actual, "patch digest mismatch for {name}");
    }
    Ok(())
}
fn region(before: &str, tag: &str, body: &str) -> Result<String> {
    let open = format!("<!-- {tag} -->");
    let close = format!("<!-- /{tag} -->");
    ensure!(
        before.matches(&open).count() == 1 && before.matches(&close).count() == 1,
        "missing or duplicate marker {tag}"
    );
    let (top, rest) = before.split_once(&open).context("open")?;
    let (_, end) = rest.split_once(&close).context("close")?;
    Ok(format!("{top}{open}\n{}\n{close}{end}", body.trim()))
}
fn update(path: &str, body: &str, write: bool) -> Result<()> {
    if write {
        fs::write(Path::new(ROOT).join(path), body)?;
    } else {
        ensure!(
            read(path)? == body,
            "{path} is out of date. Run pages --write and review the diff."
        );
    }
    Ok(())
}
fn main() -> Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let edit = match args.first().map(String::as_str) {
        None | Some("--check") => false,
        Some("--write") => true,
        _ => bail!("usage: pages [--check|--write]"),
    };
    ensure!(args.len() <= 1);
    let list = load()?;
    let ds = list
        .iter()
        .find(|m| m.id == DS)
        .context("missing DeepSeek")?;
    let f = focus(ds)?;
    verify_lock()?;
    let (times, checks) = detailed(&list)?;
    let results = region(
        &region(&read("RESULTS.md")?, "results", &times)?,
        "quality",
        &checks,
    )?;
    let history = region(&read("ARCHIVE.md")?, "archive", &archive()?)?;
    update("ARCHIVE.md", &history, edit)?;
    update("RESULTS.md", &results, edit)?;
    for ru in [false, true] {
        let tail = tr(ru, "", "-ru");
        let path = tr(ru, "README.md", "README.ru.md");
        let doc = region(&read(path)?, "models", &table(&list, ru)?)?;
        let med = fmt(ds.pair.median, ru);
        let code = fmt(f.code, ru);
        let prose = fmt(f.prose, ru);
        let pooled = fmt(ds.pair.pooled, ru);
        let first = ds.pair.first.round();
        let ds_text = if ru {
            format!(
                "При окне 1М медиана по 20 коротким ответам составила **{med} ток/с**. По суммарному времени генерации получаем **{code}** на коде, **{prose}** на текстах и **{pooled} ток/с** на всём наборе. Медиана до первого токена составила {first} мс."
            )
        } else {
            format!(
                "At 1M context the median across 20 short answers was **{med} tok/s**. Rates over total decode time were **{code}** on code, **{prose}** on prose and **{pooled} tok/s** overall. Median time to first token was {first} ms."
            )
        };
        let mut doc = region(&doc, "deepseek", &ds_text)?;
        let cover = format!("strix-halo{tail}");
        let cover_text = read(&current_asset(&doc, &cover)?)?;
        publish_figure(&mut doc, &cover, &cover_text, &[], edit)?;
        publish_figure(
            &mut doc,
            &format!("throughput{tail}"),
            &overview(&list, ru),
            if ru { &[] } else { &["RESULTS.md"] },
            edit,
        )?;
        publish_figure(
            &mut doc,
            &format!("deepseek-1214{tail}"),
            &detail(ds, &f, ru),
            if ru {
                &[]
            } else {
                &["models/deepseek-v41-flash/README.md"]
            },
            edit,
        )?;
        publish_figure(
            &mut doc,
            &format!("throughput-small{tail}"),
            &compact(&list, ru),
            &[],
            edit,
        )?;
        publish_figure(
            &mut doc,
            &format!("deepseek-1214-small{tail}"),
            &compact_detail(ds, &f, ru),
            &[],
            edit,
        )?;
        update(path, &doc, edit)?;
    }
    navigation::verify(Path::new(ROOT))?;
    for m in &list {
        println!(
            "{:32} {:6.2} tok/s · {:4.0} ms · {} streams",
            m.id,
            m.pair.median,
            m.pair.first,
            m.pair.samples.len()
        )
    }
    println!(
        "DeepSeek code {:.2}, prose {:.2}, overall {:.2}, loader {:.2}x",
        f.code,
        f.prose,
        ds.pair.pooled,
        f.old / f.new
    );
    Ok(())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn changed_image_changes_url() {
        let x = fingerprinted("throughput", "x");
        let y = fingerprinted("throughput", "y");
        assert_ne!(x, y);
        let page = format!(
            "<source srcset=\"assets/throughput-small-v0123456789ab.svg\"><img src=\"{x}\">"
        );
        assert_eq!(current_asset(&page, "throughput").unwrap(), x);
    }
    #[test]
    fn no_partial_edit() {
        assert!(region("incomplete", "models", "x").is_err());
    }
    #[test]
    fn order_and_clock() {
        let mut d = json("models/deepseek-v41-flash/speed-1m.json").unwrap();
        let r = d["speed"].as_array_mut().unwrap();
        assert!(summary(r, false).is_ok());
        r.swap(1, 2);
        assert!(summary(r, false).is_err());
        r.swap(1, 2);
        r[0]["last"] = r[0]["first"].clone();
        assert!(summary(r, false).is_err());
    }
    #[test]
    fn both_editions() {
        let list = load().unwrap();
        for ru in [true, false] {
            let page = table(&list, ru).unwrap();
            let graphic = overview(&list, ru);
            for m in &list {
                assert!(graphic.contains(m.name) && page.contains(m.name));
                assert!(graphic.contains(&fmt(m.pair.median, ru)));
            }
            for old in ARCHIVED {
                assert!(!page.contains(old));
            }
        }
    }
}
