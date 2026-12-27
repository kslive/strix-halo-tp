// Deliberately local. The answer is graded in WebAssembly and never executed by Node.
import { readFileSync as read } from "node:fs";
import { pathToFileURL } from "node:url";
import { grade } from "./grade.mjs";
const tasks = JSON.parse(read(new URL("./cases.json", import.meta.url)));
const prompt = (t)=>"Repair the JavaScript function in this module. Return only the complete replacement function named solve. Use plain JavaScript with no imports, I/O, or environment dependencies. Do not mutate input. Do not include an explanation.\n\nContract\n"+t[1]+"\n\nExisting implementation\n"+t[2];

export async function run({ model, level, budget, port, index }) {
  if (!/^[\w.-]+$/.test(model) || !["off", "low", "max"].includes(level) ||
      ![3072, 8192, 16384].includes(budget) || !Number.isInteger(port) ||
      port < 1 || port > 65535 || !Number.isInteger(index) || !tasks[index])
    throw new Error("invalid local test settings");
  const task = tasks[index];
  const request = {
    model,
    messages: [{ role: "user", content: prompt(task) }],
    temperature: 0,
    stream: false,
    max_tokens: budget,
    chat_template_kwargs: level === "off"
      ? { enable_thinking: false }
      : { enable_thinking: true, reasoning_effort: level },
  };
  const started = performance.now();
  const response = await fetch("http://127.0.0.1:" + port + "/v1/chat/completions", {
    method: "POST",
    headers: { "content-type": "application/json" },
    redirect: "error",
    body: JSON.stringify(request),
    signal: AbortSignal.timeout(1000000),
  });
  if (!response.ok) throw new Error("inference failed, HTTP " + response.status);
  const bytes = [];
  let length = 0;
  for await (const chunk of response.body) {
    length += chunk.byteLength;
    if (length > 8 * 1024 * 1024) throw new Error("response too large");
    bytes.push(chunk);
  }
  const elapsed = (performance.now() - started) / 1000;
  const data = JSON.parse(Buffer.concat(bytes).toString("utf8"));
  const choice = data.choices?.[0];
  const message = choice?.message;
  const tokens = data.usage?.completion_tokens;
  if (!message || !Number.isInteger(tokens) || tokens > budget || tokens < 0 ||
      !["stop","length"].includes(choice.finish_reason))
    throw new Error("incomplete response");
  const result = grade(typeof message.content === "string" ? message.content : "", index);
  return {
    level, budget, task: task[0], index, finish: choice.finish_reason,
    tokens, seconds: +elapsed.toFixed(6),
    thinking: Boolean(message.reasoning_content || message.reasoning), ...result,
  };
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [level, cap, targetPort = "19561", model = "deepseek-v41-flash", name] = process.argv.slice(2);
  if (!level || !cap) throw new Error("node run.mjs off|low|max 3072|8192|16384 [port] [model] [task]");
  const indexes = name ? [tasks.findIndex(t => t[0] === name)] : [...tasks.keys()];
  for (const index of indexes)
    console.log(JSON.stringify(await run({model, level, budget: Number(cap), port: Number(targetPort), index})));
}
