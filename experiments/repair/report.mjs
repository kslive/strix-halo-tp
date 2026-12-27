import assert from "node:assert/strict";
import { readFileSync as read } from "node:fs";
const load = name => JSON.parse(read(new URL(name,import.meta.url)));
const tasks = load("cases.json");
const series = load("results.json");
const expected = [["off",3072],["low",3072],["max",3072],["max",8192],["max",16384]];
assert.deepEqual(series.map(s=>[s.level,s.budget]),expected);
for (const {level,budget,scope,results} of series) {
  const indexes = results.map(row=>row.index);
  assert.deepEqual(indexes,scope==="full"?[...tasks.keys()]:[1,2,6]);
  let passed=0, tests=0, solved=0, tokens=0, seconds=0, truncated=0;
  for (const row of results) {
    const [task,,,cases] = tasks[row.index];
    assert.equal(task,row.task);
    assert.ok(row.seconds>0 && row.tokens>0 && row.tokens<=budget);
    assert.equal(row.total,cases.length);
    assert.equal(row.thinking,level!=="off");
    assert.ok(row.finish==="stop" || row.finish==="length");
    if (row.finish==="length") {
      assert.equal(row.tokens,budget);
      truncated++;
    }
    assert.ok(row.passed>=0 && row.passed<=row.total);
    if (row.failures===null) assert.equal(row.passed,0);
    else {
      assert.equal(new Set(row.failures).size,row.total-row.passed);
      assert.ok(row.failures.every(n=>Number.isInteger(n) && n>=0 && n<cases.length));
    }
    passed+=row.passed; tests+=row.total;
    solved+=Number(row.passed===row.total); tokens+=row.tokens; seconds+=row.seconds;
  }
  console.log(level, budget, scope, solved+"/"+results.length,"functions", passed+"/"+tests,
              "assertions",truncated,"cut short", tokens,"tokens",seconds.toFixed(2),"s");
}
